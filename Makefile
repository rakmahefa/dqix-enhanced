SHELL := /bin/bash
.SHELLFLAGS := -eu -o pipefail -c
.ONESHELL:
.DEFAULT_GOAL := help
ROOT := $(CURDIR)
empty :=
space := $(empty) $(empty)
escape_spaces = $(subst $(space),\$(space),$(1))
ROM ?=
WORKSPACE ?= $(ROOT)
WORKSPACE_ABS := $(shell realpath -m -- "$(WORKSPACE)")
BUILD_DIR ?= $(WORKSPACE_ABS)/build
# Custom ROM profiles (config/profiles): emulated main RAM, and the limits for a modified game
RAM_MB ?= 4
CUSTOM_ROM ?=
CLEAN_ROM ?=
CLEAN_ABS = $(if $(strip $(CLEAN_ROM)),$(shell realpath -m -- "$(CLEAN_ROM)"))
CLEAN_DIR = $(BUILD_DIR)/clean-extract
GAME_DEFS = -DRECOMP_TRACE -DMAIN_RAM_MB=$(RAM_MB) $(if $(filter 1,$(CUSTOM_ROM)),-DDQIX_CUSTOM_ROM)
GAME_DIR ?= $(WORKSPACE_ABS)/game
ROM_ABS := $(if $(strip $(ROM)),$(shell realpath -m -- "$(ROM)"),)
PYTHON ?= python3
JOBS ?= $(shell getconf _NPROCESSORS_ONLN 2>/dev/null || nproc 2>/dev/null || echo 2)
PAYLOAD ?=
PAYLOAD_ABS := $(if $(strip $(PAYLOAD)),$(shell realpath -m -- "$(PAYLOAD)"),)
SOURCE ?= $(BUILD_DIR)/source
SOURCE_ABS := $(shell realpath -m -- "$(SOURCE)")
EXTRACT_DIR := $(BUILD_DIR)/extract
REGION_DIR := $(BUILD_DIR)/region
RECOMP_DIR := $(BUILD_DIR)/recomp
RECOMP7_DIR := $(BUILD_DIR)/recomp7
ifneq ($(findstring $(space),$(WORKSPACE_ABS)$(BUILD_DIR)$(GAME_DIR)),)
WORKSPACE_HASH := $(shell printf '%s' "$(ROOT)|$(WORKSPACE_ABS)|$(BUILD_DIR)|$(GAME_DIR)" | sha256sum | cut -c1-16)
OBJ_DIR := /tmp/dqix-enhanced-obj-$(shell id -u)-$(WORKSPACE_HASH)
else
OBJ_DIR := $(BUILD_DIR)/obj
endif
ROM_STAMP := $(BUILD_DIR)/.rom-sha256
REGION_FILE := $(BUILD_DIR)/region.txt
ARM9_STAMP := $(BUILD_DIR)/.arm9-recompiler.stamp
ARM7_STAMP := $(BUILD_DIR)/.arm7-recompiler.stamp

ifeq ($(OS),Windows_NT)
GAME_EXE := $(GAME_DIR)/dqix.exe
GAME_CORE := $(GAME_DIR)/dqixcore.dll
else
GAME_EXE := $(GAME_DIR)/dqix
GAME_CORE := $(GAME_DIR)/dqixcore.so
endif

ifeq ($(OS),Windows_NT)
BUILD_OS_ARGS := OS=Windows_NT
GAME_LDFLAGS := -static-libgcc -Wl,--stack,67108864
else
BUILD_OS_ARGS :=
GAME_LDFLAGS := -pthread
endif

ifeq ($(strip $(PAYLOAD_ABS)),)
SDL_CFLAGS ?= $(shell sdl2-config --cflags 2>/dev/null)
SDL_LIBS ?= $(shell sdl2-config --libs 2>/dev/null)
else
SDL_CFLAGS ?= -I$(call escape_spaces,$(PAYLOAD_ABS))/include/SDL2
SDL_LIBS ?= -L$(call escape_spaces,$(PAYLOAD_ABS))/lib -lSDL2
endif

