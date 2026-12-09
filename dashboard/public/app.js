// Eddy bedside view: renders the controller's telemetry and sends commands.
const $ = (sel, root = document) => root.querySelector(sel);
const CH = ['A', 'B'];
const SPARK_POINTS = 300; // about 5 minutes at 1 sample per second of telemetry

const state = {
  tel: null,
  sim: false,
  linkUp: false,
  hist: { A: [], B: [] },
  occluded: { A: false, B: false },
  mainsCut: false,
  pendingChange: null, // { ch, rate }
  silencedUntil: 0,
  silencedKey: '',
  lastTelAt: 0,
  successUntil: 0,
  lastAlarmKey: '',
};

const ALARM_TEXT = {
  HARD_LIMIT: 'line pressure reached the safety limit',
  RESIDUAL: 'blocked line suspected: pressure is rising faster than the line model expects',
  SD2: 'blocked line suspected: pressure is above its normal range',
  THRESHOLD: 'blocked line: pressure passed the fixed alarm threshold',
  CO_OCCLUSION: 'both channels show rising pressure: the shared line may be blocked',
  SENSOR_FAULT: 'pressure sensor stopped reporting',
  EMPTY: 'syringe is empty',
};
const HIGH = new Set(['HARD_LIMIT', 'RESIDUAL', 'SD2', 'THRESHOLD', 'CO_OCCLUSION', 'SENSOR_FAULT', 'EMPTY']);

// ---------- channel cards ----------
for (const ch of CH) {
  const card = $(`.channel[data-ch="${ch}"]`);
  card.append($('#channel-tpl').content.cloneNode(true));
  $('.ch-name', card).textContent = `Channel ${ch}`;
  $('.ch-controls', card).addEventListener('submit', (e) => {
    e.preventDefault();
    const rate = Number(e.target.rate.value);
    requestRateChange(ch, rate);
  });
  card.querySelectorAll('[data-act]').forEach((b) =>
    b.addEventListener('click', () => send({ c: b.dataset.act, ch })));
  $('select[name="syringe"]', card).addEventListener('change', (e) =>
    send({ c: 'syringe', ch, ml: Number(e.target.value) }));
}

function requestRateChange(ch, rate) {
  const t = state.tel;
  const flowing = (c) => t && ['RUNNING', 'PRIMING'].includes(c.state);
  const both = t && flowing(t.ch[0]) && flowing(t.ch[1]);
  if (both) {
    state.pendingChange = { ch, rate };
    send({ c: 'set_rate', ch, rate, mode: 'preview' });
  } else {
    send({ c: 'set_rate', ch, rate, mode: 'apply' });
  }
}

// ---------- Interaction Guard dialog ----------
const dlg = $('#ig');
function showIg(ig) {
  if (!state.pendingChange || state.pendingChange.ch !== ig.ch) return;
  const up = ig.peak_dev_pct >= 0;
  const mins = Math.round(ig.t_peak_s / 60);
  $('#ig-title').textContent = `Changing channel ${ig.ch} affects drug ${ig.target}`;
  $('#ig-text').textContent =
    `Going from ${ig.from.toFixed(1)} to ${ig.to.toFixed(1)} mL/h ${up ? 'pushes' : 'holds back'} drug ${ig.target} ` +
    `that is already in the shared line. The baby would get ${up ? 'up to' : 'as little as'} ` +
    `${Math.abs(ig.peak_dev_pct).toFixed(0)}% ${up ? 'more' : 'less'} drug ${ig.target} than set, ` +
    `peaking in about ${mins} min (${Math.abs(ig.extra_ml).toFixed(2)} mL ${up ? 'extra' : 'missing'} in total).`;
  const steps = ig.staged.steps;
  $('#ig-staged').textContent = steps > 1
    ? `In ${steps} steps, one every ${Math.round(ig.staged.interval_s / 60)} min, the swing stays within ${Math.abs(ig.staged.peak_dev_pct).toFixed(0)}%.`
    : 'A stepped change would not reduce this swing.';
  $('#ig-stage').hidden = steps <= 1;
  if (!dlg.open) dlg.showModal();
  renderEddy();
}
$('#ig-cancel').addEventListener('click', () => { state.pendingChange = null; dlg.close(); renderEddy(); });
$('#ig-now').addEventListener('click', () => commitChange('apply'));
$('#ig-stage').addEventListener('click', () => commitChange('staged'));
function commitChange(mode) {
  const p = state.pendingChange;
  if (p) send({ c: 'set_rate', ch: p.ch, rate: p.rate, mode });
  state.pendingChange = null;
  dlg.close();
  renderEddy();
}

