// Eddy dashboard server: bridges the controller's JSON-lines protocol to the browser.
//   node dashboard/server.mjs --sim [--speed 1]     spawn the host simulator
//   node dashboard/server.mjs --pi 192.168.1.50      connect to the Pi bridge on TCP 7070
//   node dashboard/server.mjs                        simulator first; the page can switch to the
//                                                    live pump (Pi IP from --pi, or the one the
//                                                    test panel last found)
// The page switches source with POST /source {"source":"sim"|"pi"}; GET /source tells which.
// Browser: http://localhost:8080. Telemetry arrives as Server-Sent Events on /events;
// commands are POSTed to /cmd and forwarded as one line each. Losing the link never
// sends a command on anyone's behalf.
//
// Tablet / other device on the same Wi-Fi:  node dashboard/server.mjs --lan
// The server then also listens on the network, but a device other than this laptop must
// first open the link with the access key printed at start-up (it is kept in
// dashboard/.lan-key, so a bookmark keeps working). The key is stored as a cookie on that
// device; without it every page, stream and command is refused, so nobody else on the
// hotspot can drive the pumps.
import http from 'node:http';
import net from 'node:net';
import { spawn as spawnChild } from 'node:child_process';
import { homedir, networkInterfaces } from 'node:os';
import { randomBytes, timingSafeEqual } from 'node:crypto';
import { readFile } from 'node:fs/promises';
import { copyFileSync, existsSync, readFileSync, writeFileSync } from 'node:fs';
import { extname, join, dirname, normalize, sep } from 'node:path';
import { fileURLToPath } from 'node:url';

const HERE = dirname(fileURLToPath(import.meta.url));
const PUBLIC = join(HERE, 'public');
const TYPES = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript', '.css': 'text/css', '.png': 'image/png', '.json': 'application/json', '.svg': 'image/svg+xml' };

const LOOPBACK = new Set(['127.0.0.1', '::1', '::ffff:127.0.0.1']);
export const lanAddresses = () => Object.values(networkInterfaces()).flat()
  .filter((a) => a && a.family === 'IPv4' && !a.internal).map((a) => a.address);
const cookieKey = (req) => {
  const m = /(?:^|;\s*)eddykey=([0-9a-f]+)/.exec(req.headers.cookie ?? '');
  return m ? m[1] : null;
};
const sameKey = (a, b) => !!a && !!b && a.length === b.length && timingSafeEqual(Buffer.from(a), Buffer.from(b));

