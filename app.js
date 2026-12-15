// Eddy monitor: renders the controller's telemetry and sends commands.
import { mountEddies, setEddyState } from './eddy-avatar.js';
const $ = (sel, root = document) => root.querySelector(sel);
const CH = ['A', 'B'];
const HIST = 480; // telemetry points kept for the pressure scope (about 2 minutes at 4 Hz)
const SPEEDS = [1, 10, 60, 600];
const reduceMotion = matchMedia('(prefers-reduced-motion: reduce)').matches;
const [, eddyLive, eddyDialog] = mountEddies(); // [header badge, diagram, dialog]
setEddyState(eddyDialog, 'explain');

const state = {
  tel: null, sim: false, linkUp: false,
  hist: { A: [], B: [] },
  occluded: { A: false, B: false }, sensorDead: { A: false, B: false },
  mainsCut: false, speedIdx: 0,
  pending: { A: 1, B: 1 }, pendingTouched: { A: false, B: false },
  pendingChange: null,
  silencedUntil: 0, silencedKey: '', lastAlarmKey: '',
  successUntil: 0, lastTelAt: 0,
};

const ALARM_TEXT = {
  HARD_LIMIT: 'line pressure reached the safety limit',
  RESIDUAL: 'blocked line suspected: pressure is rising faster than the line model expects',
  ML: 'blocked line suspected: the trained detector recognises a blockage in the pressure trend',
  SD2: 'blocked line suspected: pressure is above its normal range',
  THRESHOLD: 'blocked line: pressure passed the fixed alarm threshold',
  CO_OCCLUSION: 'both channels show rising pressure: the shared line may be blocked',
  SENSOR_FAULT: 'pressure sensor stopped reporting',
  EMPTY: 'syringe is empty',
};
const HIGH = new Set(Object.keys(ALARM_TEXT));
const STATE_LABEL = { IDLE: 'Ready', PRIMING: 'Priming', RUNNING: 'Running', PAUSED: 'Paused', ALARM: 'Alarm', EMPTY: 'Empty' };
const SHARED_LINE_ML = 1.0; // shared-line volume used by the rig and simulator
const MAIN_ACT = {
  IDLE: { c: 'start', label: 'Start', icon: 'i-play', cls: '' },
  PRIMING: { c: 'pause', label: 'Pause', icon: 'i-pause', cls: 'act-pause' },
  RUNNING: { c: 'pause', label: 'Pause', icon: 'i-pause', cls: 'act-pause' },
  PAUSED: { c: 'resume', label: 'Resume', icon: 'i-resume', cls: 'act-resume' },
  ALARM: { c: 'resume', label: 'Resume', icon: 'i-resume', cls: 'act-resume' },
  EMPTY: { c: null, label: 'Fit syringe', icon: 'i-play', cls: '' },
};

// ---------- pump modules ----------
const stepFor = (v, dir) => (dir > 0 ? (v < 1 ? 0.05 : v < 5 ? 0.1 : 0.5) : (v <= 1 ? 0.05 : v <= 5 ? 0.1 : 0.5));
for (const ch of CH) {
  const card = $(`.pump[data-ch="${ch}"]`);
  card.append($('#pump-tpl').content.cloneNode(true));
  $('.pump-name span', card).textContent = `Pump ${ch}`;
  const setPending = (v) => {
    state.pending[ch] = Math.min(60, Math.max(0, Math.round(v * 100) / 100));
    state.pendingTouched[ch] = true;
    renderPending(ch);
  };
  card.querySelectorAll('[data-step]').forEach((b) => b.addEventListener('click', () => {
    const v = state.pending[ch], dir = Number(b.dataset.step);
    setPending(v + dir * stepFor(v, dir));
  }));
  card.querySelectorAll('[data-preset]').forEach((b) => b.addEventListener('click', () => setPending(Number(b.dataset.preset))));
  $('.set-rate', card).addEventListener('click', () => { requestRateChange(ch, state.pending[ch]); state.pendingTouched[ch] = false; });
  $('.main-act', card).addEventListener('click', (e) => { const c = e.currentTarget.dataset.c; if (c) send({ c, ch }); });
  card.querySelectorAll('[data-ml]').forEach((b) => b.addEventListener('click', () => send({ c: 'syringe', ch, ml: Number(b.dataset.ml) })));
  renderPending(ch);
}