// ---------- simulator panel ----------
document.querySelectorAll('[data-occlude]').forEach((b) =>
  b.addEventListener('click', () => {
    const ch = b.dataset.occlude;
    state.occluded[ch] = !state.occluded[ch];
    b.classList.toggle('on', state.occluded[ch]);
    b.textContent = `${state.occluded[ch] ? 'Unblock' : 'Block'} line ${ch}`;
    send({ c: 'occlude', ch, on: state.occluded[ch] });
  }));
$('#speed').addEventListener('change', (e) => send({ c: 'speed', x: Number(e.target.value) }));
$('#mains').addEventListener('click', (e) => {
  state.mainsCut = !state.mainsCut;
  e.target.textContent = state.mainsCut ? 'Restore mains power' : 'Cut mains power';
  send({ c: 'power', mains: !state.mainsCut });
});
$('#reboot').addEventListener('click', () => send({ c: 'reboot' }));
$('#silence').addEventListener('click', () => { state.silencedUntil = Date.now() + 120000; state.silencedKey = state.lastAlarmKey; renderAlarm(); });

// ---------- transport ----------
async function send(cmd) {
  try {
    const r = await fetch('/cmd', { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify(cmd) });
    if (!r.ok) toast(r.status === 503 ? 'The pump controller is not connected.' : 'The pump controller did not accept that command.');
  } catch {
    toast('The dashboard server is not reachable.');
  }
}

const es = new EventSource('/events');
es.onmessage = (e) => {
  let m;
  try { m = JSON.parse(e.data); } catch { return; }
  if (m.t === 'tel') onTel(m);
  else if (m.t === 'evt') onEvent(m);
  else if (m.t === 'ig') showIg(m);
  else if (m.t === 'link') onLink(m.up);
  else if (m.t === 'err') toast(friendlyError(m.detail));
};
es.onerror = () => onLink(false);

function friendlyError(d) {
  if (String(d).includes('-16')) return 'That channel is paused or in alarm. Resume it before changing the rate.';
  return 'The pump controller rejected that command.';
}

function onLink(up) {
  state.linkUp = up;
  const el = $('#link');
  el.textContent = up ? (state.sim ? 'Simulator connected' : 'Pump connected') : 'Pump not connected';
  el.className = `badge ${up ? 'badge-on' : 'badge-off'}`;
  renderAlarm();
}

function onTel(t) {
  state.tel = t;
  state.sim = t.sim;
  state.lastTelAt = Date.now();
  $('#sim-badge').hidden = !t.sim;
  $('#simpanel').hidden = !t.sim;
  const p = $('#power');
  p.textContent = t.power === 'MAINS' ? 'Mains power' : 'On battery';
  p.className = `badge ${t.power === 'MAINS' ? '' : 'badge-battery'}`;
  t.ch.forEach((c) => {
    const h = state.hist[c.id];
    h.push(c.p);
    if (h.length > SPARK_POINTS) h.shift();
    renderChannel(c);
  });
  renderFlow();
  renderAlarm();
  renderEddy();
}

function renderChannel(c) {
  const card = $(`.channel[data-ch="${c.id}"]`);
  $('.num', card).textContent = c.rate.toFixed(2);
  const pill = $('.pill', card);
  pill.textContent = { IDLE: 'Ready', PRIMING: 'Priming', RUNNING: 'Running', PAUSED: 'Paused', ALARM: 'Alarm', EMPTY: 'Empty' }[c.state] ?? c.state;
  pill.className = `pill ${c.state}`;
  $('.delivered', card).textContent = `${c.delivered.toFixed(3)} mL`;
  $('.remaining', card).textContent = `${c.remaining.toFixed(2)} mL`;
  $('.pressure', card).textContent = `${Math.max(0, c.p).toFixed(1)} mmHg`;
  card.classList.toggle('in-alarm', c.alarms.length > 0 && c.alarms.some((a) => a !== 'POWER'));
  const can = (s) => s.includes(c.state);
  $('[data-act="start"]', card).disabled = !can(['IDLE']);
  $('[data-act="pause"]', card).disabled = !can(['RUNNING', 'PRIMING']);
  $('[data-act="resume"]', card).disabled = !can(['PAUSED', 'ALARM']);
  $('select[name="syringe"]', card).disabled = !['IDLE', 'EMPTY'].includes(c.state);
  $('select[name="syringe"]', card).value = String(c.syringe);
  drawSpark($('.spark', card), state.hist[c.id], c.id === 'A' ? '--drug-a' : '--drug-b');
}

