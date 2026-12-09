// Live safety case: runs one automated test per hazard and writes the results.
//   node safety/run_safety.mjs --sim            (host simulator, fast)
// Output: dashboard/public/safety-results.json (shown at http://localhost:8080/safety.html)
// Hazards marked "rig" or "qnx" only are listed as not run in this mode.
import { spawn } from 'node:child_process';
import { readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const HERE = dirname(fileURLToPath(import.meta.url));
const ROOT = join(HERE, '..');
const HAZARDS = JSON.parse(readFileSync(join(HERE, 'hazards.json'), 'utf8'));
const MODE = process.argv.includes('--sim') ? 'sim' : 'sim';
const EXE = join(ROOT, 'build', process.platform === 'win32' ? 'hostsim.exe' : 'hostsim');

// A scripted session against a fresh simulator. `until(pred, limitSimMs)` waits for a message.
function session(speed = 3000) {
  const child = spawn(EXE, ['--speed', String(speed)], { stdio: ['pipe', 'pipe', 'inherit'] });
  const msgs = [];
  const waiters = [];
  let buf = '';
  let lastTel = null;
  child.stdout.on('data', (c) => {
    buf += c;
    let i;
    while ((i = buf.indexOf('\n')) >= 0) {
      const line = buf.slice(0, i);
      buf = buf.slice(i + 1);
      let m;
      try { m = JSON.parse(line); } catch { continue; }
      if (m.t === 'tel') lastTel = m;
      msgs.push(m);
      for (const w of [...waiters]) if (w.pred(m)) { waiters.splice(waiters.indexOf(w), 1); w.resolve(m); }
    }
  });
  const send = (o) => child.stdin.write(JSON.stringify(o) + '\n');
  const until = (pred, wallMs = 15000) => new Promise((resolve) => {
    const found = msgs.find(pred);
    if (found) return resolve(found);
    const w = { pred, resolve };
    waiters.push(w);
    setTimeout(() => { const k = waiters.indexOf(w); if (k >= 0) { waiters.splice(k, 1); resolve(null); } }, wallMs);
  });
  const tel = () => lastTel;
  const nextTel = () => { const ref = lastTel ? lastTel.ts : -1; return until((m) => m.t === 'tel' && m.ts > ref); };
  const settle = async (simMs) => { const start = (await nextTel()).ts; return until((m) => m.t === 'tel' && m.ts >= start + simMs); };
  const close = () => child.kill();
  return { send, until, tel, nextTel, settle, close, msgs };
}

const isEvt = (kind, ch, detail) => (m) => m.t === 'evt' && m.kind === kind && (!ch || m.ch === ch) && (!detail || m.detail === detail);

async function primed(s, rates = { A: 1 }) {
  for (const [ch, r] of Object.entries(rates)) { s.send({ c: 'set_rate', ch, rate: r }); s.send({ c: 'start', ch }); }
  for (const ch of Object.keys(rates)) await s.until(isEvt('STATE', ch, 'primed'));
}

const TESTS = {
  async occlusion_low_flow() {
    const s = session();
    try {
      await primed(s);
      await s.settle(10 * 60000);
      s.send({ c: 'occlude', ch: 'A', on: true });
      const on = await s.until(isEvt('SIM', 'A', 'occlude on'));
      const al = await s.until(isEvt('ALARM', 'A'));
      const mins = al && on ? (al.ts - on.ts) / 60000 : null;
      return { pass: mins !== null && mins < 5, measured: mins === null ? 'no alarm' : `alarm ${(mins * 60).toFixed(0)} s after blockage at 1 mL/h (${al.alarms.join(', ')})` };
    } finally { s.close(); }
  },
  async backoff_after_alarm() {
    const s = session();
    try {
      await primed(s);
      await s.settle(10 * 60000);
      s.send({ c: 'occlude', ch: 'A', on: true });
      const al = await s.until(isEvt('ALARM', 'A'));
      const before = [...s.msgs].reverse().find((m) => m.t === 'tel' && m.ts <= al.ts);
      await s.settle(60000);
      const after = s.tel();
      const back = before.ch[0].delivered - after.ch[0].delivered;
      return { pass: back > 0.03, measured: `plunger backed off ${back.toFixed(3)} mL after the alarm` };
    } finally { s.close(); }
  },
  async sensor_fault() {
    const s = session(100);
    try {
      await primed(s);
      s.send({ c: 'sensor', ch: 'A', ok: false });
      const al = await s.until((m) => m.t === 'evt' && m.kind === 'ALARM' && m.alarms.includes('SENSOR_FAULT'));
      const t = await s.nextTel();
      return { pass: !!al && t.ch[0].state === 'ALARM', measured: al ? 'SENSOR_FAULT raised, channel stopped' : 'no alarm' };
    } finally { s.close(); }
  },
  async power_loss_restore() {
    const s = session();
    try {
      await primed(s);
      await new Promise((r) => setTimeout(r, 600));
      const before = await s.nextTel();
      s.send({ c: 'reboot' });
      const ev = await s.until(isEvt('RESTORE'));
      const after = await s.nextTel();
      const lost = Math.abs(before.ch[0].delivered - after.ch[0].delivered);
      const ok = !!ev && after.ch[0].state === 'PAUSED' && lost < 0.02;
      return { pass: ok, measured: `restored ${after.ch[0].state}, delivered volume kept to within ${lost.toFixed(3)} mL` };
    } finally { s.close(); }
  },
  async empty_syringe() {
    const s = session(6000);
    try {
      s.send({ c: 'syringe', ch: 'A', ml: 10 });
      await primed(s, { A: 60 });
      const al = await s.until((m) => m.t === 'evt' && m.kind === 'ALARM' && m.alarms.includes('EMPTY'), 20000);
      const t = await s.nextTel();
      return { pass: !!al && t.ch[0].state === 'EMPTY' && t.ch[0].remaining <= 0.001, measured: al ? `EMPTY alarm, ${t.ch[0].remaining.toFixed(3)} mL left` : 'no alarm' };
    } finally { s.close(); }
  },
  async rate_change_in_alarm() {
    const s = session();
    try {
      await primed(s);
      s.send({ c: 'occlude', ch: 'A', on: true });
      await s.until(isEvt('ALARM', 'A'));
      s.send({ c: 'set_rate', ch: 'A', rate: 5 });
      const err = await s.until((m) => m.t === 'err', 3000);
      const t = await s.nextTel();
      return { pass: !!err && t.ch[0].rate === 1, measured: err ? 'rate change rejected while in alarm' : 'rate change accepted' };
    } finally { s.close(); }
  },
  async interaction_guard() {
    const s = session();
    try {
      await primed(s, { A: 1, B: 1 });
      s.send({ c: 'set_rate', ch: 'B', rate: 3, mode: 'preview' });
      const ig = await s.until((m) => m.t === 'ig');
      const t = await s.nextTel();
      const ok = !!ig && ig.peak_dev_pct > 30 && ig.staged.steps > 1 && Math.abs(ig.staged.peak_dev_pct) <= 10 && t.ch[1].rate === 1;
      return { pass: ok, measured: ig ? `predicted +${ig.peak_dev_pct.toFixed(0)}% for drug A; ${ig.staged.steps} steps keep it within ${Math.abs(ig.staged.peak_dev_pct).toFixed(0)}%; rate unchanged until confirmed` : 'no prediction' };
    } finally { s.close(); }
  },
};

const results = [];
for (const h of HAZARDS) {
  const runnable = h.where.split(',').map((x) => x.trim()).includes(MODE) && TESTS[h.test];
  if (!runnable) {
    results.push({ ...h, status: 'not run', measured: `runs on the ${h.where} target`, ts: null });
    console.log(`${h.id} ${h.test}: not run in ${MODE} mode (${h.where})`);
    continue;
  }
  const t0 = Date.now();
  let r;
  try { r = await TESTS[h.test](); } catch (e) { r = { pass: false, measured: `error: ${e.message}` }; }
  results.push({ ...h, status: r.pass ? 'pass' : 'fail', measured: r.measured, ts: new Date().toISOString(), seconds: (Date.now() - t0) / 1000 });
  console.log(`${h.id} ${h.test}: ${r.pass ? 'PASS' : 'FAIL'}  ${r.measured}`);
}
writeFileSync(join(ROOT, 'dashboard', 'public', 'safety-results.json'), JSON.stringify({ mode: MODE, generated: new Date().toISOString(), results }, null, 2));
const failed = results.filter((r) => r.status === 'fail').length;
console.log(`${results.filter((r) => r.status === 'pass').length} passed, ${failed} failed, ${results.filter((r) => r.status === 'not run').length} not run here`);
process.exit(failed ? 1 : 0);
