// Eddy test panel: a one-page bench control panel for the real rig.
//   node tools/testpanel/server.mjs [--pi <ip>] [--port 8090]
// Then open http://localhost:8090.
//
// The server finds the Pi on the laptop's network (or uses --pi), keeps one SSH
// shell open for quick commands, runs long actions (motor moves, clamp moves) in
// their own SSH session so STOP can cut them at once, and streams live readings
// to the page as Server-Sent Events. For bench testing only: no patient line.
import http from 'node:http';
import net from 'node:net';
import os from 'node:os';
import { spawn } from 'node:child_process';
import { readFile, writeFile } from 'node:fs/promises';
import { existsSync, readFileSync } from 'node:fs';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const HERE = dirname(fileURLToPath(import.meta.url));
const LAST_PI = join(HERE, '.last-pi');
const KEY = join(os.homedir(), '.ssh', 'eddy_pi');
const USER = 'qnxuser';
// The Pi's IP follows the phone hotspot; its host key is stored under its first address.
const HOST_KEY_ALIAS = '10.173.41.229';
const SSH_OPTS = ['-i', KEY, '-o', 'MACs=hmac-sha2-256', '-c', 'aes128-ctr', '-o', 'BatchMode=yes',
  '-o', 'ConnectTimeout=6', '-o', 'LogLevel=ERROR', '-o', `HostKeyAlias=${HOST_KEY_ALIAS}`,
  '-o', 'ServerAliveInterval=5', '-o', 'ServerAliveCountMax=2'];
const EDDY = '/data/home/qnxuser/eddy';
const TRAVEL_MM = 117.5; // carriage travel from the CAD fit check

const args = process.argv.slice(2);
const arg = (k) => { const i = args.indexOf(k); return i >= 0 ? args[i + 1] : undefined; };
const PORT = Number(arg('--port') ?? 8090);

// ---------- browser fan-out ----------
const clients = new Set();
const state = {
  pi: null, connected: false, mode: 'unknown', status: null, job: null,
  serial: { port: null, ports: [] }, travel: TRAVEL_MM,
};
const send = (obj) => { const s = `data: ${JSON.stringify(obj)}\n\n`; for (const r of clients) r.write(s); };
const recentLog = [];
const log = (text, level = 'info') => {
  const e = { t: 'log', text, level, at: Date.now() };
  recentLog.push(e); if (recentLog.length > 60) recentLog.shift();
  send(e);
  console.log(`[${level}] ${text}`);
};
const pushState = () => send({ t: 'state', ...state });

// ---------- SSH plumbing ----------
const sshSpawn = (host, remote) => spawn('ssh', [...SSH_OPTS, `${USER}@${host}`, remote], { stdio: ['pipe', 'pipe', 'pipe'], windowsHide: true });

function lines(stream, onLine) {
  let buf = '';
  stream.on('data', (c) => {
    buf += c.toString('utf8');
    let i;
    while ((i = buf.indexOf('\n')) >= 0) {
      const l = buf.slice(0, i).replace(/\r$/, '');
      buf = buf.slice(i + 1);
      if (l.trim()) onLine(l);
    }
  });
}

