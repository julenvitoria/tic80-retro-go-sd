/* TIC-80 on the Game & Watch: the Retro-Go SD external core.

   The firmware loads this core into RAM_EMU and calls app_main(); the game is
   the selected .tic (tools/tic_prep.py), which the firmware caches into the
   QSPI flash and maps. The engine copies the cart into its own state as it
   loads (tic_cart_load), so the mapped file is read once.

   Screen: the engine composes its 240x136 picture, with the border, as
   BGRA8888 a row at a time (TIC_BLIT_ROWS: the whole picture would take
   147 KB); each row is converted to RGB565 and scaled by 4/3 straight into
   the LCD's back buffer -- 320x181, centred, the bands above and below in
   the border's colour -- and the buffers swap. A frame the firmware's pacer
   will not show is run without being composed.
   Sound: the engine's stereo at 44100 Hz (735 samples a frame, its own
   rate), summed to mono into a ring the firmware's DMA interrupt plays
   from, the menu volume applied there; the loop waits while three frames
   of sound are queued, which paces it at 60 frames a second.
   Persistent memory (pmem): /data/tic80/<cart>.pmem, read at start and
   written when it changed, at most once a second, and on leaving. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>

#include "common.h"
#include "gw_lcd.h"
#include "gw_audio.h"
#include "rom_manager.h"
#include "odroid_system.h"
#include "odroid_overlay.h"
#include "odroid_settings.h"
#include "odroid_sdcard.h"
#include "gw_malloc.h"
#include "gw_core_bridge.h"

#include "tic80.h"
#include "api.h"
#include "core/core.h"
#include "cart.h"
#include "tic_heap.h"

#define APP_ID          1           /* APPID_CORE */
#define SAMPLE_RATE     TIC80_SAMPLERATE
#define FRAME_SAMPLES   (SAMPLE_RATE / TIC80_FRAMERATE)
#define LCD_W           GW_LCD_WIDTH
#define LCD_H           GW_LCD_HEIGHT
#define RAM_RESERVE     (8 * 1024)
#define AHB_LEAVE       (24 * 1024)
#define DTCM_HEAP_MAX   (128 * 1024)
#define AHB_HEAP_MAX    (96 * 1024)

/* the picture on the panel: 240x136 scaled by 4/3 */
#define OUT_W           320
#define OUT_H           181
#define OUT_Y           ((LCD_H - OUT_H) / 2)

/* Read by a probe (probe.py --watch): how far start-up got, frames run */
volatile uint32_t tic_stage, tic_frames, tic_skipped;
volatile uint32_t tic_heap_size, tic_heap_used, tic_heap_peak;
volatile uint32_t tic_cyc_mean, tic_cyc_max;    /* DWT cycles of a frame's work, last 64 frames */
volatile uint32_t tic_snd_under;                /* samples the DMA found the ring without */
volatile uint32_t tic_snd_extra;                /* frames of sound made without a game frame (audio_keep_up) */
volatile uint32_t tic_skip_fw, tic_skip_snd;    /* frames not composed: the firmware's pacer said so, the sound */
volatile uint32_t tic_errors;                   /* script errors reported */
enum { ST_ENTRY = 1, ST_HEAP, ST_CACHED, ST_LOADED, ST_RUNNING, ST_FAILED = 0xDEAD };

static tic_mem *tic;
static uint16_t *drawn;             /* the LCD buffer the last frame went into */
static bool exit_requested;

static void fail(const char *what, const char *detail);

/* ------------------------------------------------------------------- input */

/* TIC-80's gamepad: up down left right, then A (Z), B (X), X (A), Y (S).
   The G&W's A and B are TIC's A and B; GAME and TIME are its X and Y, and on
   the Zelda console START and SELECT are too. PAUSE/SET stays the
   firmware's menu. */
