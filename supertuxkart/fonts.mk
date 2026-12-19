# SPDX-License-Identifier: GPL-2.0-only
# Include after png.mk. FreeType's PNG support is needed by Noto Color Emoji.
FT_TAR := $(DIST)/freetype_2.14.3+dfsg.orig.tar.xz
HB_TAR := $(DIST)/harfbuzz_10.2.0.orig.tar.xz
FT_DIR := $(OUT)/freetype
HB_DIR := $(OUT)/harfbuzz
FONT_INCLUDES := -I$(FT_DIR)/include -I$(HB_DIR)/include
FONT_HEADERS := $(FT_DIR)/.ready $(HB_DIR)/.ready
FONT_LIBS := $(OUT)/libharfbuzz.a $(OUT)/libfreetype.a
FT_SOURCES := autofit/autofit base/ftbase base/ftbbox base/ftbdf base/ftbitmap \
	base/ftcid base/ftdebug base/ftfstype base/ftgasp base/ftglyph base/ftgxval \
	base/ftinit base/ftmm base/ftotval base/ftpatent base/ftpfr base/ftstroke \
	base/ftsynth base/ftsystem base/fttype1 base/ftwinfnt bdf/bdf bzip2/ftbzip2 \
	cache/ftcache cff/cff cid/type1cid gzip/ftgzip lzw/ftlzw pcf/pcf pfr/pfr \
	psaux/psaux pshinter/pshinter psnames/psnames raster/raster sdf/sdf sfnt/sfnt \
	smooth/smooth svg/svg truetype/truetype type1/type1 type42/type42 winfonts/winfnt
FT_OBJS := $(addprefix $(FT_DIR)/src/,$(addsuffix .o,$(FT_SOURCES)))

$(FT_TAR):
	mkdir -p $(@D)
	curl -fL -o $@ https://deb.debian.org/debian/pool/main/f/freetype/$(@F)

$(HB_TAR):
	mkdir -p $(@D)
	curl -fL -o $@ https://deb.debian.org/debian/pool/main/h/harfbuzz/$(@F)

$(FT_DIR)/.ready: $(FT_TAR) $(P)/fonts.mk
	echo "dc1bec263a6fffa436029efe6428f601d6b1a0b800837508ee3e49bbab8f1006  $<" | sha256sum -c
	mkdir -p $(@D)
	tar -xJf $< --strip-components=1 -C $(@D)
	touch $@

$(HB_DIR)/.ready: $(HB_TAR) $(P)/fonts.mk
	echo "620e3468faec2ea8685d32c46a58469b850ef63040b3565cde05959825b48227  $<" | sha256sum -c
	mkdir -p $(@D)/include
	tar -xJf $< --strip-components=1 -C $(@D)
	ln -sfn ../src $(@D)/include/harfbuzz
	touch $@

$(FT_OBJS): $(FT_DIR)/.ready $(PNG_DIR)/.ready $(ZLIB_DIR)/.ready
	$(KRNL_CC) $(KRNL_CFLAGS) -O2 -std=gnu11 -I$(FT_DIR)/include $(PNG_INCLUDES) \
		-DFT2_BUILD_LIBRARY -DFT_CONFIG_OPTION_SYSTEM_ZLIB -DFT_CONFIG_OPTION_USE_PNG \
		-MMD -MP -c $(@:.o=.c) -o $@

$(OUT)/libfreetype.a: $(FT_OBJS)
	$(KRNL_AR) rcs $@ $^

-include $(FT_OBJS:.o=.d)

# Use the upstream amalgamation and its C API. HarfBuzz uses the host C++
# headers for templates only. Its external calls resolve to krnl libc.
$(HB_DIR)/harfbuzz.o: $(FONT_HEADERS)
	$(KRNL_CXX) -std=gnu++17 -mno-red-zone -mcmodel=large -fno-pic -fno-pie \
		-ffunction-sections -fdata-sections -ftls-model=local-exec -fno-builtin \
		-fno-exceptions -fno-rtti -fno-use-cxa-atexit -fno-c++-static-destructors \
		-DNDEBUG -Os -DHAVE_FREETYPE -DHAVE_PTHREAD -DHB_NO_ATEXIT -DHB_NO_GETENV \
		-DHB_NO_MMAP -DHB_NO_SETLOCALE -I$(FT_DIR)/include -c $(HB_DIR)/src/harfbuzz.cc -o $@
	llvm-objcopy --redefine-sym __isoc23_strtol=strtol --redefine-sym __isoc23_strtoul=strtoul $@

$(OUT)/libharfbuzz.a: $(HB_DIR)/harfbuzz.o
	$(KRNL_AR) rcs $@ $^
