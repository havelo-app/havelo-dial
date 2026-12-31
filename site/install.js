// Puts the firmware on a dial over USB and gives it Wi-Fi. PretendDial does the same steps without a dial.
const OURS = { 'havelo.dial': '1.28', 'havelo.dial-large': '2.1' }, ESPRESSIF = 0x303a;
const FOLDERS = { 1.28: new URL('firmware/', import.meta.url), 2.1: new URL('firmware/2.1/', import.meta.url) };
const nap = (ms) => new Promise((done) => setTimeout(done, ms));
const silent = { log() {}, error() {}, debug() {} };

// What went wrong, for the page to put into words.
export class Problem extends Error {
  constructor(kind, cause) { super(kind); this.kind = kind; this.cause = cause; }
}

const INSTALL_MODE = 0x6000812c;  // the ESP32-S3 register whose first bit keeps it in install mode; esptool-js doesn't know it

// Leaves install mode and starts the firmware, the way Espressif's own tool does.
// esptool-js 0.7.1 only ever turns RTS off, and it's turning it on that restarts the chip.
export async function restart(loader, line) {
  try {
    await loader.writeReg(INSTALL_MODE, 0, 1);
  } catch (e) { console.warn('install mode', e); }  // the firmware is written and checked, so restart anyway
  try {
    await line.setDTR(false);
    await line.setRTS(true);
    await nap(200);
    await line.setRTS(false);
  } catch { /* it leaves USB while it restarts */ }
}

export class UsbDial {
  static works = 'serial' in navigator;

  async pick(everything) {
    try {
      this.port = await navigator.serial.requestPort(everything ? {} : { filters: [{ usbVendorId: ESPRESSIF }] });
    } catch (e) {
      throw new Problem(e.name === 'NotFoundError' ? 'nothing picked' : 'no usb', e);
    }
  }

  // What is on it now, if it's ours: { version }
  async look() {
    try { await this.#talk(2500); } catch (e) { if (e instanceof Problem) throw e; return null; }
    const { firmware, version } = this.improv.info;
    return OURS[firmware] ? { version, size: OURS[firmware] } : null;
  }

  // Both sizes always have the same version.
  async newest() {
    try { return (await (await fetch(new URL('firmware.json', FOLDERS['1.28']), { cache: 'no-cache' })).json()).version; } catch (e) { throw new Problem('no download', e); }
  }
  async #download(size) {
    const folder = FOLDERS[size];
    try {
      this.release = await (await fetch(new URL('firmware.json', folder), { cache: 'no-cache' })).json();
      const answer = await fetch(new URL(this.release.file, folder));
      if (!answer.ok) throw new Error(answer.status);
      this.image = new Uint8Array(await answer.arrayBuffer());
      const sum = new Uint8Array(await crypto.subtle.digest('SHA-256', this.image));
      if ([...sum].map((b) => b.toString(16).padStart(2, '0')).join('') !== this.release.sha256) throw new Error('wrong checksum');
    } catch (e) { throw new Problem('no download', e); }
  }

  // An update keeps Wi-Fi and settings. Otherwise their place is wiped, since other software may have used it.
  async install(size, update, report) {
    await this.#download(size);
    const { ESPLoader, Transport } = await import('./vendor/esptool.js');
    await this.#hangUp();
    const { settings, md5 } = this.release;
    const files = [{ data: this.image, address: 0, md5, share: 1 }];
    if (!update) files.unshift({ data: new Uint8Array(settings.size).fill(0xff), address: settings.address, md5: settings.md5 });
    const line = new Transport(this.port);
    let started = false;
    try {
      const loader = new ESPLoader({ transport: line, baudrate: 115200, terminal: { clean() {}, write() {}, writeLine() {} } });
      await loader.detectChip();
      if (loader.chip.CHIP_NAME !== 'ESP32-S3') throw new Problem('other device');
      loader.chip.getChipRevision = undefined;  // esptool-js 0.7.1 asks this chip the way only the first ESP32 answers
      await loader.chip.postConnect(loader);
      await loader.runStub();
      if ((await loader.detectFlashSize()) !== '16MB') throw new Problem('other device');
      started = true;
      await loader.writeFlash({
        fileArray: files, flashMode: 'keep', flashFreq: 'keep', flashSize: 'keep', eraseAll: false, compress: true,
        reportProgress: (file, sent, all) => report(files[file].share ? (sent / all) * 100 : 0),
        calculateMD5Hash: (data) => files.find((f) => f.data.length === data.length).md5,
      });
      await restart(loader, line);
    } catch (e) {
      if (e instanceof Problem) throw e;
      throw new Problem(started ? 'stopped' : /open|lock/i.test(e.message) ? 'busy' : 'no answer', e);
    } finally {
      await line.disconnect().catch(() => {});
    }
  }

  // The dial leaves USB and comes back while it starts.
  async start() {
    const { usbVendorId, usbProductId } = this.port.getInfo();
    for (const end = Date.now() + 30000; Date.now() < end; await nap(500)) {
      const same = (await navigator.serial.getPorts()).filter((p) => p.getInfo().usbVendorId === usbVendorId && p.getInfo().usbProductId === usbProductId);
      if (!same.length) continue;
      if (!same.includes(this.port)) this.port = same.at(-1);
      try { await this.#talk(4000); return; } catch { /* still starting */ }
    }
    throw new Problem('no start');
  }

  get online() { return this.improv?.state === 4; }
  get name() { return this.improv?.info?.name ?? ''; }

  // The dial answers with its last scan, which is empty until the first one after a start is done.
  async networks() {
    for (const end = Date.now() + 20000; Date.now() < end; await nap(1000)) {
      try {
        const found = (await this.improv.scan(20000)).filter((n) => n.name);
        if (found.length) return found.sort((a, b) => b.rssi - a.rssi);
      } catch { break; }
    }
    return [];
  }
  async join(name, password) {
    try { await this.improv.provision(name, password, 45000); } catch (e) { throw new Problem('no wifi', e); }
  }
  leave() { return this.#hangUp(); }

  async #talk(limit) {
    const { ImprovSerial } = await import('./vendor/improv/serial.js');
    await this.#hangUp();
    try { await this.port.open({ baudRate: 115200, bufferSize: 8192 }); } catch (e) { throw new Problem('busy', e); }
    const improv = new ImprovSerial(this.port, silent);
    try { await improv.initialize(limit); } catch (e) { await this.port.close().catch(() => {}); throw e; }
    this.improv = improv;
  }
  async #hangUp() {
    if (this.improv) await Promise.race([this.improv.close().catch(() => {}), nap(1500)]);
    this.improv = null;
    if (this.port?.readable) await this.port.close().catch(() => {});
  }
}

export class PretendDial {
  online = false;
  name = 'havelo-dial-4f2a1c';
  async pick() { await nap(300); }
  async look() { await nap(1100); return null; }
  async newest() { return '0.1.10'; }
  async install(size, update, report) { for (let i = 0; i <= 100; i++) { report(i); await nap(i < 8 ? 90 : 55); } }
  async start() { await nap(1800); }
  async networks() {
    await nap(1200);
    return [{ name: 'Home', rssi: -48, secured: true }, { name: 'Home guests', rssi: -52, secured: true }, { name: 'Bakery upstairs', rssi: -78, secured: false }];
  }
  async join() { await nap(2600); }
  async leave() {}
}
