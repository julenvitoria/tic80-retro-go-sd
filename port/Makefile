# TIC-80 as a Retro-Go SD external core.
#
#   make -C port            build + pack -> port/tic80.bin (copy to /cores/ on the card)
#   make -C port clean
#
# The engine (../third_party/tic80, only Lua) is built with what the console
# keeps of a cart (the same CART_DEFS as the PC's Makefile); tic_main.c is the
# firmware side and tic_heap.c the allocator. Rules: sdk/Makefile, the SDK
# vendored from sylverb/game-and-watch-retro-go-sd external_cores
# (sdk/SDK_VERSION), the same snapshot gmrunner-retro-go-sd ships.

CORE_NAME  := tic80
CORE_ENTRY := app_main

T := ../third_party/tic80
L := ../third_party/lua
B := ../third_party/blip-buf

CORE_C_SOURCES := \
tic_main.c \
tic_heap.c \
tic_libc.c \
../src/stubs.c \
../src/glue.c \
../src/tic_printf.c \
$(T)/src/tic.c $(T)/src/cart.c $(T)/src/script.c $(T)/src/tools.c \
$(T)/src/tilesheet.c $(T)/src/fontmap.c $(T)/src/fftdata.c $(T)/src/vqtdata.c \
$(T)/src/core/core.c $(T)/src/core/draw.c $(T)/src/core/io.c $(T)/src/core/sound.c \
$(T)/src/api/lua.c $(T)/src/api/luaapi.c $(T)/src/api/parse_note.c \
$(filter-out $(addprefix $(L)/,lua.c luac.c liolib.c loslib.c lutf8lib.c linit.c),$(wildcard $(L)/*.c)) \
$(B)/blip_buf.c

# glue.h (Lua's random numbers, snprintf) goes before every file but the
# SDK's bridge, which defines the firmware's own sprintf & co.
GLUE = -include ../src/glue.h
CORE_C_INCLUDES = -I$(T)/include -I$(T)/src -I$(L) -I$(B) $(GLUE)

# COVERFLOW and the cheat fields must match the release firmware's layout of
# retro_emulator_file_t (ACTIVE_FILE). The heap is ours (tic_heap.c).
# JUMPTABLE=1: Lua's VM jumps to the next instruction's code from the end of
# each one (third_party/lua/lvm.c, LUA_JUMPTABLE); 0: its switch
JUMPTABLE ?= 1
# VALUE4=1: Lua's values packed at 4 bytes, 12 bytes a slot, not 16
# (third_party/lua/lobject.h, LUA_VALUE_ALIGN4); 0: as the ARM aligns them
VALUE4 ?= 1
# GCROOM=1: Lua's collector starts its next cycle while the heap still has
# room for it (third_party/lua/lgc.c, LUA_GC_ROOM; port/tic_heap.c)
GCROOM ?= 1

CORE_C_DEFS := \
-DCOVERFLOW=1 \
-DCHEAT_CODES=1 \
-DMAX_CHEAT_CODES=13 \
-DGW_CORE_BRIDGE_DISABLE_SDK_MALLOC \
-DTIC_RUNTIME_STATIC -DTIC_BUILD_WITH_LUA -DLUA_COMPAT_5_2 -DTIC80_FFT_UNSUPPORTED -DBUILD_DEPRECATED \
-DTIC_CART_BANKS=1 -DTIC_CART_CODE_SIZE=65540 -DTIC_CART_BINARY_SIZE=4 -DTIC_CORE_NO_PAUSE_RAM -DTIC_LAZY_ZBUFFER -DTIC_ZBUFFER_FLOAT -DTIC_BLIT_ROWS \
-DTIC_CART_CODE_EXTERNAL -DTIC_CART_BANK_EXTERNAL -DTIC_BLIP_DIVISOR=30 -DTIC_FAST_I2D -DLUA_CODE_IN_PLACE $(if $(filter 1,$(JUMPTABLE)),-DLUA_JUMPTABLE) -DTIC_INPUT_USAGE -DLUA_WDOG -DLUA_NUM_COMPARE -DLUA_TIC_FAST -DTIC_TILE32 -DTIC_BLIT_WORDS -DTIC_TRI_UNROLL -DLUA_INT32_DIV $(if $(filter 1,$(VALUE4)),-DLUA_VALUE_ALIGN4) $(if $(filter 1,$(GCROOM)),-DLUA_GC_ROOM) \
-DNDEBUG \
-std=gnu11 \
$(EXTRA_DEFS)

OPT := -O2

CORE_LDLIBS := -lm

GNW_CORE_SDK := sdk
BUILD_DIR := build
# the SDK's script and an ITCM segment for the hot code (tic80_core.ld);
# ITCM=0 links as before, all in RAM_EMU (to measure one against the other)
ITCM ?= 1
ifeq ($(ITCM),1)
CORE_LDSCRIPT := tic80_core.ld
endif

include $(GNW_CORE_SDK)/Makefile

$(BUILD_DIR)/gw_core_bridge.o $(BUILD_DIR)/gw_core_i18n.o: GLUE =

# Code that does not run every frame -- Lua's compiler and loader, its
# rarer libraries, the cart's loading -- at -Os: the RAM_EMU it frees is
# the carts' heap (COLD_OS=0: all at -O2). Not lauxlib, lbaselib, ltablib,
# lstrlib, lobject nor the printf: a game calls them every frame
COLD_OS ?= 1

COLD_OBJECTS := lparser llex lcode ldump lundump ldebug ldblib loadlib lbitlib lutf8lib lcorolib \
                loslib liolib linit cart tools lzio lctype lopcodes
ifeq ($(COLD_OS),1)
$(addprefix $(BUILD_DIR)/,$(addsuffix .o,$(COLD_OBJECTS))): CFLAGS += -Os
endif

# the objects made again when the flags change (the SDK's rules do not see
# them: a define added to the flags left the objects that did not change as
# they were, and an incremental build was not the clean one)
FLAGS_STAMP := $(BUILD_DIR)/flags
$(shell mkdir -p $(BUILD_DIR); echo '$(CC) $(CFLAGS) $(CORE_LDSCRIPT) cold $(COLD_OS) $(COLD_OBJECTS)' | cmp -s - $(FLAGS_STAMP) || echo '$(CC) $(CFLAGS) $(CORE_LDSCRIPT) cold $(COLD_OS) $(COLD_OBJECTS)' > $(FLAGS_STAMP))
$(C_OBJECTS) $(BRIDGE_OBJECTS) $(ASM_OBJECTS): $(FLAGS_STAMP)

PACKED_BIN := tic80.bin
PAD_LOGO := assets/pad.png
HEADER_LOGO := assets/header.png
CORE_VERSION ?= $(shell git describe --tags --dirty 2>/dev/null || cat VERSION 2>/dev/null || echo NOTAG)

.PHONY: pack
pack: $(TARGET_BIN) $(PAD_LOGO) $(HEADER_LOGO)
	$(V)$(ECHO) [ PACK CORE ] $(PACKED_BIN)
	$(V)python3 $(GNW_CORE_SDK)/tools/pack_core.py \
		--elf $(TARGET_ELF) --bin $(TARGET_BIN) \
		--system-name "TIC-80" --dirname tic80 \
		--extensions "tic" \
		--core-name "TIC-80" \
		--version "$(CORE_VERSION)" \
		--pad-logo $(PAD_LOGO) \
		--header-logo $(HEADER_LOGO) \
		--out $(PACKED_BIN)

all: pack

clean::
	$(V)rm -f $(PACKED_BIN)
