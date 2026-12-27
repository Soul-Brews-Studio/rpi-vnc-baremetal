// Loads QEMU and the files of the SD card, switches the emulated Pi on, and connects it with the page: picture, keys, mouse, serial port,
// network cable. The functions _page_... are in page.c.
import { Demo } from './demo.js';
import { Cable } from './cable.js';

const $ = id => document.getElementById(id);
const screen = $('screen'), power = $('power'), state = $('state'), log = $('log'), bar = $('bar');
const measured = window.measured = { pictures: 0 };            // times in ms since the click; tests read this

const FILES = { 'kernel8-rpi4.img': 'the kernel', 'bcm2711-rpi-4-b.dtb': 'the device tree', 'vnc.txt': 'the settings', 'qemu-system-aarch64.wasm': 'the emulator' };

function command(w, h) {                                       // as tools/power-on.sh does it
  return ['-M', 'raspi4b', '-kernel', '/kernel8-rpi4.img', '-dtb', '/bcm2711-rpi-4-b.dtb', '-initrd', '/vnc.txt', '-append', 'socmaxtemp=78 ',
    '-accel', 'tcg,tb-size=64', '-global', `bcm2835-fb.xres=${w}`, '-global', `bcm2835-fb.yres=${h}`,
    '-netdev', 'hubport,id=cable,hubid=0', '-net', 'nic,model=bcm2838-genet,netdev=cable,macaddr=00:00:5e:00:53:01',
    '-device', 'qemu-xhci,id=xhci,bus=pcie.1,msi=off,msix=off,p2=1,p3=0', '-device', 'usb-hub,bus=xhci.0,port=1',
    '-device', 'usb-kbd,id=keyboard,bus=xhci.0,port=1.1', '-device', 'usb-tablet,id=tablet,bus=xhci.0,port=1.2',
    '-serial', 'file:/dev/stdout', '-monitor', 'none', '-display', 'none'];
}

async function load() {
  const sizes = await Promise.all(Object.keys(FILES).map(async f => {
    const r = await fetch(f, { method: 'HEAD' });
    if (!r.ok) throw new Error(`${f}: ${r.status}`);
    return Number(r.headers.get('Content-Length'));
  }));
  const all = sizes.reduce((a, b) => a + b), out = {};
  let done = 0;
  for (const [f, name] of Object.entries(FILES)) {
    const r = await fetch(f), parts = [];
    if (!r.ok) throw new Error(`${f}: ${r.status}`);
    for (const reader = r.body.getReader();;) {
      const { value, done: end } = await reader.read();
      if (end) break;
      parts.push(value);
      done += value.length;
      bar.value = done / all;
      state.textContent = `Loading ${name}: ${(done / 1e6).toFixed(0)} of ${(all / 1e6).toFixed(0)} MB`;
    }
    out[f] = new Uint8Array(await new Blob(parts).arrayBuffer());
  }
  return out;
}

function write(line, own) {
  const at_end = log.scrollTop + log.clientHeight > log.scrollHeight - 20;
  const e = document.createElement(own ? 'i' : 'span');
  e.textContent = line + '\n';
  log.append(e);
  while (log.childElementCount > 500) log.firstChild.remove();
  if (at_end) log.scrollTop = log.scrollHeight;
}

async function start() {
  const clicked = performance.now(), since = () => Math.round(performance.now() - clicked);
  const time = name => { measured[name] ??= since(); };
  power.disabled = true;
  bar.hidden = false;
  const files = await load();
  time('loaded');
  bar.hidden = true;
  state.textContent = 'Starting the emulator';
  const [w, h] = (new URLSearchParams(location.search).get('size') ?? '1280x720').split('x').map(Number);
  const { default: qemu } = await import('./qemu-system-aarch64.js');
  let end;
  const pi = await qemu({
    arguments: command(w, h),
    wasmBinary: files['qemu-system-aarch64.wasm'],
    print: line => {
      time('serial');
      if (line.includes('PICTURE on the screen')) { time('desktop'); screen.classList.add('picture'); }
      if (line.includes('ended after')) screen.classList.remove('picture');
      write(line.replace(/\r/g, ''));
    },
    printErr: line => {                                        // our end of the cable gets its plug right after this warning
      if (!line.includes('hub 0 is not connected')) write('emulator: ' + line, true);
    },
    onExit: code => { end = code; },
    preRun: [m => { for (const f of Object.keys(FILES).slice(0, 3)) m.FS.writeFile('/' + f, files[f]); }],
  });
  time('emulator');
  window.pi = pi;
  state.textContent = 'The Pi is on. Its first picture needs a moment.';
  picture(pi, time);
  network(pi);
  hands(pi);
  const watch = setInterval(() => {
    if (end === undefined) return;
    clearInterval(watch);
    state.textContent = 'The emulator has stopped. Load the page again to start it once more.';
  }, 500);
}

