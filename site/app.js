import { Dial } from './dial.js';
import { PretendDial, Problem, UsbDial } from './install.js';

const $ = (id) => document.getElementById(id);
const setup = $('setup');
const preview = document.documentElement.hasAttribute('data-preview') || new URLSearchParams(location.search).has('preview');
let device, update = false, dial;

// ---- shapes: a circle whose edge ripples

for (const svg of document.querySelectorAll('.shape')) {
  const { lobes, depth, turn = 0 } = svg.dataset, points = [];
  const base = 100 / (1 + +depth) - 1;
  for (let i = 0; i < 360; i++) {
    const a = (i * Math.PI) / 180, r = base * (1 + depth * Math.cos(lobes * a));
    points.push(`${(100 + r * Math.cos(a + +turn)).toFixed(1)} ${(100 + r * Math.sin(a + +turn)).toFixed(1)}`);
  }
  svg.firstElementChild.setAttribute('d', `M${points.join('L')}Z`);
}

// ---- the steps

// What the dial next to the steps shows, the same words as the real one.
const shows = {
  starting: () => dial.message('Starting'),
  wifi: () => dial.message('Set up Wi-Fi\nJoin “Havelo dial”'),
  joining: () => dial.message('Connecting\nto Wi-Fi'),
  add: () => dial.message('Add this dial\nin Home Assistant'),
  installing: () => dial.progress('Installing', 0),
};

function go(step) {
  for (const s of setup.querySelectorAll('.step')) s.hidden = s.dataset.step !== step;
  $('demo').hidden = step !== 'home';
  $('looks').style.visibility = step === 'home' ? '' : 'hidden';
  if (dial) (shows[step] ?? (() => dial.home()))();
  if (step !== 'home') {
    const title = setup.querySelector('.step:not([hidden]) h1');
    title.tabIndex = -1;
    title.focus({ preventScroll: true });
    if (setup.getBoundingClientRect().top < 0) scrollTo({ top: 0 });
  }
}

const problems = {
  'no usb': ['USB access is blocked', 'Allow it in your browser’s settings for this page.'],
  busy: ['The dial is in use', 'Close other tabs or programs that are connected to it.'],
  'other device': ['Unsupported device', 'This firmware only runs on the Elecrow CrowPanel 1.28″. Nothing was changed.'],
  'no answer': ['The dial isn’t responding', 'Hold BOOT, press RESET, then let go of BOOT. Nothing was changed.'],
  'no download': ['Download failed', 'Check your internet connection. Nothing was changed.'],
  stopped: ['Install failed', 'The dial won’t start until the install finishes. Check the cable.'],
  'no start': ['Press RESET on the dial', 'The firmware is installed, but the dial didn’t restart.'],
};

function fail(problem, retry) {
  if (!(problem instanceof Problem)) { console.error(problem); problem = new Problem('stopped', problem); }
  if (problem.cause) console.warn(problem.kind, problem.cause);
  [$('stopped-title').textContent, $('stopped-text').textContent] = problems[problem.kind];
  $('again').onclick = retry;
  go('stopped');
}

async function begin() {
  if (!preview && !UsbDial.works) return go('browser');
  $('missing').open = false;
  go('cable');
}

async function find(everything) {
  device = preview ? new PretendDial() : new UsbDial();
  try {
    await device.pick(everything);
  } catch (e) {
    if (e.kind !== 'nothing picked') return fail(e, begin);
    $('missing').open = true;
    return;
  }
  try {
    go('looking');
    const [has, release] = await Promise.all([device.look(), device.download()]);
    update = !!has;
    setup.querySelector('.version').textContent = release.version;
    if (has) {
      const same = has.version === release.version;
      $('update-title').textContent = same ? `Version ${release.version} is installed` : `Update to version ${release.version}`;
      $('update').textContent = same ? 'Reinstall' : 'Update';
    }
    go(has ? 'update' : 'replace');
  } catch (e) { fail(e, begin); }
}

async function install() {
  go('installing');
  progress(0);
  try {
    await device.install(update, progress);
  } catch (e) { return fail(e, e.kind === 'stopped' ? install : begin); }
  start();
}

async function start() {
  go('starting');
  try { await device.start(); } catch (e) { return fail(e, start); }
  if (device.online) return add();
  wifi();
}