.PHONY: help check-rom extract region recompile-arm9 recompile-arm7 compile assemble build run test launcher screenshots release clean golden golden-check options map ownership
help:
	printf '%s\n' 'DQIX Enhanced — build targets' '' \
	  '  make build ROM=/path/to/dqix.nds [WORKSPACE=/path] [JOBS=N]' \
	  		  '  make test' '  make launcher [PAYLOAD=build/payload]' \
		  '  make screenshots' '  make map' '  make clean [WORKSPACE=/path]' '' \
	  '  make release [PAYLOAD=...] [SOURCE=...] — the product archive and' \
	  '  the separate source archive (payload.py --source-out builds its input).' '' \
	  'Build outputs are written to WORKSPACE/build and WORKSPACE/game.'

check-rom:
	test -n "$(ROM)" || { echo "Set ROM=/path/to/your/DQIX.nds"; exit 2; }
	test -f "$(ROM_ABS)" || { echo "ROM does not exist: $(ROM_ABS)"; exit 2; }
	$(PYTHON) "$(ROOT)/tools/check-rom.py" "$(ROM_ABS)"

extract: check-rom
	mkdir -p "$(BUILD_DIR)"
	rom_hash="$$(sha256sum "$(ROM_ABS)" | awk '{print $$1}')"
	if [[ -s "$(ROM_STAMP)" && "$$(cat "$(ROM_STAMP)")" == "$$rom_hash" && -f "$(EXTRACT_DIR)/arm9/arm9.bin" ]]; then
		echo "== Extraction is up to date"
	else
		echo "== Extracting the game's code"
		rm -rf "$(EXTRACT_DIR)" "$(RECOMP_DIR)" "$(RECOMP7_DIR)" "$(OBJ_DIR)/gen" "$(OBJ_DIR)/gen7"
		mkdir -p "$(EXTRACT_DIR)"
		"$(PYTHON)" "$(ROOT)/tools/extract_rom.py" "$(ROM_ABS)" "$(EXTRACT_DIR)"
		printf '%s\n' "$$rom_hash" > "$(ROM_STAMP)"
		rm -f "$(ARM9_STAMP)" "$(ARM7_STAMP)"
	fi

region: extract
	mkdir -p "$(REGION_DIR)"
	echo "== Mapping ROM region"
	"$(PYTHON)" "$(ROOT)/tools/region.py" "$(ROM_ABS)" "$(EXTRACT_DIR)" "$(REGION_DIR)" > "$(BUILD_DIR)/region.txt.tmp"
	region="$$(cat "$(REGION_FILE)" 2>/dev/null || true)"
	next="$$(cat "$(BUILD_DIR)/region.txt.tmp")"
	if [[ "$$region" != "$$next" ]]; then
		rm -rf "$(RECOMP_DIR)" "$(RECOMP7_DIR)" "$(OBJ_DIR)/gen" "$(OBJ_DIR)/gen7"
		rm -f "$(ARM9_STAMP)" "$(ARM7_STAMP)"
	fi
	mv "$(BUILD_DIR)/region.txt.tmp" "$(REGION_FILE)"
	echo "   Region: $$(cat "$(REGION_FILE)")"