export async function startServer({ port = 8080, spawn, pi, sim, initial, lanKey = null } = {}) {
  // Who may use the dashboard: this laptop always; with --lan, a device holding the key.
  const isLocal = (req) => LOOPBACK.has(req.socket.remoteAddress);
  const authorised = (req) => isLocal(req) || (lanKey && sameKey(cookieKey(req), lanKey));
  // Commands only from pages this server served: a local origin, or (LAN) this server's
  // own address. A Host that is not one of our addresses (DNS rebinding) is refused.
  const ownHost = (host) => {
    const h = String(host ?? '').replace(/:\d+$/, '');
    return h === 'localhost' || h === '127.0.0.1' || (lanKey && lanAddresses().includes(h));
  };
  const originOk = (req) => {
    const origin = req.headers.origin;
    if (!origin) return true;
    if (/^http:\/\/(localhost|127\.0\.0\.1)(:\d+)?$/.test(origin)) return true;
    return !!lanKey && ownHost(req.headers.host) && origin === `http://${req.headers.host}`;
  };
  const clients = new Set();
  const recentTel = []; // replayed to new browser tabs so traces and the log are not empty
  const recentEvt = [];
  let upstream = null; // { write(line) }
  let closed = false;
  let child = null;
  let socket = null;
  let retryTimer = null;
  // available sources: the simulator (a spawned process) and the live pump (the Pi bridge)
  const sources = { sim: sim ?? spawn ?? null, pi: pi ?? null };
  let source = initial ?? (spawn ? 'sim' : pi ? 'pi' : sources.sim ? 'sim' : null);
  let gen = 0; // bumped on every switch, so a stale connection cannot touch the new one

  const broadcast = (line) => {
    for (const res of clients) res.write(`data: ${line}\n\n`);
  };
  const link = (up, detail) => broadcast(JSON.stringify({ t: 'link', up, detail, source }));

  const makeParser = () => {
    let buf = '';
    return (chunk) => {
      buf += chunk.toString('utf8');
      let i;
      while ((i = buf.indexOf('\n')) >= 0) {
        const line = buf.slice(0, i).trim();
        buf = buf.slice(i + 1);
        if (!line) continue;
        if (line.startsWith('{"t":"tel"')) { recentTel.push(line); if (recentTel.length > 300) recentTel.shift(); }
        else if (line.startsWith('{"t":"evt"')) { recentEvt.push(line); if (recentEvt.length > 100) recentEvt.shift(); }
        broadcast(line);
      }
    };
  };

  const disconnect = () => {
    gen++;
    upstream = null;
    clearTimeout(retryTimer);
    if (child && child.exitCode === null) child.kill();
    child = null;
    if (socket) socket.destroy();
    socket = null;
  };

  const useSim = (spec) => {
    const my = gen;
    child = spawnChild(spec.cmd, spec.args ?? [], { stdio: ['pipe', 'pipe', 'inherit'] });
    const c = child;
    c.stdout.on('data', makeParser());
    c.on('error', () => { if (my === gen) { upstream = null; link(false, 'simulator failed to start'); } });
    c.on('exit', (code) => {
      if (my !== gen) return;
      upstream = null;
      link(false, `controller exited (${code})`);
    });
    c.stdin.on('error', () => {});
    upstream = { write: (l) => c.stdin.write(l + '\n') };
  };

  const usePi = (spec) => {
    const my = gen;
    const connect = () => {
      if (closed || my !== gen) return;
      const s = net.connect({ host: spec.host, port: spec.port ?? 7070 });
      socket = s;
      s.on('data', makeParser());
      s.on('connect', () => {
        if (my !== gen) return;
        upstream = { write: (l) => s.write(l + '\n') };
        link(true, `connected to ${spec.host}`);
      });
      s.on('error', () => {});
      s.on('close', () => {
        if (my !== gen) return;
        upstream = null;
        link(false, `lost ${spec.host}, retrying`);
        retryTimer = setTimeout(connect, 2000);
      });
    };
    connect();
  };

  const switchTo = (next) => {
    if (!sources[next]) throw new Error(next === 'pi' ? 'no Pi address known (start with --pi <ip>)' : 'simulator not available');
    disconnect();
    recentTel.length = 0;
    recentEvt.length = 0;
    source = next;
    broadcast(JSON.stringify({ t: 'source', source, available: Object.keys(sources).filter((k) => sources[k]) }));
    if (next === 'sim') useSim(sources.sim);
    else {
      usePi(sources.pi); // keeps retrying until the bridge is up
      if (sources.pi.start) {
        const my = gen;
        link(false, 'starting the Eddy software on the Pi');
        sources.pi.start().then((msg) => { if (my === gen) broadcast(JSON.stringify({ t: 'startup', ok: true, detail: msg })); },
          (e) => { if (my === gen) broadcast(JSON.stringify({ t: 'startup', ok: false, detail: e.message })); });
      }
    }
  };
  if (source) switchTo(source);
  let resetting = false;

  const server = http.createServer(async (req, res) => {
    if (lanKey && req.method === 'GET') {
      const q = new URL(req.url, 'http://x').searchParams.get('key');
      if (q && !isLocal(req)) {
        if (!sameKey(q, lanKey)) { res.writeHead(403, { 'content-type': 'text/plain' }); return res.end('wrong key'); }
        res.writeHead(302, {
          'set-cookie': `eddykey=${lanKey}; Path=/; HttpOnly; SameSite=Strict; Max-Age=${30 * 24 * 3600}`,
          location: '/',
        });
        return res.end();
      }
    }
    if (!authorised(req) || !ownHost(req.headers.host)) {
      res.writeHead(401, { 'content-type': 'text/plain; charset=utf-8' });
      return res.end('Eddy dashboard: open the link with the access key that the dashboard window printed.');
    }
    if (req.method === 'GET' && req.url === '/events') {
      res.writeHead(200, { 'content-type': 'text/event-stream', 'cache-control': 'no-cache', connection: 'keep-alive' });
      for (const l of recentEvt) res.write(`data: ${l}\n\n`);
      for (const l of recentTel) res.write(`data: ${l}\n\n`);
      // link status last, so a replay of old telemetry never looks live
      res.write(`data: ${JSON.stringify({ t: 'source', source, available: Object.keys(sources).filter((k) => sources[k]) })}\n\n`);
      res.write(`data: ${JSON.stringify({ t: 'link', up: !!upstream, source })}\n\n`);
      clients.add(res);
      req.on('close', () => clients.delete(res));
      return;
    }
    if (req.url === '/source' && req.method === 'GET') {
      res.writeHead(200, { 'content-type': 'application/json' });
      return res.end(JSON.stringify({ source, available: Object.keys(sources).filter((k) => sources[k]), pi: sources.pi?.host ?? null }));
    }
    if (req.url === '/source' && req.method === 'POST') {
      if (!originOk(req)) { res.writeHead(403); return res.end(); }
      if (!String(req.headers['content-type'] ?? '').startsWith('application/json')) { res.writeHead(415); return res.end(); }
      let body = '';
      req.on('data', (c) => { body += c; if (body.length > 1024) req.destroy(); });
      req.on('end', () => {
        let obj = {};
        try { obj = JSON.parse(body); } catch { /* empty */ }
        try {
          if (obj.source !== 'sim' && obj.source !== 'pi') throw new Error('source must be "sim" or "pi"');
          switchTo(obj.source);
          res.writeHead(200, { 'content-type': 'application/json' });
          res.end(JSON.stringify({ ok: true, source }));
        } catch (e) {
          res.writeHead(400, { 'content-type': 'application/json' });
          res.end(JSON.stringify({ ok: false, error: e.message }));
        }
      });
      return;
    }
    if (req.method === 'POST' && req.url === '/reset-live') {
      // Live pump only: stop Eddy on the Pi, set its journal aside, start it fresh.
      if (!originOk(req)) { res.writeHead(403); return res.end(); }
      if (!String(req.headers['content-type'] ?? '').startsWith('application/json')) { res.writeHead(415); return res.end(); }
      const done = (code, obj) => { res.writeHead(code, { 'content-type': 'application/json' }); res.end(JSON.stringify(obj)); };
      if (source !== 'pi' || !sources.pi?.reset) return done(409, { ok: false, error: 'Reset works only on the live pump.' });
      if (resetting) return done(409, { ok: false, error: 'A reset is already running.' });
      resetting = true;
      broadcast(JSON.stringify({ t: 'reset', phase: 'start' }));
      sources.pi.reset().then(
        (msg) => { resetting = false; broadcast(JSON.stringify({ t: 'reset', phase: 'done', ok: true, detail: msg })); done(200, { ok: true, detail: msg }); },
        (e) => { resetting = false; broadcast(JSON.stringify({ t: 'reset', phase: 'done', ok: false, detail: e.message })); done(500, { ok: false, error: e.message }); });
      return;
    }
    if (req.method === 'POST' && req.url === '/cmd') {
      // Commands only from this dashboard: JSON content type (forces a CORS preflight
      // that we never approve) and, when the browser sends one, a local Origin.
      if (!originOk(req)) {
        res.writeHead(403, { 'content-type': 'application/json' });
        return res.end('{"error":"commands are accepted only from the local dashboard"}');
      }
      if (!String(req.headers['content-type'] ?? '').startsWith('application/json')) {
        res.writeHead(415, { 'content-type': 'application/json' });
        return res.end('{"error":"expected application/json"}');
      }
      let body = '';
      req.on('data', (c) => { body += c; if (body.length > 4096) req.destroy(); });
      req.on('end', () => {
        let obj;
        try { obj = JSON.parse(body); } catch { obj = null; }
        if (!obj || typeof obj !== 'object' || typeof obj.c !== 'string') {
          res.writeHead(400, { 'content-type': 'application/json' });
          return res.end('{"error":"expected a JSON command object"}');
        }
        if (!upstream) {
          res.writeHead(503, { 'content-type': 'application/json' });
          return res.end('{"error":"controller not connected"}');
        }
        upstream.write(JSON.stringify(obj));
        res.writeHead(200, { 'content-type': 'application/json' });
        res.end('{"ok":true}');
      });
      return;
    }
    if (req.method === 'GET') {
      const url = decodeURIComponent(req.url.split('?')[0]);
      const rel = normalize(url === '/' ? '/index.html' : url).replace(/^([/\\])+/, '');
      const file = join(PUBLIC, rel);
      if (!file.startsWith(PUBLIC + sep) && file !== PUBLIC) { res.writeHead(403); return res.end(); }
      try {
        const data = await readFile(file);
        res.writeHead(200, { 'content-type': TYPES[extname(file)] ?? 'application/octet-stream' });
        return res.end(data);
      } catch {
        res.writeHead(404);
        return res.end('not found');
      }
    }
    res.writeHead(405);
    res.end();
  });

  await new Promise((resolve) => server.listen(port, lanKey ? '0.0.0.0' : '127.0.0.1', resolve));
  return {
    port: server.address().port,
    close: async () => {
      closed = true;
      disconnect();
      for (const res of clients) res.end();
      await new Promise((r) => server.close(r));
    },
  };
}

