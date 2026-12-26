# Licences

The code of this project is under the GNU General Public License, version 3 or (at your option) any later version: see [LICENSE](LICENSE).
This is not a product of Raspberry Pi Ltd and is not endorsed by them; "Raspberry Pi" is their trademark.

| On the card | Licence | Source |
|---|---|---|
| our program, in `kernel8-rpi4.img` | GPL-3.0-or-later | this repository |
| Circle 51.1.1, in the same file: start, memory, tasks, interrupts, USB, Ethernet, TCP/IP | GPL-3.0-or-later | https://github.com/rsta2/circle at `20bc3101116de089a9a6deb6d5d909725cbf26be`, with [patches/circle.patch](patches/circle.patch) |
| zlib 1.4, in the same file: unpacks the pictures | zlib | https://github.com/madler/zlib |
| the letters on the monitor, in the same file: Inter 4.1, regular and semibold | SIL Open Font License 1.1 | [src/core/shapes.c](src/core/shapes.c), which has the whole text of it; https://github.com/rsms/inter |
| the pictures of the kitten, in the same file | GPL-3.0-or-later, as far as anybody can own them: they are AI-generated | [src/art](src/art) |
| the keyboard layouts, in the same file: xkeyboard-config, as libxkbcommon reads it | MIT and similar | [src/core/keymaps.c](src/core/keymaps.c), which has the whole text of it |
| libgcc of Arm's GNU toolchain 15.2, in the same file | GPL-3.0 with the GCC Runtime Library Exception | https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads |
| `start4.elf`, `fixup4.dat`: the firmware of the Raspberry Pi 4, unchanged | `LICENCE.broadcom` on the card: only for use with a Raspberry Pi | https://github.com/raspberrypi/firmware at `0641c5bf25d185d5bf25d8dcafd1da6dc8fdbf68` |
| `bcm2711-rpi-4-b.dtb`: the description of the hardware | GPL-2.0, `COPYING.linux` on the card | https://github.com/raspberrypi/linux |

Some files of Circle are ported from Linux, and their heads name GPL version 2 for the original: `lib/bcm54213.cpp` (Ethernet),
`lib/bcmrandom200.cpp` (random numbers), `lib/serial.cpp`. Circle as a whole says version 3 or later.

The table from USB keys to key codes in [tools/make-keymaps.py](tools/make-keymaps.py) and [test/keys-xkb.c](test/keys-xkb.c) is from
Linux 6.18, `drivers/hid/hid-input.c`, GPL-2.0-or-later.

[tools/qemu.patch](tools/qemu.patch) changes QEMU 11.2.0 and is under QEMU's licence, GPL-2.0-or-later. QEMU is only for the tests; it is
not on the card.
