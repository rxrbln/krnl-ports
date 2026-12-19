# Programs of others for krnl: make ARCH=x86_64 [KRNL=<krnl tree>] [tyrquake ...]
# Copyright (C) 2026 René Rebe <rene@exactco.de>
# SPDX-License-Identifier: GPL-2.0-only

ARCH  ?= x86_64
KRNL  ?= ..
PORTS := tyrquake sdl3 sdl2-compat sdl12-compat

TOP   := $(CURDIR)
SDK   := $(abspath $(KRNL))/build/$(ARCH)/sdk.mk
OUT   := $(TOP)/build/$(ARCH)
DIST  := $(TOP)/distfiles

.PHONY: all clean sdk $(PORTS)
all: $(PORTS)

# krnl writes its compiler, flags and libraries into sdk.mk
sdk:
	$(MAKE) -C $(KRNL) ARCH=$(ARCH) sdk

# Each port has its rules in <port>/port.mk, with these variables: OUT, DIST, SDK, P (the port's directory) and BUILD, where
# the ports it builds on have their results (BUILD/<port>).
$(PORTS) supertuxkart: sdk
	$(MAKE) -f $@/port.mk ARCH=$(ARCH) SDK=$(SDK) OUT=$(OUT)/$@ DIST=$(DIST) P=$(TOP)/$@ BUILD=$(OUT)

# What a port builds on
.PHONY: supertuxkart libcxx
supertuxkart: sdl2-compat libcxx
libcxx: sdk
	$(MAKE) -C $(KRNL) ARCH=$(ARCH) build/$(ARCH)/libcxx.a

sdl2-compat: sdl3
sdl12-compat: sdl2-compat

clean:
	rm -rf build