// One long-lived remote shell; commands run one at a time, each ends with a marker line.
class Shell {
  constructor(host) {
    this.host = host; this.queue = Promise.resolve(); this.pending = null; this.dead = false;
    this.p = sshSpawn(host, 'sh');
    lines(this.p.stdout, (l) => {
      if (!this.pending) return;
      const m = l.match(/^@@END@@ (\d+)$/);
      if (m) { const p = this.pending; this.pending = null; clearTimeout(p.timer); p.resolve({ code: Number(m[1]), out: p.out.join('\n') }); }
      else this.pending.out.push(l);
    });
    lines(this.p.stderr, (l) => log(`ssh: ${l}`, 'warn'));
    this.p.on('exit', () => {
      this.dead = true;
      if (this.pending) { this.pending.reject(new Error('the SSH link to the Pi closed')); this.pending = null; }
      onLinkLost();
    });
    this.p.stdin.on('error', () => {});
  }
  run(cmd, timeoutMs = 20000) {
    const job = () => new Promise((resolve, reject) => {
      if (this.dead) return reject(new Error('not connected to the Pi'));
      const timer = setTimeout(() => {
        if (this.pending) { this.pending = null; reject(new Error(`the Pi did not answer in ${timeoutMs / 1000} s`)); this.p.kill(); }
      }, timeoutMs);
      this.pending = { resolve, reject, out: [], timer };
      this.p.stdin.write(`{ cd ${EDDY} && ${cmd} ; } 2>&1 </dev/null; echo "@@END@@ $?"\n`);
    });
    const r = this.queue.then(job, job);
    this.queue = r.catch(() => {});
    return r;
  }
  close() { this.dead = true; try { this.p.stdin.end(); this.p.kill(); } catch { /* gone */ } }
}

// A remote process in its own SSH session. The first output line carries the
// remote PID (sudo's, which passes signals on), so stop() can send SIGTERM.
class Remote {
  constructor(host, cmd, onLine, onExit) {
    this.pid = null;
    this.p = sshSpawn(host, `cd ${EDDY} && echo "@@PID@@ $$" && exec sudo -n ${cmd} 2>&1`);
    lines(this.p.stdout, (l) => {
      const m = l.match(/^@@PID@@ (\d+)$/);
      if (m) this.pid = Number(m[1]); else onLine(l);
    });
    lines(this.p.stderr, (l) => onLine(l));
    this.p.on('exit', (code) => onExit?.(code));
    this.p.stdin.on('error', () => {});
  }
  async stop() {
    if (this.pid && shell && !shell.dead) await shell.run(`sudo -n kill -TERM ${this.pid} 2>/dev/null; true`, 5000).catch(() => {});
    setTimeout(() => { try { this.p.kill(); } catch { /* gone */ } }, 1500);
  }
}

let shell = null;
let stream = null;
let job = null;
let statusTimer = null;

// ---------- finding the Pi ----------
function tcpOpen(host, port, ms) {
  return new Promise((res) => {
    const s = net.connect({ host, port });
    const done = (ok) => { s.destroy(); res(ok); };
    s.setTimeout(ms, () => done(false));
    s.on('connect', () => done(true));
    s.on('error', () => done(false));
  });
}
function sshCheck(host) {
  return new Promise((res) => {
    const p = sshSpawn(host, 'echo eddy-ok');
    let out = '';
    p.stdout.on('data', (c) => { out += c; });
    p.on('exit', () => res(out.includes('eddy-ok')));
    p.on('error', () => res(false));
    setTimeout(() => { try { p.kill(); } catch { /* gone */ } }, 9000);
  });
}
async function findPi() {
  const tried = new Set();
  const tryHost = async (h) => { tried.add(h); return (await tcpOpen(h, 22, 1500)) && (await sshCheck(h)) ? h : null; };
  const first = arg('--pi') ?? (existsSync(LAST_PI) ? readFileSync(LAST_PI, 'utf8').trim() : null);
  if (first && await tryHost(first)) return first;
  for (const list of Object.values(os.networkInterfaces())) {
    for (const ni of list ?? []) {
      if (ni.family !== 'IPv4' || ni.internal) continue;
      const base = ni.address.split('.').slice(0, 3).join('.');
      const hosts = [];
      for (let i = 1; i < 255; i++) { const h = `${base}.${i}`; if (h !== ni.address && !tried.has(h)) hosts.push(h); }
      log(`looking for the Pi on ${base}.x`);
      const open = (await Promise.all(hosts.map(async (h) => ((await tcpOpen(h, 22, 1200)) ? h : null)))).filter(Boolean);
      for (const h of open) if (await tryHost(h)) return h;
    }
  }
  return null;
}