recompile-arm9: region
	needs=0
	if [[ "$(CUSTOM_ROM)" == 1 ]]; then
		[[ -f "$(CLEAN_ABS)" ]] || { echo "A custom ROM build needs CLEAN_ROM=<your untouched cartridge dump>"; exit 1; }
		clean_hash="$$(sha256sum "$(CLEAN_ABS)" | cut -d' ' -f1)"
		if [[ "$$clean_hash" != "$$(cat "$(CLEAN_DIR).sha256" 2>/dev/null || true)" ]]; then
			rm -rf "$(CLEAN_DIR)"
			"$(PYTHON)" "$(ROOT)/tools/extract_rom.py" "$(CLEAN_ABS)" "$(CLEAN_DIR)"
			printf '%s\n' "$$clean_hash" > "$(CLEAN_DIR).sha256"
			needs=1
		fi
	fi
	if [[ ! -f "$(ARM9_STAMP)" || ! -d "$(RECOMP_DIR)" ]]; then needs=1; fi
	if [[ $$needs -eq 0 ]] && find "$(ROOT)/recomp" "$(ROOT)/config" \
		"$(ROOT)/tools/region.py" "$(ROOT)/hle.txt" "$(ROOT)/interpret.txt" \
		"$(ROOT)/patches.txt" "$(ROOT)/tags.txt" "$(ROOT)/wrap.txt" \
		-type f -newer "$(ARM9_STAMP)" -print -quit | grep -q .; then needs=1; fi
	if [[ $$needs -eq 1 ]]; then
		region="$$(cat "$(REGION_FILE)")"
		if [[ "$$region" == "eur" ]]; then cfg="$(REGION_DIR)"; config="$(REGION_DIR)/arm9"
		else cfg="$(ROOT)"; config="$(ROOT)/config/usa/arm9"; fi
		echo "== Recompiling ARM9 to C"
		rm -rf "$(RECOMP_DIR)"
		"$(PYTHON)" "$(ROOT)/recomp/build.py" --extract "$(EXTRACT_DIR)" --config "$$config" \
			--out "$(RECOMP_DIR)" --hle "$$cfg/hle.txt" --interpret "$$cfg/interpret.txt" \
			--patch "$$cfg/patches.txt" --tags "$$cfg/tags.txt" --wrap "$$cfg/wrap.txt" $(if $(filter 1,$(CUSTOM_ROM)),--clean-extract "$(CLEAN_DIR)" --mod-rom "$(ROM_ABS)")
		touch "$(ARM9_STAMP)"
	else
		echo "== ARM9 generated code is up to date"
	fi

recompile-arm7: extract
	needs=0
	if [[ ! -f "$(ARM7_STAMP)" || ! -d "$(RECOMP7_DIR)" ]]; then needs=1; fi
	if [[ $$needs -eq 0 ]] && find "$(ROOT)/recomp/arm7.py" "$(ROOT)/hle7.txt" \
		-type f -newer "$(ARM7_STAMP)" -print -quit | grep -q .; then needs=1; fi
	if [[ $$needs -eq 1 ]]; then
		echo "== Recompiling ARM7 to C"
		rm -rf "$(RECOMP7_DIR)"
		"$(PYTHON)" "$(ROOT)/recomp/arm7.py" --extract "$(EXTRACT_DIR)" \
			--out "$(RECOMP7_DIR)" --hle "$(ROOT)/hle7.txt"
		touch "$(ARM7_STAMP)"
	else
		echo "== ARM7 generated code is up to date"
	fi

compile: recompile-arm9 recompile-arm7
	echo "== Compiling the native game and multiplayer core"
	mkdir -p "$(GAME_DIR)" "$(OBJ_DIR)"
	$(MAKE) -C "$(ROOT)" -f "$(ROOT)/build.mk" \
		GEN="$(RECOMP_DIR)" GEN7="$(RECOMP7_DIR)" OBJ="$(OBJ_DIR)" \
		FRONTEND=sdl OUT="$(GAME_EXE)" CORE="$(GAME_CORE)" \
		CC="$(CC)" CFLAGS="-O1 -w" DEFS="$(GAME_DEFS)" PIC=-fPIC \
		SDL_CFLAGS="$(SDL_CFLAGS)" SDL_LIBS="$(SDL_LIBS)" \
		$(BUILD_OS_ARGS) LDFLAGS="$(GAME_LDFLAGS)" \
		-j$(JOBS) "$(GAME_EXE)" core

