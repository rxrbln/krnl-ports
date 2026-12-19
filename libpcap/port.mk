# libpcap with the krnl /net capture backend
# SPDX-License-Identifier: GPL-2.0-only
include $(SDK)

VERSION := 1.11.1
TAR := $(DIST)/libpcap-$(VERSION).tar.gz
SHA256 := 7985b1d20ff82c1e384115038046e0b15034648c6f45c92e08601d4ee1b369ed
SRC := $(OUT)/src
LIB := $(OUT)/lib/libpcap.a
SOURCES := pcap gencode optimize nametoaddr etherent fmtutils pcap-util pcap-new savefile \
           sf-pcap sf-pcapng pcap-common bpf_image bpf_filter bpf_dump scanner grammar \
           missing/strlcpy missing/strlcat
OBJ := $(addprefix $(OUT)/obj/,$(addsuffix .o,$(SOURCES) names pcap-krnl))
FLAGS := -O2 -I$(P) -I$(P)/compat -I$(SRC)
DEPS := $(OUT)/.prepared $(SDK) $(KRNL_HEADERS) $(P)/config.h $(wildcard $(P)/compat/*.h $(P)/compat/*/*.h)

.DELETE_ON_ERROR:
all: $(LIB)

$(TAR):
	mkdir -p $(@D)
	curl -fL -o $@ https://www.tcpdump.org/release/$(@F)

$(OUT)/.prepared: $(TAR) $(P)/port.mk $(P)/patches/krnl.patch
	echo "$(SHA256)  $(TAR)" | sha256sum -c --quiet
	rm -rf $(SRC) && mkdir -p $(SRC) $(OUT)/include
	tar -xzf $(TAR) --strip-components=1 -C $(SRC)
	patch -s -p1 -d $(SRC) < $(P)/patches/krnl.patch
	cd $(SRC) && sed 's/@REENTRANT_PARSER@/%define api.pure/' grammar.y.in > grammar.y && \
		bison -p pcap_ -o grammar.c -d grammar.y && flex -P pcap_ --header-file=scanner.h --nounput -o scanner.c scanner.l
	cp -R $(SRC)/pcap $(SRC)/pcap.h $(SRC)/pcap-bpf.h $(SRC)/pcap-namedb.h $(OUT)/include/
	touch $@

$(OUT)/obj/pcap-krnl.o: $(P)/pcap-krnl.cc $(DEPS)
	@mkdir -p $(@D)
	$(KRNL_CXX) $(KRNL_CXXFLAGS) $(FLAGS) -c $< -o $@

$(OUT)/obj/names.o: $(P)/names.c $(DEPS)
	@mkdir -p $(@D)
	$(KRNL_CC) $(KRNL_CFLAGS) $(FLAGS) -c $< -o $@

$(OUT)/obj/%.o: $(DEPS)
	@mkdir -p $(@D)
	$(KRNL_CC) $(KRNL_CFLAGS) $(FLAGS) -c $(SRC)/$*.c -o $@

$(LIB): $(OBJ)
	mkdir -p $(@D)
	rm -f $@ && $(KRNL_AR) rcs $@ $^