let connecting = false;
async function connect() {
  if (connecting) return;
  connecting = true;
  try {
    state.connected = false; pushState();
    const host = await findPi();
    if (!host) { log('Pi not found: is it on and on the same hotspot as this laptop? Retrying in 5 s', 'error'); setTimeout(connect, 5000); return; }
    await writeFile(LAST_PI, host).catch(() => {});
    state.pi = host;
    shell = new Shell(host);
    await shell.run('true');
    state.connected = true;
    log(`connected to the Pi at ${host}`, 'ok');
    await refreshStatus();
    state.mode = state.status?.guardian ? 'eddy' : 'bench';
    log(state.mode === 'eddy' ? 'the Eddy software is running (dashboard Live pump): press "Stop Eddy" for bench tests' : 'ready for bench tests');
    startStream();
    clearInterval(statusTimer);
    statusTimer = setInterval(() => refreshStatus().catch(() => {}), 3000);
    pushState();
  } catch (e) {
    log(`connect failed: ${e.message}; retrying in 5 s`, 'error');
    setTimeout(connect, 5000);
  } finally {
    connecting = false;
  }
}
function onLinkLost() {
  if (!state.connected) return;
  state.connected = false;
  clearInterval(statusTimer);
  stream = null;
  log('lost the link to the Pi; reconnecting', 'error');
  pushState();
  setTimeout(connect, 2000);
}

async function refreshStatus() {
  const r = await shell.run('sudo -n ./bench status', 8000);
  const line = r.out.split('\n').find((l) => l.startsWith('{'));
  if (!line) return;
  state.status = JSON.parse(line);
  send({ t: 'status', ...state.status });
  const running = !!state.status.guardian;
  if (!job && !modeBusy && state.mode !== 'unknown' && running !== (state.mode === 'eddy')) {
    state.mode = running ? 'eddy' : 'bench';
    log(running ? 'the Eddy software was started (dashboard Live pump): bench tests are locked' : 'the Eddy software stopped: bench tests available', 'warn');
    await stopStream();
    startStream();
    pushState();
  }
}

// ---------- live stream ----------
function startStream() {
  if (stream) return;
  const isBench = state.mode === 'bench';
  const cmd = isBench ? './bench stream -hz 10' : './eddyctl watch 1000000';
  const me = new Remote(state.pi, cmd, (l) => {
    if (l.startsWith('{')) {
      try { send(JSON.parse(l)); } catch { /* partial line */ }
    } else log(`stream: ${l}`, 'warn');
  }, () => {
    if (stream === me) {
      stream = null;
      if (state.connected) setTimeout(() => { if (!stream && state.connected) startStream(); }, 2000);
    }
  });
  stream = me;
}
async function stopStream() {
  const s = stream; stream = null;
  if (s) await s.stop();
}

// ---------- actions ----------
function runJob(kind, cmd, meta) {
  if (job) throw new Error(`busy: ${job.kind} is still running (press STOP to cut it)`);
  const j = { kind, meta, started: Date.now() };
  job = j;
  state.job = { kind, ...meta, started: j.started };
  pushState();
  send({ t: 'job', phase: 'start', kind, ...meta });
  j.remote = new Remote(state.pi, cmd, (l) => {
    const at = l.match(/^jog: at A=([\d.]+) B=([\d.]+)$/);
    if (at) return send({ t: 'job', phase: 'progress', kind, ...meta, at: { A: Number(at[1]), B: Number(at[2]) } });
    const done = l.match(/^jog: (done:|STOPPED after:) A=([\d.]+) B=([\d.]+) mm/);
    if (done) { j.moved = { A: Number(done[2]), B: Number(done[3]) }; j.stopped = done[1] !== 'done:'; }
    log(l, /refuse|running;|denied|not |error/i.test(l) ? 'error' : 'info');
  }, (code) => {
    if (job === j) job = null;
    state.job = null;
    send({ t: 'job', phase: 'end', kind, code, moved: j.moved ?? null, stopped: !!j.stopped, ...meta });
    pushState();
  });
}

