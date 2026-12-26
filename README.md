# rpi-vnc-baremetal

A Raspberry Pi 4 that shows the screen of another computer, and nothing else. There is no Linux on it, and no other operating system: one
program of about 600 KB drives the network port, the monitor and the USB ports itself.

It does the same job as [rpi-vnc-boot](https://github.com/Soul-Brews-Studio/rpi-vnc-boot), which does it with Raspberry Pi OS.

**It has only run on an emulated Raspberry Pi 4 Model B (QEMU).** Nobody has tried it on a real one yet.

| The remote screen, and our panel (Ctrl+Alt+S) | No network cable |
|---|---|
| ![Test picture with a panel for CPU, RAM and network](proof/panel.png) | ![The words: No network cable. Plug a cable into the Ethernet port](proof/no-cable.png) |

| | this one | rpi-vnc-boot |
|---|---|---|
| Under the viewer | nothing: [Circle](https://github.com/rsta2/circle), a C++ library, is part of the program | Raspberry Pi OS Lite, 64 bit |
| Remote picture after power-on, in the emulator (Pi 4) | 2 to 5 seconds | 31 to 40 seconds |
| Image to download, compressed | 1.4 MB | 624 MB |
| Models | Pi 4 Model B | Pi 3 and 4 emulated; the base image supports more |
| Network | cable | cable or Wi-Fi |
| Encryption (TLS), SSH | no | yes |

A real Pi runs its own firmware before our program starts. That time is not in the table, because it was not measured.

## Try it without a Pi

You need Linux with docker, git and Python. [just](https://just.systems) is only for the short commands: each recipe is one line around
`./build`, `./run` or `./prove`.

```
just build     # everything from the sources; the first time it also compiles QEMU
just up        # an emulated Pi 4, a test computer, and a link to the Pi's screen
just server desktop      # the test computer shows windows to type and draw in
just cable out           # pull the network cable, and look at what the Pi says
just rm
```

If this computer is in a [Tailscale](https://tailscale.com) network with HTTPS certificates switched on, the link is an `https://` one, and
**everybody in that network who opens it controls the emulated Pi**. `./run new --only LOGIN` lets in one login only. With a real computer
behind the Pi there is no such link unless you ask for it.

## Write the card

1. `just build`, then write `.work/out/rpi-vnc-baremetal.img` to an SD card, for example with Raspberry Pi Imager (as a custom image; say no
   to its own settings).
2. The other computer needs a VNC server. On a Mac: System Settings, General, Sharing, Screen Sharing.
3. Open `vnc.txt` on the card and fill in what you need. For a Mac that is its user name and password. [card/vnc.txt](card/vnc.txt) explains
   each line.
4. Card, monitor and network cable into the Pi 4, then the power.

When the monitor stays black, [this list](docs/how-a-pi-4-starts.md#when-nothing-appears-on-the-monitor) says what the green light means.

## Keys

- **Ctrl+Alt+S** shows and hides the panel. The other computer does not get it.
- With two layouts, like `keyboard = us,th`, **Alt+Shift** changes between them. Where the right Alt key is AltGr, use the left one.
- Everything else goes to the other computer, unless `view_only = yes`.

## Not encrypted

What you see and type goes over the network in the clear. Use it in a network that you trust, or with one cable straight to the other
computer (`address = 169.254.10.10/16`).

- The login of a Mac account is encrypted, but nothing proves who asked for it: a false server gets the name and the password.
- An ordinary VNC password has 8 characters at most, and its protection is weak by today's standards.
- `server = find` takes a server that announces itself. An address in `vnc.txt` is safer.
- Whoever has the SD card can read `vnc.txt`.

If you need encryption, use rpi-vnc-boot with a server that offers TLS.

## Read the code

| | |
|---|---|
| [src/pi/main.cpp](src/pi/main.cpp) | our first line of code on the Pi: memory, serial port, settings, then the viewer |
| [src/pi/view.cpp](src/pi/view.cpp) | **the viewer**: finds the server, logs in, shows the picture, and begins again whenever that ends |
| [src/pi/net.cpp](src/pi/net.cpp), [usb.cpp](src/pi/usb.cpp), [screen.cpp](src/pi/screen.cpp) | network, keyboard and mouse, monitor |
| [src/core/rfb.c](src/core/rfb.c), [zrle.c](src/core/zrle.c) | the VNC protocol and its compressed pictures |
| [src/core/auth.c](src/core/auth.c) | logins: VNC password, account of a Mac |
| [src/core/find.c](src/core/find.c) | asks the network which computers offer their screen (mDNS) |
| [src/core/keys.c](src/core/keys.c), [hid.c](src/core/hid.c), [mouse.c](src/core/mouse.c) | from what USB devices say to keys and pointer |
| [src/core/scale.c](src/core/scale.c), [draw.c](src/core/draw.c), [waiting.c](src/core/waiting.c) | fits the picture to the monitor; letters; the words while there is no picture |
| [patches/circle.patch](patches/circle.patch), [tools/qemu.patch](tools/qemu.patch) | what we corrected in Circle and in QEMU |

`src/core` knows nothing about the Pi, so its tests and fuzzers run on any computer: `just test`. `keymaps.c` and `font.c` are made by
scripts in [tools/](tools/). How a Pi 4 gets from the power switch to our program: [docs/how-a-pi-4-starts.md](docs/how-a-pi-4-starts.md).

## What is tested

`just prove` starts new emulated Pis and tries about 60 cases: every pixel of the picture, logins, several sizes of screen and monitor,
keyboard, tablet, cable out and in, a server that stops, hangs, restarts or means harm, a dead network, mistakes in `vnc.txt`, 60
connections one after the other, and a program that hangs (the watchdog starts the Pi again).

**One case still fails:** a hostile server that sends a picture without an end is not refused. The Pi goes on, but shows "Its first
picture is on the way" for as long as that server likes.

**Not proven**
- Anything on a real Pi: the firmware reading this card, the monitor, the Ethernet port, USB devices other than QEMU's, the speed.
- A real Mac. Its login was compared with four other programs and with the documents, but no Mac was asked.
- A mouse (the tests use a tablet, which points at a place), and touchscreens.

## Licence

GPL-3.0-or-later. The parts of the image and where their sources are: [LICENCES.md](LICENCES.md). Not a product of Raspberry Pi Ltd.
