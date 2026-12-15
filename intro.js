// Opening animation. Eddy assembles on the brand gradient, the wordmark and
// tagline rise, then Eddy flies into the navbar logo while the blue collapses
// into it and the dashboard appears. Plays once per browser session (or with
// ?intro); a click or key skips straight to the exit. Returns two promises:
// `reveal` (dashboard may start its entrance) and `done` (overlay removed).
import { eddySvg } from './eddy-avatar.js';

const KEY = 'eddy.intro.v1';
const OUT = 'cubic-bezier(.7, 0, .2, 1)';
const SPRING = 'cubic-bezier(.34, 1.56, .64, 1)';
const SMOOTH = 'cubic-bezier(.22, 1, .36, 1)';

function wanted() {
  const q = new URLSearchParams(location.search);
  if (q.has('intro')) return true;
  if (window.matchMedia('(prefers-reduced-motion: reduce)').matches) return false;
  try { return sessionStorage.getItem(KEY) !== 'seen'; } catch { return false; }
}

export function playIntro() {
  if (!wanted()) return { reveal: Promise.resolve(), done: Promise.resolve(), played: false };
  try { sessionStorage.setItem(KEY, 'seen'); } catch { /* private mode */ }

  let revealNow, doneNow;
  const reveal = new Promise((r) => { revealNow = r; });
  const done = new Promise((r) => { doneNow = r; });

  const root = document.createElement('div');
  root.className = 'intro';
  root.setAttribute('aria-hidden', 'true');
  const word = 'Eddy'.split('').map((c) => `<span>${c}</span>`).join('');
  root.innerHTML = `
    <div class="intro-bg"><i class="glow g1"></i><i class="glow g2"></i></div>
    <div class="intro-swirl"></div>
    <div class="intro-rings"><i></i><i></i><i></i><i></i></div>
    <div class="intro-center">
      <div class="intro-eddy">${eddySvg('static')}</div>
      <div class="intro-word">${word}</div>
      <div class="intro-tag">Intelligence in Every Infusion.</div>
      <div class="intro-line"></div>
    </div>`;
  document.body.append(root);
  document.documentElement.classList.add('intro-on', 'intro-badge');

  const $ = (s) => root.querySelector(s);
  const svg = $('.intro-eddy .eddy');
  const parts = {
    shadow: svg.querySelector('.shadow'),
    tuft: svg.querySelector('.tuft'),
    body: svg.querySelector('.whole > ellipse.ol'),
    gloss: svg.querySelector('.whole > ellipse:not(.ol)'),
    ribbon: svg.querySelector('.ribbon'),
    sheen: svg.querySelector('.ribbon + .sheen'),
    eyes: [...svg.querySelectorAll('.eyes > g')],
    mouth: svg.querySelector('.m-smile'),
  };
  const anims = [];
  const run = (el, frames, opts) => { if (!el) return null; const a = el.animate(frames, { fill: 'both', ...opts }); anims.push(a); return a; };

  // ---- entrance
  run($('.intro-bg'), [{ opacity: 0 }, { opacity: 1 }], { duration: 350, easing: 'ease-out' });
  root.querySelectorAll('.glow').forEach((g, i) => run(g, [
    { transform: 'translate(0, 0) scale(1)' },
    { transform: `translate(${i ? -6 : 6}vw, ${i ? 4 : -4}vh) scale(1.15)` },
  ], { duration: 4200, easing: 'ease-in-out', direction: 'alternate', iterations: 2 }));
  run($('.intro-swirl'), [
    { opacity: 0, transform: 'translate(-50%, -50%) rotate(0deg) scale(.6)' },
    { opacity: 1, transform: 'translate(-50%, -50%) rotate(140deg) scale(1)', offset: .35 },
    { opacity: .85, transform: 'translate(-50%, -50%) rotate(400deg) scale(1.05)' },
  ], { duration: 4000, easing: 'linear' });
  root.querySelectorAll('.intro-rings i').forEach((r, i) => run(r, [
    { opacity: 0, transform: 'translate(-50%, -50%) scale(.15)' },
    { opacity: .55, transform: 'translate(-50%, -50%) scale(.5)', offset: .2 },
    { opacity: 0, transform: 'translate(-50%, -50%) scale(2.2)' },
  ], { duration: 2400, delay: 120 + i * 380, easing: 'cubic-bezier(.2, .7, .3, 1)' }));

  run(parts.shadow, [{ opacity: 0, transform: 'scaleX(.2)' }, { opacity: 1, transform: 'scaleX(1)' }], { duration: 600, delay: 250, easing: SMOOTH });
  run(parts.body, [
    { opacity: 0, transform: 'scale(0)' },
    { opacity: 1, transform: 'scale(1.14)', offset: .55 },
    { transform: 'scale(.95)', offset: .8 },
    { opacity: 1, transform: 'scale(1)' },
  ], { duration: 720, delay: 180, easing: 'ease-out' });
  run(parts.tuft, [
    { opacity: 0, transform: 'rotate(-170deg) scale(.2)' },
    { opacity: 1, transform: 'rotate(12deg) scale(1.05)', offset: .7 },
    { opacity: 1, transform: 'rotate(0) scale(1)' },
  ], { duration: 760, delay: 420, easing: SMOOTH });
  run(parts.ribbon, [
    { opacity: 0, transform: 'rotate(-150deg) scale(.7)' },
    { opacity: 1, transform: 'rotate(8deg) scale(1.02)', offset: .75 },
    { opacity: 1, transform: 'rotate(0) scale(1)' },
  ], { duration: 820, delay: 520, easing: SMOOTH });
  [parts.gloss, parts.sheen, ...svg.querySelectorAll('.tuft .sheen')].forEach((el) =>
    run(el, [{ opacity: 0 }, { opacity: 1 }], { duration: 500, delay: 1050, easing: 'ease-out' }));
  parts.eyes.forEach((e) => run(e, [
    { transform: 'scaleY(0)' }, { transform: 'scaleY(1.15)', offset: .6 }, { transform: 'scaleY(1)' },
  ], { duration: 360, delay: 1020, easing: 'ease-out' }));
  run(parts.mouth, [{ opacity: 0, transform: 'scale(.4)' }, { opacity: 1, transform: 'scale(1)' }], { duration: 420, delay: 1180, easing: SPRING });
  // a happy blink once he is assembled
  parts.eyes.forEach((e) => run(e, [
    { transform: 'scaleY(1)' }, { transform: 'scaleY(.08)', offset: .5 }, { transform: 'scaleY(1)' },
  ], { duration: 220, delay: 1900, easing: 'ease-in-out', fill: 'forwards' }));
  run($('.intro-eddy'), [
    { transform: 'translateY(0)' }, { transform: 'translateY(-6px)' }, { transform: 'translateY(0)' },
  ], { duration: 1600, delay: 1250, easing: 'ease-in-out', iterations: 2 });

  root.querySelectorAll('.intro-word span').forEach((s, i) => run(s, [
    { opacity: 0, transform: 'translateY(34px) rotate(8deg)', filter: 'blur(6px)' },
    { opacity: 1, transform: 'translateY(0) rotate(0)', filter: 'blur(0)' },
  ], { duration: 640, delay: 1000 + i * 85, easing: SMOOTH }));
  run($('.intro-tag'), [
    { opacity: 0, letterSpacing: '.42em', transform: 'translateY(8px)' },
    { opacity: 1, letterSpacing: '.02em', transform: 'translateY(0)' },
  ], { duration: 900, delay: 1480, easing: SMOOTH });
  run($('.intro-line'), [{ transform: 'scaleX(0)' }, { transform: 'scaleX(1)' }], { duration: 700, delay: 1750, easing: SMOOTH });

  // ---- exit: fly into the navbar logo while the blue collapses into it
  let exiting = false;
  function exit() {
    if (exiting) return;
    exiting = true;
    window.removeEventListener('pointerdown', exit, true);
    window.removeEventListener('keydown', exit, true);
    anims.forEach((a) => { if (a.playState !== 'finished') a.finish(); });

    const badge = document.querySelector('.brand .badge');
    const from = $('.intro-eddy').getBoundingClientRect();
    const to = badge ? badge.getBoundingClientRect() : { left: 24, top: 24, width: 48, height: 48 };
    const dx = to.left + to.width / 2 - (from.left + from.width / 2);
    const dy = to.top + to.height / 2 - (from.top + from.height / 2);
    const k = to.width / from.width;
    const cx = to.left + to.width / 2, cy = to.top + to.height / 2;

    run($('.intro-word'), [{ opacity: 1, transform: 'translateY(0)' }, { opacity: 0, transform: 'translateY(-14px)' }], { duration: 320, easing: 'ease-in' });
    run($('.intro-tag'), [{ opacity: 1, transform: 'translateY(0)' }, { opacity: 0, transform: 'translateY(-10px)' }], { duration: 320, delay: 40, easing: 'ease-in' });
    run($('.intro-line'), [{ opacity: 1 }, { opacity: 0 }], { duration: 240, easing: 'ease-in' });
    run($('.intro-rings'), [{ opacity: 1 }, { opacity: 0 }], { duration: 300, easing: 'ease-in' });
    run($('.intro-swirl'), [{ opacity: .85 }, { opacity: 0 }], { duration: 380, easing: 'ease-in' });

    const fly = run($('.intro-eddy'), [
      { transform: 'translate(0, 0) scale(1) rotate(0)' },
      { transform: `translate(${dx * .35}px, ${dy * .35 - 30}px) scale(${(1 + k) / 2}) rotate(-12deg)`, offset: .45 },
      { transform: `translate(${dx}px, ${dy}px) scale(${k}) rotate(0)` },
    ], { duration: 900, delay: 120, easing: OUT });
    run($('.intro-bg'), [
      { clipPath: 'circle(150% at 50% 50%)' },
      { clipPath: `circle(0px at ${cx}px ${cy}px)` },
    ], { duration: 950, delay: 160, easing: OUT });

    setTimeout(() => { document.documentElement.classList.remove('intro-on'); revealNow(); }, 420);
    fly.finished.then(() => {
      document.documentElement.classList.remove('intro-badge');
      const fade = root.animate([{ opacity: 1 }, { opacity: 0 }], { duration: 220, fill: 'forwards' });
      fade.finished.then(() => {
        root.remove();
        doneNow();
      });
    });
  }
  window.addEventListener('pointerdown', exit, true);
  window.addEventListener('keydown', exit, true);
  setTimeout(exit, 3100);

  return { reveal, done, played: true };
}
