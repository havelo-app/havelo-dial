// The install page from start to finish, with a pretend USB port. Installing goes to a virtual ESP32-S3
// (tools/chip/install.sh runs this and checks what arrived), and Wi-Fi to a pretend dial.
//   node tests/install_test.mjs fresh|update|wifi [1.28|2.1] [folder for pictures]
// It needs Chrome, playwright-core, and the page on http://127.0.0.1:8300.
import net from 'node:net';
import { chromium } from 'playwright-core';
const [, , mode = 'fresh', size = '1.28', shots] = process.argv;
const b = await chromium.launch({channel:'chrome'}), p = await (await b.newContext({viewport:{width:1280,height:800}})).newPage();
p.on('console', m => /error|warning/.test(m.type()) && console.log('  page:', m.text().slice(0,300))); p.on('pageerror', e => console.log('  page error:', e.message));
let chip; const toPage = (d) => p.evaluate((t) => window.fromChip?.(t), d.toString('base64')).catch(()=>{});
await p.exposeFunction('toChip', (t) => { if (!chip) { chip = net.connect(+(process.env.CHIP || 5555),'127.0.0.1'); chip.on('data', toPage); chip.on('error', e=>console.log('chip',e.message)); } chip.write(Buffer.from(t,'base64')); });
await p.addInitScript(([mode, size]) => {
  const say = (type, data) => { const a = [...new TextEncoder().encode('IMPROV'), 1, type, data.length, ...data]; return new Uint8Array([10, ...a, a.reduce((x, y) => x + y, 0) & 255, 10]); };
  const words = (cmd, list) => { const d = list.flatMap((s) => { const e = [...new TextEncoder().encode(s)]; return [e.length, ...e]; }); return say(4, [cmd, d.length, ...d]); };
  let installed = mode !== 'fresh', tries = 0, searches = 0, out, opens = 0;
  window.log = []; window.restarted = false; let sent = 0; const lines = { dtr: false, rts: false };
  const improv = (bytes) => {
    const at = bytes.findIndex((v, i) => v === 73 && bytes[i + 1] === 77 && bytes[i + 5] === 86); if (at < 0) return;
    const cmd = bytes[at + 9], body = Uint8Array.from(bytes.slice(at + 11));
    const send = (x, ms = 20) => setTimeout(() => { try { out.enqueue(x); } catch {} }, ms);
    if (cmd === 2) send(say(1, [2]));
    if (cmd === 3) send(words(3, [size === '2.1' ? 'havelo.dial-large' : 'havelo.dial', mode === 'update' ? '0.0.9' : '0.1.0', 'ESP32-S3', 'havelo-dial-4f2a1c']));
    if (cmd === 4 && searches++ < 3) send(words(4, []));  // its first scan isn't done yet
    else if (cmd === 4) { send(words(4, ['Guests', '-70', 'YES'])); send(words(4, ['Home', '-45', 'YES']), 60); send(words(4, ['Open one', '-80', 'NO']), 90); send(words(4, []), 120); }
    if (cmd === 1) {
      const n = body[0], name = new TextDecoder().decode(body.slice(1, 1 + n)), pass = new TextDecoder().decode(body.slice(2 + n, 2 + n + body[1 + n]));
      window.log.push(`wifi ${name} / ${pass}`); send(say(1, [3]));
      if (tries++ === 0) { send(say(2, [3]), 300); send(say(1, [2]), 320); } else { send(say(1, [4]), 300); send(words(1, ['http://192.168.1.50']), 340); }
    }
  };
  const port = {
    readable: null, writable: null, connected: true, getInfo: () => ({ usbVendorId: 0x303a, usbProductId: 0x1001 }),
    async open(o) { if (this.readable) throw new DOMException('already open', 'InvalidStateError'); opens++; window.log.push('open ' + o.baudRate);
      const flashing = !!window.installing;
      this.readable = new ReadableStream({ start: (c) => { out = c; } }); 
      window.fromChip = (t) => { if (flashing) try { out.enqueue(Uint8Array.from(atob(t), (c) => c.charCodeAt(0))); } catch {} };
      this.writable = new WritableStream({ write: async (d) => { if (flashing) { sent += d.length; let t = ''; for (const c of d) t += String.fromCharCode(c); await window.toChip(btoa(t)); } else if (installed) improv([...d]); } }); },
    async close() { if (this.readable?.locked || this.writable?.locked) throw new TypeError('locked'); this.readable = this.writable = null; window.log.push('close'); },
    async setSignals(s) {  // like the chip: RTS on and then off, with DTR off, restarts it
      if ('dataTerminalReady' in s) lines.dtr = s.dataTerminalReady;
      if ('requestToSend' in s) { if (lines.rts && !s.requestToSend && !lines.dtr && sent > 500000) window.restarted = installed = true; lines.rts = s.requestToSend; }
    }, async getSignals() { return {}; }, addEventListener() {}, removeEventListener() {}, async forget() {},
  };
  Object.defineProperty(navigator, 'serial', { value: { requestPort: async (o) => { window.log.push('ask ' + JSON.stringify(o)); return port; }, getPorts: async () => [port], addEventListener() {}, removeEventListener() {} } });
}, [mode, size]);
const on = (s, ms=20000) => p.waitForSelector(`[data-step=${s}]:not([hidden])`, {timeout: ms}).catch(async () => { throw new Error(`no "${s}", it shows: ` + await p.evaluate(() => document.querySelector('.step:not([hidden])').innerText.slice(0,200))); });
const shot = async (n) => { if (shots) { await p.waitForTimeout(700); await p.screenshot({path: `${shots}/${mode}-${size}-${n}.png`}); } };
const good = (w, x) => { console.log((x ? '  ok    ' : '  FAIL  ') + w); if (!x) process.exitCode = 1; };
try {
  await p.goto('http://127.0.0.1:8300/'); await p.waitForTimeout(800);
  await p.click('[data-go=cable]'); await p.click('#find');
  await on(mode === 'fresh' ? 'replace' : 'update'); good(mode !== 'fresh' ? 'it sees our older software and offers an update' : 'it sees other software and says it will be replaced', true);
  const drawn = () => p.evaluate(() => document.querySelector('#dial').classList.contains('big') ? '2.1' : '1.28');
  if (mode === 'fresh') {
    good('nothing is installed before a size is chosen', await p.isDisabled('#install')); await shot('found');
    await p.check(`[name=size][value="${size}"]`, { force: true }); good('and then it can be', await p.isEnabled('#install'));
  } else {
    await shot('found'); good('it offers the way out if the size is wrong', (await p.innerText('#resize')).includes(size));
  }
  good(`the picture is the ${size}" one`, await drawn() === size);
  if (mode === 'wifi') await p.click('#rewifi');
  else { await p.evaluate(() => { window.installing = true; }); const t = Date.now();
  await p.click(mode === 'update' ? '#update' : '#install'); 
  await p.waitForFunction(() => document.querySelector('[data-step=installing]').hidden, null, {timeout: 200000});
  good('the page restarts the dial', await p.evaluate(() => { window.installing = false; return window.restarted; }));
  await on('wifi', 30000); good(`installed, checked and started in ${((Date.now()-t)/1000).toFixed(0)} s`, true); }
  await p.waitForFunction(() => !document.querySelector('#network').disabled); good('networks, strongest first', await p.evaluate(() => [...document.querySelector('#network').options].map((o) => o.text).join()) === 'Home,Guests,Open one,Other');
  await p.fill('#password', 'wrong one'); await p.click('#join'); await on('joining'); await on('wifi'); good('a wrong password is explained', await p.isVisible('#wifi-trouble')); await shot('wrong');
  await p.fill('#password', 'right pass 1'); await p.click('#join'); await on('add'); good('the address for Home Assistant', await p.inputValue('#address') === 'havelo-dial-4f2a1c.local');
  const log = await p.evaluate(() => window.log); good('Wi-Fi details arrive as typed', log.filter((l) => l.startsWith('wifi')).join() === 'wifi Home / wrong one,wifi Home / right pass 1'); console.log('  ', log.join(' | '));
} catch (e) { good(e.message, false); await shot('failed'); }
chip?.destroy(); await b.close();