// ---- CLI ----
if (process.argv[1] && fileURLToPath(import.meta.url) === process.argv[1]) {
  const args = process.argv.slice(2);
  const get = (k) => { const i = args.indexOf(k); return i >= 0 ? args[i + 1] : undefined; };
  const port = Number(get('--port') ?? 8080);
  const opts = { port };
  const built = join(HERE, '..', 'build', process.platform === 'win32' ? 'hostsim.exe' : 'hostsim');
  if (existsSync(built)) {
    // run a copy so the simulator can be rebuilt while the dashboard is open
    const exe = built.replace(/hostsim(\.exe)?$/, 'hostsim-live$1');
    try { copyFileSync(built, exe); } catch { /* the copy is in use by another dashboard: reuse it */ }
    const simArgs = ['--speed', get('--speed') ?? '1'];
    if (get('--journal')) simArgs.push('--journal', get('--journal'));
    opts.sim = { cmd: exe, args: simArgs };
  }
  // Live pump: upload tools/pi/eddy-start.sh and run it (it does nothing if Eddy already runs).
  // It starts Eddy with the calibration the test panel saved on the Pi (calib.env).
  // Reset: also upload tools/pi/eddy-reset.sh, which stops Eddy, keeps the journal as a
  // dated backup and starts fresh (full syringes, alarms cleared, line models relearned).
  const piScript = (name) => readFileSync(join(HERE, '..', 'tools', 'pi', name)).toString('utf8').replace(/\r\n/g, '\n');
  const startEddyOnPi = (host) => sshRun(host, 'cd eddy && cat > eddy-start.sh && chmod +x eddy-start.sh && sudo -n ./eddy-start.sh', piScript('eddy-start.sh'));
  const resetEddyOnPi = async (host) => {
    await sshRun(host, 'cd eddy && cat > eddy-start.sh && chmod +x eddy-start.sh', piScript('eddy-start.sh'));
    return sshRun(host, 'cd eddy && cat > eddy-reset.sh && chmod +x eddy-reset.sh && sudo -n ./eddy-reset.sh', piScript('eddy-reset.sh'));
  };
  const sshRun = (host, remote, input) => new Promise((resolve, reject) => {
    const ssh = spawnChild('ssh', ['-i', join(homedir(), '.ssh', 'eddy_pi'), '-o', 'MACs=hmac-sha2-256', '-c', 'aes128-ctr',
      '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=8', '-o', 'LogLevel=ERROR', '-o', `HostKeyAlias=${process.env.EDDY_HOST_KEY_ALIAS ?? '10.173.41.229'}`,
      `qnxuser@${host}`, remote], { windowsHide: true });
    let out = '';
    ssh.stdout.on('data', (d) => { out += d; });
    ssh.stderr.on('data', (d) => { out += d; });
    ssh.on('error', (e) => reject(new Error(`ssh: ${e.message}`)));
    ssh.on('close', (code) => {
      const msg = out.trim().split('\n').pop() || (code === 0 ? 'done' : `ssh exited ${code}`);
      if (out.trim()) console.log(`[pi] ${msg}`);
      code === 0 ? resolve(msg) : reject(new Error(msg));
    });
    ssh.stdin.end(input); // line endings already LF: a CRLF shell script will not run on the Pi
  });
  const lastPi = join(HERE, '..', 'tools', 'testpanel', '.last-pi');
  const piHost = get('--pi') ?? (existsSync(lastPi) ? readFileSync(lastPi, 'utf8').trim() : null);
  if (piHost) {
    // the Pi's address changes with the phone hotspot: read the test panel's latest find at each switch
    const fixed = get('--pi');
    const hostNow = () => fixed ?? (existsSync(lastPi) ? readFileSync(lastPi, 'utf8').trim() : piHost);
    opts.pi = { get host() { return hostNow(); }, port: Number(get('--pi-port') ?? 7070), start: () => startEddyOnPi(hostNow()), reset: () => resetEddyOnPi(hostNow()) };
  }
  opts.initial = args.includes('--sim') ? 'sim' : get('--pi') ? 'pi' : opts.sim ? 'sim' : 'pi';
  if (!opts.sim && !opts.pi) {
    console.error('usage: node dashboard/server.mjs [--sim [--speed X]] [--pi <ip>]  (build the simulator with make, or give --pi)');
    process.exit(2);
  }
  if (args.includes('--lan')) {
    const keyFile = join(HERE, '.lan-key');
    if (!existsSync(keyFile)) writeFileSync(keyFile, randomBytes(8).toString('hex') + '\n');
    opts.lanKey = readFileSync(keyFile, 'utf8').trim();
  }
  const srv = await startServer(opts);
  console.log(`Eddy dashboard on http://localhost:${srv.port} (${opts.initial === 'sim' ? 'simulator' : 'live pump'}; switch on the page)`);
  if (opts.lanKey) {
    console.log('Other devices on the same Wi-Fi (open once; the device then remembers the key):');
    for (const a of lanAddresses()) console.log(`  http://${a}:${srv.port}/?key=${opts.lanKey}`);
  }
}