assemble: compile
	echo "== Assembling the game folder"
	mkdir -p "$(GAME_DIR)/data" "$(GAME_DIR)/skins" "$(GAME_DIR)/fonts"
	rm -rf "$(GAME_DIR)/data/code"
	cp -a "$(EXTRACT_DIR)" "$(GAME_DIR)/data/code"
	if ! cmp -s "$(ROM_ABS)" "$(GAME_DIR)/data/dqix.nds"; then cp "$(ROM_ABS)" "$(GAME_DIR)/data/dqix.nds"; fi
	cp "$(ROOT)"/skins/*.png "$(ROOT)"/skins/*.txt "$(GAME_DIR)/skins/" 2>/dev/null || true
	cp "$(ROOT)"/fonts/* "$(GAME_DIR)/fonts/" 2>/dev/null || true
	for src in "$(ROOT)/extras/wfc" "$(ROOT)/wfc"; do
		[[ -d "$$src" ]] || continue
		for group in "$$src"/*/; do
			[[ -f "$${group}_list.txt" ]] || continue
			mkdir -p "$(GAME_DIR)/wfc/$$(basename "$$group")"
			cp "$$group"* "$(GAME_DIR)/wfc/$$(basename "$$group")/"
		done
	done
	if [[ "$$(cat "$(REGION_FILE)")" == "eur" ]]; then gc=YDQP; news=infomes_45.bin
	else gc=YDQE; news=infomes_47.bin; fi
	if [[ ! -f "$(GAME_DIR)/wfc/$$gc/$$news" ]]; then
		mkdir -p "$(GAME_DIR)/wfc/$$gc"
		if command -v curl >/dev/null 2>&1 && curl -fsSL --max-time 30 \
			-o "$(GAME_DIR)/wfc/$$gc/$$news" \
			"https://raw.githubusercontent.com/InternalLoss/DLS1-Files/master/$$gc/$$news"; then
			echo "   DQVC news: fetched"
		else
			rm -f "$(GAME_DIR)/wfc/$$gc/$$news"
			echo "   DQVC news: not fetched (optional)"
		fi
	fi
	if [[ -n "$(PAYLOAD_ABS)" && -f "$(PAYLOAD_ABS)/lib/libSDL2-2.0.so.0" && "$(OS)" != "Windows_NT" ]]; then
		cp "$(PAYLOAD_ABS)/lib/libSDL2-2.0.so.0" "$(GAME_DIR)/libSDL2-2.0.so.0"
	fi
	if [[ "$(OS)" == "Windows_NT" && -f /ucrt64/bin/SDL2.dll ]]; then
		cp /ucrt64/bin/SDL2.dll "$(GAME_DIR)/SDL2.dll"
	fi
	cp "$(ROOT)/tools/play.sh" "$(GAME_DIR)/play.sh"
	cp "$(ROOT)/tools/play.bat" "$(GAME_DIR)/play.bat"
	chmod 0755 "$(GAME_DIR)/play.sh"
	echo "== Build ready: $(GAME_DIR)"

build: assemble
run: build
ifeq ($(OS),Windows_NT)
	"$(GAME_DIR)/play.bat"
else
	"$(GAME_DIR)/play.sh"
endif

# Android (the port plan's M7): the payload as an arm64 shared library
# the SDL2 activity calls (staged straight into the Gradle project's
# jniLibs, where the APK picks it up), built with the NDK's clang against an SDL2
# built for Android (make android-sdl2 first, or point SDL2_ANDROID at a
# prefix that holds include/ and lib/). NDK = the NDK's root (the one
# ANDROID_NDK_HOME names on a CI runner); NDK_API = the minimum Android
# (24 = Android 7.0, the first with a complete enough libc for the game).
# The Gradle project (android/) packages the result into the APK; no ROM
# ever goes into any artifact (the non-negotiable).
NDK ?= $(ANDROID_NDK_HOME)
NDK_HOST ?= linux-x86_64
NDK_API ?= 24
NDK_CC ?= $(NDK)/toolchains/llvm/prebuilt/$(NDK_HOST)/bin/aarch64-linux-android$(NDK_API)-clang
SDL2_ANDROID ?= $(BUILD_DIR)/sdl2-android/prefix
ANDROID_OUT ?= $(ROOT)/android/app/jniLibs/arm64-v8a
SDL2_SRC ?= $(BUILD_DIR)/sdl2-android/src
SDL2_VER ?= 2.30.12