const num = (v, lo, hi, name) => {
  const n = Number(v);
  if (!Number.isFinite(n) || n < lo || n > hi) throw new Error(`${name} must be between ${lo} and ${hi}`);
  return n;
};
const needBench = () => { if (state.mode !== 'bench') throw new Error('the Eddy software is running (dashboard Live pump): press Stop Eddy first'); };
const needLink = () => { if (!state.connected || !shell) throw new Error('not connected to the Pi yet'); };

let modeBusy = false;
// The panel never starts the Eddy software (the dashboard's Live pump does); it can stop it for bench work.
async function stopEddy() {
  if (state.mode === 'bench') return 'already free for bench tests';
  if (job) throw new Error('wait for the running action to finish, or press STOP');
  modeBusy = true;
  try {
    await stopStream();
    log('stopping the Eddy software (guardian, dosers, pressure reader, clamp, bridge)');
    await shell.run('for p in eddy_super bridge guardian clamp doser press_rm; do sudo -n slay -f -Q -s SIGTERM $p >/dev/null 2>&1; done; sleep 1; true', 15000);
    state.mode = 'bench';
    await refreshStatus();
    startStream();
    pushState();
  } finally { modeBusy = false; }
  return 'Eddy stopped: bench mode';
}

// Calibration the Eddy software starts with (tools/pi/eddy-start.sh reads it).
async function saveCalib(b) {
  const k = (v, c) => { const n = Number(v); if (!Number.isFinite(n) || n === 0 || Math.abs(n) > 1e8) throw new Error(`sensor ${c} scale must be a non-zero number`); return n; };
  const t = {};
  for (const c of ['A', 'B']) for (const d of ['close', 'open']) t[c + d] = Math.round(num(b.clamp?.[c]?.[d], 50, 5000, `clamp ${c} ${d} time (ms)`));
  const thr = Math.round(num(b.thr ?? 50, 5, 300, 'blockage limit (mmHg)'));
  const body = `KA=${k(b.kA, 'A')} KB=${k(b.kB, 'B')} TCA=${t.Aclose} TOA=${t.Aopen} TCB=${t.Bclose} TOB=${t.Bopen} THR=${thr}`;
  await shell.run(`echo '${body}' > calib.env`, 5000);
  log(`calibration saved on the Pi for Eddy: ${body}`, 'ok');
  return 'calibration saved';
}

