// Eddy as a vector character: round body, cyan swirl, navy face. No arms or hands.
// Expressions and motion are driven by a state class on the root:
//   s-idle, s-think, s-process, s-explain, s-alert, s-success
let uid = 0;

export function eddySvg(extraClass = '') {
  const id = `eddy${uid++}`;
  return `
<svg class="eddy s-idle ${extraClass}" viewBox="0 0 100 100" aria-hidden="true">
  <defs>
    <radialGradient id="${id}-body" cx="40%" cy="35%" r="70%">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset=".75" stop-color="#F3FAFE"/>
      <stop offset="1" stop-color="#DDF0FA"/>
    </radialGradient>
    <linearGradient id="${id}-swirl" x1="0" y1="0" x2="1" y2="1">
      <stop offset="0" stop-color="#5CD6F5"/>
      <stop offset="1" stop-color="#0E8FD0"/>
    </linearGradient>
  </defs>
  <ellipse class="shadow" cx="48" cy="95" rx="22" ry="3.2"/>
  <g class="whole">
    <g class="tuft"><path fill="url(#${id}-swirl)" d="M34 30 C34 14 52 4 68 10 C74 12 78 17 78 22 C72 16 62 15 56 20 C51 24 52 30 46 33 C41 35 35 34 34 30 Z"/></g>
    <circle cx="48" cy="58" r="34" fill="url(#${id}-body)"/>
    <path class="ribbon" fill="url(#${id}-swirl)" d="M70 32 C86 42 89 66 76 80 C66 91 49 95 34 89 C29 87 27 83 31 82 C46 84 62 79 70 67 C77 56 77 44 70 32 Z"/>
    <g class="face">
      <g class="eyes">
        <ellipse class="eye" cx="38" cy="55" rx="3.6" ry="5.4"/>
        <ellipse class="eye" cx="57" cy="55" rx="3.6" ry="5.4"/>
      </g>
      <g class="happy-eyes">
        <path d="M34 56 Q38 51 42 56"/>
        <path d="M53 56 Q57 51 61 56"/>
      </g>
      <path class="mouth m-smile" d="M43 66 Q47.5 70.5 52 66"/>
      <path class="mouth m-big" d="M42 65 Q47.5 73 53 65 Z"/>
      <path class="mouth m-flat" d="M44 67 L51 67"/>
      <ellipse class="mouth m-o" cx="47.5" cy="67.5" rx="2.6" ry="3.2"/>
    </g>
  </g>
</svg>`;
}

// Mount an avatar into every element with [data-eddy]; returns the created SVGs.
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
