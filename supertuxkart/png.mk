# SPDX-License-Identifier: GPL-2.0-only
PNG_TAR := $(DIST)/libpng1.6_1.6.59.orig.tar.gz
ZLIB_TAR := $(DIST)/zlib_1.3.dfsg+really1.3.2.orig.tar.gz
PNG_DIR := $(OUT)/libpng
ZLIB_DIR := $(OUT)/zlib
PNG_INCLUDES := -I$(PNG_DIR) -I$(ZLIB_DIR)
PNG_FLAGS := $(KRNL_CFLAGS) $(PNG_INCLUDES) -std=gnu11 -O2 -MMD -MP
PNG_OBJS := $(addprefix $(PNG_DIR)/,png.o pngerror.o pngget.o pngmem.o pngpread.o pngread.o \
	pngrio.o pngrtran.o pngrutil.o pngset.o pngtrans.o pngwio.o pngwrite.o pngwtran.o pngwutil.o)
ZLIB_OBJS := $(addprefix $(ZLIB_DIR)/,adler32.o compress.o crc32.o deflate.o gzclose.o gzlib.o gzread.o \
	gzwrite.o infback.o inffast.o inflate.o inftrees.o trees.o uncompr.o zutil.o)

$(PNG_TAR):
	mkdir -p $(@D)
	curl -fL -o $@ https://deb.debian.org/debian/pool/main/libp/libpng1.6/$(@F)

$(ZLIB_TAR):
	mkdir -p $(@D)
	curl -fL -o $@ https://deb.debian.org/debian/pool/main/z/zlib/$(@F)

$(PNG_DIR)/.ready: $(PNG_TAR) $(P)/png.mk
	echo "2540302a1844ad2b2b501977abecfa850f265f97b78f065a712ab4074a89f5b5  $<" | sha256sum -c
	rm -rf $(PNG_DIR)
	mkdir -p $(PNG_DIR)
	tar -xzf $< --strip-components=1 -C $(PNG_DIR)
	cp $(PNG_DIR)/scripts/pnglibconf.h.prebuilt $(PNG_DIR)/pnglibconf.h
	touch $@

$(ZLIB_DIR)/.ready: $(ZLIB_TAR) $(P)/png.mk
	echo "7b6903eb019983987b7112eccf90f1703f1c6c0e0cede36564bf611d19ca579d  $<" | sha256sum -c
	rm -rf $(ZLIB_DIR)
	mkdir -p $(ZLIB_DIR)
	tar -xzf $< --strip-components=1 -C $(ZLIB_DIR)
	touch $@

$(PNG_OBJS): $(PNG_DIR)/.ready $(ZLIB_DIR)/.ready
	$(KRNL_CC) $(PNG_FLAGS) -c $(@:.o=.c) -o $@

$(ZLIB_OBJS): $(ZLIB_DIR)/.ready
	$(KRNL_CC) $(PNG_FLAGS) -DZ_HAVE_UNISTD_H -c $(@:.o=.c) -o $@

$(OUT)/libz.a: $(ZLIB_OBJS)
	$(KRNL_AR) rcs $@ $^

$(OUT)/libpng.a: $(PNG_OBJS)
	$(KRNL_AR) rcs $@ $^

-include $(PNG_OBJS:.o=.d) $(ZLIB_OBJS:.o=.d)
