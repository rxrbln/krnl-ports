# Upstream tcpdump with krnl's libpcap
# SPDX-License-Identifier: GPL-2.0-only
include $(SDK)

VERSION := 4.99.7
TAR := $(DIST)/tcpdump-$(VERSION).tar.gz
SHA256 := 8be364e28d3b745ef1459b385cd2f4bc0e1ebad7a5d2ebdf70071d6c9b5b9a54
SRC := $(OUT)/src
PCAP := $(BUILD)/libpcap
COMPAT := $(P)/../libpcap/compat
PATCHES := $(sort $(wildcard $(P)/patches/*.patch))

.DELETE_ON_ERROR:
all: $(OUT)/tcpdump

$(TAR):
	mkdir -p $(@D)
	curl -fL -o $@ https://www.tcpdump.org/release/$(@F)

$(OUT)/sources.mk: $(TAR) $(P)/port.mk $(PATCHES)
	echo "$(SHA256)  $(TAR)" | sha256sum -c --quiet
	rm -rf $(SRC) && mkdir -p $(SRC)
	tar -xzf $(TAR) --strip-components=1 -C $(SRC)
	for p in $(PATCHES); do patch -s -p1 -d $(SRC) < $$p || exit 1; done
	sed -n '/^LIBNETDISSECT_SRC=/,/^$$/p' $(SRC)/Makefile.in > $@

include $(OUT)/sources.mk
SOURCES := tcpdump.c fptype.c $(LIBNETDISSECT_SRC) missing/strlcpy.c missing/strlcat.c missing/strsep.c
OBJ := $(addprefix $(OUT)/obj/,$(SOURCES:.c=.o))

$(OUT)/obj/%.o: $(OUT)/sources.mk $(SDK) $(KRNL_HEADERS) $(P)/config.h $(PCAP)/.prepared \
                $(wildcard $(COMPAT)/*.h $(COMPAT)/*/*.h)
	@mkdir -p $(@D)
	$(KRNL_CC) $(KRNL_CFLAGS) -O2 -I$(P) -I$(COMPAT) -I$(SRC) -I$(PCAP)/include -c $(SRC)/$*.c -o $@

$(OUT)/tcpdump.elf: $(OBJ) $(PCAP)/lib/libpcap.a $(KRNL_LIBS)
	$(KRNL_LD) $(KRNL_LDFLAGS) -o $@ $^

$(OUT)/tcpdump: $(OUT)/tcpdump.elf
	llvm-strip -o $@ $<