function renderPending(ch) {
  const card = $(`.pump[data-ch="${ch}"]`);
  const out = $('.pending', card);
  out.textContent = state.pending[ch].toFixed(2);
  const current = state.tel ? state.tel.ch[CH.indexOf(ch)].rate : null;
  out.classList.toggle('changed', current !== null && Math.abs(current - state.pending[ch]) > 1e-9);
  card.querySelectorAll('[data-preset]').forEach((b) => b.classList.toggle('on', Number(b.dataset.preset) === state.pending[ch]));
}

function requestRateChange(ch, rate) {
  const t = state.tel;
  const flowing = (c) => t && ['RUNNING', 'PRIMING'].includes(c.state);
  if (t && flowing(t.ch[0]) && flowing(t.ch[1])) {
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
  $('#ig-title').textContent = `Changing pump ${ig.ch} affects drug ${ig.target}`;
  $('#ig-peak').textContent = `${up ? '+' : ''}${ig.peak_dev_pct.toFixed(0)}%`;
  $('#ig-when').textContent = `${Math.round(ig.t_peak_s / 60)} min`;
  $('#ig-extra').textContent = `${up ? '+' : ''}${ig.extra_ml.toFixed(2)} mL`;
  $('#ig-text').textContent =
    `Going from ${ig.from.toFixed(2)} to ${ig.to.toFixed(2)} mL/h ${up ? 'pushes' : 'holds back'} drug ${ig.target} ` +
    `that is already in the shared line, so the baby gets ${up ? 'more' : 'less'} of it than set for a while.`;
  const steps = ig.staged.steps;
  $('#ig-staged').textContent = steps > 1
    ? `Changing in ${steps} steps, one every ${Math.round(ig.staged.interval_s / 60)} min, keeps the swing within ${Math.abs(ig.staged.peak_dev_pct).toFixed(0)}%.`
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

// ---------- simulator deck ----------
document.querySelectorAll('[data-occlude]').forEach((b) => b.addEventListener('click', () => {
  const ch = b.dataset.occlude;
  state.occluded[ch] = !state.occluded[ch];
  b.classList.toggle('on', state.occluded[ch]);
  $('span', b).textContent = `${state.occluded[ch] ? 'Unblock' : 'Block'} line ${ch}`;
  send({ c: 'occlude', ch, on: state.occluded[ch] });
}));
document.querySelectorAll('[data-sensor]').forEach((b) => b.addEventListener('click', () => {
  const ch = b.dataset.sensor;
  state.sensorDead[ch] = !state.sensorDead[ch];
  b.classList.toggle('on', state.sensorDead[ch]);
  $('span', b).textContent = `${state.sensorDead[ch] ? 'Repair' : 'Fail'} sensor ${ch}`;
  send({ c: 'sensor', ch, ok: !state.sensorDead[ch] });
}));
$('#mains').addEventListener('click', (e) => {
  state.mainsCut = !state.mainsCut;
  e.currentTarget.classList.toggle('on', state.mainsCut);
  $('span', e.currentTarget).textContent = state.mainsCut ? 'Restore mains' : 'Cut mains';
  send({ c: 'power', mains: !state.mainsCut });
});
$('#reboot').addEventListener('click', () => send({ c: 'reboot' }));
$('#speed').addEventListener('click', () => {
  state.speedIdx = (state.speedIdx + 1) % SPEEDS.length;
  $('#speed-val').textContent = `${SPEEDS[state.speedIdx]}x`;
  send({ c: 'speed', x: SPEEDS[state.speedIdx] });
});
// Silence lives in the guardian when it reports "buzz": one press mutes this screen,
// the pump's own buzzer and any other open dashboard together; a new alarm ends it.
$('#silence').addEventListener('click', () => {
  const t = state.tel, shared = t && typeof t.buzz === 'boolean';
  const muted = shared ? t.silenced > 0 : Date.now() < state.silencedUntil;
  if (shared) {
    send({ c: 'silence', ms: muted ? 0 : 120000 });
    t.silenced = muted ? 0 : 120000; t.buzz = muted; // show it now; the next telemetry confirms
  }
  state.silencedUntil = muted ? 0 : Date.now() + 120000; state.silencedKey = state.lastAlarmKey;
  renderAlarm();
});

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
  else if (m.t === 'source') onSource(m);
  else if (m.t === 'reset') onReset(m);
  else if (m.t === 'startup') toast(m.ok ? `Pump: ${m.detail.replace(/^eddy: /, '')}` : `Could not start the pump software: ${m.detail}`);
  else if (m.t === 'err') toast(friendlyError(m.detail));
};
es.onerror = () => onLink(false);

// ---- data source: simulator or the live pump on the Pi ----
let currentSource = null;
function onSource(m) {
  // a switch made here or in another tab: start clean so old traces and events do not mix in
  if (currentSource && m.source !== currentSource) { location.reload(); return; }
  currentSource = m.source;
  document.querySelectorAll('.src-switch button').forEach((b) => {
    b.setAttribute('aria-pressed', String(b.dataset.src === m.source));
    b.disabled = !m.available.includes(b.dataset.src);
    if (b.disabled) b.title = b.dataset.src === 'pi' ? 'No Pi address known: start the test panel once, or run the dashboard with --pi <ip>' : 'Simulator not built (run make)';
  });
  const lbl = document.getElementById('clock-lbl');
  if (lbl) lbl.textContent = m.source === 'pi' ? 'Pump time' : 'Sim time';
}
document.querySelectorAll('.src-switch button').forEach((b) => b.addEventListener('click', async () => {
  if (b.dataset.src === currentSource || b.disabled) return;
  if (b.dataset.src === 'pi' && !confirm('Switch to the live pump? This starts the Eddy software on the Pi (with the test panel\'s calibration), and commands from this page will move the real syringes.')) return;
  const r = await fetch('/source', { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify({ source: b.dataset.src }) });
  const j = await r.json().catch(() => ({}));
  if (!j.ok) toast(j.error || 'Could not switch the data source');
}));

function friendlyError(d) {
  if (String(d).includes('-16')) return 'That pump is paused, empty or in alarm. Resume it (or fit a new syringe) first.';
  if (String(d).includes('-22')) return 'That rate is outside the allowed range (0 to 60 mL/h).';
  return 'The pump controller rejected that command.';
}

function onLink(up) {
  state.linkUp = up;
  state.replayDone = true;
  const el = $('#link');
  $('span', el).textContent = up ? (state.sim ? 'Simulator live' : 'Pump live') : 'Not connected';
  el.className = `st${up ? ' live' : ''}`;
  renderAlarm();
}

// ---- Reset & restart (live pump) ----
// Remembers each pump's syringe size, has the server reset Eddy on the Pi (journal set
// aside, fresh start), then fits each pump with a full syringe of that size again.
let resetSizes = null, refitArmed = false, refitSent = {};
$('#reset-live').addEventListener('click', async () => {
  if (!state.tel || state.tel.sim) return;
  if (state.tel.ch.some((c) => c.state === 'RUNNING' || c.state === 'PRIMING')) {
    toast('Pause both pumps first, then reset.');
    return;
  }
  if (!confirm('Reset the live pump?\n\nThis stops the pump software on the Pi, clears delivered volumes, alarms and the learned line models, refits full syringes of the current sizes and starts again. The first start of each pump then primes for 3 minutes.\n\nThe old record is kept on the Pi as a backup.')) return;
  resetSizes = Object.fromEntries(state.tel.ch.map((c) => [c.id, c.syringe]));
  const btn = $('#reset-live');
  btn.disabled = true;
  $('span', btn).textContent = 'Resetting…';
  try {
    const r = await fetch('/reset-live', { method: 'POST', headers: { 'content-type': 'application/json' }, body: '{}' });
    const j = await r.json().catch(() => ({}));
    if (!r.ok || !j.ok) throw new Error(j.error || `reset failed (${r.status})`);
  } catch (e) {
    resetSizes = null;
    toast(`Reset failed: ${e.message}`);
  } finally {
    btn.disabled = false;
    $('span', btn).textContent = 'Reset & restart';
  }
});
function onReset(m) {
  if (m.phase === 'start') { toast('Resetting the live pump…'); return; }
  if (!m.ok) { toast(`Reset failed: ${m.detail}`); return; }
  toast('Live pump reset: fresh start, full syringes.');
  refitArmed = true;
  refitSent = {};
  state.occluded = { A: false, B: false };
  document.querySelectorAll('[data-occlude]').forEach((b) => { b.classList.remove('on'); $('span', b).textContent = `Block ${b.dataset.occlude}`; });
}
// After a reset the fresh guardian reports IDLE pumps with 20 mL syringes: refit the
// sizes that were in use, once each, as soon as the new telemetry arrives.
function refitAfterReset(t) {
  if (!resetSizes || !refitArmed || t.sim) return;
  let pending = false;
  t.ch.forEach((c) => {
    const want = resetSizes[c.id];
    if (!want || c.syringe === want) return;
    pending = true;
    const now = Date.now();
    // one try a second, only on the fresh (idle, nothing delivered) channel
    if (c.state === 'IDLE' && c.delivered === 0 && !(refitSent[c.id] > now - 1000)) {
      refitSent[c.id] = now;
      send({ c: 'syringe', ch: c.id, ml: want });
    }
  });
  if (!pending) { resetSizes = null; refitArmed = false; }
}

function onTel(t) {
  state.tel = t;
  refitAfterReset(t);
  state.sim = t.sim;
  state.lastTelAt = Date.now();
  $('#sim-badge').hidden = !t.sim;
  // the clamp tiles work on the real rig too (guardian -> clamp process); the rest are simulator-only
  $('#simpanel').hidden = false;
  document.querySelectorAll('#simpanel .sim-only').forEach((el) => { el.hidden = !t.sim; });
  document.querySelectorAll('#simpanel .live-only').forEach((el) => { el.hidden = t.sim; });
  $('#tools-title').textContent = t.sim ? 'Demo controls' : 'Blockage test';
  $('#tools-hint').textContent = t.sim ? 'simulator' : 'real tube clamps on the rig';
  $('#clock').textContent = clock(t.ts);
  const p = $('#power');
  $('.pw', p).textContent = t.power === 'MAINS' ? 'Mains power' : 'On battery';
  p.className = `st${t.power === 'MAINS' ? '' : ' battery'}`;
  t.ch.forEach((c) => {
    const h = state.hist[c.id];
    h.push(Math.max(0, c.p));
    if (h.length > HIST) h.shift();
    if (!state.pendingTouched[c.id] && c.rate > 0) { state.pending[c.id] = c.rate; }
    renderPump(c);
  });
  renderLineStats(t);
  renderFlow();
  renderAlarm();
  renderEddy();
}

function renderPump(c) {
  const card = $(`.pump[data-ch="${c.id}"]`);
  $('.rate', card).textContent = c.rate.toFixed(2);
  const st = $('.state', card);
  st.textContent = STATE_LABEL[c.state] ?? c.state;
  st.className = `state ${c.state}`;
  const p = Math.max(0, c.p).toFixed(1);
  $('.delivered', card).textContent = `${c.delivered.toFixed(3)} mL`;
  $('.pressure', card).textContent = p;
  $('.pressure2', card).textContent = `${p} mmHg`;
  $('.syr-left', card).textContent = `${c.remaining.toFixed(2)} mL left`;
  $('.syr-size', card).textContent = `of ${c.syringe} mL`;
  const frac = c.syringe > 0 ? Math.max(0, Math.min(1, c.remaining / c.syringe)) : 0;
  $('.syr-bar i', card).style.width = `${(frac * 100).toFixed(1)}%`;
  card.classList.toggle('in-alarm', c.alarms.some((a) => a !== 'POWER'));
  const editable = ['IDLE', 'EMPTY'].includes(c.state);
  card.classList.toggle('editable', editable);
  card.querySelectorAll('[data-ml]').forEach((b) => b.setAttribute('aria-checked', String(Number(b.dataset.ml) === c.syringe)));
  const act = MAIN_ACT[c.state] ?? MAIN_ACT.IDLE;
  const btn = $('.main-act', card);
  btn.dataset.c = act.c ?? '';
  btn.disabled = !act.c;
  btn.className = `btn btn-primary main-act ${act.cls}`;
  $('span', btn).textContent = act.label;
  $('use', btn).setAttribute('href', `#${act.icon}`);
  drawSpark(c.id);
  renderPending(c.id);
}

function drawSpark(id) {
  const card = $(`.pump[data-ch="${id}"]`);
  const canvas = $('.spark', card);
  const dpr = window.devicePixelRatio || 1;
  const w = Math.max(50, Math.round(canvas.clientWidth * dpr)), h = Math.max(20, Math.round(canvas.clientHeight * dpr));
  if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; }
  const ctx = canvas.getContext('2d');
  ctx.clearRect(0, 0, w, h);
  const data = state.hist[id];
  if (data.length < 2) return;
  const max = Math.max(10, ...data) * 1.25;
  const color = getComputedStyle(card).getPropertyValue('--c').trim() || '#12B5E5';
  const pts = data.map((p, i) => [w - (data.length - 1 - i) * (w / (HIST - 1)), h - (p / max) * (h - 10 * dpr) - 5 * dpr]);
  const grad = ctx.createLinearGradient(0, 0, 0, h);
  grad.addColorStop(0, color + '33');
  grad.addColorStop(1, color + '00');
  ctx.beginPath();
  pts.forEach(([x, y], i) => (i ? ctx.lineTo(x, y) : ctx.moveTo(x, y)));
  ctx.lineTo(pts[pts.length - 1][0], h); ctx.lineTo(pts[0][0], h); ctx.closePath();
  ctx.fillStyle = grad; ctx.fill();
  ctx.beginPath();
  pts.forEach(([x, y], i) => (i ? ctx.lineTo(x, y) : ctx.moveTo(x, y)));
  ctx.strokeStyle = color; ctx.lineWidth = 2 * dpr; ctx.lineJoin = 'round'; ctx.stroke();
}

