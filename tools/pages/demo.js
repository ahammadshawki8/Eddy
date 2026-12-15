// Static demo for hosting without a server: replays a session recorded from the real
// host simulator (tools/pages/record.mjs) through the unchanged dashboard. Controls
// show a note instead of acting; run the dashboard locally for live control.
(function () {
  const realFetch = window.fetch.bind(window);
  let es = null;
  window.EventSource = class { constructor() { es = this; setTimeout(play, 300); } close() {} };
  const emit = (m) => es && es.onmessage && es.onmessage({ data: JSON.stringify(m) });
  async function play() {
    const lines = (await (await realFetch('session.jsonl')).text()).trim().split('\n').map((l) => JSON.parse(l));
    emit({ t: 'source', source: 'sim', available: ['sim'] });
    const t0 = performance.now();
    let i = 0;
    (function tick() {
      const now = performance.now() - t0;
      while (i < lines.length && lines[i].w <= now) { emit(lines[i++].m); if (i === 1) emit({ t: 'link', up: true }); }
      if (i < lines.length) setTimeout(tick, 50); else setTimeout(() => location.reload(), 5000);
    })();
  }
  function nudge() {
    const b = document.getElementById('demo-banner');
    if (b) { b.classList.remove('flash'); void b.offsetWidth; b.classList.add('flash'); }
  }
  window.fetch = (u, o) => {
    if (typeof u === 'string' && ['/cmd', '/source', '/reset-live'].includes(u)) {
      nudge();
      return Promise.resolve(new Response('{"ok":true}', { status: 200, headers: { 'content-type': 'application/json' } }));
    }
    return realFetch(u, o);
  };
  document.addEventListener('DOMContentLoaded', () => {
    const b = document.createElement('div');
    b.id = 'demo-banner';
    b.innerHTML = 'Recorded session of the Eddy simulator, replayed in your browser: pumps start and prime, the Interaction Guard stages a rate change, line A is blocked and alarms. For live control, run it locally: <a href="https://github.com/ahammadshawki8/Eddy" target="_blank" rel="noopener">github.com/ahammadshawki8/Eddy</a>';
    document.body.prepend(b);
    const s = document.createElement('style');
    s.textContent = '#demo-banner{position:sticky;top:0;z-index:50;background:#0B1A40;color:#fff;font:500 14px/1.45 Inter,system-ui,sans-serif;padding:9px 16px;text-align:center}#demo-banner a{color:#7DD3FC}#demo-banner.flash{animation:f 1.2s}@keyframes f{0%{background:#2563EB}100%{background:#0B1A40}}';
    document.head.appendChild(s);
  });
})();
