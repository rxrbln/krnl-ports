# SPDX-License-Identifier: GPL-2.0-only
# Keep the upstream source tree intact for the other port targets.
DEMO_UNITS := main karts/kart_properties_manager modes/world modes/demo_world
DEMO_SRC := $(addprefix $(G)/demo/,$(addsuffix .cpp,$(DEMO_UNITS)))
$(DEMO_SRC) &: $(P)/demo.patch $(OUT)/.ready
	@mkdir -p $(G)/demo/karts $(G)/demo/modes
	@cd $(SRC)/src && cp --parents $(addsuffix .cpp,$(DEMO_UNITS)) $(G)/demo
	patch -s -p1 -d $(G)/demo < $(P)/demo.patch

$(addprefix $(G)/src/,$(addsuffix .o,$(DEMO_UNITS))): $(G)/src/%.o: $(G)/demo/%.cpp $(P)/stage.hpp $(P)/demo.mk
	@mkdir -p $(@D)
	@$(G_CXX) -iquote $(P) -iquote $(dir $(SRC)/src/$*) -c $< -o $@
