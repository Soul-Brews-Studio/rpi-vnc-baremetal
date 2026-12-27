# rpi-vnc-baremetal

A Raspberry Pi 4, or a Raspberry Pi 3 Model A+, that shows the screen of another computer, and nothing else. There is no Linux on it, and no
other operating system: one program of 2 or 3 MB, most of it pictures of a cat, drives the network, the monitor and the USB ports itself.

![The remote screen on the emulated Pi, with a panel for CPU, memory and network](https://raw.githubusercontent.com/wiki/Soul-Brews-Studio/rpi-vnc-baremetal/proof/panel.png)

**It has only run on an emulated Raspberry Pi 4 Model B and an emulated Raspberry Pi 3 Model A+ (QEMU).** Nobody has tried it on a real one
yet, neither on a Pi 4 nor on an A+, and nobody has reviewed the code independently. The Wi-Fi chip in the emulator is a model that we wrote
ourselves: that the real one works with this program is not shown. When commands on their way to the chip get lost, the program tries again, as
long as it takes; how often that happens on a real board is not known. [What was tested, with pictures and logs](https://github.com/Soul-Brews-Studio/rpi-vnc-baremetal/wiki/What-was-tested)

| | this one | [rpi-vnc-boot](https://github.com/Soul-Brews-Studio/rpi-vnc-boot) |
|---|---|---|
| Under the viewer | nothing: [Circle](https://github.com/rsta2/circle), a C++ library, is part of the program | Raspberry Pi OS Lite, 64 bit |
| Remote picture in the emulator (Pi 4), without the time of the firmware | 2 to 6 seconds; Pi 3 A+, which has to join a Wi-Fi network first: 7 to 13 | 31 to 40 seconds |
| Image, compressed | 5.5 MB with xz, for both boards; there is no download, `just build` makes it | 624 MB |
| Models | Pi 4 Model B, Pi 3 Model A+; one card for both | Pi 3 and 4 emulated; the base image supports more |
| Network | Pi 4: cable. Pi 3 A+: Wi-Fi, WPA2 with a password at 2.4 GHz; not tried: networks with WPA2 and WPA3 together | cable or Wi-Fi |
| Encryption (TLS), SSH | no | yes |

A real Pi runs its own firmware before our program starts. How long that takes was not measured.

## Try it without a Pi

You need Linux on a 64-bit x86 processor, with git, Python and a current docker that has buildx. [just](https://just.systems) is only for
the short commands: each recipe is one line around `./build`, `./run` or `./prove`.

```
just build     # everything from the sources; the first time it also compiles QEMU
just up        # an emulated Pi 4, a test computer, and a link to the Pi's screen
just server desktop      # the test computer shows windows to type and draw in
just cable out           # pull the network cable, and look at what the Pi says
just rm
just up pi3a             # an emulated Pi 3 A+, in a Wi-Fi network of its own
just wifi up=off         # switch that network off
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
   A Pi 3 A+ also needs `wifi`, `wifi_password` and `wifi_country`: Wi-Fi is its only network.
4. Card and network cable into the Pi 4, or only the card into the Pi 3 A+. The A+ has one USB socket: for a keyboard and a mouse it needs a
   USB hub. On the Pi 4 the monitor goes into the socket marked HDMI0 (next to the power socket). Then the power.

The monitor shows a message until the picture is there.
[When it stays black, or says why there is no picture](https://github.com/Soul-Brews-Studio/rpi-vnc-baremetal/wiki/When-it-does-not-work)

**Keys:** Ctrl+Alt+S shows and hides the panel; S is the key where a US keyboard has it. With two layouts, like `keyboard = us,th`,
Alt+Shift changes between them; where the right Alt key is AltGr, use the left one. Everything else goes to the other computer, unless
`view_only = yes`.

**The desktop:** Ctrl+Alt+D goes from the remote screen to the desktop of Cat Lab OS; the connection stays, and "Show it" goes back at once.
It has windows, a dock and a menu for the mouse, and the first icon tells about the cable (Pi 4) or the Wi-Fi (Pi 3 A+); Tab, arrows, Enter
and Esc work, too. Nothing that you do there reaches the other computer. With `desktop = yes` the desktop stays after the start until you
ask for the remote screen.

## Not encrypted

What you see and type goes over the network in the clear. Use it in a network that you trust, or with one cable straight to the other
computer (`address = 169.254.10.10/16`).

- The login of a Mac account is encrypted, but nothing proves who asked for it: a false server gets the name and the password.
- An ordinary VNC password has 8 characters at most, and its protection is weak by today's standards.
- `server = find` takes a server that announces itself. An address in `vnc.txt` is safer.
- Whoever has the SD card can read `vnc.txt`, also the password of the Wi-Fi.
- WPA2 protects the way through the air, and only that. This version joins no Wi-Fi network without a password.

If you need encryption, use rpi-vnc-boot with a server that offers TLS.

## Read the code

| | |
|---|---|
| [src/pi/main.cpp](src/pi/main.cpp) | our first line of code on the Pi: memory, serial port, settings, then the viewer |
| [src/pi/view.cpp](src/pi/view.cpp) | **the viewer**: finds the server, logs in, shows the picture, and begins again whenever that ends |
| [src/pi/net.cpp](src/pi/net.cpp), [usb.cpp](src/pi/usb.cpp), [screen.cpp](src/pi/screen.cpp) | network, keyboard and mouse, monitor |
| [src/pi/wifi.cpp](src/pi/wifi.cpp) | Wi-Fi, only in the program for the Pi 3 A+ |
| [src/core/rfb.c](src/core/rfb.c), [zrle.c](src/core/zrle.c) | the VNC protocol and its compressed pictures |
| [src/core/auth.c](src/core/auth.c) | logins: VNC password, account of a Mac |
| [src/core/find.c](src/core/find.c) | asks the network which computers offer their screen (mDNS) |
| [src/core/keys.c](src/core/keys.c), [hid.c](src/core/hid.c), [mouse.c](src/core/mouse.c) | from what USB devices say to keys and pointer |
| [src/core/scale.c](src/core/scale.c), [waiting.c](src/core/waiting.c) | fits the picture to the monitor; the words while there is no picture |
| [src/core/shell.c](src/core/shell.c) | the desktop under a hand: where its windows and buttons are, and what a click does |
| [src/core/desk.c](src/core/desk.c), [paint.c](src/core/paint.c) | **Cat Lab OS**, the look: windows, dock, panel; smooth letters, glass, shadows and pictures, without any graphics library |
| [patches/](patches/), [tools/qemu.patch](tools/qemu.patch) | what we corrected in Circle and in QEMU |
| [patches/pi3/](patches/pi3), [tools/qemu/](tools/qemu) | the same for the Pi 3 A+, and the emulated Wi-Fi chip with its access point |

`src/core` knows nothing about the Pi, so its tests and fuzzers run on any computer: `just test`. `just prove` tries the finished image on
new emulated Pis, more than 200 cases for the two boards in about 15 minutes (`just prove pi3a`: only the Pi 3 A+). `keymaps.c` and `shapes.c` are made by scripts in [tools/](tools/).

Longer texts are in the [wiki](https://github.com/Soul-Brews-Studio/rpi-vnc-baremetal/wiki):
[how a Pi 4 starts](https://github.com/Soul-Brews-Studio/rpi-vnc-baremetal/wiki/How-a-Pi-4-starts),
[why it is built this way](https://github.com/Soul-Brews-Studio/rpi-vnc-baremetal/wiki/Why-it-is-built-this-way),
[what we changed in Circle and QEMU](https://github.com/Soul-Brews-Studio/rpi-vnc-baremetal/wiki/What-we-changed-in-Circle-and-QEMU).

## Licence

GPL-3.0-or-later. The parts of the image and where their sources are: [LICENCES.md](LICENCES.md); the card has the licence texts.
Not a product of Raspberry Pi Ltd.
