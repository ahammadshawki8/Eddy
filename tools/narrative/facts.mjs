// Decode Eddy's black-box journal (64-byte records, see src/core/journal.h) into a fact table.
const STATE_NAMES = ['IDLE', 'PRIMING', 'RUNNING', 'PAUSED', 'ALARM', 'EMPTY'];
const EVENT_KINDS = { 1: 'ALARM', 2: 'ALARM CLEARED', 3: 'COMMAND', 4: 'RESTORE', 5: 'POWER', 6: 'INTERACTION GUARD', 7: 'STATE' };
const TYPES = { 1: 'STATE', 2: 'EVENT', 3: 'SAMPLE' };

const CRC_TABLE = (() => {
  const t = new Uint32Array(256);
  for (let n = 0; n < 256; n++) {
    let c = n;
    for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
    t[n] = c >>> 0;
  }
  return t;
})();

function crc32(bytes) {
  let c = 0xffffffff;
  for (const b of bytes) c = CRC_TABLE[(c ^ b) & 0xff] ^ (c >>> 8);
  return (c ^ 0xffffffff) >>> 0;
}

export function decodeJournal(buf) {
  const out = [];
  for (let off = 0; off + 64 <= buf.length; off += 64) {
    const r = buf.subarray(off, off + 64);
    const type = r.readUInt32LE(4);
    const rec = {
      seq: r.readUInt32LE(0),
      type: TYPES[type] ?? `UNKNOWN(${type})`,
      t_ms: Number(r.readBigUInt64LE(8)),
      valid: crc32(r.subarray(0, 60)) === r.readUInt32LE(60) && !!TYPES[type],
    };
    const p = r.subarray(16, 60);
    if (rec.type === 'STATE') {
      Object.assign(rec, {
        group: p.readUInt32LE(0),
        ch: 'AB'[p[4]] ?? '?',
        state: STATE_NAMES[p[5]] ?? String(p[5]),
        syringe_ml: p[6],
        rate: p.readDoubleLE(8),
        delivered: p.readDoubleLE(16),
        remaining: p.readDoubleLE(24),
        alarms: p.readUInt32LE(32),
      });
    } else if (rec.type === 'EVENT') {
      const end = p.indexOf(0, 8);
      Object.assign(rec, {
        kind: EVENT_KINDS[p.readUInt32LE(0)] ?? `EVENT ${p.readUInt32LE(0)}`,
        ch: p[4] < 2 ? 'AB'[p[4]] : '',
        detail: p.subarray(8, end < 0 ? 44 : end).toString('ascii'),
      });
    }
    out.push(rec);
  }
  return out;
}

export function clock(ms) {
  const s = Math.floor(ms / 1000);
  return [Math.floor(s / 3600), Math.floor((s % 3600) / 60), s % 60].map((v) => String(v).padStart(2, '0')).join(':');
}

// One row per event, plus a row whenever a channel's state or rate changes.
export function buildFacts(recs) {
  const facts = [];
  const last = {};
  for (const r of recs) {
    if (!r.valid) continue;
    if (r.type === 'EVENT') {
      const what = r.kind === 'COMMAND' ? `Command: ${r.detail}` : r.kind === 'ALARM' ? `Alarm: ${r.detail}` : `${r.kind[0]}${r.kind.slice(1).toLowerCase()}: ${r.detail}`;
      facts.push({ t_ms: r.t_ms, time: clock(r.t_ms), channel: r.ch || 'both', what });
    } else if (r.type === 'STATE') {
      const prev = last[r.ch];
      if (!prev || prev.state !== r.state || prev.rate !== r.rate) {
        facts.push({
          t_ms: r.t_ms, time: clock(r.t_ms), channel: r.ch,
          what: `State ${r.state} at ${r.rate.toFixed(2)} mL/h, ${r.delivered.toFixed(3)} mL delivered, ${r.remaining.toFixed(2)} mL left in a ${r.syringe_ml} mL syringe`,
        });
      }
      last[r.ch] = r;
    }
  }
  return facts.sort((a, b) => a.t_ms - b.t_ms);
}

export function factsTable(facts) {
  const rows = facts.map((f) => `| ${f.time} | ${f.channel} | ${f.what} |`);
  return ['| Time (since start) | Channel | What the pump recorded |', '|---|---|---|', ...rows].join('\n');
}

// Numbers in the report that do not appear anywhere in the fact table.
export function unsupportedNumbers(text, table) {
  const nums = text.match(/\d+(?:[.:]\d+)*/g) ?? [];
  const allowed = new Set(table.match(/\d+(?:[.:]\d+)*/g) ?? []);
  return [...new Set(nums.filter((n) => !allowed.has(n)))];
}
