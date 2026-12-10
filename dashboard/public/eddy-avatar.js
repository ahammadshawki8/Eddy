// Eddy as a vector character, true to the brand art: glossy egg-shaped body, a curling
// wave tuft and a two-tone ribbon swirl, sparkling eyes. No arms or hands.
// State class on the root drives expression, motion and the floating cue marks:
//   s-idle, s-think, s-process, s-explain, s-alert, s-success
let uid = 0;

export function eddySvg(extraClass = '') {
  const id = `eddy${uid++}`;
  return `
<svg class="eddy s-idle ${extraClass}" viewBox="-8 -10 116 116" aria-hidden="true">
  <defs>
    <radialGradient id="${id}-body" cx="38%" cy="32%" r="75%">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset=".62" stop-color="#F4FBFE"/>
      <stop offset="1" stop-color="#CFEAF7"/>
    </radialGradient>
    <linearGradient id="${id}-swirl" x1="0" y1="0" x2="1" y2="1">
      <stop offset="0" stop-color="#7BE3FA"/>
      <stop offset=".45" stop-color="#22BDEB"/>
      <stop offset="1" stop-color="#0A7CC4"/>
    </linearGradient>
    <linearGradient id="${id}-tuft" x1="0" y1="1" x2="1" y2="0">
      <stop offset="0" stop-color="#0E92D2"/>
      <stop offset=".55" stop-color="#2CC6EF"/>
      <stop offset="1" stop-color="#8BE8FB"/>
    </linearGradient>
    <radialGradient id="${id}-gloss" cx="50%" cy="50%" r="50%">
      <stop offset="0" stop-color="#FFFFFF" stop-opacity=".95"/>
      <stop offset="1" stop-color="#FFFFFF" stop-opacity="0"/>
    </radialGradient>
  </defs>

  <ellipse class="shadow" cx="48" cy="97" rx="24" ry="3.4"/>

  <g class="whole">
    <!-- curling wave tuft -->
    <g class="tuft">
      <path fill="url(#${id}-tuft)" d="M25 42 C21 24 34 8 52 7 C66 6 78 12 80 22 C81 28 77 32 73 31 C74 27 72 24 69 25 C64 27 56 28 46 28 C38 28 30 34 27 44 Z"/>
      <path class="sheen" d="M31 32 C31 20 41 12 54 11"/>
    </g>
    <!-- body -->
    <ellipse cx="48" cy="60" rx="33" ry="32" fill="url(#${id}-body)"/>
    <ellipse cx="36" cy="44" rx="10" ry="6" transform="rotate(-28 36 44)" fill="url(#${id}-gloss)"/>
    <!-- ribbon swirl wrapping the right side and the front -->
    <path class="ribbon" fill="url(#${id}-swirl)" d="M71 30 C90 41 93 70 79 85 C67 97 45 99 28 91 C22 88 21 83 26 82 C45 87 63 81 72 69 C80 58 80 43 71 30 Z"/>
    <path class="sheen" d="M76 38 C86 50 86 67 77 78"/>
    <!-- face -->
    <g class="face">
      <ellipse class="blush" cx="31" cy="66" rx="5" ry="2.8"/>
      <ellipse class="blush" cx="63" cy="66" rx="5" ry="2.8"/>
      <g class="eyes">
        <g><ellipse class="eye" cx="38" cy="55" rx="3.9" ry="5.8"/><circle class="glint" cx="39.4" cy="52.6" r="1.3"/></g>
        <g><ellipse class="eye" cx="57" cy="55" rx="3.9" ry="5.8"/><circle class="glint" cx="58.4" cy="52.6" r="1.3"/></g>
      </g>
      <g class="happy-eyes">
        <path d="M33.5 56.5 Q38 50.5 42.5 56.5"/>
        <path d="M52.5 56.5 Q57 50.5 61.5 56.5"/>
      </g>
      <path class="mouth m-smile" d="M43 66.5 Q47.5 71 52 66.5"/>
      <path class="mouth m-big" d="M42 65.5 Q47.5 74 53 65.5 Z"/>
      <path class="mouth m-flat" d="M44.5 67.5 Q47.5 66.5 50.5 67.5"/>
      <ellipse class="mouth m-o" cx="47.5" cy="68" rx="2.7" ry="3.4"/>
    </g>
  </g>

  <!-- floating cue marks (decoration, not body parts) -->
  <g class="cue cue-think"><text x="80" y="14">?</text></g>
  <g class="cue cue-process">
    <circle cx="48" cy="58" r="44" class="orbit-path"/>
    <g class="orbit"><circle cx="48" cy="14" r="2.6"/><circle cx="92" cy="58" r="2"/><circle cx="48" cy="102" r="1.5"/></g>
  </g>
  <g class="cue cue-explain"><path d="M87 50 Q92 58 87 66"/><path d="M93 45 Q100 58 93 71"/></g>
  <g class="cue cue-alert"><path d="M83 4 L79 15"/><path d="M92 12 L84 19"/><path d="M14 8 L19 17"/></g>
  <g class="cue cue-success">
    <path class="spark s1" d="M84 8 L86 13 L91 15 L86 17 L84 22 L82 17 L77 15 L82 13 Z"/>
    <path class="spark s2" d="M95 26 L96.2 29 L99 30 L96.2 31 L95 34 L93.8 31 L91 30 L93.8 29 Z"/>
    <path class="spark s3" d="M10 18 L11.2 21 L14 22 L11.2 23 L10 26 L8.8 23 L6 22 L8.8 21 Z"/>
  </g>
</svg>`;
}

// Mount an avatar into every element with [data-eddy]; returns the created SVGs in document order.
export function mountEddies(root = document) {
  return [...root.querySelectorAll('[data-eddy]')].map((host) => {
    host.innerHTML = eddySvg(host.dataset.eddy || '');
    return host.firstElementChild;
  });
}

export function setEddyState(svg, state) {
  if (!svg) return;
  const cls = `s-${state}`;
  if (svg.classList.contains(cls)) return;
  svg.classList.remove('s-idle', 's-think', 's-process', 's-explain', 's-alert', 's-success');
  svg.classList.add(cls);
}
