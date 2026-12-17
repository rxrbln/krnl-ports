# Yamagi Quake II for krnl
# SPDX-License-Identifier: GPL-2.0-only

include $(SDK)

ifneq ($(ARCH),x86_64)
$(error yquake2 requires ARCH=x86_64)
endif
ifeq ($(wildcard $(KRNL)/user/libsdl3/sdl3.mk),)
$(error See yquake2/README.md for the required krnl SDL3 and POSIX changes)
endif
ifeq ($(wildcard $(SDL3_SRC)/include/SDL3/SDL.h),)
$(error Set SDL3_SRC to an SDL release-3.4.22 source tree)
endif

VERSION := a3647d661f9df3834794cbbdb01ef78fc0217a70
TAR := $(DIST)/yquake2-$(VERSION).tar.gz
URL := https://codeload.github.com/yquake2/yquake2/tar.gz/$(VERSION)
SHA256 := 006ecdb148d400edbd592e2d9aa80d3d074f82a1f004f4657808693ffb183ede
SRC := $(OUT)/src
PATCHES := $(sort $(wildcard $(P)/patches/*.patch))
SDL3 := $(abspath $(SDL3_SRC))
SDL3_LIB := $(KRNL)/build/$(ARCH)/libSDL3.a
LIBS := $(SDL3_LIB) $(filter-out %/libSDL.a,$(KRNL_LIBS))

.DELETE_ON_ERROR:
all: $(OUT)/yquake2

$(TAR):
	mkdir -p $(@D)
	curl -fL -o $@ $(URL)

# Read the source lists only after unpacking, including on the first build.
$(OUT)/.unpacked: $(PATCHES) $(P)/port.mk $(TAR)
	echo "$(SHA256)  $(TAR)" | sha256sum -c --quiet
	rm -rf $(SRC) && mkdir -p $(SRC)
	tar -xzf $(TAR) --strip-components=1 -C $(SRC)
	for p in $(PATCHES); do patch -s --batch --forward --fuzz=0 -p1 -d $(SRC) < $$p || exit 1; done
	touch $@
include $(OUT)/.unpacked

# Ask krnl to refresh its own SDL3 archive, which is not yet in sdk.mk.
.PHONY: FORCE
$(SDL3_LIB): FORCE
	$(MAKE) -C $(KRNL) ARCH=$(ARCH) SDL3_SRC=$(SDL3) build/$(ARCH)/libSDL3.a

YQ_DIR := $(OUT)/obj
YQ_SRC := $(SRC)/src
YQ_FLAGS := $(KRNL_CFLAGS) -std=gnu11 -I$(KRNL)/user/libsdl3 -I$(SDL3)/include -MMD -MP -O2 -fno-strict-aliasing -fwrapv -ffp-contract=off \
 -I$(YQ_SRC) -DYQ2ARCH=\"$(ARCH)\" -DYQ2OSTYPE=\"krnl\" -DUSE_SDL3 -DNOUNCRYPT
YQ_SHARED := common/shared/shared.c
YQ_HUNK := backends/unix/shared/hunk.c
YQ_CLIENT := $(filter-out client/input/sdl2.c client/vid/glimp_sdl2.c,$(patsubst $(YQ_SRC)/%,%,\
 $(foreach dir,client client/curl client/input client/menu client/sound client/vid common common/shared \
 common/unzip common/unzip/miniz server,$(wildcard $(YQ_SRC)/$(dir)/*.c)))) \
 backends/generic/misc.c backends/unix/system.c backends/unix/main.c \
 backends/unix/network.c backends/unix/signalhandler.c $(YQ_HUNK)
YQ_GAME := $(patsubst $(YQ_SRC)/%,%,$(wildcard $(YQ_SRC)/game/*.c $(YQ_SRC)/game/monster/*/*.c \
 $(YQ_SRC)/game/player/*.c $(YQ_SRC)/game/savegame/*.c $(YQ_SRC)/common/shared/*.c))
YQ_REFRESH := $(patsubst $(YQ_SRC)/%,%,$(wildcard $(YQ_SRC)/client/refresh/files/*.c)) \
 $(YQ_SHARED) common/md4.c $(YQ_HUNK)
YQ_SOFT := $(YQ_REFRESH) $(patsubst $(YQ_SRC)/%,%,$(wildcard $(YQ_SRC)/client/refresh/soft/*.c))
YQ_GL1 := $(YQ_REFRESH) $(patsubst $(YQ_SRC)/%,%,$(wildcard $(YQ_SRC)/client/refresh/gl1/*.c))
YQ_GL3 := $(YQ_REFRESH) $(patsubst $(YQ_SRC)/%,%,$(wildcard $(YQ_SRC)/client/refresh/gl3/*.c)) \
 client/refresh/gl3/glad/src/glad.c
$(YQ_DIR)/client/refresh/gl3/%.o: private YQ_FLAGS += -I$(YQ_SRC)/client/refresh/gl3/glad/include
YQ_OBJS := $(addprefix $(YQ_DIR)/,$(sort $(YQ_CLIENT:.c=.o) $(YQ_GAME:.c=.o) $(YQ_SOFT:.c=.o) $(YQ_GL1:.c=.o) $(YQ_GL3:.c=.o)))
YQ_ENGINE := $(addprefix $(YQ_DIR)/,$(YQ_CLIENT:.c=.o) platform.o game.o soft.o gl1.o gl3.o)

$(YQ_DIR)/backends/unix/main.o: private YQ_FLAGS += -D__krnl__ -Dmain=YQ_Main
$(YQ_DIR)/backends/unix/system.o: private YQ_FLAGS += -D_POSIX_MONOTONIC_CLOCK=1 -include $(P)/platform.h
$(YQ_DIR)/backends/unix/network.o: private YQ_FLAGS += -include $(P)/net.h
$(YQ_DIR)/backends/generic/misc.o: private YQ_FLAGS += -include unistd.h
$(YQ_DIR)/client/vid/vid.o: private YQ_FLAGS += -DSys_IsFile=YQ_HasRenderer

$(YQ_OBJS): $(YQ_DIR)/%.o: $(YQ_SRC)/%.c
$(YQ_DIR)/platform.o: $(P)/platform.c
$(YQ_DIR)/probe.o: $(P)/probe.c
$(YQ_OBJS) $(YQ_DIR)/platform.o $(YQ_DIR)/probe.o: $(OUT)/.unpacked $(SDK) $(KRNL_HEADERS)
	@mkdir -p $(@D)
	$(KRNL_CC) $(YQ_FLAGS) -c $(firstword $(filter %.c,$^)) -o $@

# Localize definitions after the partial link. Each module has its own copy
# of shared code and data, just as it would with a dynamic loader.
$(YQ_DIR)/game.o: $(addprefix $(YQ_DIR)/,$(YQ_GAME:.c=.o))
	$(KRNL_LD) -r -o $@.tmp $^
	llvm-objcopy --keep-global-symbol=GetGameAPI $@.tmp $@
$(YQ_DIR)/soft.o: $(addprefix $(YQ_DIR)/,$(YQ_SOFT:.c=.o))
	$(KRNL_LD) -r -o $@.tmp $^
	llvm-objcopy --keep-global-symbol=GetRefAPI $@.tmp $@

$(YQ_DIR)/gl1.o: $(addprefix $(YQ_DIR)/,$(YQ_GL1:.c=.o))
	$(KRNL_LD) -r -o $@.tmp $^
	llvm-objcopy --keep-global-symbol=GetRefAPI --redefine-sym GetRefAPI=GetGL1RefAPI --keep-global-symbol=GetGL1RefAPI $@.tmp $@

$(YQ_DIR)/gl3.o: $(addprefix $(YQ_DIR)/,$(YQ_GL3:.c=.o)) $(P)/gl3.ld
	$(KRNL_LD) -r -T $(P)/gl3.ld -o $@.tmp $(filter %.o,$^)
	llvm-objcopy --keep-global-symbol=GetRefAPI --redefine-sym GetRefAPI=GetGL3RefAPI --keep-global-symbol=GetGL3RefAPI \
	 --keep-global-symbol=__yq_gl3_start --keep-global-symbol=__yq_gl3_end $@.tmp $@

$(OUT)/yqtest.elf: private YQ_WRAP := --wrap=SDL_RenderPresent --wrap=SDL_GL_SwapWindow
$(OUT)/yqtest.elf: $(YQ_DIR)/probe.o
$(OUT)/yquake2.elf $(OUT)/yqtest.elf: $(YQ_ENGINE) $(LIBS) $(SDK)
	$(KRNL_LD) $(KRNL_LDFLAGS) $(YQ_WRAP) -o $@ $(filter %.o %.a,$^)

$(OUT)/yquake2: $(OUT)/yquake2.elf
	llvm-strip -o $@ $<

-include $(YQ_OBJS:.o=.d) $(YQ_DIR)/platform.d $(YQ_DIR)/probe.d

YQ2_RENDERER ?= soft
.PHONY: test-yquake2 run-yquake2
test-yquake2: $(OUT)/yqtest.elf
run-yquake2: $(OUT)/yquake2.elf
test-yquake2 run-yquake2:
	@test -f "$(YQ2_DATA)/pak0.pak" || { echo "Set YQ2_DATA to the baseq2 directory"; exit 1; }
	$(MAKE) -C $(KRNL) ARCH=$(ARCH) INTERACTIVE=1 build/x86_64-efi/esp/EFI/BOOT/BOOTX64.EFI build/x86_64/disk.img
	KRNL=$(KRNL) OUT=$(OUT) python3 $(P)/test.py --renderer "$(YQ2_RENDERER)" $(if $(filter run-yquake2,$@),--play) "$(YQ2_DATA)"