# SDL2 itself, built for arm64 with the NDK (CMake, the official way):
# installs a prefix with include/SDL2 and libSDL2.so. Nothing of the
# game's own code here; the same pinned version CI builds.
android-sdl2:
	mkdir -p "$(BUILD_DIR)/sdl2-android"
	curl -fsSL --retry 3 -o "$(BUILD_DIR)/sdl2-android/sdl2.tar.gz" \
		"https://github.com/libsdl-org/SDL/releases/download/release-$(SDL2_VER)/SDL2-$(SDL2_VER).tar.gz"
	rm -rf "$(SDL2_SRC)" "$(BUILD_DIR)/sdl2-android/build"
	tar -xzf "$(BUILD_DIR)/sdl2-android/sdl2.tar.gz" -C "$(BUILD_DIR)/sdl2-android"
	mv "$(BUILD_DIR)/sdl2-android/SDL2-$(SDL2_VER)" "$(SDL2_SRC)"
	cmake -S "$(SDL2_SRC)" -B "$(BUILD_DIR)/sdl2-android/build" \
		-DCMAKE_TOOLCHAIN_FILE="$(NDK)/build/cmake/android.toolchain.cmake" \
		-DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-$(NDK_API) \
		-DCMAKE_BUILD_TYPE=Release -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST=OFF
	cmake --build "$(BUILD_DIR)/sdl2-android/build" --parallel $(JOBS)
	cmake --install "$(BUILD_DIR)/sdl2-android/build" --prefix "$(SDL2_ANDROID)"
	@echo "== SDL2 for Android: $(SDL2_ANDROID)"

# the payload: the same generated code and runtime, the NDK's clang, out
# as the shared library the SDL2 activity calls (SDL_main)
android: recompile-arm9 recompile-arm7
	echo "== Compiling the Android payload (aarch64, the NDK)"
	mkdir -p "$(OBJ_DIR)/android" "$(ANDROID_OUT)"
	$(MAKE) -C "$(ROOT)" -f "$(ROOT)/build.mk" \
		GEN="$(RECOMP_DIR)" GEN7="$(RECOMP7_DIR)" OBJ="$(OBJ_DIR)/android" \
		FRONTEND=sdl OUT="$(ANDROID_OUT)/libdqix.so" ANDROID=1 \
		CC="$(NDK_CC)" CFLAGS="-O1 -w" DEFS=-DRECOMP_TRACE PIC=-fPIC \
		SDL_CFLAGS="-I$(SDL2_ANDROID)/include/SDL2" \
		SDL_LIBS="-L$(SDL2_ANDROID)/lib -lSDL2 -llog" \
		LDFLAGS="-shared -Wl,-soname,libdqix.so" \
		-j$(JOBS) "$(ANDROID_OUT)/libdqix.so"
	cp -f "$(SDL2_ANDROID)/lib/libSDL2.so" "$(ANDROID_OUT)/libSDL2.so" 2>/dev/null \
		|| cp -f "$(SDL2_ANDROID)/lib/arm64-v8a/libSDL2.so" "$(ANDROID_OUT)/libSDL2.so"
	@echo "== Android payload: $(ANDROID_OUT)/libdqix.so with libSDL2.so beside it"