static u8 gamepad(const odroid_gamepad_state_t *joy)
{
    u8 b = 0;
    if (joy->values[ODROID_INPUT_UP])     b |= 1 << 0;
    if (joy->values[ODROID_INPUT_DOWN])   b |= 1 << 1;
    if (joy->values[ODROID_INPUT_LEFT])   b |= 1 << 2;
    if (joy->values[ODROID_INPUT_RIGHT])  b |= 1 << 3;
    if (joy->values[ODROID_INPUT_A])      b |= 1 << 4;
    if (joy->values[ODROID_INPUT_B])      b |= 1 << 5;
    if (joy->values[ODROID_INPUT_START] || joy->values[ODROID_INPUT_X]) b |= 1 << 6;
    if (joy->values[ODROID_INPUT_SELECT] || joy->values[ODROID_INPUT_Y]) b |= 1 << 7;
    return b;
}

/* ------------------------------------------------------------------- video */

/* The LCD's buffers are mapped strongly-ordered (no cache, no write buffer:
   the firmware's MPU setup), so each pixel is written once, a whole row at
   a time from a converted row in cached RAM. */
static inline uint16_t rgb565(u32 c)
{
    return (uint16_t)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F));
}

static void wait_swap(void)
{
    uint32_t t0 = HAL_GetTick();
    while (lcd_is_swap_pending()) {
        wdog_refresh();
        if (HAL_GetTick() - t0 >= 100) break;
        cpumon_sleep();
    }
}

static void fill_rows(uint16_t *fb, int y0, int y1, uint16_t c)
{
    uint32_t c2 = (uint32_t)c | (uint32_t)c << 16;
    uint32_t *p = (uint32_t *)(fb + y0 * LCD_W), *e = (uint32_t *)(fb + y1 * LCD_W);
    while (p < e) *p++ = c2;
}

/* The engine composes the picture a row at a time (TIC_BLIT_ROWS) and hands
   each over here, into the back buffer: x 240 -> 320 (every third pixel
   twice), y 136 -> 181 (each picture row onto the one or two output rows
   whose source it is). The border's rows give the colour of the bands
   above and below: the last one before the picture, the first after. */
static uint16_t *row_fb;                    /* the back buffer of the frame being composed */
static uint8_t out_first[TIC80_HEIGHT], out_count[TIC80_HEIGHT];

static void rows_init(void)
{
    for (int y = 0; y < OUT_H; y++) {
        int sy = y * TIC80_HEIGHT / OUT_H;
        if (!out_count[sy]) out_first[sy] = (uint8_t)y;
        out_count[sy]++;
    }
}

static void take_row(s32 row, const u32 *pixels)
{
    uint16_t *fb = row_fb;
    if (row == TIC80_MARGIN_TOP - 1) {
        fill_rows(fb, 0, OUT_Y, rgb565(pixels[0]));
        return;
    }
    if (row == TIC80_MARGIN_TOP + TIC80_HEIGHT) {
        fill_rows(fb, OUT_Y + OUT_H, LCD_H, rgb565(pixels[0]));
        return;
    }
    int sy = row - TIC80_MARGIN_TOP;
    if (sy < 0 || sy >= TIC80_HEIGHT) return;
    uint16_t *d = fb + (OUT_Y + out_first[sy]) * LCD_W, *first = d;
    const u32 *s = pixels + TIC80_MARGIN_LEFT;
    for (int x = 0; x < TIC80_WIDTH; x += 3, s += 3, d += 4) {
        uint16_t a = rgb565(s[0]), b = rgb565(s[1]), c = rgb565(s[2]);
        d[0] = a;
        d[1] = b;
        d[2] = b;
        d[3] = c;
    }
    for (int k = 1; k < out_count[sy]; k++) memcpy(first + k * LCD_W, first, LCD_W * 2);
}

/* the frame's picture into the back buffer -- once a pending swap is done
   (until the vblank the buffer is still on the glass): the main loop waits
   for it before the frame, so the wait is not counted as the frame's work */
static void compose(void)
{
    row_fb = lcd_get_active_buffer();
    tic_core_blit(tic);
    drawn = row_fb;
}

/* the pause menu repaints over the last frame: put it in the back buffer */
static void repaint(void)
{
    uint16_t *fb = lcd_get_active_buffer();
    if (drawn && drawn != fb) memcpy(fb, drawn, LCD_W * LCD_H * sizeof(uint16_t));
}

