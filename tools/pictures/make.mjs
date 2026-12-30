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
  const [color, strength, lit] = said.split('glow ').at(-1).trim().split(' ').map(Number);
  dials[name] = `<div class="dial" style="--glow:#${color.toString(16).padStart(6, '0')};--glowing:${strength};--lit:${lit}"><i class="light"></i><i class="knob"></i><img src="${name}.png"></div>`;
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
  section { display: grid; grid-template-columns: repeat(3, auto); place-content: center; place-items: center; gap: 64px 56px; width: 1100px; padding: 44px 0; }
  #clock { grid-template-columns: repeat(4, auto); gap: 34px; }
  .dial { width: 296px; }
  #top .dial { width: 240px; }
  #top .big { width: 395px; }  /* to the same scale: 48 and 79 mm */
  #clock .dial { width: 240px; }
</style>${Object.entries(groups).map(([id, names]) => `<section id="${id}">${names.map((name) => name === 'color' ? dials[name].replace('"dial"', '"dial big"') : dials[name]).join('')}</section>`).join('\n')}`);
const browser = await chromium.launch({ channel: 'chrome' });
const page = await browser.newPage({ deviceScaleFactor: 2, viewport: { width: 1400, height: 900 } });
await page.goto(`file://${made}/index.html`);
for (const id of Object.keys(groups)) await page.locator(`#${id}`).screenshot({ path: `${out}/${id}.png`, omitBackground: true });
await browser.close();
console.log(`${Object.keys(groups).length} pictures in docs/images`);