async function handle(path, b) {
  switch (path) {
    case '/api/reconnect': {
      if (shell) shell.close();
      state.connected = false; stream = null;
      if (b.ip) { if (!/^\d+\.\d+\.\d+\.\d+$/.test(b.ip)) throw new Error('bad IP'); args.push('--pi', b.ip); await writeFile(LAST_PI, b.ip).catch(() => {}); }
      setTimeout(connect, 100);
      return 'reconnecting';
    }
    case '/api/stop-eddy': needLink(); return stopEddy();
    case '/api/calib': needLink(); return saveCalib(b);
    case '/api/stop': {
      const out = [];
      if (job?.remote) { await job.remote.stop(); out.push(`stopped ${job.kind}`); }
      if (shell && !shell.dead) {
        await shell.run('sudo -n slay -f -Q -s SIGTERM jog >/dev/null 2>&1; true', 5000).catch(() => {});
        if (state.mode === 'eddy') { await shell.run(`sudo -n ./eddyctl cmd '{"c":"stop_all"}'`, 5000).catch(() => {}); out.push('Eddy: stop_all sent'); }
      }
      log(`STOP: ${out.join(', ') || 'nothing was running'}`, 'warn');
      return out.join(', ') || 'nothing was running';
    }
    case '/api/jog': {
      needLink(); needBench();
      const ch = ['A', 'B', 'AB'].includes(b.ch) ? b.ch : null;
      if (!ch) throw new Error('motor must be A, B or AB');
      const acc = num(b.acc ?? 4, 0.5, 20, 'ramp');
      const back = !!b.back;
      const per = {};
      let cmd = `./jog -ch ${ch} -acc ${acc}${back ? ' -rev' : ''}`;
      for (const c of ch.split('')) {
        const s = b[c] ?? {};
        per[c] = { mm: num(s.mm, 0.1, 120, `motor ${c} distance (mm)`), rps: num(s.rps, 0.5, 8, `motor ${c} speed (turns/s)`) };
        cmd += ` -mm${c} ${per[c].mm} -rps${c} ${per[c].rps}`;
      }
      runJob('jog', cmd, { ch, back, per });
      return `moving ${ch.split('').map((c) => `${c} ${per[c].mm} mm`).join(', ')} ${back ? 'back' : 'forward'}`;
    }
    case '/api/clamp': {
      needLink();
      const ch = b.ch === 'B' ? 'B' : 'A';
      const close = !!b.close;
      if (state.mode === 'eddy') {
        const r = await shell.run(`sudo -n ./eddyctl cmd '{"c":"occlude","ch":"${ch}","on":${close}}'`, 8000);
        log(`clamp ${ch} ${close ? 'close' : 'open'} (through the guardian): ${r.out.trim()}`);
        return r.out.trim();
      }
      const ms = Math.round(num(b.ms ?? 700, 50, 5000, 'clamp time (ms)'));
      runJob('clamp', `./bench clamp ${ch} ${close ? 'close' : 'open'} ${ms}`, { ch, close, ms });
      return `clamp ${ch} ${close ? 'closing' : 'opening'}`;
    }
    case '/api/enable': {
      needLink(); needBench();
      const ms = Math.round(num(b.ms ?? 2000, 100, 30000, 'time (ms)'));
      runJob('enable', `./bench enable ${ms}`, { ms });
      return `motors enabled for ${ms} ms`;
    }
    case '/api/dircheck': {
      needLink(); needBench();
      const ch = b.ch === 'B' ? 'B' : 'A';
      runJob('dircheck', `./bench dir ${ch} 10000`, { ch });
      return `DIR ${ch} check: HIGH 10 s, then LOW 10 s`;
    }
    case '/api/hbloss': {
      needLink(); needBench();
      const ms = Math.round(num(b.ms ?? 2000, 500, 30000, 'beep time (ms)'));
      runJob('hbloss', `./bench hbloss ${ms}`, { ms });
      return `buzzer test: the Arduino should beep for ${ms / 1000} s`;
    }
    case '/api/alarmline': {
      needLink(); needBench();
      const ms = Math.round(num(b.ms ?? 3000, 500, 30000, 'beep time (ms)'));
      runJob('alarmline', `./bench alarm ${ms}`, { ms });
      return `alarm line test: Pi pin 12 high for ${ms / 1000} s, the Arduino should double-beep`;
    }
    case '/api/serial': {
      if (b.port === 'off' || !b.port) { stopSerial(); return 'serial closed'; }
      if (!/^COM\d+$/.test(b.port)) throw new Error('pick a COM port');
      startSerial(b.port);
      return `listening on ${b.port}`;
    }
    case '/api/ports': await listPorts(); return state.serial.ports;
    default: throw new Error('unknown action');
  }
}

