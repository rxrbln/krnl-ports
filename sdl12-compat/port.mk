# sdl12-compat over the sdl2-compat port: $(OUT)/lib/libSDL.a, $(OUT)/include and the test programs in $(OUT)/test
# Copyright (C) 2026 René Rebe <rene@exactco.de>
# SPDX-License-Identifier: GPL-2.0-only

include $(SDK)

VERSION := 1.2.78
TAR     := $(DIST)/sdl12-compat-$(VERSION).tar.gz
URL     := https://github.com/libsdl-org/sdl12-compat/releases/download/release-$(VERSION)/sdl12-compat-$(VERSION).tar.gz
SHA256  := bdc5277cf3a8ae18c7493a7d4d0867c53439a9e5a661133dcf1f2eb0b9ddca4d
SRC     := $(OUT)/src
OBJ     := $(OUT)/obj
PATCHES := $(sort $(wildcard $(P)/patches/*.patch))
SDL2    := $(BUILD)/sdl2-compat

# The headers of SDL 1.2 come before krnl's own <SDL/SDL.h>. krnl's libGL declares the GL extensions and has no GLU.
CFLAGS    := $(KRNL_CFLAGS) -std=gnu11 -Os -I$(OUT)/include -I$(OUT)/include/SDL -DNO_SDL_GLU -DNO_SDL_GLEXT -MMD -MP
LIBCFLAGS := $(KRNL_CFLAGS) -std=gnu11 -Os -I$(SDL2)/include -I$(SDL2)/include/SDL2 -I$(SRC)/src -D__krnl__ -MMD -MP
LIBS      := $(OUT)/lib/libSDL.a $(filter-out $(KRNL_SDL_LIB),$(KRNL_LIBS))
TESTS     := $(addprefix $(OUT)/test/,sdl12smoke sdl12gray sdl12auto)

# The programs of sdl12-compat that run without a person: one process each
PROBES    := testver testplatform testvidinfo testkeys testerror testfile testiconv testblitspeed testsem testtimer
AUTO_OBJS := $(addprefix $(OBJ)/test/,$(addsuffix .o,runner fixtures $(PROBES)))

.DELETE_ON_ERROR:
all: $(OUT)/lib/libSDL.a $(TESTS)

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

$(OUT)/.headers: $(OUT)/.unpacked
	rm -rf $(OUT)/include && mkdir -p $(OUT)/include
	cp -r $(SRC)/include/SDL $(OUT)/include/
	touch $@

$(OBJ)/SDL12_compat.o: $(SRC)/src/SDL12_compat.c $(OUT)/.headers $(SDL2)/lib/libSDL2.a $(SDK)
	@mkdir -p $(@D)
	$(KRNL_CC) $(LIBCFLAGS) -c $< -o $@

# sdl2-compat under the names KRNL2_SDL_*, next to the KRNL_SDL_* of SDL3, so that the names of SDL 1.2 stay free
$(OBJ)/private.a: $(SDL2)/lib/libSDL2.a
	@mkdir -p $(@D)
	llvm-nm --defined-only -g -j $< | awk '/^SDL_/ {print $$1, "KRNL2_" $$1}' | sort -u > $(OBJ)/private.syms
	llvm-objcopy --redefine-syms=$(OBJ)/private.syms $< $@

$(OUT)/lib/libSDL.a: $(OBJ)/SDL12_compat.o $(OBJ)/private.a
	@mkdir -p $(@D)
	rm -f $@ && $(KRNL_AR) qcsL $@ $^

$(OBJ)/test/%.o: $(SRC)/test/%.c $(OUT)/.headers $(SDK)
	@mkdir -p $(@D)
	$(KRNL_CC) $(CFLAGS) $(PROBEFLAGS) -c $< -o $@

$(OBJ)/test/%.o: $(P)/test/%.c $(OUT)/.headers $(SDK)
	@mkdir -p $(@D)
	$(KRNL_CC) $(CFLAGS) -Wall -Wextra -Werror -c $< -o $@

# Each probe has its own main and ThreadFunc
$(addprefix $(OBJ)/test/,$(addsuffix .o,$(PROBES))): PROBEFLAGS = -Dmain=$(basename $(@F))_main -DThreadFunc=$(basename $(@F))_thread

$(OBJ)/test/runner.o: $(P)/test/automation.c $(OUT)/.headers $(SDK)
	@mkdir -p $(@D)
	$(KRNL_CC) $(CFLAGS) -DSDL12_PROBES='$(foreach name,$(PROBES),PROBE($(name)))' -Wall -Wextra -Werror -c $< -o $@

$(OBJ)/test/fixtures.o: $(P)/test/fixtures.S $(OUT)/.unpacked $(SDK)
	@mkdir -p $(@D)
	$(KRNL_CC) $(KRNL_CFLAGS) -I$(SRC)/test -c $< -o $@

$(OUT)/test/sdl12smoke.elf: $(OBJ)/test/smoke.o
$(OUT)/test/sdl12gray.elf: $(OBJ)/test/graywin.o
$(OUT)/test/sdl12auto.elf: $(AUTO_OBJS)
$(OUT)/test/%.elf: $(LIBS)
	@mkdir -p $(@D)
	$(KRNL_LD) $(KRNL_LDFLAGS) -o $@ $(filter %.o,$^) $(LIBS)

$(OUT)/test/%: $(OUT)/test/%.elf
	llvm-strip -o $@ $<

-include $(OBJ)/SDL12_compat.d $(AUTO_OBJS:.o=.d) $(OBJ)/test/smoke.d $(OBJ)/test/graywin.d
