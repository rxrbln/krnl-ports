# SPDX-License-Identifier: GPL-2.0-only
# Native x86_64 GNU C++ ABI for SuperTuxKart only. Link GNU_RUNTIME before
# KRNL_LIBS, with GNU_LDFLAGS replacing the SDK's default linker flags.
GNU_DIR := $(OUT)/gnu
GNU_CFLAGS := -mno-red-zone -mcmodel=large -fno-pic -fno-pie -ftls-model=local-exec \
	-ffunction-sections -fdata-sections -fno-stack-protector
GNU_CXXFLAGS := -std=gnu++17 $(GNU_CFLAGS)
GNU_SCRIPT := $(filter %.ld,$(KRNL_LDFLAGS))
GNU_DEPS := $(GNU_DIR)/user.ld $(GNU_DIR)/bridge.o $(GNU_DIR)/locale.a
GNU_RUNTIME := $(filter %.o %.a,$(GNU_DEPS)) $(foreach a,libstdc++ libgcc_eh libgcc,$(shell gcc -print-file-name=$(a).a))
# C locale functions use ordinary C semantics. The extra locale_t argument
# is passed in a trailing register on x86_64. No glibc gconv code is linked.
GNU_LDFLAGS := $(subst $(GNU_SCRIPT),$(GNU_DIR)/user.ld,$(KRNL_LDFLAGS)) --eh-frame-hdr \
	--defsym=_nl_global_locale=_nl_C_locobj --defsym=__wcsmbs_gconv_fcts_c=0 \
	--defsym=__strtof_l=strtof --defsym=__strtod_l=strtod --defsym=strtold_l=strtold \
	--defsym=__strcoll_l=strcmp --defsym=__wcscoll_l=wcscmp --defsym=__strftime_l=strftime \
	--defsym=__isoc23_strtoul=strtoul --defsym=__isoc23_strtol=strtol --defsym=__isoc23_strtoll=strtoll \
	--defsym=__isoc23_sscanf=sscanf --defsym=__isoc99_sscanf=sscanf

$(GNU_DIR)/user.ld: $(GNU_SCRIPT) $(P)/gnu/eh.sed
	@mkdir -p $(@D)
	sed -f $(P)/gnu/eh.sed $< > $@

$(GNU_DIR)/bridge.o: $(P)/gnu/bridge.c $(P)/gnu/runtime.mk
	@mkdir -p $(@D)
	$(KRNL_CC) $(GNU_CFLAGS) -D_GNU_SOURCE -O2 -c $< -o $@

# libstdc++ accesses glibc's C locale tables directly. Take the matching
# tables and read-only accessors from the host without pulling in its libc.
GNU_LIBC := $(shell gcc -print-file-name=libc.a)
GNU_CATEGORIES := address collate ctype identification measurement messages monetary name numeric paper telephone time
GNU_TABLES := $(foreach c,$(GNU_CATEGORIES),C-$(c).o lc-$(c).o) C_name.o xlocale.o \
	nl_langinfo_l.o wcfuncs_l.o wctype_l.o iswctype_l.o
$(GNU_DIR)/locale.a: $(GNU_LIBC) $(P)/gnu/runtime.mk
	@mkdir -p $(@D)/tables
	cd $(@D)/tables && $(KRNL_AR) x $(GNU_LIBC) $(GNU_TABLES) && $(KRNL_AR) rcs ../$(@F) $(GNU_TABLES)

# Run the resulting binary on krnl with the text fixture as argv[1].
.PHONY: gnu-smoke
gnu-smoke: $(GNU_DIR)/smoke $(GNU_DIR)/test.txt
$(GNU_DIR)/test.txt:
	@mkdir -p $(@D)
	echo test123 > $@
$(GNU_DIR)/smoke: $(P)/gnu/smoke.cc $(P)/abi.c $(P)/abi.map $(GNU_DEPS)
	$(KRNL_CXX) $(GNU_CXXFLAGS) -O2 -c $< -o $@.o
	llvm-objcopy --redefine-syms=$(P)/abi.map $@.o
	$(KRNL_CC) $(KRNL_CFLAGS) -O2 -c $(P)/abi.c -o $@-abi.o
	$(KRNL_LD) $(GNU_LDFLAGS) -o $@ $@.o $@-abi.o $(GNU_RUNTIME) $(KRNL_LIBS)
