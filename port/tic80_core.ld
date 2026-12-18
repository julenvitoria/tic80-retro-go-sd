/*
 * TIC-80's link: the SDK's default script (sdk/ld/core_ram_emu.ld, below
 * unchanged) and an ITCM segment for the code that runs all the time.
 *
 * On the console 99 % of the CPU's time was in code in AXI SRAM, through
 * the 16 KB instruction cache, and none in the ITCM, the 64 KB the
 * firmware leaves whole to a core (sdk/ld/gnw_itcm_core.ld): zero wait
 * states, nothing to miss. Balmung's profile there: the Lua VM
 * (luaV_execute 25 %, luaH_get 7, luaD_precall 7, luaD_poscall 5,
 * lua_tonumberx 5, luaH_getint 3), drawTile 8, the cart API (lua_mget 3),
 * memcpy 2, blip_add_delta 2. So the ITCM takes, by object or by function
 * (the SDK compiles with -ffunction-sections):
 *   - the Lua core the VM lives in: lvm ldo ltable lgc ltm lfunc lstring
 *     lapi lmem, and lmathlib (math.* in every game loop);
 *   - the heap (tic_heap.c: TLSF, under every Lua allocation);
 *   - the API calls a game makes every frame, and what draws them: sprites,
 *     the map, pixels, rectangles, lines, circles, text, buttons, peek/poke;
 *   - the sound synthesis (sound.c's synthesis, blip_buf);
 *   - memcpy, memset, memmove (the SDK bridge's).
 * It must stay under 64 KB with the long-branch veneers ld adds for calls
 * between the ITCM (address 0) and RAM_EMU; ld says so if it does not.
 * pack_core.py finds the segment by its symbols and the firmware copies it
 * into the ITCM before the core starts.
 */

INCLUDE gnw_ram_emu.ld
INCLUDE gnw_itcm_core.ld

MEMORY
{
  /* (xrw) matches reality: the image executes from writable AXI SRAM. */
  RAM_EMU (xrw) : ORIGIN = __RAM_EMU_START__, LENGTH = __RAM_EMU_LENGTH__
  ITCM (xrw) : ORIGIN = __ITCM_CORE_START__, LENGTH = __ITCM_CORE_LENGTH__
}

PHDRS
{
  text PT_LOAD FLAGS(5); /* PF_R | PF_X */
  data PT_LOAD FLAGS(6); /* PF_R | PF_W */
  itcm PT_LOAD FLAGS(5);
}

SECTIONS
{
  /* ------------------------------------------------------------------ */
  /* The ITCM segment: first, so that its input sections are not taken  */
  /* by .core_entry's *(.text*) (the first match in the script wins).    */
  /* ------------------------------------------------------------------ */
  .core_itcm __ITCM_CORE_START__ :
  {
    *lvm.o(.text .text.*)
    *ldo.o(.text .text.*)
    *ltable.o(.text .text.*)
    *lgc.o(.text .text.*)
    *ltm.o(.text .text.*)
    *lfunc.o(.text .text.*)
    *lstring.o(.text .text.*)
    *lapi.o(.text .text.*)
    *lmem.o(.text .text.*)
    *lmathlib.o(.text .text.*)
    *tic_heap.o(.text .text.*)
    *luaapi.o(.text.lua_spr .text.lua_map .text.lua_mget .text.lua_mset .text.lua_pix
              .text.lua_btn .text.lua_btnp .text.lua_key .text.lua_rect .text.lua_rectb
              .text.lua_line .text.lua_circ .text.lua_circb .text.lua_elli .text.lua_tri
              .text.lua_cls .text.lua_print .text.lua_peek .text.lua_poke .text.lua_time
              .text.lua_sfx .text.lua_fget .text.lua_fset .text.lua_clip
              .text.argS32 .text.argCore)
    *draw.o(.text.drawTile .text.tic_api_spr .text.tic_api_map .text.tic_api_pix
            .text.tic_api_rect .text.tic_api_rectb .text.tic_api_cls .text.drawHLine
            .text.drawHLineFill .text.drawLine .text.tic_api_line .text.tic_api_circ
            .text.tic_api_circb .text.tic_api_print .text.drawChar*)
    *io.o(.text.tic_api_btn .text.tic_api_btnp .text.tic_api_key)
    *core.o(.text.tic_api_peek .text.tic_api_poke .text.tic_api_mget .text.tic_api_mset)
    *sound.o(.text.stereo_synthesize .text.tic_core_synth_sound .text.sfx)
    *blip_buf.o(.text .text.*)
    *gw_core_bridge.o(.text.memcpy .text.memset .text.memmove)
    . = ALIGN(4);
  } >ITCM :itcm

  __CORE_ITCM_CODE_END__ = .;
  __CORE_ITCM_BSS_END__ = .;

  /* ------------------------------------------------------------------ */
  /* Segment 0 payload (file-backed): entry + text/rodata + init_array  */
  /* ------------------------------------------------------------------ */
  .core_entry __RAM_EMU_START__ :
  {
    /* Offset 0: Thumb trampoline — firmware jumps here blindly. */
    KEEP(*(.core_entry))

    /* ABI bake-ins for pack_core.py (KEEP: otherwise --gc-sections drops). */
    KEEP(*(.gw_core_bridge_probe))

    . = ALIGN(4);
    *(.text*)
    *(.rodata*)
    *(.glue_7)
    *(.glue_7t)

    /* Nested in .core_entry so packaging needs no third --only-section. */
    . = ALIGN(4);
    __CORE_INIT_ARRAY_START__ = .;
    KEEP(*(SORT(.init_array.*)))
    KEEP(*(.init_array*))
    __CORE_INIT_ARRAY_END__ = .;
  } >RAM_EMU :text

  /* ------------------------------------------------------------------ */
  /* Initialized data (file-backed). May be empty — do not ALIGN before. */
  /* ------------------------------------------------------------------ */
  .data :
  {
    *(.data*)
  } >RAM_EMU :data

  /* End of bytes stored in the CORE .bin for segment 0. */
  __CORE_CODE_END__ = .;

  /* ------------------------------------------------------------------ */
  /* BSS (NOT in the .bin). Firmware zeroes [__CORE_CODE_END__, here).  */
  /* ------------------------------------------------------------------ */
  .bss (NOLOAD) :
  {
    . = ALIGN(8);
    *(.bss*)
    *(COMMON)
    . = ALIGN(8);
  } >RAM_EMU :data

  __CORE_BSS_END__ = .;

  ASSERT(__CORE_BSS_END__ <= __RAM_EMU_END__,
         "Error: core code+data+bss overflows RAM_EMU")

  /* Empty unwind table bounds (Stella / -lstdc++ may still reference). */
  __exidx_start = .;
  __exidx_end = .;

  /DISCARD/ :
  {
    *(.fini_array*)
    *(.preinit_array*)
    *(.ARM.exidx*)
    *(.ARM.extab*)
    *(.comment)
    *(.ARM.attributes)
  }
}
