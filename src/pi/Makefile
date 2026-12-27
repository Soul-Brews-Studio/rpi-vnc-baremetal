# Makes kernel8-rpi4.img in the current directory. Called by ../../build, which says where everything is: LAB, CIRCLEHOME, ZLIB
CORE = auth cat desk find hid keymaps keys mouse paint rfb scale settings shapes shell text waiting zrle
PI = art main net screen usb view
INFLATE = adler32 inffast inflate inftrees zutil

OBJS = $(addsuffix .o, $(PI) $(CORE) $(INFLATE) $(EXTRA))
LIBS = $(foreach lib, usb input fs net sched, $(CIRCLEHOME)/lib/$(lib)/lib$(lib).a) $(CIRCLEHOME)/lib/libcircle.a

VPATH = $(LAB)/src/pi:$(LAB)/src/core:$(ZLIB)
EXTRAINCLUDE = -I $(ZLIB) -DNO_GZIP
C_STANDARD = -std=gnu11
WARNINGS = -Wall -Wextra -Wno-unused-parameter

include $(CIRCLEHOME)/Rules.mk
-include $(DEPS)

# The pictures: from JPEG to what src/core/paint.c reads
ART = cable.art look.art connect.art
art.o: EXTRAINCLUDE += -I .
art.o: $(ART)
%.art: $(LAB)/src/art/%.jpg $(LAB)/tools/make-art.py
	python3 $(LAB)/tools/make-art.py $< $@
