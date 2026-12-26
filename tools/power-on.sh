#!/usr/bin/env bash
# Does what the firmware of a Raspberry Pi 4 does, then becomes the Pi: reads config.txt on the SD card, and takes our program, vnc.txt
# and the device tree from there, as they are now.
#   power-on.sh WxH        the size that the monitor asks for
set -euo pipefail
cd /pi
rm -f qmp.sock vnc.txt cmdline.txt
card() { mcopy -n -o -i card.img@@4M "::$1" .; }
setting() { tr -d '\r' < config.txt | sed -n "s/^$1[ =]//p" | tail -1; }
must() { [ "$2" = "$3" ] || { echo "config.txt: $1 is \"$2\", and has to be $3" > qemu.log; exit 1; }; }
card config.txt
kernel=$(setting kernel) tree=bcm2711-rpi-4-b.dtb
read -r settings place <<< "$(setting initramfs)"
# QEMU chooses these places itself, so a mistake would show up on a real Pi only
must arm_64bit "$(setting arm_64bit)" 1
must kernel_address "$(setting kernel_address)" 0x80000                          # where Circle links a program: MEM_KERNEL_START
must "the address behind initramfs" "$place" 0x10000000
card "$kernel"; card "$tree"
card "$settings" 2> /dev/null || settings=                      # the firmware goes on without it, too
card cmdline.txt 2> /dev/null || : > cmdline.txt                # and without this one: a card may be older than it
IFS= read -r -d '' options < cmdline.txt || true                # with the end of its line, if it has one
exec qemu-system-aarch64 -M raspi4b -kernel "$kernel" -dtb "$tree" ${settings:+-initrd "$settings"} -append "$options" \
  -global bcm2835-fb.xres="${1%x*}" -global bcm2835-fb.yres="${1#*x}" \
  -netdev tap,id=cable,ifname=tap0,script=no,downscript=no -net nic,model=bcm2838-genet,netdev=cable,macaddr=00:00:5e:00:53:01 \
  -device qemu-xhci,id=xhci,bus=pcie.1,msi=off,msix=off,p2=1,p3=0 -device usb-hub,bus=xhci.0,port=1 \
  -device usb-kbd,id=keyboard,bus=xhci.0,port=1.1 -device usb-tablet,id=tablet,bus=xhci.0,port=1.2 \
  -serial file:serial.log -display none -vnc "$([ ! -f /pi/only ] || echo 127.0.0.1):1,share=force-shared" \
  -qmp unix:qmp.sock,server=on,wait=off > qemu.log 2>&1
