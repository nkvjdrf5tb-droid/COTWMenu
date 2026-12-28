OO_PS4_TOOLCHAIN ?= /path/to/PS4Toolchain
GOLDHEN_SDK ?= ./vendor/GoldHEN_Plugins_SDK
CC := clang
LD := ld.lld
LLC ?= llc

CFLAGS := --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -c \
          -isysroot $(OO_PS4_TOOLCHAIN) -isystem $(OO_PS4_TOOLCHAIN)/include \
          -I$(GOLDHEN_SDK)/include -Ibuild -Isrc
LDFLAGS := -m elf_x86_64 -pie --script $(OO_PS4_TOOLCHAIN)/link.x \
           -e _init --eh-frame-hdr -L$(OO_PS4_TOOLCHAIN)/lib \
           -L$(GOLDHEN_SDK) -lSceLibcInternal -lGoldHEN_Hook \
           -lkernel -lSceSysmodule

.PHONY: all clean
all: build/COTWMenu.prx

build:
	mkdir -p build

build/main.o: src/main.c src/menu_model.h src/pad_input.h src/pad_worker.h src/overlay_gpu.h src/population_hook.h src/profile_hook.h | build
	$(CC) $(CFLAGS) -o $@ $<

build/fur_seed.o: src/fur_seed.c src/fur_seed.h | build
	$(CC) $(CFLAGS) -o $@ $<

build/profile_data.o: src/profile_data.c src/profile_data.h src/weapon_hashes.h | build
	$(CC) $(CFLAGS) -o $@ $<

build/profile_hook.o: src/profile_hook.c src/profile_hook.h src/profile_data.h src/pad_worker.h src/menu_model.h | build
	$(CC) $(CFLAGS) -o $@ $<

build/fur_tables.o: src/fur_tables.c src/fur_tables.h src/fur_seed.h | build
	$(CC) $(CFLAGS) -o $@ $<

build/population_data.o: src/population_data.c src/population_data.h src/fur_tables.h | build
	$(CC) $(CFLAGS) -o $@ $<

build/population_hook.o: src/population_hook.c src/population_hook.h src/population_data.h src/pad_worker.h src/menu_model.h | build
	$(CC) $(CFLAGS) -o $@ $<

build/menu_model.o: src/menu_model.c src/menu_model.h | build
	$(CC) $(CFLAGS) -o $@ $<

build/pad_input.o: src/pad_input.c src/pad_input.h src/menu_model.h | build
	$(CC) $(CFLAGS) -o $@ $<

build/pad_worker.o: src/pad_worker.c src/pad_worker.h src/pad_input.h src/menu_model.h src/profile_hook.h | build
	$(CC) $(CFLAGS) -o $@ $<

build/vov.o: src/vov.c src/vov.h src/vov_fonts.h | build
	$(CC) $(CFLAGS) -o $@ $<

build/menu_view.o: src/menu_view.c src/menu_view.h src/menu_model.h src/vov.h | build
	$(CC) $(CFLAGS) -o $@ $<

build/overlay_cmd.o: src/overlay_cmd.c src/overlay_cmd.h src/pm4_scan.h src/vov.h src/osd8_shader.h | build
	$(CC) $(CFLAGS) -o $@ $<

build/overlay_splice.o: src/overlay_splice.c src/overlay_splice.h | build
	$(CC) $(CFLAGS) -o $@ $<

build/overlay_gpu.o: src/overlay_gpu.c src/overlay_gpu.h src/overlay_cmd.h src/menu_view.h src/pad_worker.h | build
	$(CC) $(CFLAGS) -o $@ $<

build/pm4_scan.o: src/pm4_scan.c src/pm4_scan.h | build
	$(CC) $(CFLAGS) -o $@ $<

build/pm4_runtime.o: src/pm4_runtime.c src/pm4_runtime.h src/pm4_scan.h | build
	$(CC) $(CFLAGS) -o $@ $<

build/elf_imports.o: src/elf_imports.c src/elf_imports.h | build
	$(CC) $(CFLAGS) -o $@ $<

build/gnm_hook.o: src/gnm_hook.c src/gnm_hook.h src/pm4_runtime.h src/pm4_scan.h src/overlay_gpu.h src/overlay_splice.h src/pad_worker.h | build
	$(CC) $(CFLAGS) -o $@ $<

build/COTWMenu.elf: build/main.o build/fur_seed.o build/fur_tables.o build/population_data.o build/population_hook.o build/profile_data.o build/profile_hook.o build/menu_model.o build/pad_input.o build/pad_worker.o build/vov.o build/menu_view.o build/overlay_cmd.o build/overlay_splice.o build/overlay_gpu.o build/pm4_scan.o build/pm4_runtime.o build/gnm_hook.o $(GOLDHEN_SDK)/build/crtprx.o $(GOLDHEN_SDK)/libGoldHEN_Hook.a
	$(LD) $(GOLDHEN_SDK)/build/crtprx.o build/main.o build/fur_seed.o build/fur_tables.o build/population_data.o build/population_hook.o build/profile_data.o build/profile_hook.o build/menu_model.o build/pad_input.o build/pad_worker.o build/vov.o build/menu_view.o build/overlay_cmd.o build/overlay_splice.o build/overlay_gpu.o build/pm4_scan.o build/pm4_runtime.o build/gnm_hook.o -o $@ $(LDFLAGS)

build/COTWMenu.prx: build/COTWMenu.elf
	$(OO_PS4_TOOLCHAIN)/bin/linux/create-fself -in=$< -out=build/COTWMenu.oelf --lib=$@ --paid 0x3800000000000011

clean:
	rm -rf build

# Overlay renderer is host-tested separately in CI.
