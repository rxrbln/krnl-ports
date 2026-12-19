# SPDX-License-Identifier: GPL-2.0-only
include $(SDK)
SRC := $(OUT)/src
TAR := $(DIST)/SuperTuxKart-1.5-src.tar.gz
SHA := 33cf8841e4ff4082d80b9248014295bbbea61d14683e86dff100e3ab8f7b27cb
.DELETE_ON_ERROR:
.PHONY: all binary
all: $(OUT)/.ready
	$(MAKE) -f $(P)/port.mk binary

$(TAR):
	mkdir -p $(@D)
	curl -fL -o $@ https://github.com/supertuxkart/stk-code/releases/download/1.5/$(@F)

$(OUT)/.ready: $(TAR) $(P)/bullet/no-rtti.patch $(P)/irr.patch
	echo "$(SHA)  $(TAR)" | sha256sum -c
	rm -rf $(SRC)
	mkdir -p $(SRC)
	tar -xzf $(TAR) --strip-components=1 -C $(SRC)
	patch -s -p1 -d $(SRC) < $(P)/bullet/no-rtti.patch
	sed -i 's/\r$$//' $(addprefix $(SRC)/lib/irrlicht/source/Irrlicht/,CFileSystem.cpp CIrrDeviceSDL.cpp CGUIFileOpenDialog.cpp)
	patch -s -p1 -d $(SRC) < $(P)/irr.patch
	touch $@

IRRXML_FLAGS := -I$(SRC)/lib/irrlicht/include
include $(P)/bullet.mk
STKFLAGS := $(KRNL_CXXFLAGS) $(BULLET_INCLUDES) $(IRRXML_FLAGS) -I$(P)/xml -I$(P)/compat \
	-I$(SRC)/src -I$(SRC)/lib/graphics_engine/include -DNDEBUG -O2 -MMD -MP
$(OUT)/quad.o: $(SRC)/src/tracks/quad.cpp
	$(KRNL_CXX) $(STKFLAGS) -c $< -o $@
$(OUT)/vec3.o: $(SRC)/src/utils/vec3.cpp
	$(KRNL_CXX) $(STKFLAGS) -c $< -o $@

-include $(OUT)/quad.d $(OUT)/vec3.d
include $(P)/jpeg.mk
include $(P)/png.mk
include $(P)/irr.mk

# Keep the reduced on-device test data separate from the full installation.
LIGHTHOUSE := $(SRC)/data/tracks/lighthouse
SHARED := city_checker stk_greyMetal_a stk_lightGrayMetal_a stktex_generic_concreteA stktex_waterLily_a
binary: $(OUT)/lighthouse/.ready
$(OUT)/lighthouse/.ready: $(OUT)/.ready $(P)/port.mk
	mkdir -p $(@D)
	cp $(LIGHTHOUSE)/scene.xml $(LIGHTHOUSE)/quads.xml $(LIGHTHOUSE)/lighthouse_track.spm \
		$(LIGHTHOUSE)/*.png $(LIGHTHOUSE)/*.jpg \
		$(addprefix $(SRC)/data/textures/,$(addsuffix .png,$(SHARED))) $(@D)/
	touch $@
ifeq ($(ARCH),x86_64)
include $(P)/game.mk
include $(P)/demo.mk
endif
