#!/usr/bin/env python3
# Writes font.c, the letters of the monitor, out of a console font of 16 x 32 pixels that says which characters it has:
#   apt-get download console-setup-linux && dpkg-deb -x console-setup-linux_*.deb DIR           (Debian 13)
#   tools/make-font.py DIR/usr/share/consolefonts/Uni2-TerminusBold32x16.psf.gz src/core/font.c
import gzip
import hashlib
import os
import struct
import sys

HEAD = """\
The letters of the monitor, 16 x 32 pixels each. Made by tools/make-font.py: do not edit.

From %s in Debian's package console-setup-linux,
SHA-256 %s.
It has the bold letters of Terminus Font. What was changed: only the format. This file is not under the licence of the rest of
the project, but under that of the font:

"""

LICENCE = """\
Copyright (c) 2019 Dimitar Toshkov Zhekov,
with Reserved Font Name "Terminus Font".

This Font Software is licensed under the SIL Open Font License, Version 1.1.
This license is copied below, and is also available with a FAQ at:
http://scripts.sil.org/OFL

-----------------------------------------------------------
SIL OPEN FONT LICENSE Version 1.1 - 26 February 2007
-----------------------------------------------------------

PREAMBLE
The goals of the Open Font License (OFL) are to stimulate worldwide
development of collaborative font projects, to support the font creation
efforts of academic and linguistic communities, and to provide a free and
open framework in which fonts may be shared and improved in partnership
with others.

The OFL allows the licensed fonts to be used, studied, modified and
redistributed freely as long as they are not sold by themselves. The
fonts, including any derivative works, can be bundled, embedded,
redistributed and/or sold with any software provided that any reserved
names are not used by derivative works. The fonts and derivatives,
however, cannot be released under any other type of license. The
requirement for fonts to remain under this license does not apply
to any document created using the fonts or their derivatives.

DEFINITIONS
"Font Software" refers to the set of files released by the Copyright
Holder(s) under this license and clearly marked as such. This may
include source files, build scripts and documentation.

"Reserved Font Name" refers to any names specified as such after the
copyright statement(s).

"Original Version" refers to the collection of Font Software components as
distributed by the Copyright Holder(s).

"Modified Version" refers to any derivative made by adding to, deleting,
or substituting -- in part or in whole -- any of the components of the
Original Version, by changing formats or by porting the Font Software to a
new environment.

"Author" refers to any designer, engineer, programmer, technical
writer or other person who contributed to the Font Software.

PERMISSION & CONDITIONS
Permission is hereby granted, free of charge, to any person obtaining
a copy of the Font Software, to use, study, copy, merge, embed, modify,
redistribute, and sell modified and unmodified copies of the Font
Software, subject to the following conditions:

1) Neither the Font Software nor any of its individual components,
in Original or Modified Versions, may be sold by itself.

2) Original or Modified Versions of the Font Software may be bundled,
redistributed and/or sold with any software, provided that each copy
contains the above copyright notice and this license. These can be
included either as stand-alone text files, human-readable headers or
in the appropriate machine-readable metadata fields within text or
binary files as long as those fields can be easily viewed by the user.

3) No Modified Version of the Font Software may use the Reserved Font
Name(s) unless explicit written permission is granted by the corresponding
Copyright Holder. This restriction only applies to the primary font name as
presented to the users.

4) The name(s) of the Copyright Holder(s) or the Author(s) of the Font
Software shall not be used to promote, endorse or advertise any
Modified Version, except to acknowledge the contribution(s) of the
Copyright Holder(s) and the Author(s) or with their explicit written
permission.

5) The Font Software, modified or unmodified, in part or in whole,
must be distributed entirely under this license, and must not be
distributed under any other license. The requirement for fonts to
remain under this license does not apply to any document created
using the Font Software.

TERMINATION
This license becomes null and void if any of the above conditions are
not met.

DISCLAIMER
THE FONT SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO ANY WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT
OF COPYRIGHT, PATENT, TRADEMARK, OR OTHER RIGHT. IN NO EVENT SHALL THE
COPYRIGHT HOLDER BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
INCLUDING ANY GENERAL, SPECIAL, INDIRECT, INCIDENTAL, OR CONSEQUENTIAL
DAMAGES, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
FROM, OUT OF THE USE OR INABILITY TO USE THE FONT SOFTWARE OR FROM
OTHER DEALINGS IN THE FONT SOFTWARE.
"""


def read(path):
    with open(path, 'rb') as f:
        packed = f.read()
    font = gzip.decompress(packed)
    magic, _, head, flags, count, size, height, width = struct.unpack('<4s7I', font[:32])
    if magic != b'\x72\xb5\x4a\x86' or (width, height, size) != (16, 32, 64) or not flags & 1:
        sys.exit(f'{path}: not a console font (PSF, version 2) of 16 x 32 pixels that says which characters it has')
    end = head + count * size
    shapes = [struct.unpack('>32H', font[at:at + size]) for at in range(head, end, size)]
    characters = {}
    for shape, entry in enumerate(font[end:].split(b'\xff')[:count]):
        for c in entry.split(b'\xfe')[0].decode():               # after 0xfe: letters that are made of several characters
            characters.setdefault(ord(c), shape)
    if ord('?') not in characters or max(characters) > 0xffff:
        sys.exit(f'{path}: draw.c needs a "?", and no character above U+FFFF')
    return hashlib.sha256(packed).hexdigest(), shapes, characters


def lines(entries, n):
    return [''.join(entries[i:i + n]) for i in range(0, len(entries), n)]


def main():
    path, target = sys.argv[1:]
    digest, shapes, characters = read(path)
    out = [f'// {line}'.rstrip() for line in (HEAD % (os.path.basename(path), digest) + LICENCE).splitlines()]
    out += ['#include "core.h"', '']
    out += ['// Each character and the number of its shape, sorted by character']
    out += [f'const int font_characters = {len(characters)};', 'const uint16_t font_character[][2] = {']
    out += ['    ' + line for line in lines([f'{{0x{c:04x},{shape}}},' for c, shape in sorted(characters.items())], 9)]
    out += ['};', '', '// The 32 rows of each shape, from the top; the leftmost pixel is the highest bit']
    out += ['const uint16_t font_shape[][32] = {']
    for number, shape in enumerate(shapes):
        upper, lower = lines([f'0x{row:04x},' for row in shape], 16)
        out += [f'    // {number}', f'    {{{upper}', f'     {lower[:-1]}}},']
    with open(target, 'w', encoding='ascii') as f:
        f.write('\n'.join(out) + '\n};\n')


main()