function drawSpark(canvas, data, colorVar) {
  const dpr = window.devicePixelRatio || 1;
  const cw = Math.max(50, Math.round(canvas.clientWidth * dpr)), ch = Math.max(20, Math.round(canvas.clientHeight * dpr));
  if (canvas.width !== cw || canvas.height !== ch) { canvas.width = cw; canvas.height = ch; }
  const ctx = canvas.getContext('2d');
  const w = canvas.width, h = canvas.height;
  ctx.clearRect(0, 0, w, h);
  if (data.length < 2) return;
  const max = Math.max(10, ...data) * 1.1;
  ctx.strokeStyle = getComputedStyle(document.documentElement).getPropertyValue(colorVar).trim();
  ctx.lineWidth = 2 * dpr;
  ctx.beginPath();
  data.forEach((v, i) => {
    const x = (i / (SPARK_POINTS - 1)) * w;
    const y = h - (v / max) * (h - 6) - 3;
    i ? ctx.lineTo(x, y) : ctx.moveTo(x, y);
  });
  ctx.stroke();
  ctx.fillStyle = '#5B6B82';
  ctx.font = `${11 * dpr}px sans-serif`;
  ctx.textAlign = 'right';
  ctx.fillText(`scale ${max.toFixed(0)} mmHg`, w - 4, 12);
}

// Flow animation speed follows each channel's rate; stopped lines go pale.
const flowOffset = { A: 0, B: 0, S: 0 };
function renderFlow() {
  const t = state.tel;
  if (!t) return;
  const rate = (c) => (['RUNNING', 'PRIMING'].includes(c.state) ? (c.state === 'PRIMING' ? 10 : c.rate) : 0);
  const ra = rate(t.ch[0]), rb = rate(t.ch[1]);
  $('#flow-a').classList.toggle('stopped', ra === 0);
  $('#flow-b').classList.toggle('stopped', rb === 0);
  $('#flow-s').classList.toggle('stopped', ra + rb === 0);
  $('#flow-a').classList.toggle('blocked', t.ch[0].state === 'ALARM');
  $('#flow-b').classList.toggle('blocked', t.ch[1].state === 'ALARM');
  state.flowRates = { A: ra, B: rb, S: ra + rb };
}
const reduceMotion = matchMedia('(prefers-reduced-motion: reduce)').matches;
function animate() {
  if (!reduceMotion && state.flowRates) {
    for (const [k, id] of [['A', '#flow-a'], ['B', '#flow-b'], ['S', '#flow-s']]) {
      flowOffset[k] -= Math.min(4, 0.15 + state.flowRates[k] * 0.25) * (state.flowRates[k] > 0 ? 1 : 0);
      $(id).style.strokeDashoffset = flowOffset[k];
    }
  }
  requestAnimationFrame(animate);
}
requestAnimationFrame(animate);

// ---------- alarm banner (independent of the avatar) ----------
let audioCtx = null;
function beep() {
  try {
    audioCtx ??= new AudioContext();
    const now = audioCtx.currentTime;
    [0, 0.2, 0.4, 0.9, 1.1].forEach((d) => {
      const o = audioCtx.createOscillator(), g = audioCtx.createGain();
      o.frequency.value = 880; g.gain.value = 0.15;
      o.connect(g).connect(audioCtx.destination);
      o.start(now + d); o.stop(now + d + 0.12);
    });
  } catch { /* audio needs a user gesture first */ }
}
let beepTimer = null;
function renderAlarm() {
  const t = state.tel;
  const box = $('#alarm');
  if (!t) return;
  const items = [];
  let high = false;
  t.ch.forEach((c) => c.alarms.filter((a) => a !== 'POWER').forEach((a) => {
    items.push(`Channel ${c.id}: ${ALARM_TEXT[a] ?? a}.`);
    if (HIGH.has(a)) high = true;
  }));
  if (t.power !== 'MAINS') items.push('Mains power lost: running on battery.');
  const quietFor = Math.round((Date.now() - state.lastTelAt) / 1000);
  if (!state.linkUp) { items.push('Pump not connected: this screen is not live.'); }
  else if (quietFor > 2) { items.push(`No data from the pump for ${quietFor} s: this screen may be out of date.`); }
  if (!items.length) {
    box.hidden = true;
    clearInterval(beepTimer); beepTimer = null;
    return;
  }
  box.hidden = false;
  box.className = `alarm ${high ? 'flash' : 'medium'}`;
  const empty = t.ch.some((c) => c.alarms.includes('EMPTY'));
  const action = empty ? ' Fit a new syringe (choose its size on the channel).' : ' Check the line, then press Resume.';
  $('#alarm-text').textContent = items.join(' ') + (high ? action : '');
  const key = items.filter((x) => !x.startsWith('No data')).join('|');
  const silenced = Date.now() < state.silencedUntil && key === state.silencedKey; /* new alarms are never pre-silenced */
  if (key !== state.lastAlarmKey) { state.lastAlarmKey = key; if (!silenced) beep(); }
  if (!beepTimer && !silenced) beepTimer = setInterval(() => { if (Date.now() >= state.silencedUntil) beep(); }, 10000);
  if (silenced) { clearInterval(beepTimer); beepTimer = null; }
}

