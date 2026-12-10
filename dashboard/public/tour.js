// Guided tour led by Eddy. A spotlight glides between parts of the page while
// Eddy floats beside it and explains each one. Runs once per page on the first
// visit (localStorage), and again from the navbar tour button or with ?tour.
import { eddySvg, setEddyState } from './eddy-avatar.js';

const EASE_MS = 620;
const reduceMotion = () => window.matchMedia('(prefers-reduced-motion: reduce)').matches;

function visibleTarget(sel) {
  if (!sel) return null;
  const el = document.querySelector(sel);
  if (!el || el.closest('[hidden]')) return null;
  const r = el.getBoundingClientRect();
  return r.width > 4 && r.height > 4 ? el : null;
}

export function createTour({ key, steps }) {
  let root, spot, guide, card, eddy, idx = 0, live = [], onKey, onResize, raf = 0;

  function build() {
    root = document.createElement('div');
    root.className = 'tour';
    root.setAttribute('role', 'dialog');
    root.setAttribute('aria-modal', 'true');
    root.setAttribute('aria-label', 'Guided tour');
    root.innerHTML = `
      <div class="tour-spot"></div>
      <div class="tour-guide">
        <div class="tour-eddy">${eddySvg('')}</div>
        <div class="tour-card">
          <div class="tour-swap">
            <span class="tour-step"></span>
            <h2 class="tour-title"></h2>
            <p class="tour-text"></p>
          </div>
          <div class="tour-foot">
            <div class="tour-dots" aria-hidden="true"></div>
            <button type="button" class="tour-skip">Skip</button>
            <button type="button" class="btn tour-back">Back</button>
            <button type="button" class="btn btn-primary tour-next">Next</button>
          </div>
        </div>
      </div>`;
    document.body.append(root);
    spot = root.querySelector('.tour-spot');
    guide = root.querySelector('.tour-guide');
    card = root.querySelector('.tour-card');
    eddy = root.querySelector('.tour-eddy .eddy');
    root.querySelector('.tour-next').addEventListener('click', next);
    root.querySelector('.tour-back').addEventListener('click', back);
    root.querySelector('.tour-skip').addEventListener('click', () => end());
    root.addEventListener('click', (e) => { if (e.target === root) next(); });
    onKey = (e) => {
      if (e.key === 'Escape') { e.preventDefault(); end(); }
      else if (e.key === 'ArrowRight' || e.key === 'Enter') { e.preventDefault(); next(); }
      else if (e.key === 'ArrowLeft') { e.preventDefault(); back(); }
    };
    onResize = () => { cancelAnimationFrame(raf); raf = requestAnimationFrame(() => { if (root) place(false); }); };
    window.addEventListener('keydown', onKey, true);
    window.addEventListener('resize', onResize);
  }

  function dots() {
    const d = root.querySelector('.tour-dots');
    d.replaceChildren(...live.map((_, i) => {
      const s = document.createElement('i');
      if (i === idx) s.className = 'on';
      else if (i < idx) s.className = 'done';
      return s;
    }));
  }

  // Spotlight rectangle and guide position for the current step.
  function place(first) {
    const step = live[idx];
    const target = visibleTarget(step.target);
    const vw = window.innerWidth, vh = window.innerHeight, m = 16, pad = step.pad ?? 8;
    let r;
    if (target) {
      const b = target.getBoundingClientRect();
      r = { x: b.left - pad, y: b.top - pad, w: b.width + pad * 2, h: b.height + pad * 2 };
      const radius = parseFloat(getComputedStyle(target).borderRadius) || 12;
      spot.style.borderRadius = `${Math.min(radius + pad, 28)}px`;
    } else {
      r = { x: vw / 2, y: vh / 2, w: 0, h: 0 };
      spot.style.borderRadius = '50%';
    }
    spot.style.transform = `translate(${r.x}px, ${r.y}px)`;
    spot.style.width = `${r.w}px`;
    spot.style.height = `${r.h}px`;
    root.classList.toggle('no-target', !target);

    const gw = guide.offsetWidth, gh = guide.offsetHeight, gap = 18;
    let x, y;
    if (!target) {
      x = (vw - gw) / 2; y = (vh - gh) / 2;
    } else {
      const fits = {
        right: r.x + r.w + gap + gw <= vw - m,
        left: r.x - gap - gw >= m,
        below: r.y + r.h + gap + gh <= vh - m,
        above: r.y - gap - gh >= m,
      };
      const order = [step.place, 'right', 'left', 'below', 'above'].filter(Boolean);
      const side = order.find((s) => fits[s]) || 'inside';
      if (side === 'right') { x = r.x + r.w + gap; y = r.y + r.h / 2 - gh / 2; }
      else if (side === 'left') { x = r.x - gap - gw; y = r.y + r.h / 2 - gh / 2; }
      else if (side === 'below') { x = r.x + r.w / 2 - gw / 2; y = r.y + r.h + gap; }
      else if (side === 'above') { x = r.x + r.w / 2 - gw / 2; y = r.y - gap - gh; }
      else { x = r.x + r.w - gw - m; y = r.y + r.h - gh - m; }
    }
    x = Math.max(m, Math.min(x, vw - gw - m));
    y = Math.max(m, Math.min(y, vh - gh - m));
    guide.style.transform = `translate(${Math.round(x)}px, ${Math.round(y)}px)`;
  }

  function fill() {
    const step = live[idx];
    root.querySelector('.tour-step').textContent = `${idx + 1} of ${live.length}`;
    root.querySelector('.tour-title').textContent = step.title;
    root.querySelector('.tour-text').textContent = step.text;
    root.querySelector('.tour-back').disabled = idx === 0;
    root.querySelector('.tour-next').textContent = idx === live.length - 1 ? (step.done || 'Finish') : 'Next';
    root.querySelector('.tour-skip').hidden = idx === live.length - 1;
    setEddyState(eddy, step.pose || 'explain');
    dots();
  }

  function show(i, first = false) {
    idx = i;
    const target = visibleTarget(live[idx].target);
    if (target) target.scrollIntoView({ block: 'nearest', behavior: reduceMotion() ? 'auto' : 'smooth' });
    if (first) { fill(); place(true); return; }
    // fade the words out, glide to the new place, fade the new words in
    card.classList.add('swapping');
    guide.classList.remove('hop'); void guide.offsetWidth; guide.classList.add('hop');
    setTimeout(() => {
      if (!root) return;
      fill();
      place(false);
      card.classList.remove('swapping');
      root.querySelector('.tour-next').focus({ preventScroll: true });
    }, reduceMotion() ? 0 : 160);
  }

  function next() { if (idx < live.length - 1) show(idx + 1); else end(); }
  function back() { if (idx > 0) show(idx - 1); }

  function end() {
    if (!root) return;
    try { localStorage.setItem(key, 'done'); } catch { /* private mode */ }
    window.removeEventListener('keydown', onKey, true);
    window.removeEventListener('resize', onResize);
    const el = root;
    root = null;
    el.classList.remove('in');
    el.classList.add('out');
    setTimeout(() => el.remove(), reduceMotion() ? 0 : 420);
  }

  function start() {
    if (root) return;
    live = steps.filter((s) => (!s.when || s.when()) && (!s.target || visibleTarget(s.target)));
    if (!live.length) return;
    build();
    root.classList.add('init');
    show(0, true);
    requestAnimationFrame(() => requestAnimationFrame(() => {
      if (!root) return;
      root.classList.remove('init');
      root.classList.add('in');
      root.querySelector('.tour-next').focus({ preventScroll: true });
    }));
    setTimeout(() => { if (root) place(false); }, EASE_MS);
  }

  function shouldAutoStart() {
    if (new URLSearchParams(location.search).has('tour')) return true;
    try { return localStorage.getItem(key) !== 'done'; } catch { return false; }
  }

  return { start, shouldAutoStart };
}

// Wire a navbar button and the first-visit start.
export function setupTour(config, { delay = 700, after = Promise.resolve() } = {}) {
  const tour = createTour(config);
  document.querySelector('#tour-btn')?.addEventListener('click', () => tour.start());
  if (tour.shouldAutoStart()) after.then(() => setTimeout(() => tour.start(), delay));
  return tour;
}
