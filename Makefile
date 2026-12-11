# OpenClaw+ — RetroFW 2.4+ (RS-97 Plus), Native SDL 2.30.11 + Vivante GC200 2D GPU
#
#   make -j$(nproc)
#   make opk

APP       := openclaw
VERSION   := 0.3-retrofw-sdl2

UP        := upstream
SRC_DIR   := src

SDK_ROOT  ?= /home/sean/retrofw-dev/sdk-2.3
SYSROOT   ?= $(SDK_ROOT)/mipsel-RetroFW-linux-uclibc/sysroot

CROSS     ?= $(SDK_ROOT)/bin/mipsel-RetroFW-linux-uclibc-
CXX       := $(CROSS)g++
STRIP     := $(CROSS)strip

SDL2_CFG  := $(SYSROOT)/usr/bin/sdl2-config
SDL2_CFLAGS := -I$(SYSROOT)/usr/include -I$(SYSROOT)/usr/include/SDL2 -D_REENTRANT
SDL2_LIBS   := -L$(SYSROOT)/usr/lib -lSDL2 -lSDL2_mixer -lSDL2_image -lSDL2_ttf -lSDL2_gfx -ljzaux_audio -ljzaux

ENGINE_CPP := $(shell find $(UP)/OpenClaw -name '*.cpp' ! -name 'Miniz.cpp' | sort)
LIBWAP_CPP := $(wildcard $(UP)/libwap/*.cpp)
BOX2D_CPP  := $(shell find $(UP)/Box2D/Box2D -name '*.cpp' | sort)
TINY_CPP   := $(UP)/ThirdParty/Tinyxml/tinyxml.cpp \
              $(UP)/ThirdParty/Tinyxml/tinyxmlerror.cpp \
              $(UP)/ThirdParty/Tinyxml/tinyxmlparser.cpp
OUR_CPP    := $(SRC_DIR)/bootlog.cpp \
              $(SRC_DIR)/aux_midi_player.cpp \
              $(SRC_DIR)/aux_midi/midisynth.cpp \
              $(SRC_DIR)/aux_midi/midisequencer.cpp

ALL_CPP    := $(ENGINE_CPP) $(LIBWAP_CPP) $(BOX2D_CPP) $(TINY_CPP) $(OUR_CPP)

OBJS := $(patsubst $(UP)/%.cpp,build/up/%.o,$(filter $(UP)/%,$(ALL_CPP))) \
        $(patsubst $(SRC_DIR)/%.cpp,build/our/%.o,$(OUR_CPP))

DEFS := -DRETROFW=1 -DSDL_MAIN_HANDLED -DTIXML_USE_STL \
        -D_GNU_SOURCE -DHAVE_STDINT_H -DNDEBUG

INC  := -I$(SRC_DIR) \
        -I$(UP)/OpenClaw \
        -I$(UP)/OpenClaw/Engine \
        -I$(UP)/libwap \
        -I$(UP)/Box2D \
        -I$(UP)/ThirdParty \
        -I$(UP)/ThirdParty/Tinyxml

WARN := -Wall -Wno-unused-parameter -Wno-unused-variable \
        -Wno-unused-function -Wno-sign-compare \
        -Wno-missing-field-initializers -Wno-write-strings \
        -Wno-deprecated-declarations -Wno-class-memaccess \
        -Wno-unused-but-set-variable -Wno-format-truncation \
        -Wno-parentheses -Wno-delete-non-virtual-dtor \
        -Wno-uninitialized -Wno-unused-but-set-parameter \
        -Wno-unknown-pragmas -Wno-strict-aliasing \
        -Wno-maybe-uninitialized -Wno-psabi \
        -Wno-implicit-fallthrough

CXXFLAGS_TARGET := --sysroot=$(SYSROOT) -std=c++11 -O3 -mips32 -march=mips32 \
                   -mhard-float -mno-mips16 -mplt -mno-shared -fsigned-char \
                   -fno-strict-aliasing \
                   -ffunction-sections -fdata-sections \
                   $(DEFS) $(INC) -I$(SRC_DIR)/aux_midi $(SDL2_CFLAGS) $(WARN)

LDFLAGS_TARGET  := --sysroot=$(SYSROOT) -Wl,--as-needed -Wl,--gc-sections \
                   $(SDL2_LIBS) \
                   -lpthread -lm -lz \
                   -static-libstdc++ -static-libgcc

.PHONY: all opk clean dirs check-toolchain

all: check-toolchain dirs build/$(APP)

check-toolchain:
	@test -x "$(CXX)" || { \
	  echo "ERROR: $(CXX) not found"; exit 1; }

dirs:
	@mkdir -p build/our

build/up/%.o: $(UP)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS_TARGET) -MMD -MP -c $< -o $@

build/our/%.o: $(SRC_DIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS_TARGET) -MMD -MP -c $< -o $@

-include $(OBJS:.o=.d)

build/$(APP): $(OBJS)
	$(CXX) $(OBJS) -o $@ $(LDFLAGS_TARGET)
	$(STRIP) $@
	@echo "Built $@  ($$(wc -c < $@) bytes)"

opk: build/$(APP)
	@rm -rf build/opk-root
	@mkdir -p build/opk-root
	cp build/$(APP) build/opk-root/
	cp opk/openclaw.sh build/opk-root/
	chmod +x build/opk-root/openclaw.sh
	cp opk/default.retrofw.desktop build/opk-root/
	-cp opk/icon.png build/opk-root/icon.png
	-cp opk/README.txt build/opk-root/README.txt
	cp config.xml build/opk-root/
	cp $(UP)/Build_Release/SAVES.XML build/opk-root/
	cp $(UP)/Build_Release/ASSETS.ZIP build/opk-root/
	cp $(UP)/Build_Release/clacon.ttf build/opk-root/
	cp $(UP)/Build_Release/console02.tga build/opk-root/
	@if [ -f data/CLAW.REZ ]; then cp data/CLAW.REZ build/opk-root/; else \
	  echo "WARNING: data/CLAW.REZ missing — OPK will need it at runtime"; fi
	mksquashfs build/opk-root build/$(APP).opk -all-root -noappend -no-exports -no-xattrs -comp gzip
	@echo "OPK ready: build/$(APP).opk"
	@md5sum build/$(APP).opk
	@cp -f build/$(APP).opk $(HOME)/$(APP).opk 2>/dev/null || true

clean:
	rm -rf build