async function wifi(trouble) {
  $('wifi-trouble').textContent = trouble ?? '';
  $('wifi-trouble').hidden = !trouble;
  go('wifi');
  if (trouble) return $('password').focus();
  const list = $('network');
  list.replaceChildren(new Option('Searching…', ''));
  list.disabled = $('join').disabled = true;
  const found = await device.networks();
  list.replaceChildren(...found.map((n) => Object.assign(new Option(n.name, n.name), { open: !n.secured })), new Option('Other', ''));
  list.disabled = $('join').disabled = false;
  chosen();
}

function chosen() {
  const picked = $('network').selectedOptions[0];
  $('other-field').hidden = !!picked.value;
  $('password-field').hidden = !!picked.open;
}

async function join(event) {
  event.preventDefault();
  const picked = $('network').selectedOptions[0], name = picked.value || $('other').value.trim();
  if (!name) return $('other').focus();
  $('joining').textContent = name;
  go('joining');
  try {
    await device.join(name, picked.open ? '' : $('password').value);
  } catch (e) {
    console.warn(e.kind, e.cause);
    return wifi(`Couldn’t connect to ${name}. Check the password. Only 2.4 GHz networks work.`);
  }
  $('password').value = '';
  add();
}

function add() {
  $('address').value = `${device.name}.local`;
  device.leave();
  go('add');
}

// ---- the wavy line while it installs

let done = 0;
function progress(percent) {
  done = percent;
  $('wave').setAttribute('aria-valuenow', Math.floor(percent));
  dial?.progress('Installing', percent);
}
function wave(at) {
  requestAnimationFrame(wave);
  const svg = $('wave'), wide = svg.clientWidth;
  if (!wide) return;
  const [rest, line] = svg.children, end = 3 + ((wide - 6) * done) / 100, high = 5 * Math.min(1, done / 8, (100 - done) / 5);
  const still = matchMedia('(prefers-reduced-motion: reduce)').matches ? 0 : at / 160;
  let d = '';
  for (let x = 3; x <= end; x += 2) d += `${d ? 'L' : 'M'}${x} ${(12 + high * Math.sin(x / 6.5 - still)).toFixed(1)}`;
  line.setAttribute('d', d || 'M3 12h.1');
  rest.setAttribute('d', end + 16 < wide ? `M${end + 13} 12H${wide - 3}` : '');
}
requestAnimationFrame(wave);

// ---- buttons

for (const button of document.querySelectorAll('[data-go]')) {
  button.addEventListener('click', () => {
    if (button.dataset.go === 'cable') begin();
    else { device?.leave(); go(button.dataset.go); }
  });
}
$('find').onclick = () => find(false);
$('all').onclick = () => find(true);
$('install').onclick = $('update').onclick = install;
$('rewifi').onclick = () => wifi();
$('network').onchange = chosen;
setup.querySelector('form').onsubmit = join;
$('see').onclick = () => {
  const show = $('password').type === 'password';
  $('password').type = show ? 'text' : 'password';
  $('see').setAttribute('aria-pressed', show);
};
$('copy').onclick = async () => {
  const text = $('copy').querySelector('span');
  try { await navigator.clipboard.writeText(location.href); text.textContent = 'Copied'; } catch { return; }
  setTimeout(() => { text.textContent = 'Copy link'; }, 2000);
};
$('copy-address').onclick = async () => {
  $('address').select();
  try { await navigator.clipboard.writeText($('address').value); } catch { /* it's selected */ }
};
addEventListener('beforeunload', (e) => { if (!preview && !setup.querySelector('[data-step=installing]').hidden) e.preventDefault(); });

// ---- the dials

$('preview').hidden = !preview;
const dials = [];
for (const element of document.querySelectorAll('.dial')) {
  const one = await Dial.in(element);
  one.code.open(+(element.dataset.room ?? 1), +(element.dataset.page ?? 1));
  one.settle();
  one.listen();
  one.run();
  dials.push(one);
  if (element === $('dial')) {
    dial = one;
    shows[setup.querySelector('.step:not([hidden])').dataset.step]?.();
  }
}
const looks = document.querySelectorAll('[data-look]');
for (const button of looks) {
  button.onclick = () => {
    for (const b of looks) b.setAttribute('aria-pressed', b === button);
    for (const one of dials) one.code.look(+button.dataset.look);
  };
}
