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
import http from 'node:http';
import net from 'node:net';
import { spawn as spawnChild } from 'node:child_process';
import { homedir } from 'node:os';
import { readFile } from 'node:fs/promises';
import { copyFileSync, existsSync, readFileSync } from 'node:fs';
import { extname, join, dirname, normalize, sep } from 'node:path';
import { fileURLToPath } from 'node:url';

const HERE = dirname(fileURLToPath(import.meta.url));
const PUBLIC = join(HERE, 'public');
const TYPES = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript', '.css': 'text/css', '.png': 'image/png', '.json': 'application/json', '.svg': 'image/svg+xml' };

export async function startServer({ port = 8080, spawn, pi, sim, initial } = {}) {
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

  const server = http.createServer(async (req, res) => {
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
      const origin = req.headers.origin;
      if (origin && !/^http:\/\/(localhost|127\.0\.0\.1)(:\d+)?$/.test(origin)) { res.writeHead(403); return res.end(); }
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
    if (req.method === 'POST' && req.url === '/cmd') {
      // Commands only from this dashboard: JSON content type (forces a CORS preflight
      // that we never approve) and, when the browser sends one, a local Origin.
      const origin = req.headers.origin;
      if (origin && !/^http:\/\/(localhost|127\.0\.0\.1)(:\d+)?$/.test(origin)) {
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

  await new Promise((resolve) => server.listen(port, '127.0.0.1', resolve));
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
  const startEddyOnPi = (host) => new Promise((resolve, reject) => {
    const script = readFileSync(join(HERE, '..', 'tools', 'pi', 'eddy-start.sh'));
    const ssh = spawnChild('ssh', ['-i', join(homedir(), '.ssh', 'eddy_pi'), '-o', 'MACs=hmac-sha2-256', '-c', 'aes128-ctr',
      '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=8', '-o', 'LogLevel=ERROR', '-o', `HostKeyAlias=${process.env.EDDY_HOST_KEY_ALIAS ?? '10.173.41.229'}`,
      `qnxuser@${host}`, 'cd eddy && cat > eddy-start.sh && chmod +x eddy-start.sh && sudo -n ./eddy-start.sh'], { windowsHide: true });
    let out = '';
    ssh.stdout.on('data', (d) => { out += d; });
    ssh.stderr.on('data', (d) => { out += d; });
    ssh.on('error', (e) => reject(new Error(`ssh: ${e.message}`)));
    ssh.on('close', (code) => {
      const msg = out.trim().split('\n').pop() || `ssh exited ${code}`;
      console.log(`[pi] ${msg}`);
      code === 0 ? resolve(msg) : reject(new Error(msg));
    });
    ssh.stdin.end(script.toString('utf8').replace(/\r\n/g, '\n')); // a CRLF shell script will not run on the Pi
  });
  const lastPi = join(HERE, '..', 'tools', 'testpanel', '.last-pi');
  const piHost = get('--pi') ?? (existsSync(lastPi) ? readFileSync(lastPi, 'utf8').trim() : null);
  if (piHost) {
    // the Pi's address changes with the phone hotspot: read the test panel's latest find at each switch
    const fixed = get('--pi');
    const hostNow = () => fixed ?? (existsSync(lastPi) ? readFileSync(lastPi, 'utf8').trim() : piHost);
    opts.pi = { get host() { return hostNow(); }, port: Number(get('--pi-port') ?? 7070), start: () => startEddyOnPi(hostNow()) };
  }
  opts.initial = args.includes('--sim') ? 'sim' : get('--pi') ? 'pi' : opts.sim ? 'sim' : 'pi';
  if (!opts.sim && !opts.pi) {
    console.error('usage: node dashboard/server.mjs [--sim [--speed X]] [--pi <ip>]  (build the simulator with make, or give --pi)');
    process.exit(2);
  }
  const srv = await startServer(opts);
  console.log(`Eddy dashboard on http://localhost:${srv.port} (${opts.initial === 'sim' ? 'simulator' : 'live pump'}; switch on the page)`);
}
