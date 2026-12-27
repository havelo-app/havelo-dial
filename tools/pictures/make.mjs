// Makes the pictures in the README: the real screens from the simulator, in the dial of the install page.
//   npm install --no-save playwright-core && node tools/pictures/make.mjs     needs SDL2 and Chrome
import { execFileSync } from 'node:child_process';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { chromium } from 'playwright-core';

const root = new URL('../../', import.meta.url).pathname;
const made = `${root}build/pictures`, out = `${root}docs/images`;
mkdirSync(made, { recursive: true });
mkdirSync(out, { recursive: true });

const sdl = execFileSync('sdl2-config', ['--cflags', '--libs']).toString().trim().split(/\s+/);
const parts = ['canvas', 'view', 'dial', 'weather', 'assets.gen'].map((n) => `core/${n}.cpp`);
execFileSync('c++', ['-std=c++20', '-O2', '-DHAVELO_SHARP=3', `-DHAVELO_FOLDER="${root}"`, '-Icore', '-Isim', 'sim/main.cpp', 'sim/house.cpp', ...parts, ...sdl, '-lz', '-o', `${made}/dial`], { cwd: root, stdio: 'inherit' });

const rooms = (row) => ['hold', 'wait 300', 'turn -30', `turn ${row}`];
const ways = {
  room: (n) => [...rooms(n), 'press', 'wait 300'],
  rooms: (n) => rooms(n),
  timer: () => [...rooms(6), 'press', 'wait 300'],
  swipe: (n) => Array(+n).fill('swipe 1\nwait 300'),
};
const dials = {};
for (const line of readFileSync(`${root}tools/pictures/dials.txt`, 'utf8').split('\n')) {
  const [, name, what] = line.match(/^(\w+)\s+(.+)/) ?? [];
  if (!name) continue;
  const steps = ['wait 300', ...what.split(',').flatMap((step) => {
    const [way, ...rest] = step.trim().split(' ');
    return ways[way] ? ways[way](...rest) : [step.trim()];
  }), 'wait 900', `shot ${name}`, 'glow'];
  writeFileSync(`${made}/${name}.txt`, steps.join('\n') + '\n');
  const said = execFileSync(`${made}/dial`, ['--home', `${root}site/home.json`, '--script', `${made}/${name}.txt`, '--out', made]).toString();
  const [color, strength, lit, turned] = said.split('glow ').at(-1).trim().split(' ').map(Number);
  dials[name] = `<div class="dial" style="--glow:#${color.toString(16).padStart(6, '0')};--glowing:${strength};--lit:${lit};--turned:${turned}deg"><i class="light"></i><i class="knob"></i><img src="${name}.png"></div>`;
}

const groups = {
  top: ['clock', 'color', 'countdown'],
  devices: ['light', 'shade', 'thermostat', 'speaker', 'fan', 'scenes'],
  timer: ['timer', 'countdown', 'done'],
  clock: ['clock', 'night', 'rain', 'snow'],
  looks: ['ring', 'fill', 'shape'],
};
writeFileSync(`${made}/index.html`, `<!doctype html><meta charset="utf-8"><link rel="stylesheet" href="../../site/style.css"><style>
  * { animation: none !important; transition: none !important; }
  body { display: block; background: none; }
  section { display: grid; grid-template-columns: repeat(3, auto); place-content: center; place-items: center; gap: 72px; width: 1100px; padding: 44px 0; }
  #clock { grid-template-columns: repeat(4, auto); gap: 44px; }
  .dial { width: 270px; }
  .dial img { position: absolute; inset: 8%; width: 84%; height: 84%; border-radius: 50%; box-shadow: 0 0 0 2px #050606; }
  #top .dial:nth-child(2) { width: 350px; }
  #clock .dial { width: 220px; }
</style>${Object.entries(groups).map(([id, names]) => `<section id="${id}">${names.map((name) => dials[name]).join('')}</section>`).join('\n')}`);
const browser = await chromium.launch({ channel: 'chrome' });
const page = await browser.newPage({ deviceScaleFactor: 2, viewport: { width: 1400, height: 900 } });
await page.goto(`file://${made}/index.html`);
for (const id of Object.keys(groups)) await page.locator(`#${id}`).screenshot({ path: `${out}/${id}.png`, omitBackground: true });
await browser.close();
console.log(`${Object.keys(groups).length} pictures in docs/images`);