static void *screenshot(void)
{
    repaint();
    return lcd_get_active_buffer();
}

/* ------------------------------------------------------------------- sound */

#define RING 4096                           /* samples, a power of two: 93 ms */
#define QUEUE 3                             /* frames of sound queued at most */
static int16_t ring[RING];
static volatile uint16_t ring_head, ring_tail;
static uint32_t snd_edges;
static uint16_t snd_tail;

static int ring_fill(void) { return (ring_head - ring_tail) & (RING - 1); }

static void audio_restart(void)
{
    common_emu_state.frame_time_10us = (int16_t)(100000 / TIC80_FRAMERATE);
    audio_stop_playing();
    audio_clear_buffers();
    audio_start_playing((uint16_t)FRAME_SAMPLES);
    pcm_attach(ring, RING, &ring_head, &ring_tail);
    pcm_audio_enable(1);
    snd_edges = dma_counter;
    snd_tail = ring_tail;
}

static void audio_release(void)
{
    pcm_audio_enable(0);
    audio_stop_playing();
}

/* the samples the engine made last (stereo) into the ring, mono */
static void audio_push(void)
{
    const s16 *s = tic->product.samples.buffer;
    int n = tic->product.samples.count / 2;
    if (ring_fill() + n >= RING) return;
    uint16_t h = ring_head;
    for (int k = 0; k < n; k++) {
        ring[h] = (int16_t)((s[2 * k] + s[2 * k + 1]) >> 1);
        h = (uint16_t)((h + 1) & (RING - 1));
    }
    __asm__ volatile("" ::: "memory");      /* the samples before the head that shows them */
    ring_head = h;
}

/* the frame's samples into the ring, with the menu's volume, counting what
   the DMA found missing since the last frame */
static void audio_submit(void)
{
    static int vol, muted;
    if ((tic_frames & 3) == 0 || tic_frames < 4) {
        muted = common_emu_sound_loop_is_muted();
        vol = common_emu_sound_get_volume();
    }
    /* muted: played at volume 0, never with play = 0 -- the firmware then
       writes silence without taking from the ring, and the pacing below
       waited out its timeout every few frames (gmrunner's lesson) */
    pcm_audio_set(muted ? 0 : vol, 1);
    pcm_audio_enable(1);
    {
        uint32_t e = dma_counter;
        uint16_t tl = ring_tail;
        int due = (int)(e - snd_edges) * FRAME_SAMPLES;
        int took = (tl - snd_tail) & (RING - 1);
        /* (muted as well: the ring is played at volume 0, taken all the same --
           with the volume at its minimum this counted nothing) */
        if (due > took && tic_frames > 8 && (int)(e - snd_edges) <= QUEUE + 4)
            tic_snd_under += (uint32_t)(due - took);
        snd_edges = e;
        snd_tail = tl;
    }
    audio_push();
}

/* A game slower than 60 frames a second (its Lua too heavy for the console)
   makes 735 samples a frame while the DMA takes more: the sound came out in
   pieces (Balmung lost 42 % of it on the console). So the sound goes on
   without the game: while the ring holds less than the DMA will take during
   the next game frame -- the most it took during one lately, and half a
   frame more -- the music and the effects are ticked and synthesized on
   their own (tic_core_sound_tick_start/end and tic_core_synth_sound, what a
   game frame does for them), and play at their tempo and pitch, ahead of
   the game: gmrunner's answer to the same problem. The registers a cart
   writes itself hold as they were (the engine's ring of them, made so that
   a late tick does not crackle). */
#define EXTRA_MAX 6                         /* frames of sound made at most after a game frame */
static int snd_need;                        /* samples the DMA takes during a game frame, lately at most */

static int audio_target(void) { return snd_need + FRAME_SAMPLES / 2; }

