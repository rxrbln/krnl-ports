# sdl2-compat over the sdl3 port: $(OUT)/lib/libSDL2.a, $(OUT)/include and the test programs in $(OUT)/test
# Copyright (C) 2026 René Rebe <rene@exactco.de>
# SPDX-License-Identifier: GPL-2.0-only

include $(SDK)

VERSION := 2.32.76
TAR     := $(DIST)/sdl2-compat-$(VERSION).tar.gz
URL     := https://github.com/libsdl-org/sdl2-compat/releases/download/release-$(VERSION)/sdl2-compat-$(VERSION).tar.gz
SHA256  := 36494b2094f0db24abdc8881c00ac584dc2e2b610d32cb2ffcd6aeac61eea936
SRC     := $(OUT)/src
OBJ     := $(OUT)/obj
PATCHES := $(sort $(wildcard $(P)/patches/*.patch))
SDL3    := $(BUILD)/sdl3

# Programs of SDL2 see only its headers, the library itself also those of SDL3
CFLAGS   := $(KRNL_CFLAGS) -std=gnu11 -Os -I$(OUT)/include -I$(OUT)/include/SDL2 -MMD -MP
LIBCFLAGS := $(KRNL_CFLAGS) -std=gnu11 -Os -I$(SDL3)/include -I$(SRC)/src -D__krnl__ -DDYNAPI_NEEDS_DLOPEN -MMD -MP
LIBS     := $(OUT)/lib/libSDL2.a $(filter-out $(KRNL_SDL_LIB),$(KRNL_LIBS))
TESTS    := $(addprefix $(OUT)/test/,sdl2smoke sdl2chess sdl2auto)

.DELETE_ON_ERROR:
all: $(OUT)/lib/libSDL2.a $(TESTS)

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

# The configuration of krnl takes the place of SDL_config.h, which knows only the systems it lists
$(OUT)/.headers: $(OUT)/.unpacked $(P)/include/SDL_config.h
	rm -rf $(OUT)/include && mkdir -p $(OUT)/include
	cp -r $(SRC)/include/SDL2 $(OUT)/include/
	cp $(P)/include/SDL_config.h $(OUT)/include/SDL2/
	touch $@

$(OUT)/objs.mk: $(OUT)/.unpacked
	{ printf 'TEST_SRCS :='; ls $(SRC)/src/test/SDL_test_*.c $(SRC)/test/testautomation*.c | tr '\n' ' '; echo; } > $@

-include $(OUT)/objs.mk

AUTO_OBJS := $(patsubst $(SRC)/%.c,$(OBJ)/%.o,$(TEST_SRCS)) $(OBJ)/test/launcher.o

$(OBJ)/sdl2_compat.o: $(SRC)/src/sdl2_compat.c $(OUT)/.headers $(SDL3)/lib/libSDL3.a $(SDK)
	@mkdir -p $(@D)
	$(KRNL_CC) $(LIBCFLAGS) -c $< -o $@

# SDL3 under the names KRNL_SDL_*, its own calls included, so that the names of SDL2 stay free
$(OBJ)/private.a: $(SDL3)/lib/libSDL3.a
	@mkdir -p $(@D)
	llvm-nm --defined-only -g -j $< | awk '/^SDL_/ {print $$1, "KRNL_" $$1}' | sort -u > $(OBJ)/private.syms
	llvm-objcopy --redefine-syms=$(OBJ)/private.syms $< $@

$(OUT)/lib/libSDL2.a: $(OBJ)/sdl2_compat.o $(OBJ)/private.a
	@mkdir -p $(@D)
	rm -f $@ && $(KRNL_AR) qcsL $@ $^

$(OBJ)/%.o: $(SRC)/%.c $(OUT)/.headers $(SDK)
	@mkdir -p $(@D)
	$(KRNL_CC) $(CFLAGS) $(TESTFLAGS) -c $< -o $@

$(OBJ)/test/%.o: $(P)/test/%.c $(OUT)/.headers $(SDK)
	@mkdir -p $(@D)
	$(KRNL_CC) $(CFLAGS) -Wall -Wextra -Werror -c $< -o $@

$(OBJ)/test/launcher.o: $(P)/test/automation.c $(OUT)/.headers $(SDK)
	@mkdir -p $(@D)
	$(KRNL_CC) $(CFLAGS) -Wall -Wextra -Werror -c $< -o $@

$(AUTO_OBJS): TESTFLAGS := -DHAVE_LIBC=1 -DSIZEOF_VOIDP=__SIZEOF_POINTER__
$(OBJ)/test/testautomation.o: TESTFLAGS += -Dmain=SDL2_AutomationMain

$(OUT)/test/sdl2smoke.elf: $(OBJ)/test/smoke.o
$(OUT)/test/sdl2chess.elf: $(OBJ)/test/testdrawchessboard.o
$(OUT)/test/sdl2auto.elf: $(AUTO_OBJS)
$(OUT)/test/%.elf: $(LIBS)
	@mkdir -p $(@D)
	$(KRNL_LD) $(KRNL_LDFLAGS) -o $@ $(filter %.o,$^) $(LIBS)

$(OUT)/test/%: $(OUT)/test/%.elf
	llvm-strip -o $@ $<

-include $(OBJ)/sdl2_compat.d $(AUTO_OBJS:.o=.d) $(OBJ)/test/smoke.d $(OBJ)/test/testdrawchessboard.d
