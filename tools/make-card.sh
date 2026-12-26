#!/usr/bin/env bash
# In the tool box: puts our program, its settings and the firmware of the Pi 4 on an SD card: /work/out/rpi-vnc-baremetal.img
# The same files make the same image, byte by byte.
set -euo pipefail
cd /work/out
export SOURCE_DATE_EPOCH=1767225600 TZ=UTC
new=$(mktemp -d -p /work)
trap 'rm -r "$new"' EXIT
size=64 start=4                                                # MB: of the partition, and before it
cp /opt/firmware/{start4.elf,fixup4.dat,bcm2711-rpi-4-b.dtb,LICENCE.broadcom,COPYING.linux} kernel8-rpi4.img "$new"
for f in /lab/card/*; do sed 's/$/\r/' "$f" > "$new/${f##*/}"; done                    # Windows shows them as lines, too
sed 's/$/\r/' /lab/LICENCES.md > "$new/LICENCES.txt"
chmod 644 "$new"/*
touch -d @$SOURCE_DATE_EPOCH "$new"/*

truncate -s $((size + start))M "$new.img"
printf 'label: dos\nlabel-id: 0x56434e34\n%d, %d, c, *\n' $((start * 2048)) $((size * 2048)) | sfdisk -q "$new.img"
partition=$new.img@@${start}M
mformat -i "$partition" -F -c 1 -T $((size * 2048)) -h 16 -s 63 -H $((start * 2048)) -N 56434e34 -v RPI-VNC ::
mcopy -m -i "$partition" "$new"/* ::
mv "$new.img" rpi-vnc-baremetal.img
{
  echo "rpi-vnc-baremetal.img: a VNC viewer for the Raspberry Pi 4 Model B, without an operating system"
  sha256sum rpi-vnc-baremetal.img kernel8-rpi4.img
} > rpi-vnc-baremetal.txt
mdir -/ -i rpi-vnc-baremetal.img@@${start}M :: | sed -n '3,$p'