// ---------- Eddy ----------
function renderEddy() {
  const t = state.tel;
  const img = $('#eddy-img'), say = $('#eddy-say');
  let pose = 'idle', text = 'Waiting for the pumps to start.';
  const anyAlarm = t && t.ch.some((c) => c.alarms.some((a) => a !== 'POWER'));
  if (dlg.open) { pose = 'explaining'; text = 'Here is what that change would do to the other drug.'; }
  else if (anyAlarm) { pose = 'alert'; text = 'I have raised an alarm. The details are in the red bar.'; }
  else if (t && t.ch.some((c) => c.state === 'PRIMING')) { pose = 'processing'; text = 'Priming and learning how this line behaves.'; }
  else if (Date.now() < state.successUntil) { pose = 'success'; text = 'Back to normal.'; }
  else if (t && t.ch.some((c) => c.state === 'RUNNING')) { pose = 'idle'; text = 'Watching both drugs in the shared line.'; }
  else if (t && t.ch.some((c) => c.state === 'PAUSED')) { pose = 'thinking'; text = 'Paused. Press Resume when the line is ready.'; }
  if (img.getAttribute('href') !== `avatar/${pose}.png`) img.setAttribute('href', `avatar/${pose}.png`);
  say.textContent = text;
}

// ---------- events ----------
function clock(ms) {
  const s = Math.floor(ms / 1000);
  const hh = String(Math.floor(s / 3600)).padStart(2, '0');
  const mm = String(Math.floor((s % 3600) / 60)).padStart(2, '0');
  const ss = String(s % 60).padStart(2, '0');
  return `${hh}:${mm}:${ss}`;
}
function describe(e) {
  const who = e.ch ? `Channel ${e.ch}` : 'System';
  switch (e.kind) {
    case 'ALARM': return `${who}: ${e.alarms.map((a) => ALARM_TEXT[a] ?? a).join(', ')}`;
    case 'CLEAR': return `${who}: alarm acknowledged`;
    case 'RESTORE': return 'Power restored: state recovered from the journal, all channels paused';
    case 'POWER': return e.detail === 'on battery' ? 'Mains power lost, running on battery' : 'Mains power restored';
    case 'IG': return `${who}: Interaction Guard checked a rate change`;
    case 'STATE': return `${who}: ${e.detail === 'primed' ? 'primed, line model learned, now running' : e.detail}`;
    default: return `${who}: ${e.detail}`;
  }
}
function onEvent(e) {
  if (e.kind === 'CLEAR' || e.kind === 'RESTORE') state.successUntil = Date.now() + 6000;
  $('#events .empty')?.remove();
  const li = document.createElement('li');
  if (e.kind === 'ALARM') li.className = 'alarm-ev';
  const time = document.createElement('time');
  time.textContent = clock(e.ts);
  const span = document.createElement('span');
  span.textContent = describe(e);
  li.append(time, span);
  $('#events').prepend(li);
  while ($('#events').children.length > 200) $('#events').lastChild.remove();
}

let toastTimer = null;
function toast(msg) {
  const el = $('#toast');
  el.textContent = msg;
  el.hidden = false;
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => { el.hidden = true; }, 4000);
}

// stale-data watchdog: re-check the banner every second
setInterval(renderAlarm, 1000);
