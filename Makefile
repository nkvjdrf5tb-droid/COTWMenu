OO_PS4_TOOLCHAIN ?= /path/to/PS4Toolchain
GOLDHEN_SDK ?= ./vendor/GoldHEN_Plugins_SDK
CC := clang
LD := ld.lld

CFLAGS := --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -c \
          -isysroot $(OO_PS4_TOOLCHAIN) -isystem $(OO_PS4_TOOLCHAIN)/include \
          -I$(GOLDHEN_SDK)/include
LDFLAGS := -m elf_x86_64 -pie --script $(OO_PS4_TOOLCHAIN)/link.x \
           -u _init -e _init --eh-frame-hdr -L$(OO_PS4_TOOLCHAIN)/lib \
           -lSceLibcInternal -lkernel -lSceSysmodule

.PHONY: all clean
all: build/COTWMenu.sprx

build/main.o: src/main.c
	mkdir -p build
	$(CC) $(CFLAGS) -o $@ $<

build/COTWMenu.elf: build/main.o
	$(LD) $< $(GOLDHEN_SDK)/libGoldHEN_Hook.a -o $@ $(LDFLAGS)

build/COTWMenu.sprx: build/COTWMenu.elf
	$(OO_PS4_TOOLCHAIN)/bin/linux/create-fself -in=$< -out=$@ --lib=COTWMenu.sprx --paid 0x3800000000000011

clean:
	rm -rf build
