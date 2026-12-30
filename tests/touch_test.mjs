// Fingers and the mouse on the dials of the install page.
//   node tests/touch_test.mjs [address]
// It needs Chrome, playwright-core, and the page on http://127.0.0.1:8300.
import { chromium } from 'playwright-core';
const address = process.argv[2] ?? 'http://127.0.0.1:8300', b = await chromium.launch({ channel: 'chrome' });
const good = (what, yes, detail) => { console.log((yes ? '  ok    ' : '  FAIL  ') + what + (yes ? '' : `   ${JSON.stringify(detail)}`)); if (!yes) process.exitCode = 1; };
// Every dial counts what it is told, and says where its ring is.
const watch = () => { const make = WebAssembly.instantiate; window.codes = []; WebAssembly.instantiate = async (...a) => { const r = await make(...a), exports = { ...(r.exports ?? r.instance.exports) }, told = []; for (const n of ['knobDown', 'touchUp', 'turn']) { const f = exports[n]; exports[n] = (...x) => { told.push(n); return f(...x); }; } window.codes.push({ exports, told }); return { exports }; }; };
async function phone(run) {
  const c = await b.newContext({ viewport: { width: 390, height: 844 }, deviceScaleFactor: 2, hasTouch: true, isMobile: true }), p = await c.newPage(), cdp = await c.newCDPSession(p);
  await p.addInitScript(watch); await p.goto(`${address}/?preview`); await p.waitForFunction(() => window.codes?.length === 7); await p.waitForTimeout(1300);
  const touch = (type, x, y) => cdp.send('Input.dispatchTouchEvent', { type, touchPoints: type === 'touchEnd' ? [] : [{ x, y }] });
  const dial = async (n) => {
    const e = p.locator('.dial').nth(n); await e.evaluate((d) => scrollTo(0, d.getBoundingClientRect().top + scrollY - 260)); await p.waitForTimeout(500);
    const box = await e.boundingBox(), r = box.width / 2, spot = ([x, y]) => [box.x + r + x * r, box.y + r + y * r], round = (l, a) => [Math.cos(a * Math.PI / 180) * l, Math.sin(a * Math.PI / 180) * l];
    const drag = async (path) => { const from = await p.evaluate(() => scrollY); await touch('touchStart', ...spot(path(0))); for (let i = 1; i <= 20; i++) { await touch('touchMove', ...spot(path(i / 20))); await p.waitForTimeout(16); } await touch('touchEnd'); await p.waitForTimeout(500); return Math.abs(await p.evaluate(() => scrollY) - from) > 20; };
    return { round, drag, ring: () => p.evaluate((i) => codes[i].exports.ring(), n), told: () => p.evaluate((i) => codes[i].told.join(' '), n), line: (a, z) => drag((t) => [a[0] + (z[0] - a[0]) * t, a[1] + (z[1] - a[1]) * t]), around: (l, a, z) => drag((t) => round(l, a + (z - a) * t)),
      tap: async (at) => { await touch('touchStart', ...spot(at)); await p.waitForTimeout(60); await touch('touchEnd'); await p.waitForTimeout(600); } };
  };
  await run(dial, p); await c.close();
}
const near = (a, z, by = .02) => Math.abs(a - z) < by, at = (share) => -225 + 270 * share;
await Promise.all([
  phone(async (dial) => {
    const d = await dial(0); let moved = await d.around(.6, at(.7), at(.3)); good('the ring stays under the finger', near(await d.ring(), .3) && !moved, [await d.ring(), moved]);
    moved = await d.around(.92, at(.3), at(.85)); good('also on the metal edge', near(await d.ring(), .85) && !moved, [await d.ring(), moved]);
    await d.around(.6, at(.85), at(1.1)); const full = await d.ring(); await d.around(.6, at(.9), at(.8)); good('it stops at 100% and comes back', full === 1 && near(await d.ring(), .9), [full, await d.ring()]);
    good('and none of that was a press', !(await d.told()).includes('knobDown'), await d.told());
  }),
  phone(async (dial) => {
    const d = await dial(0); let moved = await d.line([0, .25], [0, -.7]); good('up through the middle scrolls the page', moved && near(await d.ring(), .7), [moved, await d.ring()]);
    const e = await dial(0); moved = await e.line([0, .92], [0, .1]); good('from the metal edge as well, without a press', moved && near(await e.ring(), .7) && !(await e.told()).includes('knobDown'), [moved, await e.ring(), await e.told()]);
    const f = await dial(0); await f.line([.62, .05], [-.3, 0]); good('across the ring is a swipe to the next device', !near(await f.ring(), .7), await f.ring());
  }),
  phone(async (dial) => {
    const d = await dial(0); await d.tap([0, 0]); const off = await d.ring(); await d.tap([0, 0]); good('a tap turns it off and on', off === 0 && near(await d.ring(), .7), [off, await d.ring()]);
    await d.tap([.92, 0]); const pressed = await d.ring(); await d.tap([.92, 0]); good('so does the metal edge', pressed === 0 && near(await d.ring(), .7), [pressed, await d.ring()]);
    await d.tap([0, .46]); await d.around(.6, -90, -40); const warm = await d.ring(); good('a tap on an icon opens warmth, and the ring sets it', warm >= 0 && !near(warm, .7), warm);
    await d.tap([0, -.4]); const list = await d.ring(), moved = await d.line([0, .2], [0, -.3]); good('a list moves instead of the page', list === -1 && !moved, [list, moved]);
  }),
  phone(async (dial) => {
    for (const [n, name] of [[1, 'light'], [2, 'shades'], [3, 'thermostat'], [4, 'speaker'], [5, 'fan']]) {
      const d = await dial(n), was = await d.ring(); let moved = await d.line(d.round(.6, 0), [.6, -.7]); good(`small ${name}: up along the ring scrolls the page and changes nothing`, moved && near(await d.ring(), was, .001) && !(await d.told()).includes('knobDown'), [moved, was, await d.ring()]);
      const e = await dial(n); moved = await e.around(.6, -90, -30); good(`small ${name}: a drag that starts sideways turns it`, !moved && (await e.ring()) > was + .1, [moved, was, await e.ring()]);
    }
  }),
  (async () => {
    const p = await (await b.newContext({ viewport: { width: 1280, height: 820 } })).newPage(); await p.addInitScript(watch); await p.goto(`${address}/?preview`); await p.waitForFunction(() => window.codes?.length === 7); await p.waitForTimeout(1300);
    const box = await p.locator('#dial').boundingBox(), r = box.width / 2, spot = (l, a) => [box.x + r + Math.cos(a * Math.PI / 180) * l * r, box.y + r + Math.sin(a * Math.PI / 180) * l * r], ring = () => p.evaluate(() => codes[0].exports.ring());
    await p.mouse.move(...spot(.6, at(.7))); await p.mouse.down(); for (let i = 1; i <= 20; i++) await p.mouse.move(...spot(.6, at(.7 - .02 * i))); await p.mouse.up(); await p.waitForTimeout(300); good('mouse: the ring stays under it', near(await ring(), .3), await ring());
    await p.focus('#dial'); await p.keyboard.press('ArrowRight'); good('keys: one step', near(await ring(), .31, .011), await ring());
  })(),
]).catch((e) => good(e.message.split('\n')[0], false));
await b.close();