static void audio_keep_up(uint32_t edges_this_frame)
{
    int took = (int)edges_this_frame * FRAME_SAMPLES;
    snd_need = took > snd_need ? took : snd_need - snd_need / 32;   /* the peak, slowly let go */
    for (int k = 0; k < EXTRA_MAX && ring_fill() < audio_target(); k++) {
        tic_core_sound_tick_start(tic);
        tic_core_sound_tick_end(tic);
        tic_core_synth_sound(tic);
        audio_push();
        tic_snd_extra++;
    }
}

/* the frame's pacing: no more than QUEUE frames of sound queued (or what
   audio_keep_up() keeps for a slow game); a DMA that stands still 200 ms
   is started again (gmrunner's lesson: the wait must not be endless, or the
   watchdog resets the console) */
static void audio_pace(void)
{
    uint32_t t0 = HAL_GetTick();
    int limit = (QUEUE - 1) * FRAME_SAMPLES;
    if (audio_target() > limit) limit = audio_target();
    while (ring_fill() > limit) {
        uint32_t d = dma_counter;
        while (dma_counter == d) {
            wdog_refresh();
            if (HAL_GetTick() - t0 > 200) {
                ring_head = ring_tail;
                audio_restart();
                return;
            }
            cpumon_sleep();
        }
    }
}

/* Whether the frame about to run is composed: with a frame of sound or less
   queued the game is behind, and the frame runs without the blit (at most
   three in a row) to catch up. A game too slow to catch up gets its sound
   made without it (audio_keep_up()), which also forgives its lag: the ring
   is filled again, so such a game is composed every frame and moves
   smoothly at its own speed, instead of showing one frame in four. */
static bool audio_can_draw(void) { return ring_fill() > FRAME_SAMPLES; }

/* --------------------------------------------------------- persistent memory */

static char pmem_path[256];
static tic_persistent pmem_saved;

static void pmem_load(void)
{
    FILE *f = fopen(pmem_path, "rb");
    if (!f) return;
    size_t n = fread(&tic->ram->persistent, 1, sizeof(tic_persistent), f);
    fclose(f);
    (void)n;
    memcpy(&pmem_saved, &tic->ram->persistent, sizeof pmem_saved);
}

static void pmem_save(bool force)
{
    if (!pmem_path[0]) return;
    if (!force && !memcmp(&pmem_saved, &tic->ram->persistent, sizeof pmem_saved)) return;
    memcpy(&pmem_saved, &tic->ram->persistent, sizeof pmem_saved);
    FILE *f = fopen(pmem_path, "wb");
    if (!f) return;
    fwrite(&pmem_saved, 1, sizeof pmem_saved, f);
    fclose(f);
}

static void set_paths(const char *rom)
{
    const char *base = strrchr(rom, '/');
    base = base ? base + 1 : rom;
    char stem[96];
    snprintf(stem, sizeof stem, "%.95s", base);
    char *dot = strrchr(stem, '.');
    if (dot) *dot = 0;
    odroid_sdcard_mkdir("/data");
    odroid_sdcard_mkdir("/data/tic80");
    snprintf(pmem_path, sizeof pmem_path, "/data/tic80/%s.pmem", stem);
}

/* ------------------------------------------------------ firmware callbacks */

static bool no_state(const char *path) { (void)path; return false; }

static void core_shutdown(void)
{
    if (tic_stage == ST_RUNNING) pmem_save(false);
}

static void sleep_wake(void)
{
    odroid_audio_init(SAMPLE_RATE);
    audio_restart();
}

/* ------------------------------------------------------------ the engine */

static char error_text[192];

static void on_error(void *data, const char *info)
{
    (void)data;
    tic_errors++;
    snprintf(error_text, sizeof error_text, "%s", info ? info : "");
    printf("tic80: error: %s\n", error_text);
}

static void on_trace(void *data, const char *text, u8 color)
{
    (void)data; (void)color;
    printf("tic80: %s\n", text ? text : "");
}

static void on_exit_req(void *data) { (void)data; exit_requested = true; }

static u64 counter(void *data) { (void)data; return HAL_GetTick(); }
static u64 freq(void *data) { (void)data; return 1000; }

