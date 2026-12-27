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
    style.setProperty('--glow', `#${this.code.glowColor().toString(16).padStart(6, '0')}`);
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
    const picture = 0.68, grips = 0.8;  // the picture's edge, and where fingers turn the knob instead: the ring alone is too thin for them
    const on = (at) => Math.min(Math.max((at / picture + 1) * 120, 0), 239);
    let grip = null;
    const place = (e) => {
      const box = element.getBoundingClientRect();
      const x = ((e.clientX - box.left) / box.width) * 2 - 1, y = ((e.clientY - box.top) / box.height) * 2 - 1;
      return { away: Math.hypot(x, y), angle: (Math.atan2(y, x) * 180) / Math.PI, x: on(x), y: on(y) };
    };
    element.addEventListener('pointerdown', (e) => {
      const at = place(e);
      if (e.button || at.away > 1.04) return;
      element.setPointerCapture(e.pointerId);
      grip = at.away < grips ? { glass: true } : { angle: at.angle, left: 0, turned: false };
      if (grip.glass) code.touchDown(at.x, at.y);
    });
    element.addEventListener('pointermove', (e) => {
      if (!grip) return;
      const at = place(e);
      if (grip.glass) return code.touchMove(at.x, at.y);
      grip.left += ((at.angle - grip.angle + 540) % 360) - 180;
      grip.angle = at.angle;
      const clicks = Math.trunc(grip.left / 15);
      if (clicks) { grip.left -= clicks * 15; grip.turned = true; code.turn(clicks); }
    });
    const release = () => {
      if (grip?.glass) code.touchUp();
      else if (grip && !grip.turned) { code.knobDown(); code.knobUp(); }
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
