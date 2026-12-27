// Looks at the page as a visitor would, in a headless Chrome of its own: node --experimental-websocket test.mjs [SECONDS]
// The pictures land in .work/viewer/shots/. SECONDS: how long the last step watches the memory (20)
import { execFileSync, spawn } from 'node:child_process';
import { mkdirSync, mkdtempSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

const work = fileURLToPath(new URL('../../.work/', import.meta.url)), shots = work + 'viewer/shots/';
const port = 6493, page = `http://127.0.0.1:${port}/`, watch = Number(process.argv[2] ?? 20);
mkdirSync(shots, { recursive: true });
const server = spawn('python3', ['-I', '-m', 'http.server', '-b', '127.0.0.1', '-d', work + 'web-out/viewer', port], { stdio: 'ignore' });
const profile = mkdtempSync(work + 'viewer/chrome-');
const chrome = spawn('google-chrome', ['--headless=new', '--no-first-run', '--window-size=1280,1100', '--remote-debugging-port=0',
  '--enable-precise-memory-info', '--js-flags=--expose-gc', `--user-data-dir=${profile}`, 'about:blank'], { stdio: ['ignore', 'ignore', 'pipe'] });
process.on('exit', () => { chrome.kill(); server.kill(); });
const sleep = ms => new Promise(r => setTimeout(r, ms));

const address = await new Promise(found => {
  let said = '';
  chrome.stderr.on('data', d => { said += d; const m = said.match(/ws:\/\/\S+/); if (m) found(m[0]); });
});
const socket = new WebSocket(address), waiting = new Map(), problems = [], requests = [];
await new Promise(r => { socket.onopen = r; });
let count = 0, session;
const send = (method, params = {}) => new Promise((good, bad) => {
  waiting.set(++count, m => m.error ? bad(Error(`${method}: ${m.error.message}`)) : good(m.result));
  socket.send(JSON.stringify({ id: count, method, params, sessionId: session }));
});
socket.onmessage = e => {
  const m = JSON.parse(e.data);
  if (m.id) return waiting.get(m.id)(m);
  if (m.method === 'Runtime.exceptionThrown') problems.push(m.params.exceptionDetails.exception?.description ?? m.params.exceptionDetails.text);
  if (m.method === 'Log.entryAdded' && !/willReadFrequently|ws:\/\/127\.0\.0\.1:1\//.test(m.params.entry.text))  // those are this test's: it reads the canvas, and calls where nobody is
    problems.push(m.params.entry.text);
  if (m.method === 'Network.requestWillBeSent') requests.push(m.params.request.url);
};
const { targetId } = await send('Target.createTarget', { url: 'about:blank' });
session = (await send('Target.attachToTarget', { targetId, flatten: true })).sessionId;
for (const part of ['Page', 'Runtime', 'Log', 'Network']) await send(part + '.enable');

const run = async expression => {
  const r = await send('Runtime.evaluate', { expression, awaitPromise: true, returnByValue: true });
  if (r.exceptionDetails) throw Error(r.exceptionDetails.exception?.description);
  return r.result.value;
};
const shot = async name => { writeFileSync(`${shots}${name}.png`, Buffer.from((await send('Page.captureScreenshot')).data, 'base64')); };
const log = () => run(`document.getElementById('log')?.textContent ?? ''`);
const until = async (text, seconds = 20, from = 0) => {        // it is on the serial port
  for (let i = 0; i < seconds * 10; i++, await sleep(100)) if ((await log()).slice(from).includes(text)) return;
  throw Error(`"${text}" never came. The log:\n${await log()}`);
};
let bad = 0;
const check = (what, good, more = '') => { console.log(`${good ? 'ok  ' : 'BAD '} ${what} ${more}`); bad += !good; };
const click = async id => run(`document.getElementById('${id}').click()`);
const place = (x, y) => run(`(() => { const r = document.getElementById('screen').getBoundingClientRect(); return [r.left + ${x} / 1280 * r.width, r.top + ${y} / 720 * r.height]; })()`);
const mouse = async (type, x, y, buttons = 0, more = {}) => {
  const [px, py] = await place(x, y);
  await send('Input.dispatchMouseEvent', { type, x: px, y: py, buttons, button: type === 'mouseMoved' ? 'none' : 'left', clickCount: type === 'mouseMoved' ? 0 : 1, ...more });
};
const key = async (letter, code, modifiers = 0) => {
  const text = letter.length === 1 ? { text: letter } : {};
  await send('Input.dispatchKeyEvent', { type: 'keyDown', key: letter, code, modifiers, ...text });
  await send('Input.dispatchKeyEvent', { type: 'keyUp', key: letter, code, modifiers });
};
const pixel = (x, y) => run(`Array.from(document.getElementById('screen').getContext('2d').getImageData(${x}, ${y}, 1, 1).data)`);

try {
  await send('Page.navigate', { url: page });
  await until('monitor:');
  await sleep(1200);
  await shot('1-start');
  await until('Waiting for the remote screen');
  await shot('2-waiting');
  await until('PICTURE on the screen');
  const began = (await log()).match(/\[ *([\d.]+)\] PICTURE/)[1];
  check('the picture comes', true, `${began} s after power-on`);
  await sleep(400);
  await shot('3-picture');
  const timing = await run(`performance.getEntriesByType('resource').map(r => [r.name.split('/').pop(), Math.round(r.startTime), Math.round(r.responseEnd)].join(' ')).join(', ')`);
  console.log('     loaded:', timing);

  await mouse('mousePressed', 300, 200, 1);
  await mouse('mouseReleased', 300, 200);
  await send('Input.dispatchKeyEvent', { type: 'keyDown', key: 'Shift', code: 'ShiftLeft', modifiers: 8 });
  await key('H', 'KeyH', 8);
  await send('Input.dispatchKeyEvent', { type: 'keyUp', key: 'Shift', code: 'ShiftLeft' });
  for (const c of 'ello') await key(c, 'Key' + c.toUpperCase());
  await sleep(300);
  check('typing arrives', await run('catlab.demo.desktop.text') === 'Hello', JSON.stringify(await run('catlab.demo.desktop.text')));

  await mouse('mouseMoved', 80, 560);
  await mouse('mousePressed', 80, 560, 1);
  for (let i = 0; i <= 60; i++) await mouse('mouseMoved', 80 + i * 8, 560 + 70 * Math.sin(i / 6), 1);
  await mouse('mouseReleased', 560, 520);
  await mouse('mouseMoved', 700, 300);
  await sleep(300);
  const ink = await pixel(80 + 8 * 28, 560 + Math.round(70 * Math.sin(28 / 6)));
  check('the mouse draws', ink[0] < 90 && ink[2] < 110, `ink ${ink}`);
  await shot('4-typed-and-drawn');
  const differs = () => run(`(() => {
    const d = catlab.demo.desktop, a = document.getElementById('screen').getContext('2d').getImageData(0, 0, 1280, 720).data;
    const b = new Uint8Array(d.pixels({ x: 0, y: 0, w: 1280, h: 720 }).buffer);
    let n = 0;
    for (let i = 0; i < a.length; i++) n += a[i] !== b[i];
    return n; })()`);
  let same = await differs();                                  // fish and clock move: a new picture may be on its way at this very moment
  for (let i = 0; same >= 1500 && i < 9; i++) { await sleep(70); same = Math.min(same, await differs()); }
  check('the monitor = what the demo computer has', same < 1500, `${same} of ${1280 * 720 * 4} bytes differ (the caret may)`);

  const speed = await run(`(async () => {
    let turns = 0, server = 0;
    const turn = catlab.machine._turn, tick = catlab.demo.tick, u0 = catlab.demo.updates, t0 = performance.now();
    let spent = 0;
    catlab.demo.tick = function () { const a = performance.now(); tick.call(this); server += performance.now() - a; };
    catlab.machine._turn = () => { const a = performance.now(); turn(); spent += performance.now() - a; turns++; };
    await new Promise(r => setTimeout(r, 5000));
    catlab.machine._turn = turn;
    delete catlab.demo.tick;
    const s = (performance.now() - t0) / 1000;
    return { turns: turns / s, updates: (catlab.demo.updates - u0) / s, ms: spent / turns, server: server / turns };
  })()`);
  check('speed', speed.turns > 20, `${speed.turns.toFixed(1)} pictures/s of the browser, ${speed.updates.toFixed(1)} new pictures/s from the server; for each, the program needs ${speed.ms.toFixed(2)} ms and the demo computer ${speed.server.toFixed(2)} ms`);

  let from = (await log()).length;
  await click('panel');
  await until('CPU ', 5, from);
  await sleep(1500);
  await shot('5-panel');
  console.log('     ', (await log()).slice(from).trim().split('\n').at(-1));
  await click('panel');

  from = (await log()).length;
  await click('cable');
  await until('No network cable', 20, from);
  await sleep(500);
  await shot('6-cable-out');
  await click('cable');
  await until('PICTURE on the screen', 30, from);
  check('the cable out and in again', true);
  check('what was typed is still there', await run('catlab.demo.desktop.text') === 'Hello');

  from = (await log()).length;
  await click('server');
  await until('no VNC server runs on it', 20, from);
  await sleep(500);
  await shot('7-server-off');
  await click('server');
  await until('PICTURE on the screen', 30, from);
  check('the server off and on again', true);

  from = (await log()).length;
  await click('power');
  await sleep(300);
  await shot('8-power-off');
  await click('power');
  await until('PICTURE on the screen', 30, from);
  check('power off and on again', true);

  // Esc gives the keyboard back; the keyboard of a phone; the wheel; Caps Lock
  await run(`document.getElementById('screen').focus()`);
  await key('Escape', 'Escape');
  check('Esc gives the keyboard back', await run('document.activeElement === document.body'));
  await click('typing');
  await send('Input.insertText', { text: ' Cat? 3!' });
  await sleep(300);
  check('the keyboard of a phone', await run('catlab.demo.desktop.text') === 'Hello Cat? 3!', JSON.stringify(await run('catlab.demo.desktop.text')));

  // Another card: a larger monitor, so the picture is scaled; a second keyboard layout; the panel from the start
  const boot = async change => {
    from = (await log()).length;
    await run(`(() => { const f = document.getElementById('file'); f.value = f.value${change}; document.getElementById('card').requestSubmit(); })()`);
  };
  await boot(`.replace(/^resolution =.*$/m, 'resolution = 1920x1080').replace(/^keyboard =.*$/m, 'keyboard = us,th').replace(/^stats =.*$/m, 'stats = yes')`);
  await until('shown as 1920x1080', 30, from);
  await run(`document.getElementById('screen').focus()`);
  await key('Enter', 'Enter');
  await send('Input.dispatchKeyEvent', { type: 'keyDown', key: 'Alt', code: 'AltLeft', modifiers: 1 });
  await key('Shift', 'ShiftLeft', 9);
  await send('Input.dispatchKeyEvent', { type: 'keyUp', key: 'Alt', code: 'AltLeft' });
  await key('d', 'KeyD');
  await sleep(1300);
  check('a Thai letter after Alt+Shift', (await run('catlab.demo.desktop.text')).endsWith('\n\u0e01'), JSON.stringify(await run('catlab.demo.desktop.text')));
  await send('Runtime.evaluate', { expression: `document.getElementById('full').click()`, userGesture: true });
  await sleep(700);
  check('full screen', await run('document.fullscreenElement?.id') === 'monitor');
  await shot('9-full-screen');
  await run('document.exitFullscreen()');
  await boot(`.replace(/^keyboard =.*$/m, 'keyboard = cat')`);
  await until('there is no keyboard', 10, from);
  await sleep(1500);
  await shot('10-mistake-on-the-card');
  await boot(`.replace(/^keyboard =.*$/m, 'keyboard = us').replace(/^resolution =.*$/m, 'resolution =').replace(/^stats =.*$/m, 'stats = no')`);
  await until('PICTURE on the screen', 30, from);

  // A WebSocket: an address that is none, then one where nobody is
  await run(`(() => { document.getElementById('relay').value = 'nonsense'; document.getElementById('card').requestSubmit(); })()`);
  check('an address that is none is refused', !await run(`document.getElementById('relay').checkValidity()`) && await run('catlab.network.relay') === '');
  from = (await log()).length;
  await run(`(() => { const r = document.getElementById('relay'); r.value = 'ws://127.0.0.1:1'; r.dispatchEvent(new Event('input')); document.getElementById('card').requestSubmit(); })()`);
  await until('did not open. Does websockify run there?', 20, from);
  await until(') Nothing answers', 10, from);
  await sleep(200);
  await shot('13-dead-websocket');
  let said = (await log()).slice(from);
  check('a dead WebSocket is said to be one, and nothing of the demo computer', said.includes('Your WebSocket (192.0.2.30:5900)') && !said.includes('192.0.2.20') && !said.includes('no VNC server runs on it'),
    said.split('\n').filter(l => /WebSocket|answers/.test(l)).slice(0, 4).join(' / '));
  from = (await log()).length;
  await run(`(() => { document.getElementById('relay').value = ''; document.getElementById('card').requestSubmit(); })()`);
  await until('PICTURE on the screen', 30, from);

  // Monitors that are not 16:9 keep their form, in the page and in full screen
  const form = `(() => { const c = document.getElementById('screen'), r = c.getBoundingClientRect(); return [r.width / r.height / (c.width / c.height), r.width, r.height]; })()`;
  for (const size of ['1024x768', '800x600']) {
    await boot(`.replace(/^resolution =.*$/m, 'resolution = ${size}')`);
    await until('PICTURE on the screen', 30, from);
    const inPage = await run(form);
    await send('Runtime.evaluate', { expression: `document.getElementById('full').click()`, userGesture: true });
    await sleep(700);
    const full = await run(form);
    if (size === '1024x768') await shot('14-full-screen-4-3');
    await run('document.exitFullscreen()');
    await sleep(300);
    await run(`document.getElementById('monitor').classList.add('fill')`);
    const fill = await run(form);
    await run(`document.getElementById('monitor').classList.remove('fill')`);
    check(`${size} is not stretched`, [inPage, full, fill].every(f => Math.abs(f[0] - 1) < 0.005), [inPage, full, fill].map(f => f.slice(1).map(Math.round).join('x')).join(', ') + ' in the page, full screen, without full screen');
  }
  await boot(`.replace(/^resolution =.*$/m, 'resolution =')`);
  await until('PICTURE on the screen', 30, from);

  // An ordinary monitor: each pixel of the canvas is one pixel of the window. The title of the demo desktop stands still, so it can be compared
  for (const [width, height] of [[1920, 950], [2560, 1300]]) {
    await send('Emulation.setDeviceMetricsOverride', { width, height, deviceScaleFactor: 1, mobile: false });
    await sleep(500);
    const picture = (await send('Page.captureScreenshot')).data;
    if (width === 1920) writeFileSync(shots + '15-pixel-for-pixel.png', Buffer.from(picture, 'base64'));
    const differ = await run(`(async () => {
      const c = document.getElementById('screen'), r = c.getBoundingClientRect(), i = new Image(), page = new OffscreenCanvas(${width}, ${height}).getContext('2d');
      i.src = 'data:image/png;base64,${picture}';
      await i.decode();
      page.drawImage(i, 0, 0);
      const a = page.getImageData(Math.round(r.left) + 40, Math.round(r.top) + 24, 420, 66).data, b = c.getContext('2d').getImageData(40, 24, 420, 66).data;
      return [r.width, a.reduce((n, v, i) => n + (v !== b[i]), 0)]; })()`);
    check(`pixel for pixel in a window of ${width}x${height}`, differ[0] === 1280 && !differ[1], `width ${differ[0]}, ${differ[1]} of ${420 * 66 * 4} bytes differ`);
  }
  await send('Emulation.clearDeviceMetricsOverride');

  // A phone, with real touches: the first tap after touching the screen must hit the button
  const tap = async (x, y) => {
    await send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: [{ x, y }] });
    await sleep(60);
    await send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] });
    await sleep(400);
  };
  const box = id => run(`(() => { const r = document.getElementById('${id}').getBoundingClientRect(); return { x: r.x + r.width / 2, y: r.y, h: r.height, below: r.bottom }; })()`);
  const label = id => run(`document.getElementById('${id}').textContent`);
  const words = () => run(`document.getElementById('focus').firstElementChild.textContent`);
  await send('Emulation.setTouchEmulationEnabled', { enabled: true });
  await run(`addEventListener('click', e => { window.hit = e.target.id; }, true)`);
  for (const width of [390, 320]) {
    await send('Emulation.setDeviceMetricsOverride', { width, height: 844, deviceScaleFactor: 2, mobile: true });
    await run('scrollTo(0, 0); document.activeElement.blur()');
    await sleep(500);
    if (width === 390) await shot('11-phone');
    check(`nothing is wider than a phone of ${width}`, await run('document.documentElement.scrollWidth') <= width);
    const missed = [];
    for (const id of ['cable', 'server', 'panel', 'power']) for (const part of [0.1, 0.5, 0.9]) for (const again of [0, 1]) {        // twice: on and off
      const s = await box('screen');
      await tap(s.x, s.y + s.h / 2);
      if (await run('!!catlab.machine && document.activeElement.id !== "screen"')) missed.push('focus');
      const b = await box(id), old = await label(id);
      await run('window.hit = null');
      await tap(b.x, b.y + b.h * part);
      if (await run('window.hit') !== id || (id !== 'panel' && await label(id) === old)) missed.push(`${id} at ${part}`);
    }
    check(`${width} wide: the first tap on a button works`, !missed.length, missed.join(', ') || '24 of 24');
  }
  await send('Emulation.setDeviceMetricsOverride', { width: 390, height: 844, deviceScaleFactor: 2, mobile: true });
  await sleep(300);
  let s = await box('screen');
  await tap(s.x, s.y + s.h / 2);
  check('a phone is told how to type', (await words()).includes('tap Keyboard'), await words());
  const k = await box('typing');
  await tap(k.x, k.y + k.h / 2);
  check('and Keyboard is a text field, which opens one', await run('document.activeElement.id') === 'soft', await words());
  await run('document.activeElement.blur(); catlab.demo.desktop.text = ""');
  for (let i = 0; i < 200 && !await run('catlab.demo.watched'); i++) await sleep(100);
  await sleep(2500);
  await shot('16-phone-hint');

  await send('Emulation.setDeviceMetricsOverride', { width: 844, height: 390, deviceScaleFactor: 2, mobile: true });
  await sleep(500);
  await run(`document.getElementById('monitor').scrollIntoView({ block: 'center' })`);
  await sleep(300);
  await shot('17-phone-sideways');
  const m = await run(`(() => { const r = document.getElementById('monitor').getBoundingClientRect(); return [r.top, r.bottom, r.left, innerWidth - r.right].map(Math.round); })()`);
  check('held sideways, the whole monitor fits', m[0] >= 0 && m[1] <= 390 && m[2] >= 40 && m[3] >= 40, `from ${m[0]} to ${m[1]} of 390, ${m[2]} free on its left`);
  await run('scrollTo(0, 0)');

  // What a visitor may do with it, and who made the pictures
  const licences = await run(`fetch('licences.txt').then(r => r.text())`);
  check('licences', ['GNU GENERAL PUBLIC LICENSE', 'SIL OPEN FONT LICENSE Version 1.1', 'Joseph Moss', 'Jean-loup Gailly', 'Emscripten authors', 'musl as a whole', 'LLVM Exceptions', 'Made from commit']
    .every(t => licences.includes(t)) && await run(`!!document.querySelector('a[href="licences.txt"]') && document.body.innerText.includes('GNU General Public License')`), licences.match(/Made from.*/)?.[0]);
  check('the kittens are labelled', await run(`/is AI-drawn after the logo of Cat Lab\\. The large pictures are AI-generated/.test(document.body.innerText)`));
  check('the logo at the top is loaded', await run(`document.querySelector('header img').naturalWidth > 0`));
  await send('Page.captureScreenshot', { captureBeyondViewport: true }).then(p => writeFileSync(shots + '18-phone-whole-page.png', Buffer.from(p.data, 'base64')));
  await send('Emulation.setEmulatedMedia', { features: [{ name: 'prefers-color-scheme', value: 'dark' }] });
  await send('Emulation.clearDeviceMetricsOverride');
  await send('Emulation.setTouchEmulationEnabled', { enabled: false });
  await sleep(500);
  await shot('12-dark');

  // A page in the background gets no turns. Its clock stands still, so nothing has "stopped answering" when it is back
  from = (await log()).length;
  await run('(() => { const t = performance.now(); while (performance.now() - t < 15000); })()');
  const seen = await run('catlab.demo.updates');
  await sleep(3000);
  check('after 15 s without a turn it goes on', await run('catlab.demo.updates') > seen && !(await log()).slice(from).includes('stopped'));

  const resident = () => Math.max(...execFileSync('ps', ['-eo', 'rss=,args='], { encoding: 'utf8' }).split('\n')
    .filter(l => l.includes(profile) && l.includes('--type=renderer')).map(l => parseInt(l) / 1000));
  console.log(`     process of the page: ${resident().toFixed(0)} MB`);
  for (let i = 0; i < 6; i++) {
    await click('power');
    await click('power');
    await sleep(1500);
  }
  await run('gc()');
  await sleep(1000);
  console.log(`     after 6 more starts: ${resident().toFixed(0)} MB`);
  await until('PICTURE on the screen', 30, (await log()).length - 1500);

  const memory = () => run(`(gc(), { js: performance.memory.usedJSHeapSize / 1e6, wasm: catlab.machine.HEAPU8.length / 1e6 })`);
  const used = async () => {                                   // as the panel's line in the log has it
    const at = (await log()).length;
    await click('panel');
    await until('KB used', 5, at);
    await click('panel');
    return Number((await log()).slice(at).match(/(\d+) KB used/)[1]);
  };
  for (let t = 0; t <= watch; t += Math.max(1, watch / 6)) {
    const m = await memory();
    console.log(`     after ${Math.round(t)} s: page ${m.js.toFixed(1)} MB, program ${await used()} KB used of ${m.wasm.toFixed(0)} MB, process ${resident().toFixed(0)} MB`);
    await sleep(watch / 6 * 1000);
  }
  check('no problem in the console', !problems.length, problems.join('\n'));
  check('only our own files', requests.every(r => r.startsWith(page) || r.startsWith('data:')), [...new Set(requests)].filter(r => !r.startsWith('data:')).map(r => r.replace(page, '/')).join(' '));
} catch (e) {
  bad++;
  console.log('BAD ', e.message, '\n', problems.join('\n'));
  await shot('failed').catch(() => { });
}
process.exit(bad ? 1 : 0);
