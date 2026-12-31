# MapAssist Forge plugin (.nro, AArch32 softfp) for the MHGURecomp Forge host or real Forge.
# Needs devkitARM (DEVKITPRO env var; arm-none-eabi-g++), GNU make and Python 3 (tools/elf2nro32.py).
#   make            -> build/mapassist.nro
#   make install INSTALL=<game>/mods/MapAssist/romfs/nativeNX/plugins
#   make syntax     -> host-compiler syntax check only (g++ or clang++ on PATH), no ARM toolchain needed
ifeq ($(strip $(DEVKITPRO)),)
$(error Set DEVKITPRO (e.g. C:/devkitPro; devkitARM must be installed under it))
endif
DEVKITARM ?= $(DEVKITPRO)/devkitARM
PREFIX    := $(DEVKITARM)/bin/arm-none-eabi-
CXX       := $(PREFIX)g++
PYTHON    ?= python
# the folder with cimgui.h (Dear ImGui's C interface)
CIMGUI    ?= third_party/cimgui
INSTALL   ?=
# a script that checks the .nro (optional, used when it is there): a failure removes the .nro
EMUCHECK  ?= $(wildcard ../../../tools/emucompat/emucheck.py)

# the same ARCH as forge's Makefile: softfp, ARM state, PIC
ARCH     := -march=armv8-a+crc+crypto -mtune=cortex-a57 -marm -mtp=soft -mfloat-abi=softfp -mfpu=fp-armv8 -fPIC
CXXFLAGS := -O2 -g -Wall -std=c++17 $(ARCH) -ffreestanding -fno-exceptions -fno-rtti -fno-threadsafe-statics \
            -fno-use-cxa-atexit -fno-tree-loop-distribute-patterns -fvisibility=hidden -fno-tree-vectorize -fno-math-errno -ffunction-sections -fdata-sections \
            -I$(CIMGUI) -Isrc
LDFLAGS  := $(ARCH) -nostdlib -nostartfiles -shared -Wl,-T,plugin.ld -Wl,--hash-style=sysv -Wl,--gc-sections \
            -Wl,-z,max-page-size=0x1000 -Wl,--build-id=none -Wl,-Bsymbolic

all: build/mapassist.nro

build/crt0.o: src/crt0.s
	@mkdir -p build
	$(PREFIX)gcc $(ARCH) -c $< -o $@
build/mapassist.o: src/mapassist.cpp $(wildcard src/*.h)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@
build/mapassist.elf: build/crt0.o build/mapassist.o plugin.ld
	$(CXX) $(LDFLAGS) build/crt0.o build/mapassist.o -o $@
build/mapassist.nro: build/mapassist.elf tools/elf2nro32.py
	$(PYTHON) tools/elf2nro32.py $< $@
	$(if $(strip $(EMUCHECK)),$(PYTHON) "$(strip $(EMUCHECK))" $@ || (rm -f $@; exit 1))

install: build/mapassist.nro
	$(if $(strip $(INSTALL)),,$(error Set INSTALL to the plugins folder))
	@mkdir -p "$(INSTALL)"
	cp build/mapassist.nro "$(INSTALL)/mapassist.nro"

syntax:
	g++ -fsyntax-only -std=c++17 -Wall -Wno-pointer-to-int-cast -I$(CIMGUI) -Isrc src/mapassist.cpp

clean:
	rm -rf build
.PHONY: all install syntax clean
