# SPDX-License-Identifier: GPL-2.0-only
include $(P)/fonts.mk
include $(P)/gnu/runtime.mk
# Build all game C++ objects with the same exception, RTTI and STL ABI.
G := $(OUT)/game
LIB := $(SRC)/lib
G_SRC := $(shell test ! -d $(SRC) || (cd $(SRC) && find src -name '*.cpp' | sort))
G_SRC := $(filter-out src/online/http_request_curl.cpp,$(G_SRC))
G_LIB := $(patsubst $(SRC)/%,%,$(BULLET_SOURCES)) $(patsubst $(SRC)/%,%,$(wildcard $(LIB)/angelscript/source/*.cpp $(LIB)/libsquish/*.cpp $(LIB)/tinygettext/src/*.cpp $(LIB)/graphics_engine/src/*.cpp))
G_IRR := $(addprefix lib/irrlicht/source/Irrlicht/,$(IRR_FILES:.o=.cpp))
G_C := $(patsubst $(SRC)/%,%,$(wildcard $(LIB)/enet/*.c $(LIB)/mcpp/*.c $(LIB)/graphics_engine/src/*.c)) lib/sheenbidi/Source/SheenBidi.c lib/graphics_utils/mipmap/cpusimd.c lib/graphics_utils/mipmap/imgresize.c
G_CPP := $(G_SRC) $(G_LIB) $(G_IRR)
G_C := $(filter-out lib/mcpp/main_libmcpp.c,$(G_C))
G_OBJ := $(addprefix $(G)/,$(G_CPP:.cpp=.o) $(G_C:.c=.o))
G_FLAGS := $(GNU_CFLAGS) -O1 -DNDEBUG -DDISABLE_SHADERC -DDISABLE_ICONV -DENABLE_IPV6 -DENABLE_CRYPTO_OPENSSL -DNO__IRR_COMPILE_WITH_ZIP_ARCHIVE_LOADER_ -DSUPERTUXKART_VERSION='"1.5"' -DSUPERTUXKART_DATADIR='"."' \
	-I$(SRC)/src $(addprefix -I$(LIB)/,bullet/src tinygettext/include irrlicht/include irrlicht/source/Irrlicht graphics_engine/include graphics_utils mcpp enet/include libsquish angelscript/include sheenbidi/Headers simd_wrapper) \
	-I$(SDL2)/include/SDL2 -I$(SDL2)/include $(PNG_INCLUDES) $(JPEG_INCLUDES) $(FONT_INCLUDES) -MMD -MP
G_CXX := $(KRNL_CXX) -std=gnu++17 -D_GTHREAD_USE_RECURSIVE_MUTEX_INIT_FUNC $(G_FLAGS)
$(G)/lib/mcpp/%.o: G_FLAGS += -DMCPP_LIB -DHAVE_CONFIG_H
$(G)/lib/sheenbidi/Source/SheenBidi.o: G_FLAGS += -DSB_CONFIG_UNITY
$(G)/lib/enet/%.o: G_FLAGS += -DHAS_FCNTL -DHAS_POLL -DHAS_GETNAMEINFO -DHAS_GETADDRINFO -DHAS_GETHOSTBYNAME_R -DHAS_GETHOSTBYADDR_R -DHAS_INET_PTON -DHAS_INET_NTOP -DHAS_MSGHDR_FLAGS -DHAS_SOCKLEN_T
$(G)/%.o: $(SRC)/%.cpp
	@mkdir -p $(@D)
	@$(G_CXX) -c $< -o $@
$(G)/%.o: $(SRC)/%.c
	@mkdir -p $(@D)
	@$(KRNL_CC) $(G_FLAGS) -c $< -o $@

G_OBJ += $(G)/offline/http.o $(G)/offline/network.o $(G)/offline/unavailable.o
-include $(G_OBJ:.o=.d)
$(G_OBJ): $(P)/game.mk $(OUT)/.ready
$(G_OBJ): | $(FONT_HEADERS) $(JPEG_DIR)/jconfig.h $(PNG_DIR)/.ready $(ZLIB_DIR)/.ready
$(G)/offline/%.o: $(P)/offline/%.cpp
	@mkdir -p $(@D)
	$(G_CXX) -c $< -o $@
$(G)/offline/%.o: $(P)/offline/%.c
	@mkdir -p $(@D)
	$(KRNL_CC) $(G_FLAGS) -c $< -o $@
$(G)/abi.o $(G)/entry.o: $(G)/%.o: $(P)/%.c | $(PNG_DIR)/.ready $(ZLIB_DIR)/.ready
	@mkdir -p $(@D)
	$(KRNL_CC) $(KRNL_CFLAGS) $(PNG_INCLUDES) -O2 -c $< -o $@

# Translate only GNU callers. SDK libraries call the native libc directly.
$(G)/combined.o: $(G_OBJ) $(P)/abi.map
	@$(KRNL_LD) -r -o $@ $(G_OBJ)
	llvm-objcopy --redefine-sym main=stk_main --redefine-syms=$(P)/abi.map $@
G_LINK := $(G)/combined.o $(G)/abi.o $(G)/entry.o $(FONT_LIBS) $(OUT)/libpng.a $(OUT)/libz.a $(OUT)/libjpeg.a \
	$(SDL2)/lib/libSDL2.a $(GNU_RUNTIME) $(filter-out $(KRNL_SDL_LIB),$(KRNL_LIBS))
$(OUT)/supertuxkart: $(G_LINK) $(GNU_DEPS) $(P)/game.mk
	$(KRNL_LD) $(GNU_LDFLAGS) --error-limit=0 -o $@ $(G_LINK)
binary: $(OUT)/supertuxkart
