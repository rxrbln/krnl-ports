# Programs of others for krnl: make ARCH=x86_64 [KRNL=<krnl tree>] [tyrquake ...]
# Copyright (C) 2026 René Rebe <rene@exactco.de>
# SPDX-License-Identifier: GPL-2.0-only

ARCH  ?= x86_64
KRNL  ?= ..
PORTS := tyrquake yquake2

TOP   := $(CURDIR)
SDK   := $(abspath $(KRNL))/build/$(ARCH)/sdk.mk
OUT   := $(TOP)/build/$(ARCH)
DIST  := $(TOP)/distfiles

.PHONY: all clean sdk $(PORTS)
# Yamagi needs the optional SDL3 backend on x86_64.
all: $(filter-out yquake2,$(PORTS))
ifeq ($(ARCH),x86_64)
ifneq ($(SDL3_SRC),)
all: yquake2
endif
endif

# krnl writes its compiler, flags and libraries into sdk.mk
sdk:
	$(MAKE) -C $(KRNL) ARCH=$(ARCH) sdk

# Each port has its rules in <port>/port.mk, with these variables: OUT, DIST, SDK, P (the port's directory).
$(PORTS): sdk
	$(MAKE) -f $@/port.mk KRNL=$(abspath $(KRNL)) ARCH=$(ARCH) SDK=$(SDK) OUT=$(OUT)/$@ DIST=$(DIST) P=$(TOP)/$@

clean:
	rm -rf build

.PHONY: test-yquake2 run-yquake2
test-yquake2 run-yquake2: sdk
	$(MAKE) -f yquake2/port.mk KRNL=$(abspath $(KRNL)) ARCH=$(ARCH) SDK=$(SDK) OUT=$(OUT)/yquake2 DIST=$(DIST) P=$(TOP)/yquake2 $@
