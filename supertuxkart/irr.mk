# SPDX-License-Identifier: GPL-2.0-only
IRR := $(SRC)/lib/irrlicht
GE := $(SRC)/lib/graphics_engine
SDL2 := $(BUILD)/sdl2-compat
IRR_FILES := $(shell test ! -f $(IRR)/CMakeLists.txt || sed -n 's|^source/Irrlicht/\([A-Za-z0-9_]*\)\.cpp.*|\1.o|p' $(IRR)/CMakeLists.txt)
IRR_OBJS := $(addprefix $(OUT)/irr/,$(IRR_FILES))
IRR_FLAGS := $(STKFLAGS) -I$(SDL2)/include/SDL2 -I$(SDL2)/include \
	-I$(IRR)/source/Irrlicht -I$(SRC)/lib/enet/include -I$(SRC)/lib/angelscript/include \
	-I$(SRC)/lib/tinygettext/include $(PNG_INCLUDES) $(JPEG_INCLUDES) \
	-DNO_IRR_COMPILE_WITH_VULKAN_ -DDISABLE_SHADERC -DNO__IRR_COMPILE_WITH_ZIP_ARCHIVE_LOADER_ \
	-include $(P)/compat/irr.hpp
$(OUT)/irr/%.o: $(IRR)/source/Irrlicht/%.cpp $(P)/irr.mk | $(JPEG_DIR)/jconfig.h $(PNG_DIR)/.ready $(ZLIB_DIR)/.ready
	@mkdir -p $(@D)
	$(KRNL_CXX) $(IRR_FLAGS) -c $< -o $@
$(OUT)/glad.o: $(GE)/src/gl.c
	$(KRNL_CC) $(KRNL_CFLAGS) -I$(GE)/include -O2 -c $< -o $@
$(OUT)/libstkirrlicht.a: $(IRR_OBJS) $(OUT)/glad.o
	rm -f $@
	$(KRNL_AR) rcs $@ $^
$(OUT)/track_test.o: $(P)/track_test.cc $(P)/irr.mk
	$(KRNL_CXX) $(IRR_FLAGS) -c $< -o $@
$(OUT)/stk-track-test: $(OUT)/track_test.o $(OUT)/quad.o $(OUT)/vec3.o $(OUT)/libbullet.a $(OUT)/libstkirrlicht.a $(OUT)/libpng.a $(OUT)/libz.a $(OUT)/libjpeg.a $(SDL2)/lib/libSDL2.a $(dir $(SDK))libcxx.a $(filter-out $(KRNL_SDL_LIB),$(KRNL_LIBS))
	$(KRNL_LD) $(KRNL_LDFLAGS) -o $@ $^
binary: $(OUT)/stk-track-test
-include $(IRR_OBJS:.o=.d) $(OUT)/track_test.d
