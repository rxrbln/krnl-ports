# TyrQuake (NetQuake with OpenGL) for krnl: $(OUT)/tyr-glquake
# Copyright (C) 2026 René Rebe <rene@exactco.de>
# SPDX-License-Identifier: GPL-2.0-only

include $(SDK)

VERSION := 0.71
TAR     := $(DIST)/tyrquake-$(VERSION).tar.gz
URL     := https://disenchant.net/files/engine/tyrquake-$(VERSION).tar.gz
SHA256  := ccdfed38e6258af4778b9f03f6a9e9d323b00548927aba7e7afb0959d8f263d3
SRC     := $(OUT)/src
PATCHES := $(sort $(wildcard $(P)/patches/*.patch))

.DELETE_ON_ERROR:
all: $(OUT)/tyr-glquake

$(TAR):
	mkdir -p $(@D)
	curl -fL -o $@ $(URL)

$(OUT)/.unpacked: $(PATCHES) $(P)/port.mk | $(TAR)
	echo "$(SHA256)  $(TAR)" | sha256sum -c --quiet
	rm -rf $(SRC) && mkdir -p $(SRC)
	tar -xzf $(TAR) --strip-components=1 -C $(SRC)
	for p in $(PATCHES); do patch -s -p1 -d $(SRC) < $$p || exit 1; done
	touch $@

# Quake's own Makefile knows neither krnl's headers nor its flags, so every change of them starts a new build directory.
TYR = $(MAKE) -C $(SRC) USE_SDL=Y CD_TARGET=null USE_X86_ASM=N TARGET_OS=UNIX TARGET_UNIX=linux SDL_CFLAGS= SDL_LIBS= \
	BUILD_DIR=$(OUT)/obj CC="$(KRNL_CC) $(KRNL_CFLAGS) -O2 -w"

$(OUT)/objs.mk: $(OUT)/.unpacked $(SDK) $(KRNL_HEADERS)
	rm -rf $(OUT)/obj
	{ printf 'OBJS :='; $(TYR) -s -n bin/tyr-glquake | grep -o '$(OUT)/obj/nqgl/[a-z0-9_]*\.o' | sort -u | tr '\n' ' '; echo; } > $@

-include $(OUT)/objs.mk

$(OUT)/tyr-glquake.elf: $(OUT)/objs.mk $(KRNL_LIBS)
	$(if $(OBJS),,$(error no objects of Quake found))
	+$(TYR) -s $(OBJS)
	$(KRNL_LD) $(KRNL_LDFLAGS) -o $@ $(OBJS) $(KRNL_LIBS)

$(OUT)/tyr-glquake: $(OUT)/tyr-glquake.elf
	llvm-strip -o $@ $<
