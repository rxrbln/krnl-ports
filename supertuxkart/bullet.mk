# SPDX-License-Identifier: GPL-2.0-only
# STK carries a modified Bullet. Build the bundled physics sources together.
BULLET_ROOT := $(SRC)/lib/bullet/src
BULLET_INCLUDES := -I$(BULLET_ROOT) -I$(P)/bullet -isystem $(dir $(SDK))../../include/c++
BULLET_SOURCES := $(wildcard $(BULLET_ROOT)/LinearMath/*.cpp \
                            $(BULLET_ROOT)/BulletCollision/*/*.cpp \
                            $(BULLET_ROOT)/BulletDynamics/*/*.cpp)
BULLET_OBJECTS := $(patsubst $(BULLET_ROOT)/%.cpp,$(OUT)/bullet/%.o,$(BULLET_SOURCES))

$(OUT)/bullet/%.o: $(BULLET_ROOT)/%.cpp
	@mkdir -p $(@D)
	$(KRNL_CXX) $(KRNL_CXXFLAGS) $(BULLET_INCLUDES) -O2 -DNDEBUG -MMD -MP -c $< -o $@

$(OUT)/libbullet.a: $(BULLET_OBJECTS)
	rm -f $@
	$(KRNL_AR) rcs $@ $^

-include $(BULLET_OBJECTS:.o=.d)