function renderLineStats(t) {
  const flow = (c) => (['RUNNING', 'PRIMING'].includes(c.state) ? (c.state === 'PRIMING' ? 10 : c.rate) : 0);
  const a = flow(t.ch[0]), b = flow(t.ch[1]), total = a + b;
  $('#ls-total').textContent = `${total.toFixed(2)} mL/h`;
  $('#ls-transit').textContent = total > 0 ? `${Math.round((SHARED_LINE_ML / total) * 60)} min` : 'stopped';
  const pa = total > 0 ? Math.round((a / total) * 100) : 0;
  $('#mix-a').style.width = `${pa}%`;
  $('#mix-b').style.width = `${total > 0 ? 100 - pa : 0}%`;
  $('#ls-mix').textContent = total > 0 ? `${pa}% A / ${100 - pa}% B` : 'no flow';
}

// Flow animation speed follows each channel's rate; stopped lines go dark; blocked lines go red.
const flowOffset = { A: 0, B: 0, S: 0 };
function renderFlow() {
  const t = state.tel;
  if (!t) return;
  const rate = (c) => (['RUNNING', 'PRIMING'].includes(c.state) ? (c.state === 'PRIMING' ? 10 : c.rate) : 0);
  const ra = rate(t.ch[0]), rb = rate(t.ch[1]);
  $('#flow-a').classList.toggle('stopped', ra === 0 && t.ch[0].state !== 'ALARM');
  $('#flow-b').classList.toggle('stopped', rb === 0 && t.ch[1].state !== 'ALARM');
  $('#flow-s').classList.toggle('stopped', ra + rb === 0);
  $('#flow-a').classList.toggle('blocked', t.ch[0].state === 'ALARM');
  $('#flow-b').classList.toggle('blocked', t.ch[1].state === 'ALARM');
  state.flowRates = { A: ra, B: rb, S: ra + rb };
}
function animate() {
  if (!reduceMotion && state.flowRates) {
    for (const [k, id] of [['A', '#flow-a'], ['B', '#flow-b'], ['S', '#flow-s']]) {
      if (state.flowRates[k] > 0) flowOffset[k] -= Math.min(4, 0.2 + state.flowRates[k] * 0.3);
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
  const items = [];
  let high = false;
  if (t) {
    t.ch.forEach((c) => c.alarms.filter((a) => a !== 'POWER').forEach((a) => {
      items.push(`Pump ${c.id}: ${ALARM_TEXT[a] ?? a}.`);
      if (HIGH.has(a)) high = true;
    }));
    if (t.power !== 'MAINS') items.push('Mains power lost: running on battery.');
  }
  const quietFor = Math.round((Date.now() - state.lastTelAt) / 1000);
  if (!state.linkUp) items.push('Pump not connected: this screen is not live.');
  else if (t && quietFor > 2) items.push(`No data from the pump for ${quietFor} s: this screen may be out of date.`);
  if (!items.length) {
    box.hidden = true;
    clearInterval(beepTimer); beepTimer = null;
    return;
  }
  box.hidden = false;
  box.className = `alarm ${high ? 'flash' : 'medium'}`;
  const empty = t && t.ch.some((c) => c.alarms.includes('EMPTY'));
  const action = empty ? ' Fit a new syringe (pick its size on the pump).' : ' Check the line, then press Resume.';
  $('#alarm-text').textContent = items.join(' ') + (high ? action : '');
  const key = items.filter((x) => !x.startsWith('No data') && !x.startsWith('Pump not connected')).join('|');
  if (key !== state.lastAlarmKey && Date.now() < state.silencedUntil && !(t && typeof t.buzz === 'boolean')) state.silencedUntil = 0; // new alarm: sound again
  state.lastAlarmKey = key;
  // what is sounding: the guardian's word if it gives one (same as the pump buzzer), else our own
  const shared = t && typeof t.buzz === 'boolean' && state.linkUp;
  const leftMs = shared ? t.silenced : Math.max(0, state.silencedUntil - Date.now());
  const muted = leftMs > 0;
  const sounding = shared ? t.buzz : high && !muted;
  const btn = $('#silence');
  btn.hidden = !high;
  btn.classList.toggle('on', muted);
  btn.querySelector('use').setAttribute('href', muted ? '#i-sound' : '#i-mute');
  const mmss = `${Math.floor(leftMs / 60000)}:${String(Math.floor(leftMs / 1000) % 60).padStart(2, '0')}`;
  $('#silence-lbl').textContent = muted ? `Muted ${mmss} \u00b7 Unmute` : 'Silence 2 min';
  btn.title = muted ? 'Sound is off on every screen and the pump buzzer. Press to turn it back on now.'
    : 'Mutes this screen and the pump buzzer for 2 min. A new alarm sounds again at once.';
  box.classList.toggle('muted', muted);
  if (high) {
    const note = document.createElement('span');
    note.className = 'alarm-note';
    note.textContent = muted ? `Sound muted for ${mmss} on all screens${shared ? ' and the pump buzzer' : ''}. A new alarm will sound at once.`
      : `Alarm sounding${shared ? ' here and on the pump buzzer' : ''}.`;
    $('#alarm-text').append(note);
  }
  if (sounding && !beepTimer) { beep(); beepTimer = setInterval(beep, 4000); }
  if (!sounding) { clearInterval(beepTimer); beepTimer = null; }
}
setInterval(() => { if (state.tel && !$('#alarm').hidden) renderAlarm(); }, 1000); // countdown

// ---------- Eddy ----------
function renderEddy() {
  const t = state.tel;
  const say = $('#eddy-say');
  let pose = 'idle', text = 'Waiting for the pumps to start.';
  const anyAlarm = t && t.ch.some((c) => c.alarms.some((a) => a !== 'POWER'));
  if (dlg.open) { pose = 'explain'; text = 'Here is what that change would do to the other drug.'; }
  else if (anyAlarm) { pose = 'alert'; text = 'I raised an alarm. Details are in the banner below.'; }
  else if (t && t.ch.some((c) => c.state === 'PRIMING')) { pose = 'process'; text = 'Priming and learning how this line behaves.'; }
  else if (Date.now() < state.successUntil) { pose = 'success'; text = 'Back to normal.'; }
  else if (t && t.ch.some((c) => c.state === 'RUNNING')) { pose = 'idle'; text = 'Watching both drugs in the shared line.'; }
  else if (t && t.ch.some((c) => c.state === 'PAUSED')) { pose = 'think'; text = 'Paused. Press Resume when the line is ready.'; }
  setEddyState(eddyLive, pose);
  say.textContent = text;
}

// ---------- events ----------
function clock(ms) {
  const s = Math.floor(ms / 1000);
  return [Math.floor(s / 3600), Math.floor((s % 3600) / 60), s % 60].map((v) => String(v).padStart(2, '0')).join(':');
}
function describe(e) {
  const who = e.ch ? `Pump ${e.ch}` : 'System';
  switch (e.kind) {
    case 'ALARM': return `${who}: ${e.alarms.map((a) => ALARM_TEXT[a] ?? a).join(', ')}`;
    case 'CLEAR': return `${who}: alarm acknowledged`;
    case 'RESTORE': return 'Power back: state recovered from the journal, all pumps paused';
    case 'POWER': return e.detail === 'on battery' ? 'Mains power lost, running on battery' : 'Mains power restored';
    case 'IG': return `${who}: Interaction Guard checked a rate change`;
    case 'STATE': return `${who}: ${e.detail === 'primed' ? 'primed, line learned, now running' : e.detail}`;
    case 'SIM': return `${who}: simulator ${e.detail}`;
    default: return `${who}: ${e.detail}`;
  }
}
function onEvent(e) {
  // replayed history (before the link status arrives) must not make Eddy react
  if (state.replayDone && (e.kind === 'CLEAR' || e.kind === 'RESTORE')) state.successUntil = Date.now() + 6000;
  $('#events .empty')?.remove();
  const li = document.createElement('li');
  li.className = `fresh k-${e.kind.toLowerCase()}`;
  const time = document.createElement('time');
  time.textContent = clock(e.ts);
  const span = document.createElement('span');
  span.textContent = describe(e);
  li.append(span, time);
  state.evCount = (state.evCount ?? 0) + 1;
  $('#ev-count').textContent = `${state.evCount}`;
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

// stale-data watchdog
setInterval(renderAlarm, 1000);
window.addEventListener('resize', () => CH.forEach(drawSpark));

// boot sequence: the single orchestrated entrance
// waits for the opening animation (if it plays) so the cards rise as the blue clears
document.body.classList.add('booting');
(window.eddyIntro?.reveal || Promise.resolve()).then(() => requestAnimationFrame(() => requestAnimationFrame(() => {
  document.body.classList.add('booted');
  document.body.classList.remove('booting');
})));