/* tic80_tick without its blit: the blit is made only for a frame shown */
static void tick(bool draw, u8 pad)
{
    tic->ram->input.gamepads.first.data = pad;
    static tic_tick_data data;           /* the engine keeps a pointer to it (core->data) */
    data = (tic_tick_data){
        .error = on_error, .trace = on_trace, .exit = on_exit_req,
        .data = NULL, .start = 0, .counter = counter, .freq = freq,
    };
    tic_core_tick_start(tic);
    tic_core_tick(tic, &data);
    tic_core_tick_end(tic);
    if (draw) compose();
    tic_core_synth_sound(tic);
}

/* ------------------------------------------------------------------ errors */

static void fail(const char *what, const char *detail)
{
    tic_stage = ST_FAILED;
    audio_release();
    printf("tic80: %s %s\n", what, detail ? detail : "");
    gw_firmware_abi()->draw_error_screen("TIC-80", what, detail ? detail : "");
    lcd_swap();
    for (;;) {
        wdog_refresh();
        odroid_gamepad_state_t joy;
        odroid_input_read_gamepad(&joy);
        if (joy.values[ODROID_INPUT_B] || joy.values[ODROID_INPUT_POWER])
            odroid_system_switch_app(0);
        HAL_Delay(20);
    }
}

/* -------------------------------------------------------------------- main */

/* A block for the heap with its start rounded up and its end down to 4 KB,
   and no more than cap */
static void *heap_block(void *p, size_t n, size_t cap, size_t *out)
{
    *out = 0;
    if (!p) return NULL;
    uintptr_t a = ((uintptr_t)p + 4095) & ~(uintptr_t)4095, e = ((uintptr_t)p + n) & ~(uintptr_t)4095;
    if (e <= a) return NULL;
    *out = e - a < cap ? e - a : cap;
    return (void *)a;
}

