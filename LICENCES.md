# Licences

The code of this project is under the GNU General Public License, version 3 or (at your option) any later version: see
[LICENSE](https://github.com/Soul-Brews-Studio/rpi-vnc-baremetal/blob/main/LICENSE), on the card `COPYING.txt`.
The sources of everything are at the addresses in this table. A card names, in the last line of its `LICENCES.txt`, the commit of this
project that it was made from.

This is not a product of Raspberry Pi Ltd and is not endorsed by them; "Raspberry Pi" is their trademark.

| On the card | Licence | Source |
|---|---|---|
| our program, in `kernel8-rpi4.img` | GPL-3.0-or-later | https://github.com/Soul-Brews-Studio/rpi-vnc-baremetal |
| Circle 51.1.1, in the same file: start, memory, tasks, interrupts, USB, Ethernet, TCP/IP | GPL-3.0-or-later | https://github.com/rsta2/circle at `20bc3101116de089a9a6deb6d5d909725cbf26be`, changed by all files in https://github.com/Soul-Brews-Studio/rpi-vnc-baremetal/tree/main/patches. Notices of others in it: `LICENCE-circle.txt` on the card |
| zlib 1.4, in the same file: unpacks the pictures | zlib | https://github.com/madler/zlib/releases/tag/v1.4 |
| the letters on the monitor, in the same file: Inter 4.1, regular and semibold | SIL Open Font License 1.1 | https://github.com/Soul-Brews-Studio/rpi-vnc-baremetal/blob/main/src/core/shapes.c; https://github.com/rsms/inter; the whole text of it: `LICENCE-font.txt` on the card |
| the large pictures of the kitten, in the same file | GPL-3.0-or-later, as far as anybody can own them: they are AI-generated | https://github.com/Soul-Brews-Studio/rpi-vnc-baremetal/tree/main/src/art |
| the sitting kitten with a collar (start screen, menu bar, panel), in the same file | the logo of Cat Lab, all rights with its owner. **Not cleared yet: ask before this version is published** | `src/art/catlab-cat.svg`, unchanged; `src/core/shapes.c` has its outlines |
| the keyboard layouts, in the same file: xkeyboard-config, as libxkbcommon reads it | MIT and similar | https://github.com/Soul-Brews-Studio/rpi-vnc-baremetal/blob/main/src/core/keymaps.c; the whole texts: `LICENCE-keymaps.txt` on the card |
| libgcc of Arm's GNU toolchain 15.2, in the same file | GPL-3.0 with the GCC Runtime Library Exception | https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads |
| `start4.elf`, `fixup4.dat`: the firmware of the Raspberry Pi 4, unchanged | `LICENCE.broadcom` on the card: only for use with a Raspberry Pi | https://github.com/raspberrypi/firmware at `0641c5bf25d185d5bf25d8dcafd1da6dc8fdbf68` |
| `bcm2711-rpi-4-b.dtb`: the description of the hardware | GPL-2.0, `COPYING.linux` on the card | https://github.com/raspberrypi/linux at `2fa00bc2d0ecd77c12620f13dbc38aa27a42cf87` (which `extra/git_hash` in the firmware's repository names) |

Circle as a whole says version 3 or later. These of its files that are part of our program name another licence for something in them that
was taken from elsewhere, mostly from Linux (searched: every file in the linker's map, and the headers they use):

- **GPL version 2:** `lib/bcm54213.cpp` and its header (Ethernet), `lib/bcmpciehostbridge.cpp` and its header (PCI Express; parts of it say
  version 2 or later), `lib/bcmrandom200.cpp` (random numbers), `lib/serial.cpp` (some constants), `lib/usb/lan7800.cpp`,
  `lib/usb/usbgamepadps3.cpp`, `usbgamepadps4.cpp`, `usbgamepadxbox360.cpp`, `usbgamepadxboxone.cpp` in the same folder, and
  in `include/circle/`: `bcm2835int.h` and `bcm2836.h` (lists of interrupts and registers), `pci_regs.h` (with the Linux-syscall-note).
- **GPL version 2 or later:** `lib/bcmwatchdog.cpp`, `lib/startup64.S`, `lib/usb/smsc951x.cpp` (says `lib/usb/README`),
  `include/circle/macb.h`.
- **LGPL version 2.1:** `lib/util_fast.S`. **NCSA (LLVM):** `lib/cxa_guard.cpp`.
- **From Linux, without a version:** `lib/virtualgpiopin.cpp`, a table in `lib/usb/usbmidi.cpp`. `lib/usb/README` names
  the sources of the USB library, with their notices.

The table from USB keys to key codes in `tools/make-keymaps.py` and `test/keys-xkb.c` is from Linux 6.18, `drivers/hid/hid-input.c`,
GPL-2.0-or-later.

`tools/qemu.patch` changes QEMU 11.2.0 and is under QEMU's licence, GPL-2.0-or-later. QEMU is only for the tests; it is not on
the card.
