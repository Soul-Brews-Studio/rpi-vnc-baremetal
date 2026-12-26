# rpi-vnc-baremetal

A Raspberry Pi 4 that shows the screen of another computer, and nothing else: power on, and a second later there it is. No Linux, no
operating system at all. One program of about 600 KB talks to the network port, the monitor and the USB ports itself.

It does the same as [rpi-vnc-boot](https://github.com/Soul-Brews-Studio/rpi-vnc-boot), which does it with Raspberry Pi OS.

**Work in progress.** It runs on an emulated Raspberry Pi 4 Model B (QEMU). Nobody has tried it on a real one yet.
