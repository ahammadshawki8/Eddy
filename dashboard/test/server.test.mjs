import { test } from 'node:test';
import assert from 'node:assert/strict';
import { mkdtempSync, readFileSync, writeFileSync, existsSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { startServer } from '../server.mjs';

// Fake controller: appends every stdin line to a file; exits on {"c":"exit_now"}.
function fakeChild(dir) {
  const log = join(dir, 'lines.txt');
  const script = join(dir, 'child.mjs');
  writeFileSync(script, `
    import { appendFileSync } from 'node:fs';
    import { createInterface } from 'node:readline';
    const rl = createInterface({ input: process.stdin });
    process.stdout.write(JSON.stringify({ t: 'tel', ts: 1, sim: true, ch: [] }) + '\\n');
    rl.on('line', (l) => { appendFileSync(${JSON.stringify(log)}, l + '\\n'); if (l.includes('exit_now')) process.exit(0); });
  `);
  return { cmd: process.execPath, args: [script], log };
}

const wait = (ms) => new Promise((r) => setTimeout(r, ms));

async function post(port, body) {
  return fetch(`http://127.0.0.1:${port}/cmd`, { method: 'POST', headers: { 'content-type': 'application/json' }, body });
}

test('valid command is forwarded as exactly one line', async () => {
  const dir = mkdtempSync(join(tmpdir(), 'eddy-'));
  const child = fakeChild(dir);
  const srv = await startServer({ port: 0, spawn: child });
  try {
    const res = await post(srv.port, '{"c":"start","ch":"A"}');
    assert.equal(res.status, 200);
    await wait(300);
    const lines = readFileSync(child.log, 'utf8').trim().split('\n');
    assert.deepEqual(lines, ['{"c":"start","ch":"A"}']);
  } finally {
    await srv.close();
  }
});

test('invalid JSON returns 400 and forwards nothing', async () => {
  const dir = mkdtempSync(join(tmpdir(), 'eddy-'));
  const child = fakeChild(dir);
  const srv = await startServer({ port: 0, spawn: child });
  try {
    const res = await post(srv.port, '{not json');
    assert.equal(res.status, 400);
    await wait(200);
    assert.equal(existsSync(child.log), false);
  } finally {
    await srv.close();
  }
});

test('child exit keeps the server up and reports the link down', async () => {
  const dir = mkdtempSync(join(tmpdir(), 'eddy-'));
  const child = fakeChild(dir);
  const srv = await startServer({ port: 0, spawn: child });
  try {
    const ctrl = new AbortController();
    const res = await fetch(`http://127.0.0.1:${srv.port}/events`, { signal: ctrl.signal });
    const reader = res.body.getReader();
    await post(srv.port, '{"c":"exit_now"}');
    let text = '';
    const deadline = Date.now() + 3000;
    while (!text.includes('"up":false') && Date.now() < deadline) {
      const { value, done } = await reader.read();
      if (done) break;
      text += new TextDecoder().decode(value);
    }
    ctrl.abort();
    assert.match(text, /"t":"link","up":false/);
    const page = await fetch(`http://127.0.0.1:${srv.port}/`);
    assert.equal(page.status, 200);
  } finally {
    await srv.close();
  }
});