// ---------- Arduino serial (laptop USB) ----------
let serialProc = null;
function ps(script) {
  return spawn('powershell.exe', ['-NoProfile', '-NonInteractive', '-Command', script], { stdio: ['ignore', 'pipe', 'pipe'], windowsHide: true });
}
async function listPorts() {
  if (process.platform !== 'win32') return;
  await new Promise((res) => {
    const p = ps('[System.IO.Ports.SerialPort]::GetPortNames() -join ","');
    let out = '';
    p.stdout.on('data', (c) => { out += c; });
    p.on('exit', () => { state.serial.ports = out.trim().split(',').filter(Boolean); res(); });
  });
  pushState();
}
function startSerial(port) {
  stopSerial();
  const script = `$p = New-Object System.IO.Ports.SerialPort '${port}',115200; $p.NewLine = "\`n"; $p.ReadTimeout = 500;
try { $p.Open() } catch { [Console]::Out.WriteLine('@@ERR@@ ' + $_.Exception.Message); exit 1 }
[Console]::Out.WriteLine('@@OPEN@@'); [Console]::Out.Flush()
while ($true) { try { $l = $p.ReadLine(); [Console]::Out.WriteLine($l.TrimEnd()); [Console]::Out.Flush() } catch [System.TimeoutException] { } }`;
  const p = ps(script);
  serialProc = p;
  state.serial.port = port; pushState();
  lines(p.stdout, (l) => {
    if (l === '@@OPEN@@') return log(`Arduino serial open on ${port} (opening it resets the Arduino)`, 'ok');
    if (l.startsWith('@@ERR@@')) return log(`serial ${port}: ${l.slice(8)} (close the Arduino IDE serial monitor?)`, 'error');
    send({ t: 'serial', line: l, at: Date.now() });
  });
  p.on('exit', () => { if (serialProc === p) { serialProc = null; state.serial.port = null; pushState(); } });
}
function stopSerial() {
  if (serialProc) { const p = serialProc; serialProc = null; try { p.kill(); } catch { /* gone */ } }
  state.serial.port = null; pushState();
}

// ---------- HTTP ----------
const server = http.createServer(async (req, res) => {
  const url = req.url.split('?')[0];
  if (req.method === 'GET' && url === '/events') {
    res.writeHead(200, { 'content-type': 'text/event-stream', 'cache-control': 'no-cache', connection: 'keep-alive' });
    for (const e of recentLog) res.write(`data: ${JSON.stringify(e)}\n\n`);
    res.write(`data: ${JSON.stringify({ t: 'state', ...state })}\n\n`);
    if (state.status) res.write(`data: ${JSON.stringify({ t: 'status', ...state.status })}\n\n`);
    clients.add(res);
    req.on('close', () => clients.delete(res));
    return;
  }
  if (req.method === 'POST' && url.startsWith('/api/')) {
    const origin = req.headers.origin;
    if (origin && !/^http:\/\/(localhost|127\.0\.0\.1)(:\d+)?$/.test(origin)) { res.writeHead(403); return res.end(); }
    if (!String(req.headers['content-type'] ?? '').startsWith('application/json')) { res.writeHead(415); return res.end(); }
    let body = '';
    req.on('data', (c) => { body += c; if (body.length > 4096) req.destroy(); });
    req.on('end', async () => {
      let b = {};
      try { b = body ? JSON.parse(body) : {}; } catch { /* empty */ }
      try {
        const result = await handle(url, b);
        res.writeHead(200, { 'content-type': 'application/json' });
        res.end(JSON.stringify({ ok: true, result }));
      } catch (e) {
        log(e.message, 'error');
        res.writeHead(400, { 'content-type': 'application/json' });
        res.end(JSON.stringify({ ok: false, error: e.message }));
      }
    });
    return;
  }
  if (req.method === 'GET' && (url === '/' || url === '/index.html')) {
    const html = await readFile(join(HERE, 'index.html'));
    res.writeHead(200, { 'content-type': 'text/html; charset=utf-8', 'cache-control': 'no-store' });
    return res.end(html);
  }
  res.writeHead(404); res.end('not found');
});

server.listen(PORT, '127.0.0.1', () => {
  console.log(`Eddy test panel: http://localhost:${PORT}`);
  listPorts().catch(() => {});
  connect();
});
const shutdown = () => { stopSerial(); if (job?.remote) job.remote.stop(); if (stream) stream.stop(); setTimeout(() => process.exit(0), 1600); };
process.on('SIGINT', shutdown);
process.on('SIGTERM', shutdown);
