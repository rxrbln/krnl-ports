# SPDX-License-Identifier: GPL-2.0-only
# IJG JPEG 9f, with the in-memory allocator (no temporary files).
JPEG_TAR := $(DIST)/jpegsrc.v9f.tar.gz
JPEG_SHA := 04705c110cb2469caa79fb71fba3d7bf834914706e9641a4589485c1f832565b
JPEG_DIR := $(OUT)/jpeg
JPEG_INCLUDES := -I$(JPEG_DIR)
JPEG_SOURCES := jaricom jcapimin jcapistd jcarith jccoefct jccolor jcdctmgr \
	jchuff jcinit jcmainct jcmarker jcmaster jcomapi jcparam jcprepct \
	jcsample jctrans jdapimin jdapistd jdarith jdatadst jdatasrc jdcoefct \
	jdcolor jddctmgr jdhuff jdinput jdmainct jdmarker jdmaster jdmerge \
	jdpostct jdsample jdtrans jerror jfdctflt jfdctfst jfdctint jidctflt \
	jidctfst jidctint jquant1 jquant2 jutils jmemmgr jmemnobs
JPEG_OBJECTS := $(addprefix $(JPEG_DIR)/,$(addsuffix .o,$(JPEG_SOURCES)))

$(JPEG_TAR):
	mkdir -p $(@D)
	curl -fL -o $@ https://www.ijg.org/files/$(@F)

$(JPEG_DIR)/jconfig.h: $(JPEG_TAR) $(P)/jpeg.mk
	echo "$(JPEG_SHA)  $(JPEG_TAR)" | sha256sum -c
	mkdir -p $(@D)
	tar -xzf $(JPEG_TAR) --strip-components=1 -C $(@D)
	cp $(@D)/jconfig.txt $@

$(JPEG_OBJECTS): $(JPEG_DIR)/%.o: $(JPEG_DIR)/jconfig.h
	$(KRNL_CC) $(KRNL_CFLAGS) -std=gnu11 -O2 -MMD -MP -c $(JPEG_DIR)/$*.c -o $@

$(OUT)/libjpeg.a: $(JPEG_OBJECTS)
	rm -f $@
	$(KRNL_AR) rcs $@ $^

-include $(JPEG_OBJECTS:.o=.d)
