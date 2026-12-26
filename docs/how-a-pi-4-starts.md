# How a Raspberry Pi 4 starts, and what our program finds there

A Raspberry Pi has no BIOS that you can enter, and its Arm processor is not the first one to run. A second processor, the graphics
processor (VideoCore), starts first, reads the SD card, and only then lets the Arm processor begin with our program. That program
replaces Linux: there is nothing under it but the firmware and the chips.

What is said here about the firmware comes from Raspberry Pi's documentation, unless it says *read in code* or *seen in QEMU*.
None of it was tried on a real Pi yet.

## From the power switch to the picture

```
 power on
    |
    v
 [1] boot ROM              in the chip, cannot be changed. Loads the next one from a small memory on the board (EEPROM)
    |
    v
 [2] EEPROM bootloader     switches the memory on, looks for something to start: SD card, network, USB
    |                      SD card, first partition (FAT): start4.elf, fixup4.dat
    v
 [3] start4.elf            the firmware proper. Reads config.txt, asks the monitor what it can show, and loads into memory:
    |                         kernel8-rpi4.img         at 0x00080000   our program
    |                         vnc.txt                  at 0x10000000   its settings
    |                         bcm2711-rpi-4-b.dtb                      the list of the hardware; adds where vnc.txt is
    v
 [4] arm stub              a few instructions inside the firmware: timer, interrupt controller, then down from the highest
    |                      level of the processor (EL3) to the next (EL2)
    v
 ==== from here on it is our program ===================================================================================
    |
 [5] lib/startup64.S       (Circle) remembers where the list of the hardware is, goes to EL1, clears its memory, turns the
    |                      memory unit and the caches on
    v
 [6] src/pi/main.cpp       copies vnc.txt before anything else can overwrite it; serial port, interrupts, clock, tasks
    |
    v
 [7] src/pi/view.cpp       asks the firmware for a screen, starts network and USB, looks for the server, shows its picture
```

Measured with `./prove`, in QEMU: from [5] to the remote picture 4.7 seconds, most of it waiting for the network cable and an
address. QEMU starts at [4], so the seconds of [1] to [3] are not in it.

`bootcode.bin`, which older models need on the card, is not used by a Pi 4. Its job is done by [2].

## What is on the card

One FAT partition, 64 MB, and only these files ([make-card.sh](../tools/make-card.sh)):