function picture(pi, time) {
  const context = screen.getContext('2d', { alpha: false }), recent = [];
  let image;
  const look = () => {
    requestAnimationFrame(look);
    if (pi._page_look() !== 1) return;
    const w = pi._page_width(), h = pi._page_height(), at = Number(pi._page_picture());
    if (image?.width !== w || image.height !== h) {
      screen.width = w;
      screen.height = h;
      image = context.createImageData(w, h);
    }
    image.data.set(pi.HEAPU8.subarray(at, at + w * h * 4));    // a canvas does not take memory that is shared with other threads
    context.putImageData(image, 0, 0);
    $('off').hidden = true;
    time('picture');
    measured.pictures++;
    recent.push(performance.now());
  };
  look();
  setInterval(() => {
    while (recent.length && recent[0] < performance.now() - 5000) recent.shift();
    if (measured.picture) state.textContent = `The Pi is on. New pictures: ${(recent.length / 5).toFixed(1)} each second.${measured.desktop ? '' : ' The desktop of the demo computer takes about a minute.'}`;
    measured.rate = recent.length / 5;
  }, 1000);
}

function network(pi) {
  const u8 = pi.HEAPU8, length = at => new DataView(u8.buffer, at, 4);
  const cable = new Cable(new Demo(), frame => {
    const at = Number(pi._page_frame_to_pi());
    if (!at) return false;
    length(at).setUint32(0, frame.length, true);
    u8.set(frame, at + 4);
    pi._page_frame_send();
    return true;
  });
  window.cable = cable;
  setInterval(() => {
    for (let at; (at = Number(pi._page_frame_from_pi()));) {
      const frame = u8.slice(at + 4, at + 4 + length(at).getUint32(0, true));
      pi._page_frame_done();
      cable.take(frame);
    }
    if (cable.waiting < 1e5) cable.demo.tick();
    cable.run();
  }, 4);
}

// The numbers that Linux gives to keys, by the place on the keyboard: rows of neighbours
const CODES = {};
const row = (from, keys) => keys.split(' ').forEach((k, i) => { if (k !== '-') CODES[k] = from + i; });
const letters = s => [...s].map(c => 'Key' + c).join(' ');
row(1, 'Escape Digit1 Digit2 Digit3 Digit4 Digit5 Digit6 Digit7 Digit8 Digit9 Digit0 Minus Equal Backspace Tab');
row(16, letters('QWERTYUIOP') + ' BracketLeft BracketRight Enter ControlLeft ' + letters('ASDFGHJKL') + ' Semicolon Quote Backquote ShiftLeft Backslash');
row(44, letters('ZXCVBNM') + ' Comma Period Slash ShiftRight NumpadMultiply AltLeft Space CapsLock F1 F2 F3 F4 F5 F6 F7 F8 F9 F10 NumLock ScrollLock');
row(71, 'Numpad7 Numpad8 Numpad9 NumpadSubtract Numpad4 Numpad5 Numpad6 NumpadAdd Numpad1 Numpad2 Numpad3 Numpad0 NumpadDecimal - - IntlBackslash F11 F12');
row(96, 'NumpadEnter ControlRight NumpadDivide - AltRight - Home ArrowUp PageUp ArrowLeft ArrowRight End ArrowDown PageDown Insert Delete');
row(125, 'MetaLeft MetaRight ContextMenu');

function hands(pi) {
  const held = new Set();
  const key = (code, down) => {
    if (!CODES[code]) return false;
    down ? held.add(code) : held.delete(code);
    pi._page_key(CODES[code], down ? 1 : 0);
    return true;
  };
  screen.addEventListener('keydown', e => {
    if (e.code === 'Escape') return screen.blur();
    if (e.repeat || key(e.code, true)) e.preventDefault();
  });
  screen.addEventListener('keyup', e => { if (key(e.code, false)) e.preventDefault(); });
  screen.addEventListener('blur', () => { for (const code of [...held]) key(code, false); });
  const point = e => {
    const r = screen.getBoundingClientRect(), at = (v, from, size) => Math.max(0, Math.min(32767, Math.round((v - from) / size * 32767)));
    pi._page_point(at(e.clientX, r.left, r.width), at(e.clientY, r.top, r.height), 32767, 32767);
  };
  screen.addEventListener('pointermove', point);
  screen.addEventListener('pointerdown', e => { screen.focus(); screen.setPointerCapture(e.pointerId); point(e); pi._page_button(e.button, 1); e.preventDefault(); });
  screen.addEventListener('pointerup', e => { point(e); pi._page_button(e.button, 0); });
  screen.addEventListener('contextmenu', e => e.preventDefault());
  screen.addEventListener('wheel', e => {
    const button = e.deltaY < 0 ? 3 : 4;
    pi._page_button(button, 1);
    pi._page_button(button, 0);
    e.preventDefault();
  }, { passive: false });
}

power.addEventListener('click', () => start().catch(e => {
  bar.hidden = true;
  power.disabled = !!window.pi;
  state.textContent = `This did not work: ${e.message ?? e}`;
  console.error(e);
}));
if (!crossOriginIsolated) {
  power.disabled = true;
  state.textContent = 'This page needs two headers from its server (Cross-Origin-Opener-Policy and Cross-Origin-Embedder-Policy): start it with serve.py.';
}
