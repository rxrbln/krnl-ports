# Programs of others for krnl: make ARCH=x86_64 [KRNL=<krnl tree>] [tyrquake ...]
# Copyright (C) 2026 René Rebe <rene@exactco.de>
# SPDX-License-Identifier: GPL-2.0-only

ARCH  ?= x86_64
KRNL  ?= ..
PORTS := tyrquake

TOP   := $(CURDIR)
SDK   := $(abspath $(KRNL))/build/$(ARCH)/sdk.mk
OUT   := $(TOP)/build/$(ARCH)
DIST  := $(TOP)/distfiles

.PHONY: all clean sdk $(PORTS)
all: $(PORTS)

# krnl writes its compiler, flags and libraries into sdk.mk
sdk:
	$(MAKE) -C $(KRNL) ARCH=$(ARCH) sdk

# Each port has its rules in <port>/port.mk, with these variables: OUT, DIST, SDK, P (the port's directory).
$(PORTS): sdk
	$(MAKE) -f $@/port.mk ARCH=$(ARCH) SDK=$(SDK) OUT=$(OUT)/$@ DIST=$(DIST) P=$(TOP)/$@

clean:
	rm -rf build
