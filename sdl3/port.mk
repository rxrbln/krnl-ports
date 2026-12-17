# SDL 3 with a krnl backend: $(OUT)/lib/libSDL3.a, $(OUT)/include and the test programs in $(OUT)/test
# Copyright (C) 2026 René Rebe <rene@exactco.de>
# SPDX-License-Identifier: GPL-2.0-only

include $(SDK)

VERSION := 3.4.22
TAR     := $(DIST)/SDL3-$(VERSION).tar.gz
URL     := https://github.com/libsdl-org/SDL/releases/download/release-$(VERSION)/SDL3-$(VERSION).tar.gz
SHA256  := 60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
SRC     := $(OUT)/src
OBJ     := $(OUT)/obj
PATCHES := $(sort $(wildcard $(P)/patches/*.patch))

# The parts of SDL that krnl has, or the dummy drivers in their place
SUBDIRS := atomic audio audio/krnl camera camera/dummy cpuinfo dialog dialog/dummy events filesystem filesystem/krnl \
	filesystem/posix gpu haptic haptic/dummy hidapi io io/generic joystick joystick/dummy libm loadso/dummy locale \
	locale/dummy main main/generic misc misc/dummy power process process/dummy render render/software sensor \
	sensor/dummy stdlib storage storage/generic thread thread/pthread time time/unix timer timer/unix tray tray/dummy \
	video video/krnl video/yuv2rgb

INCLUDES := -I$(OUT)/include -I$(SRC)/include/build_config -I$(SRC)/src -DSDL_PLATFORM_PRIVATE=1 -MMD -MP
CFLAGS   := $(KRNL_CFLAGS) -std=gnu11 -Os $(INCLUDES)
CXXFLAGS := $(KRNL_CXXFLAGS) -Os -Wall -Wextra -Werror $(INCLUDES)
LIBS     := $(OUT)/lib/libSDL3.a $(filter-out $(KRNL_SDL_LIB),$(KRNL_LIBS))
TESTS    := $(addprefix $(OUT)/test/,sdl3smoke sdl3clear sdl3auto)

.DELETE_ON_ERROR:
all: $(OUT)/lib/libSDL3.a $(TESTS)

$(TAR):
	mkdir -p $(@D)
	curl -fL -o $@ $(URL)

$(OUT)/.unpacked: $(PATCHES) $(P)/port.mk | $(TAR)
	echo "$(SHA256)  $(TAR)" | sha256sum -c --quiet
	rm -rf $(SRC) $(OBJ) $(OUT)/include && mkdir -p $(SRC)
	tar -xzf $(TAR) --strip-components=1 -C $(SRC)
	for p in $(PATCHES); do patch -s -p1 -d $(SRC) < $$p || exit 1; done
	touch $@

# The sources exist once unpacked
$(SRC)/%: | $(OUT)/.unpacked
	@test -e $@

# The headers for programs: SDL's own and the wide character types krnl's libc lacks
$(OUT)/.headers: $(OUT)/.unpacked $(P)/include/wchar.h
	rm -rf $(OUT)/include && mkdir -p $(OUT)/include
	cp -r $(SRC)/include/SDL3 $(P)/include/wchar.h $(OUT)/include/
	touch $@

# The source lists are known after unpacking
$(OUT)/objs.mk: $(OUT)/.unpacked
	{ printf 'LIB_SRCS :='; for d in $(SRC)/src $(addprefix $(SRC)/src/,$(SUBDIRS)); do ls $$d/*.c $$d/*.cc 2>/dev/null; done | tr '\n' ' '; echo; \
	printf 'TESTLIB_SRCS :='; ls $(SRC)/src/test/*.c | tr '\n' ' '; echo; \
	printf 'AUTO_SRCS :='; ls $(SRC)/test/testautomation*.c | tr '\n' ' '; echo; } > $@

-include $(OUT)/objs.mk

obj = $(patsubst $(SRC)/%,$(OBJ)/%.o,$(1))
LIB_OBJS     := $(call obj,$(LIB_SRCS))
TESTLIB_OBJS := $(call obj,$(TESTLIB_SRCS))
AUTO_OBJS    := $(call obj,$(AUTO_SRCS))

$(OBJ)/%.c.o: $(SRC)/%.c $(OUT)/.headers $(SDK)
	@mkdir -p $(@D)
	$(KRNL_CC) $(CFLAGS) $(WARN) -c $< -o $@

$(OBJ)/%.cc.o: $(SRC)/%.cc $(OUT)/.headers $(SDK)
	@mkdir -p $(@D)
	$(KRNL_CXX) $(CXXFLAGS) -c $< -o $@

$(foreach o,$(LIB_OBJS),$(if $(findstring /krnl/,$(o)),$(o))): WARN := -Wall -Wextra -Werror
$(AUTO_OBJS): CFLAGS += -DHAVE_BUILD_CONFIG

$(OUT)/lib/libSDL3.a: $(LIB_OBJS)
	$(if $(LIB_OBJS),,$(error no objects of SDL found))
	@mkdir -p $(@D)
	rm -f $@ && $(KRNL_AR) rcs $@ $^

$(OBJ)/test/smoke.o: $(P)/test/smoke.c $(OUT)/.headers $(SDK)
	@mkdir -p $(@D)
	$(KRNL_CC) $(CFLAGS) -Wall -Wextra -Werror -c $< -o $@

$(OUT)/test/sdl3smoke.elf: $(OBJ)/test/smoke.o
$(OUT)/test/sdl3clear.elf: $(OBJ)/examples/renderer/01-clear/clear.c.o
$(OUT)/test/sdl3auto.elf: $(AUTO_OBJS) $(TESTLIB_OBJS)
$(OUT)/test/%.elf: $(LIBS)
	@mkdir -p $(@D)
	$(KRNL_LD) $(KRNL_LDFLAGS) -o $@ $(filter %.o,$^) $(LIBS)

$(OUT)/test/%: $(OUT)/test/%.elf
	llvm-strip -o $@ $<

-include $(LIB_OBJS:.o=.d) $(TESTLIB_OBJS:.o=.d) $(AUTO_OBJS:.o=.d) $(OBJ)/test/smoke.d $(OBJ)/examples/renderer/01-clear/clear.c.d
