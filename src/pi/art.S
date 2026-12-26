// The pictures of Cat Lab OS, one behind the other, as tools/make-art.py packs them (see Makefile)
    .section .rodata
    .global art_cable, art_look, art_connect, art_end
art_cable:
    .incbin "cable.art"
art_look:
    .incbin "look.art"
art_connect:
    .incbin "connect.art"
art_end:
