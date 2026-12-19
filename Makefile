# tic80-retro-go-sd: the PC side.
#
#   make             build/ticrun, the engine on the PC without a window
#   make FULL=1      the engine keeping a whole cart, as upstream does (the
#                    reference the console's trimmed cart is checked against)
#   make clean
#
# The console core is built by port/Makefile (make -C port).

CC ?= gcc
BUILD ?= build
FULL ?= 0

T := third_party/tic80
L := third_party/lua
B := third_party/blip-buf

ENGINE_SRC := \
$(T)/src/tic.c $(T)/src/cart.c $(T)/src/script.c $(T)/src/tools.c \
$(T)/src/tilesheet.c $(T)/src/fontmap.c $(T)/src/fftdata.c $(T)/src/vqtdata.c \
$(T)/src/core/core.c $(T)/src/core/draw.c $(T)/src/core/io.c $(T)/src/core/sound.c \
$(T)/src/api/lua.c $(T)/src/api/luaapi.c $(T)/src/api/parse_note.c \
src/stubs.c src/glue.c src/tic_printf.c

# Lua without the libraries TIC-80 does not open (io, os, utf8) and luaL_openlibs
LUA_SRC := $(filter-out $(addprefix $(L)/,lua.c luac.c liolib.c loslib.c lutf8lib.c linit.c),$(wildcard $(L)/*.c))
BLIP_SRC := $(B)/blip_buf.c

ENGINE_DEFS := -DTIC_RUNTIME_STATIC -DTIC_BUILD_WITH_LUA -DLUA_COMPAT_5_2 -DTIC80_FFT_UNSUPPORTED -DBUILD_DEPRECATED
# What the console keeps of a cart (port/Makefile uses the same): bank 0,
# 64 KB of code and its end, no WASM binary; and no copy of the RAM for the
# studio's pause, nor the Z buffer of ttri() until a cart draws with depth,
# and then in floats (130 KB, the same frames); the picture is composed a row at a time (TIC_BLIT_ROWS), the
# console scaling each row onto the LCD; the code and bank 0 are read where
# the cart was loaded (the console's flash), and the sound buffers hold 33 ms,
# not 100. Lua keeps its 64-bit numbers: with LUA_32BITS TIC-80's own
# pattern demo draws its dither masks wrong; but those that fit in 32 bits
# go between integer and float through the FPU (TIC_FAST_I2D, src/glue.h).
# VALUE4=1: Lua's values packed at 4 bytes, as the console has them (port/Makefile);
# set before CART_DEFS, which := reads at once
VALUE4 ?= 1
GCROOM ?= 1
CART_DEFS := -DTIC_CART_BANKS=1 -DTIC_CART_CODE_SIZE=65540 -DTIC_CART_BINARY_SIZE=4 -DTIC_CORE_NO_PAUSE_RAM -DTIC_LAZY_ZBUFFER -DTIC_ZBUFFER_FLOAT -DTIC_BLIT_ROWS \
             -DTIC_CART_CODE_EXTERNAL -DTIC_CART_BANK_EXTERNAL -DTIC_BLIP_DIVISOR=30 -DTIC_FAST_I2D -DLUA_CODE_IN_PLACE -DLUA_JUMPTABLE -DTIC_INPUT_USAGE -DLUA_WDOG -DLUA_NUM_COMPARE -DLUA_TIC_FAST -DTIC_TILE32 -DTIC_BLIT_WORDS -DTIC_TRI_UNROLL -DLUA_INT32_DIV $(if $(filter 1,$(VALUE4)),-DLUA_VALUE_ALIGN4) $(if $(filter 1,$(GCROOM)),-DLUA_GC_ROOM)
ifneq ($(FULL),1)
ENGINE_DEFS += $(CART_DEFS)
endif
ENGINE_INC := -I$(T)/include -I$(T)/src -I$(L) -I$(B) -include src/glue.h

# M32=1: a 32-bit build, whose memory figures are the console's (pointers
# of 4 bytes, as on the ARM); needs gcc's 32-bit libraries. -malign-double:
# the ARM puts a double and a 64-bit integer at a multiple of 8 in a
# structure, i386 at 4 -- without it Lua's TValue is 12 bytes here and 16
# there, a table's node 28 and 32, and this build undercounted the tables of
# Dunkman and Deadly Skeltons by a quarter: they ran here and not there
M32 ?= 0
ARCH := $(if $(filter 1,$(M32)),-m32 -malign-double)
CFLAGS ?= -O2 -g
# luai_makeseed: Lua mixes the time into its strings' hash seed, so two runs
# of a cart freed its strings in another order and a heap that ran short did
# so at another frame, or not; here the seed is fixed and a run repeats
# (src/glue.h)
ALL_CFLAGS := $(ARCH) $(CFLAGS) -DTICRUN_FIXED_SEED -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 -std=gnu11 -Wall -Wno-unused-function -Wno-unused-variable $(ENGINE_DEFS) $(ENGINE_INC)

OBJ := $(patsubst %.c,$(BUILD)/obj/%.o,$(ENGINE_SRC) $(LUA_SRC) $(BLIP_SRC) host/ticrun.c host/console_heap.c)

all: $(BUILD)/ticrun

# the options in a file: a change of them rebuilds everything
FLAGS_STAMP := $(BUILD)/obj/flags
$(shell mkdir -p $(BUILD)/obj; echo '$(CC) $(ALL_CFLAGS)' | cmp -s - $(FLAGS_STAMP) || echo '$(CC) $(ALL_CFLAGS)' > $(FLAGS_STAMP))

$(BUILD)/ticrun: $(OBJ)
	$(CC) $(ARCH) $(OBJ) -o $@ -lm -Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free

$(BUILD)/obj/%.o: %.c $(FLAGS_STAMP)
	@mkdir -p $(dir $@)
	$(CC) $(ALL_CFLAGS) -MMD -MP -c $< -o $@

-include $(OBJ:.o=.d)

clean:
	rm -rf $(BUILD)/obj $(BUILD)/ticrun

.PHONY: all clean

# tic_printf.c against glibc's printf
printf-test: $(BUILD)/printf_test
	$(BUILD)/printf_test

$(BUILD)/printf_test: tests/printf_test.c src/tic_printf.c src/glue.h
	@mkdir -p $(BUILD)
	$(CC) $(ARCH) -O2 -g -Isrc tests/printf_test.c src/tic_printf.c -o $@ -lm

.PHONY: printf-test

# The tests: tic_printf.c against glibc, then every demo cart frame by frame
# against upstream's engine (tests/regress.py), and under the console's heap
test:
	@python3 -c "import lupa.lua53" 2>/dev/null || echo "note: no lupa (pip install lupa): the carts are tested as text, not as the console's bytecode"
	$(MAKE) printf-test
	$(MAKE) BUILD=build
	$(MAKE) FULL=1 BUILD=build/full
	$(MAKE) M32=1 BUILD=build/m32
	python3 tests/regress.py --heap-cap 625000

.PHONY: test

# host/luac.c: Lua source to the console's stripped bytecode (built 32-bit:
# make M32=1 BUILD=build/m32 luac); tools/tic_prep.py --bytecode runs it
LUAC_OBJ := $(patsubst %.c,$(BUILD)/obj/%.o,$(LUA_SRC) host/luac.c src/glue.c src/tic_printf.c)
luac: $(BUILD)/luac
$(BUILD)/luac: $(LUAC_OBJ)
	$(CC) $(ARCH) $(LUAC_OBJ) -o $@ -lm

.PHONY: luac
