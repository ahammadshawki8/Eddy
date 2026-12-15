// Records a scripted session of the real host simulator (build/hostsim) for the
// GitHub Pages demo: node tools/pages/record.mjs > session.jsonl
// Each output line is {"w": wall ms since start, "m": <simulator message>}.
import { spawn } from 'node:child_process';
const exe = process.platform === 'win32' ? 'build/hostsim.exe' : 'build/hostsim';
const sim = spawn(exe, ['--speed', '8'], { stdio: ['pipe', 'pipe', 'inherit'] });
const t0 = Date.now();
let buf = '';
sim.stdout.on('data', (d) => {
  buf += d;
  let i;
  while ((i = buf.indexOf('\n')) >= 0) {
    const line = buf.slice(0, i).trim(); buf = buf.slice(i + 1);
    if (line.startsWith('{')) process.stdout.write(JSON.stringify({ w: Date.now() - t0, m: JSON.parse(line) }) + '\n');
  }
});
const cmd = (o) => sim.stdin.write(JSON.stringify(o) + '\n');
const script = [
  [500, { c: 'set_rate', ch: 'A', rate: 1, mode: 'apply' }], [600, { c: 'set_rate', ch: 'B', rate: 2, mode: 'apply' }],
  [1500, { c: 'start', ch: 'A' }], [2000, { c: 'start', ch: 'B' }],
  [30000, { c: 'set_rate', ch: 'B', rate: 5, mode: 'preview' }],
  [36000, { c: 'set_rate', ch: 'B', rate: 5, mode: 'staged' }],
  [50000, { c: 'occlude', ch: 'A', on: true }],
  [80000, { c: 'silence', ms: 120000 }],
  [86000, { c: 'occlude', ch: 'A', on: false }],
  [89000, { c: 'resume', ch: 'A' }],
  [100000, { c: 'reboot' }],
  [110000, { c: 'resume', ch: 'A' }], [111000, { c: 'resume', ch: 'B' }],
];
for (const [t, o] of script) setTimeout(() => cmd(o), t);
setTimeout(() => { sim.kill(); process.exit(0); }, 125000);
