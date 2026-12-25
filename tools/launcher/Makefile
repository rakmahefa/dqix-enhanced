ROOT := $(shell realpath -m -- "$(CURDIR)/../..")
IMGUI_DIR := $(ROOT)/third_party/imgui
BUILD_DIR ?= $(ROOT)/build/launcher
PAYLOAD ?=
CXX ?= c++
PYTHON3 ?= python3
CXXFLAGS ?= -O2 -g
CXXFLAGS += -std=c++17 -Wall -Wextra -Wpedantic -Wno-unused-parameter
LAUNCHER_DIR := $(CURDIR)
ASSETS_DIR := $(LAUNCHER_DIR)/assets
GENERATED_DIR := $(BUILD_DIR)/generated
GENERATED_ASSETS := $(GENERATED_DIR)/assets.cpp
BODY_FONT := $(ROOT)/fonts/small.ttf
ASSET_INPUTS := $(ASSETS_DIR)/launcher-bg.png \
	$(ASSETS_DIR)/fonts/Marcellus-Regular.ttf \
	$(BODY_FONT)

CPPFLAGS += -I"$(IMGUI_DIR)" -I"$(IMGUI_DIR)/backends" -I"$(LAUNCHER_DIR)"

empty :=
space := $(empty) $(empty)
escape_spaces = $(subst $(space),\$(space),$(1))

ifneq ($(strip $(PAYLOAD)),)
PAYLOAD_ABS := $(if $(strip $(PAYLOAD)),$(shell realpath -m -- "$(PAYLOAD)"),)
PAYLOAD_ESC := $(call escape_spaces,$(PAYLOAD_ABS))
SDL_CFLAGS := -I$(PAYLOAD_ESC)/include/SDL2
SDL_LIBS := -L$(PAYLOAD_ESC)/lib -Wl,-rpath,'$$ORIGIN/payload/lib' -lSDL2
else
SDL_CFLAGS := $(shell pkg-config --cflags sdl2)
SDL_LIBS := $(shell pkg-config --libs sdl2)
endif

IMGUI_ESC := $(call escape_spaces,$(IMGUI_DIR))
OBJ_DIR := $(BUILD_DIR)/obj

LAUNCHER_SRC := launcher.cpp
IMGUI_SRCS := \
	$(IMGUI_DIR)/imgui.cpp \
	$(IMGUI_DIR)/imgui_draw.cpp \
	$(IMGUI_DIR)/imgui_tables.cpp \
	$(IMGUI_DIR)/imgui_widgets.cpp \
	$(IMGUI_DIR)/backends/imgui_impl_sdl2.cpp \
	$(IMGUI_DIR)/backends/imgui_impl_sdlrenderer2.cpp

# Object files: one per source, so unchanged ImGui sources are not recompiled.
LAUNCHER_OBJ := $(OBJ_DIR)/launcher.o
ASSET_OBJ := $(OBJ_DIR)/assets.o
IMGUI_OBJS := $(patsubst $(IMGUI_DIR)/%.cpp,$(OBJ_DIR)/imgui/%.o,$(IMGUI_SRCS))
OBJS := $(LAUNCHER_OBJ) $(ASSET_OBJ) $(IMGUI_OBJS)
DEPS := $(OBJS:.o=.d)

TARGET := $(BUILD_DIR)/dqix-launcher
TARGET_ESC := $(call escape_spaces,$(TARGET))

.PHONY: all clean check
all: $(TARGET_ESC)

check:
	@test -f "$(IMGUI_DIR)/imgui.h" || { echo "Dear ImGui submodule is missing. Run: git submodule update --init --recursive"; exit 1; }
	@pkg-config --exists sdl2 || test -n "$(PAYLOAD_ABS)" || { echo "SDL2 development files are missing."; exit 1; }
	@command -v $(PYTHON3) >/dev/null || { echo "$(PYTHON3) is required to embed the launcher artwork and fonts."; exit 1; }

# The background art and the two fonts are compiled into the executable, so a
# release never has to ship them beside the launcher.
$(GENERATED_ASSETS): embed_assets.py assets.h $(ASSET_INPUTS) | check
	$(PYTHON3) embed_assets.py --assets "$(ASSETS_DIR)" --body-font "$(BODY_FONT)" --out "$@"

$(ASSET_OBJ): $(GENERATED_ASSETS)
	@mkdir -p "$(dir $@)"
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c -o "$@" $(GENERATED_ASSETS)

$(TARGET_ESC): $(OBJS) | check
	@mkdir -p "$(BUILD_DIR)"
	$(CXX) $(CXXFLAGS) -o "$@" $(OBJS) $(SDL_LIBS) -pthread
	@chmod 0755 "$@"

# Pattern rules: compile each source to its own object with dependency tracking.
$(OBJ_DIR)/launcher.o: launcher.cpp | check
	@mkdir -p "$(OBJ_DIR)"
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(SDL_CFLAGS) -MMD -MP -c -o "$@" launcher.cpp

$(OBJ_DIR)/imgui/%.o: $(IMGUI_DIR)/%.cpp | check
	@mkdir -p "$(dir $@)"
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(SDL_CFLAGS) -MMD -MP -c -o "$@" "$<"

-include $(DEPS)

clean:
	rm -rf "$(BUILD_DIR)"