void app_main(uint8_t load, uint8_t start_paused, int8_t save_slot)
{
    (void)load; (void)save_slot;
    start_paused = 0;                        /* no save states: nothing to hold still for */
    gw_core_bridge_init();
    tic_stage = ST_ENTRY;

    ram_start = (uint32_t)&__CORE_BSS_END__;
    size_t avail = ram_get_free_size();
    size_t heap_n = avail > RAM_RESERVE ? avail - RAM_RESERVE : 0;
    void *heap_mem = heap_n ? heap_block(ram_malloc(heap_n), heap_n, SIZE_MAX, &heap_n) : NULL;

    common_emu_state.pause_after_frames = 0;
    odroid_system_init(APP_ID, SAMPLE_RATE);
    odroid_system_emu_init(&no_state, &no_state, &screenshot, &core_shutdown, &sleep_wake, NULL, NULL);
    lcd_clear_buffers();
    /* the panel at TIC-80's 60 frames a second. The firmware's own 60 is
       59.64 Hz (PLL3 at 6 MHz, 100,608 dots a refresh) while the sound's
       DMA takes a frame's 735 samples 60.00003 times a second (PLL2 for
       44,100: 44,100.02): the ring ran short every 2.75 s and a frame went
       unshown. In millihertz the firmware sets PLL3's fractional divider
       (since 42899458; the ABI this core needs is later): 59.99978 Hz, a
       frame's drift in an hour */
    lcd_set_refresh_rate(60000);

    if (!heap_mem || !tic_heap_init(heap_mem, heap_n)) fail("no memory for the heap", NULL);
    size_t dn = dtc_get_free_size(), an = ahb_get_free_size(), dtc_n = 0, ahb_n = 0;
    if (dn > 16 * 1024) {
        dtc_n = dn - 2 * 1024;
        void *p = heap_block(dtc_malloc(dtc_n), dtc_n, DTCM_HEAP_MAX, &dtc_n);
        if (!tic_heap_add(p, dtc_n)) dtc_n = 0;
    }
    if (an > AHB_LEAVE + 16 * 1024) {
        ahb_n = an - AHB_LEAVE;
        void *p = heap_block(ahb_malloc(ahb_n), ahb_n, AHB_HEAP_MAX, &ahb_n);
        if (!tic_heap_add(p, ahb_n)) ahb_n = 0;
    }
    tic_heap_size = (uint32_t)(heap_n + dtc_n + ahb_n);
    printf("tic80: heap %u KB + DTCM %u KB (of %u free) + AHB %u KB (of %u free)\n", (unsigned)(heap_n >> 10),
           (unsigned)(dtc_n >> 10), (unsigned)(dn >> 10), (unsigned)(ahb_n >> 10), (unsigned)(an >> 10));
    tic_stage = ST_HEAP;

    if (!ACTIVE_FILE || !ACTIVE_FILE->path[0]) fail("no game selected", NULL);
    uint32_t size = ACTIVE_FILE->size;
    const uint8_t *data = odroid_overlay_cache_file_in_flash(ACTIVE_FILE->path, &size, false);
    if (!data || size < 4) fail("cannot read", ACTIVE_FILE->path);
    tic_stage = ST_CACHED;

    rows_init();
    tic_blit_row_hook = take_row;
    /* BGRA8888: bytes B, G, R, A, which a little-endian word reads as
       0xAARRGGBB, what rgb565() takes (ARGB8888's bytes A, R, G, B read as
       0xBBGGRRAA: every colour came out blue) */
    tic = tic_core_create(SAMPLE_RATE, TIC80_PIXEL_COLOR_BGRA8888);
    if (!tic) fail("out of memory", "for the engine");
    tic_cart_load(&tic->cart, data, (s32)size);
    if (!tic_get_script(tic) || !tic_get_script(tic)->name) fail("no script language", ACTIVE_FILE->name);
    tic_api_reset(tic);
    set_paths(ACTIVE_FILE->path);
    pmem_load();
    tic_stage = ST_LOADED;
    {
        size_t s, u, p;
        tic_heap_stats(&s, &u, &p);
        printf("tic80: %s loaded, %u KB of %u KB in use\n", ACTIVE_FILE->name, (unsigned)(u >> 10),
               (unsigned)(s >> 10));
    }

    audio_restart();
    odroid_dialog_choice_t options[] = { ODROID_DIALOG_CHOICE_LAST };
    tic_stage = ST_RUNNING;
    common_emu_enable_dwt_cycles();
    uint32_t pmem_tick = HAL_GetTick();
    for (;;) {
        wdog_refresh();
        uint32_t edges0 = dma_counter;
        bool fw = common_emu_frame_loop(), ahead = audio_can_draw();
        bool draw = fw && ahead;
        tic_skip_fw += !fw;
        tic_skip_snd += !ahead;
        static int skip_run;
        if (draw || ++skip_run > 3) { draw = true; skip_run = 0; }
        odroid_gamepad_state_t joy;
        odroid_input_read_gamepad(&joy);
        common_emu_input_loop(&joy, options, &repaint);

        if (draw) wait_swap();
        uint32_t c0 = common_emu_get_dwt_cycles();
        tick(draw, gamepad(&joy));
        uint32_t c1 = common_emu_get_dwt_cycles();
        tic_skipped += !draw;
        if (error_text[0]) fail("script error", error_text);
        if (exit_requested) {
            pmem_save(false);
            audio_release();
            odroid_system_switch_app(0);
        }
        if (draw) {
            common_ingame_overlay();
            lcd_swap();
        }
        audio_submit();
        tic_frames++;
        audio_keep_up(dma_counter - edges0);
        {
            static uint32_t sum, top, k;
            uint32_t c = c1 - c0;
            sum += c;
            if (c > top) top = c;
            if (++k == 64) {
                tic_cyc_mean = sum / 64;
                tic_cyc_max = top;
                sum = top = k = 0;
                size_t hs, hu, hp;
                tic_heap_stats(&hs, &hu, &hp);
                tic_heap_used = (uint32_t)hu;
                tic_heap_peak = (uint32_t)hp;
            }
        }
        if (HAL_GetTick() - pmem_tick >= 1000) {
            pmem_tick = HAL_GetTick();
            pmem_save(false);
        }
        audio_pace();
    }
}
