# The whole machine in a web page

The unchanged `kernel8-rpi4.img` boots in QEMU 11.2.0 (`-M raspi4b`), which is compiled to WebAssembly and runs in Chrome. The page shows
the monitor and the serial port, and plays keyboard, mouse and everything behind the network cable. No server part, no request to another host.

    KERNEL=.../out/kernel8-rpi4.img CARD=.../out/rpi-vnc-baremetal.img web/machine/build-qemu.sh     # -> .work/web-out/machine/
    python3 web/machine/serve.py .work/web-out/machine 6496                                          # -> http://127.0.0.1:6496/
    node --experimental-websocket web/machine/try.mjs OUTFOLDER http://127.0.0.1:6496/ 75 40:shot    # Chrome does it by itself

The page needs `Cross-Origin-Opener-Policy: same-origin` and `Cross-Origin-Embedder-Policy: require-corp` (threads). GitHub Pages does not send them.
`?size=800x450` gives the Pi a smaller monitor: it is faster.

## The files

| File | What |
|---|---|
| `Dockerfile`, `build-qemu.sh`, `in-box.sh` | the tool box (Emscripten 5.0.2), and the build in it. Every download has its checksum |
| `cat.mak` | the devices in this QEMU. Four of them (`ARM_GIC`, `OR_IRQ`, `SPLIT_IRQ`, `UNIMP`) and `PCIE_PORT`, `ARM_GICV5` are needed but not selected by QEMU's own `RASPI` |
| `patches/page.patch` | 1 GB of memory instead of 2 (board revision a03111, a real one), cores 1 to 3 off, a watchdog that waits 10 times as long, where the picture is |
| `page.c` | goes into QEMU as `net/page.c`: picture, keys, mouse, network frames. The page calls its functions |
| `patches/wasm-jit.patch` | Kohei Tokunaga's code generator for WebAssembly (v4, January 2026), moved from 10.2.50 to 11.2.0 |
| `machine.js`, `index.html`, `machine.css` | the page |
| `cable.js` | the network: ARP, DHCP, mDNS, TCP for one connection. The computer in it is `../viewer/demo.js` |
| `serve.py` | the two headers, 127.0.0.1 only. For both pages |
| `try.mjs` | drives the page in a headless Chrome: pictures, times, serial log; names every request to another host |

## Measured

27 December 2026, headless Chrome 156 on a Core i5-12600K (16 threads) with a load of 40 to 45 from other work, 1280x720, three runs (`try.mjs`):

- 18 MB to load; first picture (the start screen) 1.8 to 2.7 s after the click
- first picture of the demo computer 42 to 48 s after the click; with `?size=800x450`, in two earlier runs, 29 and 31 s
- new pictures each second: 1 to 3 on the waiting desktop, 19 to 24 when the demo computer's desktop is there
- memory of the whole Chrome at its peak: 0.91 to 0.99 GB
- keys and mouse arrive: "meow" in the notes, and a line drawn in the paint window

## Decisions

- **Upstream 11.2.0 and not ktock/qemu-wasm:** that fork is QEMU 8.2.0; the network port (GENET) and PCI Express of the Pi 4 came in 11.2.
  11.2.0 builds with Emscripten by itself, but only with the interpreter (TCI). `MODE=tci` builds that; it was never measured here.
- **wasm64 code with 32-bit addresses** (`-sMEMORY64=2`): 1344 MB are enough, and browsers check such addresses for free.
- **The picture** is read out of the Pi's own frame buffer, on the browser's thread, 60 times a second. It can show half of a new picture; a monitor does, too.
- **The watchdog:** the kernel asks for 15 s. On a busy computer, unpacking the picture of the kitten took longer once: the emulated Pi started again, and
  then went all the way. A slower computer would do that for ever, so a second of this watchdog lasts ten.
- **The network** is a QEMU hub with our own plug in it. A slow Pi may not answer for seconds, so TCP waits 8 s before it sends again.

## Known limits

- The numbers of the panel (Ctrl+Alt+S) are those of the emulated Pi, which has no real temperature.
- "Power on" works once; to start again, load the page again.
- Only Chrome 156 on Linux was tried. It needs about 1.4 GB of address space, so it is not for phones.
- A page in the background gets fewer timers, so the network stands almost still there.

- Seen once: "connection ended after 0 s: the address of this Pi has changed", then it connected again by itself. That is the kernel, not the
  emulator: `own` in `src/pi/view.cpp` is still empty between the login and `stay_connected()`, and when `every_second()` runs just then, it
  ends the connection. Slowness makes it likely here; a real Pi has only a very short moment for it.

## Licences

`SOURCE.txt` goes with the page. QEMU is GPL version 2: whoever publishes the page has to offer the source of this very build too, which is
QEMU's archive, `tools/qemu.patch`, this folder, and the libraries at the addresses in `build-qemu.sh`.
