// A working dial on the page: the code that runs on the real one, in a pretend home.
const ready = Promise.all([
  fetch(new URL('dial.wasm', import.meta.url)).then((r) => r.arrayBuffer()).then((b) => WebAssembly.compile(b)),
  fetch(new URL('home.json', import.meta.url)).then((r) => r.text()),
]);
const words = new TextEncoder();
const quiet = matchMedia('(prefers-reduced-motion: reduce)');

export class Dial {
  static async in(element) {
    const [module, home] = await ready;
    const system = new Proxy({}, { get: () => () => 0, has: () => true });
    const { exports } = await WebAssembly.instantiate(module, { wasi_snapshot_preview1: system });
    exports._initialize();
    return new Dial(element, exports, home);
  }

  constructor(element, code, home) {
    this.element = element;
    this.code = code;
    this.canvas = element.querySelector('canvas').getContext('2d', { alpha: false });
    this.now = 1000;
    this.#words(home);
    code.start();
  }

  #words(text) {
    const bytes = words.encode(text);
    const at = this.code.room(bytes.length);  // first, since this can move the memory
    new Uint8Array(this.code.memory.buffer, at, bytes.length).set(bytes);
  }

  // Shows a message, a percentage or, with neither, the home.
  message(text) { this.#words(text); this.code.message(); }
  progress(title, percent) { this.#words(title); this.code.progress(percent); }
  home() { this.code.connected(); }

  step(ms) {
    const time = new Date();
    this.now += ms;
    if (this.code.frame(this.now, time.getHours(), time.getMinutes())) this.fresh = true;
  }
  show() {
    if (this.fresh) {
      const { width } = this.canvas.canvas;
      const at = this.code.pixels();
      const pixels = new Uint8ClampedArray(this.code.memory.buffer, at, width * width * 4);
      this.canvas.putImageData(new ImageData(pixels, width), 0, 0);
      this.fresh = false;
    }
    const style = this.element.style;
    for (let i = 0; i < 5; i++) style.setProperty(`--glow-${i}`, `#${this.code.glowColor(i).toString(16).padStart(6, '0')}`);
    style.setProperty('--glowing', this.code.glowStrength().toFixed(2));
    style.setProperty('--lit', this.code.glowLit().toFixed(2));
  }
  settle() { for (let i = 0; i < 90; i++) this.step(16); this.show(); }

  // Keeps drawing while it's on screen.
  run() {
    if (this.running) return;
    this.running = true;
    let seen = false, last = 0;
    const frame = (at) => {
      if (!seen) return;
      const passed = Math.min(at - last, 100);
      last = at;
      if (quiet.matches) for (let i = 0; i < 12; i++) this.step(16);  // the end of an animation, not the way there
      else this.step(passed);
      this.show();
      requestAnimationFrame(frame);
    };
    new IntersectionObserver(([entry]) => {
      if (entry.isIntersecting === seen) return;
      seen = entry.isIntersecting;
      if (seen) { last = performance.now(); requestAnimationFrame(frame); }
    }).observe(this.element);
  }

  // Passes the mouse, fingers and keys on.
  listen() {
    const { element, code } = this;
    const picture = 0.68, metal = 0.8, ring = 0.5, sweep = 270;  // from the middle of the dial (0) to its edge (1), and how far the ring goes around
    const on = (at) => Math.min(Math.max((at / picture + 1) * 120, 0), 239);
    let grip = null;
    const place = (e) => {
      const box = element.getBoundingClientRect();
      const across = ((e.clientX - box.left) / box.width) * 2 - 1, down = ((e.clientY - box.top) / box.height) * 2 - 1;
      return { across, down, away: Math.hypot(across, down), angle: (Math.atan2(down, across) * 180) / Math.PI, x: on(across), y: on(down), small: box.width < 240 };
    };
    // A drag along the ring turns it, and one across the glass is a swipe.
    const decide = (at) => {
      const { from, touch } = grip, across = at.across - from.across, down = at.down - from.down;
      const along = Math.abs(from.across * down - from.down * across), inward = Math.abs(from.across * across + from.down * down);
      const upright = Math.abs(down) > Math.abs(across);
      if (touch && upright && (from.small || along < inward)) grip.does = 'scroll';  // the page
      else grip.does = from.away >= metal || along > inward ? 'turn' : 'swipe';
      if (grip.does !== 'swipe') forget();
      if (grip.does === 'turn') { grip.angle = grip.from.angle; grip.left = 0; grip.to = code.ring(); }
    };
    const forget = () => { if (grip.glass) code.touchMove(grip.from.x, grip.from.y + 10); };  // no longer a tap or a swipe
    element.addEventListener('pointerdown', (e) => {
      const at = place(e);
      if (e.button || grip || at.away > 1.04) return;
      element.setPointerCapture(e.pointerId);
      const touch = e.pointerType === 'touch', follows = code.ring() >= 0;
      grip = { id: e.pointerId, from: at, touch, glass: at.away < metal, does: null };
      if (grip.glass) code.touchDown(at.x, at.y);
      if (grip.glass && (at.away < ring || !follows)) grip.does = 'swipe';
    });
    element.addEventListener('pointermove', (e) => {
      if (grip?.id !== e.pointerId) return;
      const at = place(e);
      if (!grip.does && Math.hypot(at.across - grip.from.across, at.down - grip.from.down) > 0.05) decide(at);
      if (grip.does === 'swipe') code.touchMove(at.x, at.y);
      if (grip.does !== 'turn') return;
      const by = ((at.angle - grip.angle + 540) % 360) - 180;
      grip.angle = at.angle;
      if (grip.to >= 0) { grip.to = Math.min(Math.max(grip.to + by / sweep, 0), 1); code.turnTo(grip.to); return; }
      grip.left += by;
      const clicks = Math.trunc(grip.left / 15);
      if (clicks) { grip.left -= clicks * 15; code.turn(clicks); }
    });
    // Phones scroll the page with the same finger, unless the first move says it's for the dial.
    element.addEventListener('touchmove', (e) => {
      if (!grip || !e.cancelable) return;
      if (!grip.does) decide(place(e.changedTouches[0]));
      if (grip.does === 'turn' || (grip.does === 'swipe' && code.ring() < 0)) e.preventDefault();
    }, { passive: false });
    const release = (e) => {
      if (grip?.id !== e.pointerId) return;
      if (e.type === 'pointercancel') forget();
      if (grip.glass) code.touchUp();
      else if (!grip.does && e.type === 'pointerup') { code.knobDown(); code.knobUp(); }
      grip = null;
    };
    element.addEventListener('pointerup', release);
    element.addEventListener('pointercancel', release);
    const turns = { ArrowRight: 1, ArrowUp: 1, ArrowLeft: -1, ArrowDown: -1 };
    element.addEventListener('keydown', (e) => {
      if (turns[e.key]) code.turn(turns[e.key]);
      else if ((e.key === ' ' || e.key === 'Enter')) { if (!e.repeat) code.knobDown(); }
      else return;
      e.preventDefault();
    });
    element.addEventListener('keyup', (e) => { if (e.key === ' ' || e.key === 'Enter') code.knobUp(); });
  }
}
