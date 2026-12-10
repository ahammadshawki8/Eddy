// Occlusion trial runner. Drives the Eddy protocol against the host simulator or the Pi.
//   node tools/trials/run_trials.mjs --sim --rate 0.5 --syringe 20 --n 10 --out data/trials.csv
//   node tools/trials/run_trials.mjs --pi 192.168.1.50 --rate 1 --n 5 --out data/trials.csv
// Each trial: prime, 10 min baseline, block line A, then record the first alarm time of
// every detector (trial mode keeps dosing until the hard limit) for up to 120 min.
import { spawn } from 'node:child_process';
import net from 'node:net';
import { appendFileSync, existsSync, mkdirSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const HERE = dirname(fileURLToPath(import.meta.url));
const args = process.argv.slice(2);
const get = (k, d) => { const i = args.indexOf(k); return i >= 0 ? args[i + 1] : d; };
const RATE = Number(get('--rate', '1'));
const SYRINGE = Number(get('--syringe', '20'));
const N = Number(get('--n', '10'));
const OUT = get('--out', 'data/trials.csv');
const SIM = args.includes('--sim');
const PI = get('--pi');
const SPEED = Number(get('--speed', '4000'));
const BASELINE_MS = 10 * 60000;
const LIMIT_MS = 120 * 60000;
const DETECTOR_KEY = { THRESHOLD: 'threshold', SD2: 'sd2', RESIDUAL: 'residual', HARD_LIMIT: 'hard' };
const HEADER = 'trial,rate_mlh,syringe_ml,occlusion_ms,threshold_ms,sd2_ms,residual_ms,hard_ms,source\n';

function link(seed) {
  if (SIM) {
    const exe = join(HERE, '..', '..', 'build', process.platform === 'win32' ? 'hostsim.exe' : 'hostsim');
    const child = spawn(exe, ['--speed', String(SPEED), '--seed', String(seed)], { stdio: ['pipe', 'pipe', 'inherit'] });
    return { write: (o) => child.stdin.write(JSON.stringify(o) + '\n'), input: child.stdout, close: () => child.kill() };
  }
  const sock = net.connect({ host: PI, port: 7070 });
  return { write: (o) => sock.write(JSON.stringify(o) + '\n'), input: sock, close: () => sock.end() };
}

function runTrial(trial) {
  return new Promise((resolve) => {
    const l = link(1000 + trial);
    const res = { occlusion: null, threshold: '', sd2: '', residual: '', hard: '' };
    let primedAt = null, nowTs = 0, done = false, buf = '';
    const finish = () => {
      if (done) return;
      done = true;
      l.write({ c: 'occlude', ch: 'A', on: false });
      l.write({ c: 'stop_all' });
      setTimeout(() => { l.close(); resolve(res); }, 200);
    };
    l.input.on('data', (chunk) => {
      buf += chunk;
      let i;
      while ((i = buf.indexOf('\n')) >= 0) {
        const line = buf.slice(0, i);
        buf = buf.slice(i + 1);
        let m;
        try { m = JSON.parse(line); } catch { continue; }
        if (m.ts) nowTs = Math.max(nowTs, m.ts);
        if (m.t === 'evt' && m.kind === 'STATE' && m.detail === 'primed') primedAt = m.ts;
        if (m.t === 'evt' && (m.kind === 'SIM' || m.kind === 'CLAMP') && m.detail === 'occlude on') res.occlusion = m.ts;
        if (m.t === 'evt' && m.kind === 'ALARM' && m.ch === 'A' && res.occlusion !== null) {
          for (const a of m.alarms) {
            const key = DETECTOR_KEY[a];
            if (key && res[key] === '') res[key] = m.ts;
          }
          if (m.alarms.includes('HARD_LIMIT')) finish();
        }
      }
      if (primedAt !== null && res.occlusion === null && !res.requested && nowTs >= primedAt + BASELINE_MS) {
        res.requested = true;
        l.write({ c: 'occlude', ch: 'A', on: true });
      }
      if (res.occlusion !== null && nowTs >= res.occlusion + LIMIT_MS) finish();
    });
    l.write({ c: 'syringe', ch: 'A', ml: SYRINGE });
    l.write({ c: 'trial_mode', on: true });
    l.write({ c: 'set_rate', ch: 'A', rate: RATE });
    l.write({ c: 'start', ch: 'A' });
  });
}

mkdirSync(dirname(OUT), { recursive: true });
if (!existsSync(OUT)) writeFileSync(OUT, HEADER);
for (let t = 1; t <= N; t++) {
  const r = await runTrial(t);
  const row = [t, RATE, SYRINGE, r.occlusion, r.threshold, r.sd2, r.residual, r.hard, SIM ? 'sim' : 'rig'].join(',');
  appendFileSync(OUT, row + '\n');
  const mins = (v) => (v === '' ? 'none' : ((v - r.occlusion) / 60000).toFixed(2));
  console.log(`trial ${t} @ ${RATE} mL/h: threshold ${mins(r.threshold)}  2xSD ${mins(r.sd2)}  Eddy ${mins(r.residual)} min`);
}