# The source in the APK (the port plan's M8): the same tracked tree the
# source archive ships (payload.py --source-out's set), one zip in the
# Gradle project's assets, where the launcher's "Export the source"
# writes it into the workspace - the two-download contract, one
# download on Android. Deterministic (git archive of HEAD) and never in
# git: it is a build output, like build/ itself.
android-source:
	mkdir -p android/app/src/main/assets
	git archive --format=zip --prefix=source/ -o android/app/src/main/assets/source.zip HEAD
	@echo "== The source asset: android/app/src/main/assets/source.zip"

# The fonts the HD text draws with (fonts/: the TrueType pair, the
# labels' picture-of-text spec and their licenses - tracked files that
# hold nothing of the game's own bytes), one folder in the Gradle
# project's assets, where DQIXActivity copies them into the workspace
# at start. The game looks the fonts up beside its own folder (fonts/,
# as the cwd spells it - the desktop's assemble stages the same
# tracked folder into the game dir), so the phone's prepare and a USB
# push never have to carry them, and an APK built without this asset
# still runs (the menu's text is the one thing missing). Never in
# git: it is a build output, like source.zip above.
android-fonts:
	mkdir -p android/app/src/main/assets/fonts
	cp -f "$(ROOT)"/fonts/main.ttf "$(ROOT)"/fonts/small.ttf "$(ROOT)"/fonts/labels.bin \
		"$(ROOT)"/fonts/LICENSE-merriweather.txt "$(ROOT)"/fonts/LICENSE-nunito.txt \
		"$(ROOT)"/fonts/README.txt android/app/src/main/assets/fonts/
	@echo "== The fonts asset: android/app/src/main/assets/fonts"

test:
	$(PYTHON) "$(ROOT)/tools/options_model.py"
	$(PYTHON) "$(ROOT)/tools/ownership.py"
	$(PYTHON) "$(ROOT)/tools/check_context.py"
	$(PYTHON) "$(ROOT)/tests/semantics/run.py" 2000
	$(PYTHON) -m unittest discover -s "$(ROOT)/tests/packaging" -v

launcher:
	$(MAKE) -C "$(ROOT)/tools/launcher" BUILD_DIR="$(BUILD_DIR)/launcher" PAYLOAD="$(PAYLOAD_ABS)" all

screenshots: launcher
	mkdir -p "$(BUILD_DIR)/launcher-screenshots"
	if command -v xvfb-run >/dev/null 2>&1; then
		xvfb-run -a "$(BUILD_DIR)/launcher/dqix-launcher" --preview "$(BUILD_DIR)/launcher-screenshots"
	else
		"$(BUILD_DIR)/launcher/dqix-launcher" --preview "$(BUILD_DIR)/launcher-screenshots"
	fi
	$(PYTHON) "$(ROOT)/tools/launcher/convert-screenshots.py" "$(BUILD_DIR)/launcher-screenshots"
	$(PYTHON) -m unittest discover -s "$(ROOT)/tests/packaging" -p 'test_launcher_screenshots.py' -v

release: launcher
	$(PYTHON) "$(ROOT)/tools/launcher/package.py" --repo "$(ROOT)" --launcher "$(BUILD_DIR)/launcher/dqix-launcher" \
		--payload "$(PAYLOAD_ABS)" --source "$(SOURCE_ABS)" --out "$(BUILD_DIR)/release"

options:
	$(PYTHON) "$(ROOT)/tools/options_model.py" --write
	$(PYTHON) "$(ROOT)/tools/options_model.py"

map:
	$(PYTHON) "$(ROOT)/tools/map_index.py"

ownership:
	$(PYTHON) "$(ROOT)/tools/ownership.py" --write
	$(PYTHON) "$(ROOT)/tools/ownership.py"

golden:
	"$(ROOT)/tests/golden/run.sh"

golden-check:
	"$(PYTHON)" "$(ROOT)/tests/golden/assert.py"

clean:
	echo "Removing generated files from $(WORKSPACE_ABS)"
	rm -rf "$(BUILD_DIR)" "$(GAME_DIR)" "$(OBJ_DIR)"