| File | Who reads it | What it is |
|---|---|---|
| `start4.elf`, `fixup4.dat` | the EEPROM bootloader | the firmware, unchanged from [raspberrypi/firmware](https://github.com/raspberrypi/firmware). The two belong together |
| `config.txt` | the firmware | which program, where in memory, how to treat the monitor |
| `kernel8-rpi4.img` | the firmware | our program, 0.6 MB |
| `vnc.txt` | the firmware puts it into memory, our program reads it there | what people change |
| `bcm2711-rpi-4-b.dtb` | the firmware, then our program | the description of the hardware ("device tree") |
| `LICENCES.txt`, `LICENCE.broadcom`, `COPYING.linux` | people | [LICENCES.md](../LICENCES.md) |

## `config.txt`, line by line

| Line | Why |
|---|---|
| `arm_64bit=1`, `kernel=kernel8-rpi4.img` | our program is made for 64 bits, and for the Pi 4 only |
| `kernel_address=0x80000` | the program is linked for this place. The firmware's own choice would be `0x200000` |
| `initramfs vnc.txt 0x10000000` | see the next section. The only line of this file without a `=` |
| `disable_overscan=1` | without it, a television gets black borders |
| `hdmi_force_hotplug=1` | a picture even when the monitor is switched on after the Pi |
| `disable_splash=1`, `initial_turbo=0` | no rainbow picture; the same clock speed from the first second |
| `uart_2ndstage=1` (switched off) | the firmware tells on the serial port what it does: for looking for faults |

## The settings, without a driver for the SD card

A program that wants to read a file from an SD card needs a driver for the card reader, one for partitions and one for the FAT file system.
We have none of them. The firmware has them all, and it can load one more file for us: `initramfs FILE ADDRESS`, meant for the first
file system of Linux. It does not look at what is in the file. Where the file is, and how long, it writes into the device tree, at
`/chosen`: `linux,initrd-start` and `linux,initrd-end`. `read_card()` in [main.cpp](../src/pi/main.cpp) takes it from there, 20 lines.

The program cannot write to the card. It has nothing to write, so the plug may be pulled at any time.

## What the firmware still does while our program runs

The graphics processor goes on working, and we ask it through a "mailbox": the address of a list of questions goes into a register, and
the answers come back in the same list ([documentation](https://github.com/raspberrypi/firmware/wiki/Mailbox-property-interface)).

| We ask for | Where |
|---|---|
| a screen: 32 bits for each pixel, in the size that the monitor gets | [screen.cpp](../src/pi/screen.cpp) |
| the temperature, and the highest clock speed | Circle, `cputhrottle.cpp`; once a second |
| the network address that belongs to this board (MAC) | Circle, `bcm54213.cpp` |
| a new start of the USB chip | Circle, `xhcidevice.cpp` |

The screen is ordinary memory that the graphics processor sends to the monitor, 60 times a second or as often as the monitor wants.
There is no driver for HDMI in our program. Three things about it are easy to get wrong:

- **Check the answer.** The firmware may give another size or depth than we asked for. `ask()` refuses an answer that is not 32 bits, or
  that has too little memory, and tries 1920x1080 and 1280x720. Another project on a newer model met exactly that
  ([pectin](https://github.com/Cosmo/pectin), *read in code*).
- **A row may be longer than its pixels.** The distance from row to row ("pitch") is one of the answers.
- **What kind of memory it is decides the speed.** Circle marks it like the registers of a chip: each write waits for the one before.
  `collect_writes()` marks it as "normal memory without a cache", so that the processor may put writes together.

We do not draw into it directly. Everything is drawn into a second picture in fast memory, and only what has changed is copied.

## Network and USB: two very different ways

- **The network port** is part of the main chip (GENET), at a fixed address, with a second chip for the cable (BCM54213PE). There is
  no public description of either. Circle's driver was ported from Linux.
- **The USB sockets** hang on a chip of their own (VL805) behind a PCI Express bus. So before a keyboard works, the program needs a driver
  for the bus, one for the USB controller (xHCI), one for hubs, and one for keyboards and mice. The first three are Circle's; the last is ours, because
  Circle's knows only the simplest mice: [usb.cpp](../src/pi/usb.cpp) and [hid.c](../src/core/hid.c).

## One core, four tasks

The chip has four processor cores. We use one; the other three sleep. Nobody interrupts a task: each works until it has to wait, and then the
next one gets its turn.

| Task | What it does | From |
|---|---|---|
| net | network cable, addresses, TCP/IP | Circle |
| usb | finds what is plugged in and out, lights of the keyboards | [usb.cpp](../src/pi/usb.cpp) |
| vnc | finds the server, logs in, puts its picture on the monitor, and begins again when that ends | [view.cpp](../src/pi/view.cpp) |
| main loop | keys and mouse, and once a second the waiting screen and the panel | [view.cpp](../src/pi/view.cpp) |

Reports of a keyboard or mouse come in an interrupt and wait in a queue until the main loop takes them. When nobody has anything to do, the
core sleeps until the next interrupt (`wfi`).

Without an operating system nobody ends a program that hangs. So a watchdog runs, a clock in the chip that starts the Pi again unless
the main loop sets it back. It has 15 seconds. After a crash the Pi shows its picture again without anybody touching it.

## When nothing appears on the monitor

If our program does not even start, the green light on the board tells why
([all codes](https://www.raspberrypi.com/documentation/computers/configuration.html#led-warning-flash-codes)):

| Short flashes | Meaning | On this card |
|---|---|---|
| 3 | it cannot start, no better reason known | is the card in, and written completely? |
| 4 | `start*.elf` not found | the card was not written, or files are missing |
| 7 | the program was not found | `kernel=` in `config.txt` and the name of the file differ |

Two long flashes and one short: the partition is not FAT.

After that, a USB-serial cable with 3.3 V tells the most: 115200 baud, 8N1, GPIO 14 (the Pi sends), GPIO 15, and ground. Our program writes
there what it does, from its first line on: `rpi-vnc-baremetal on a Raspberry Pi 4 Model B`. With `uart_2ndstage=1` in `config.txt` the
firmware does the same.

## Trying it without a Pi

[power-on.sh](../tools/power-on.sh) does the work of [3] in the emulator: it takes `config.txt` out of the card's image, then the files that it names,
and starts QEMU with them. So the same image is tested that a real card would get, except for `start4.elf`: QEMU does not run the firmware.

QEMU 11.2.0 is the first version whose Raspberry Pi 4 has the network port and PCI Express. Both had been tried with Linux only, and Circle does some
things differently, also correct. Three corrections to QEMU were needed ([qemu.patch](../tools/qemu.patch)):

- the driver may choose whether the network chip puts 64 bytes of status before each packet;
- the driver chooses at which address of the PCI bus the USB chip appears;
- the first registers of the USB controller may be read in pieces of one or two bytes.

What the emulator cannot tell: the seconds that the firmware needs, how fast a real Pi 4 draws, whether a certain monitor likes the picture, and every
fault in a chip that QEMU does not copy.

## What we changed in Circle

[circle.patch](../patches/circle.patch), against version 51.1.1. In short:

- **Start:** the address of the device tree is taken from the register where the firmware also puts it, as QEMU has it only there.
- **Address:** asks sooner and more often for one, accepts a network without router and name server, and asks again after the cable was out.
- **TCP:** tells the server how much room there is really, hands each packet on at once, and does not let more than 64 KB wait for a server
  that does not listen.
- **USB:** three places that a real chip forgives but the standard does not allow; plugging in does not stop the rest of the program.
- **Sleep:** a way to wait for the next interrupt instead of asking all the time.
