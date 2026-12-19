# SPDX-License-Identifier: GPL-2.0-only
include $(SDK)
ifneq ($(ARCH),x86_64)
$(error q3a requires ARCH=x86_64)
endif
REV := dbe4ddb10315479fc00086f08e25d968b4b43c49
TAR := $(DIST)/q3a-$(REV).tar.gz
SHA256 := 47909c23bb4a63b92dbe98bbabd5e98e66c0038493b0d1fa62ceabff388baecc
SRC := $(OUT)/src/code
PATCHES := $(sort $(wildcard $(P)/patches/*.patch))
.DELETE_ON_ERROR:
all: $(OUT)/q3a

$(TAR):
	mkdir -p $(@D)
	curl -fL -o $@ https://codeload.github.com/id-Software/Quake-III-Arena/tar.gz/$(REV)

$(OUT)/sources.mk: $(PATCHES) $(P)/port.mk $(TAR)
	echo "$(SHA256)  $(TAR)" | sha256sum -c --quiet
	rm -rf $(OUT)/src && mkdir -p $(OUT)/src
	tar -xzf $(TAR) --strip-components=1 -C $(OUT)/src
	for p in $(PATCHES); do patch -s -p1 -d $(OUT)/src < $$p || exit 1; done
	cd $(SRC) && echo SOURCES := client/*.c server/sv_*.c botlib/*.c renderer/*.c qcommon/*.c game/q_math.c game/q_shared.c jpeg-6/*.c > $@

-include $(OUT)/sources.mk
FILES := $(filter-out jpeg-6/jcapistd.c jpeg-6/jmemansi.c jpeg-6/jmemdos.c jpeg-6/jmemname.c jpeg-6/jpegtran.c jpeg-6/jload.c server/sv_rankings.c qcommon/vm_x86.c qcommon/vm_ppc%.c,$(SOURCES))
OBJ := $(addprefix $(OUT)/obj/,$(FILES:.c=.o) sys.o gl.o)
VPATH := $(SRC) $(P)
$(OUT)/obj/botlib/%.o: EXTRA := -DBOTLIB
$(OUT)/obj/%.o: %.c $(OUT)/sources.mk $(SDK) $(KRNL_HEADERS)
	@mkdir -p $(@D)
	@$(KRNL_CC) $(KRNL_CFLAGS) -std=gnu89 -O2 -fno-strict-aliasing -fcommon -w $(EXTRA) -D__linux__ -I$(SRC) -c $< -o $@

$(OUT)/q3a.elf: $(OBJ) $(KRNL_LIBS)
	$(KRNL_LD) $(KRNL_LDFLAGS) -o $@ $(OBJ) $(KRNL_LIBS)

$(OUT)/q3a: $(OUT)/q3a.elf
	llvm-strip -o $@ $<
