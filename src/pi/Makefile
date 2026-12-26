# Makes kernel8-rpi4.img in the current directory. Called by ../../build, which says where everything is: LAB, CIRCLEHOME, ZLIB
CORE = auth draw find font hid keymaps keys mouse rfb scale settings text waiting zrle
PI = main net screen usb view
INFLATE = adler32 inffast inflate inftrees zutil

OBJS = $(addsuffix .o, $(PI) $(CORE) $(INFLATE) $(EXTRA))
LIBS = $(foreach lib, usb input fs net sched, $(CIRCLEHOME)/lib/$(lib)/lib$(lib).a) $(CIRCLEHOME)/lib/libcircle.a

VPATH = $(LAB)/src/pi:$(LAB)/src/core:$(ZLIB)
EXTRAINCLUDE = -I $(ZLIB) -DNO_GZIP
C_STANDARD = -std=gnu11
WARNINGS = -Wall -Wextra -Wno-unused-parameter

include $(CIRCLEHOME)/Rules.mk
-include $(DEPS)
