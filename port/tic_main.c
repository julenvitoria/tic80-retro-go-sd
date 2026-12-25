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
/* What the heap leaves the firmware while a cart runs. RAM_EMU: nothing of
   the firmware's takes from it then (its ram_malloc is the launcher's: the
   covers, the lists); 1 KB to spare. AHB, the firmware's own malloc: the
   flash cache's table (4 KB, made when a cart is cached), the save slots'
   list, the files it opens (a FILE and its 1 KB buffer); 12 KB covers them.
   Each was a guess at 8 and 24 KB: 19 KB more heap, and Last in Space,
   played 2 minutes on the PC with the console's sizes, died in 2 of 16
   seeds instead of 9 */
#define RAM_RESERVE     (1 * 1024)
#define AHB_LEAVE       (12 * 1024)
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
volatile uint32_t tic_skip_fw, tic_skip_snd;    /* frames the firmware's pacer would skip (not obeyed); not composed: the sound behind */
volatile uint32_t tic_errors;                   /* script errors reported */
enum { ST_ENTRY = 1, ST_HEAP, ST_CACHED, ST_LOADED, ST_RUNNING, ST_FAILED = 0xDEAD };

static tic_mem *tic;
static uint16_t *drawn;             /* the LCD buffer the last frame went into */
static bool exit_requested;

static void fail(const char *what, const char *detail);
extern void (*lua_wdog_hook)(void);
static void wdog_cb(void) { wdog_refresh(); }
extern ptrdiff_t (*lua_gc_room)(void);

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

/* ------------------------------------------------------------------- mouse */

/* A cart played with the mouse (its "-- input: mouse", or the pause menu's
   Mouse: On): the D-pad moves a pointer, faster the longer it is held, A is
   the left button and B the right; GAME and TIME stay TIC's X and Y. The
   pointer is drawn over the frame, as TIC-80's own window draws it (the
   engine does not): an arrow for the system's cursors, or the sprite the
   cart chose for it (poke 0x3FFB), its colour 0 left out. */
enum { MOUSE_AUTO, MOUSE_ON, MOUSE_OFF };
static int mouse_setting;                   /* kept per cart: mouse_path */
static char mouse_path[256];                /* /data/tic80/<cart>.cfg, one byte: the cart's setting
                                               (the core's own settings made one cart's On every cart's) */
static int mouse_x = TIC80_WIDTH / 2 * 16, mouse_y = TIC80_HEIGHT / 2 * 16;   /* in 1/16 pixels */
static int mouse_speed;                     /* 1/16 pixels a frame */
static void mouse_auto_frame(void);
static char mouse_value[8];
static const char *const mouse_names[] = { "Auto", "On", "Off" };

/* Auto: by what the cart asked for in the last half second (api/luaapi.c's
   tic_input_used): the mouse and no buttons, the pointer; buttons and no
   mouse, the D-pad; both or neither, as it was -- at first as its metadata
   says ("-- input: mouse"; MineTic and Powder Game do not say it, and ask
   for the mouse in their menus, keys and buttons in a text field) */
static bool auto_mouse, auto_known;
static uint32_t mouse_asked = 1000, buttons_asked = 1000;   /* frames since each was asked for */

static void mouse_auto_frame(void)
{
    uint32_t u = tic_input_used;
    tic_input_used = 0;
    mouse_asked = (u & 2) ? 0 : mouse_asked + 1;
    buttons_asked = (u & 1) ? 0 : buttons_asked + 1;
    if (!auto_known && (u & 3)) {
        auto_known = true;
        auto_mouse = tic->input.mouse && !tic->input.gamepad;
    }
    bool m = mouse_asked < 30, b = buttons_asked < 30;
    if (m && !b) auto_mouse = true;
    if (b && !m) auto_mouse = false;
}

static bool mouse_mode(void)
{
    if (mouse_setting != MOUSE_AUTO) return mouse_setting == MOUSE_ON;
    return auto_mouse;
}

/* the pointer moved by the D-pad's bits of pad: 1 pixel a frame at first,
   up to 4 after 0.4 s held */
static void mouse_update(u8 pad)
{
    int dx = ((pad >> 3) & 1) - ((pad >> 2) & 1), dy = ((pad >> 1) & 1) - (pad & 1);
    if (dx || dy) mouse_speed = mouse_speed < 16 ? 16 : mouse_speed < 64 ? mouse_speed + 2 : 64;
    else mouse_speed = 0;
    mouse_x += dx * mouse_speed;
    mouse_y += dy * mouse_speed;
    if (mouse_x < 0) mouse_x = 0;
    if (mouse_x > (TIC80_WIDTH - 1) * 16) mouse_x = (TIC80_WIDTH - 1) * 16;
    if (mouse_y < 0) mouse_y = 0;
    if (mouse_y > (TIC80_HEIGHT - 1) * 16) mouse_y = (TIC80_HEIGHT - 1) * 16;
    tic80_mouse *m = &tic->ram->input.mouse;
    m->x = (u8)(mouse_x / 16 + TIC80_OFFSET_LEFT);
    m->y = (u8)(mouse_y / 16 + TIC80_OFFSET_TOP);
    m->btns = 0;
    m->left = (pad >> 4) & 1;
    m->right = (pad >> 5) & 1;
}

/* a TIC pixel of the pointer, scaled as the picture is (3 to 4 across) */
static void pointer_pixel(uint16_t *fb, int x, int y, uint16_t c)
{
    if (x < 0 || x >= TIC80_WIDTH || y < 0 || y >= TIC80_HEIGHT) return;
    int x0 = x * 4 / 3, x1 = (x + 1) * 4 / 3;
    for (int k = 0; k < out_count[y]; k++) {
        uint16_t *d = fb + (OUT_Y + out_first[y] + k) * LCD_W;
        for (int i = x0; i < x1; i++) d[i] = c;
    }
}

static void draw_pointer(uint16_t *fb)
{
    int px = mouse_x / 16, py = mouse_y / 16;
    if (tic->ram->vram.vars.cursor.system) {
        static const char *const arrow[] = {
            "1", "11", "121", "1221", "12221", "122221", "12211", "11 21",
        };
        for (int r = 0; r < 8; r++)
            for (int c = 0; arrow[r][c]; c++)
                if (arrow[r][c] != ' ') pointer_pixel(fb, px + c, py + r, arrow[r][c] == '1' ? 0x0000 : 0xFFFF);
        return;
    }
    const tic_tile *t = &tic->ram->sprites.data[tic->ram->vram.vars.cursor.sprite];
    for (int r = 0; r < 8; r++)
        for (int c = 0; c < 8; c++) {
            int i = r * 8 + c, ci = (t->data[i >> 1] >> ((i & 1) * 4)) & 15;
            if (!ci) continue;
            const tic_rgb *rgb = &tic->ram->vram.palette.colors[ci];
            pointer_pixel(fb, px + c, py + r,
                          (uint16_t)(((rgb->r & 0xF8) << 8) | ((rgb->g & 0xFC) << 3) | (rgb->b >> 3)));
        }
}

static bool mouse_cb(odroid_dialog_choice_t *option, odroid_dialog_event_t event, uint32_t repeat)
{
    (void)repeat;
    if (event == ODROID_DIALOG_PREV) mouse_setting = (mouse_setting + 2) % 3;
    if (event == ODROID_DIALOG_NEXT || event == ODROID_DIALOG_ENTER) mouse_setting = (mouse_setting + 1) % 3;
    if (event == ODROID_DIALOG_PREV || event == ODROID_DIALOG_NEXT || event == ODROID_DIALOG_ENTER) {
        FILE *f = fopen(mouse_path, "wb");
        if (f) {
            uint8_t b = (uint8_t)mouse_setting;
            fwrite(&b, 1, 1, f);
            fclose(f);
        }
    }
    snprintf(option->value, 8, "%s", mouse_names[mouse_setting]);
    return false;
}

/* the frame's picture into the back buffer -- once a pending swap is done
   (until the vblank the buffer is still on the glass): the main loop waits
   for it before the frame, so the wait is not counted as the frame's work */
static void compose(void)
{
    row_fb = lcd_get_active_buffer();
    tic_core_blit(tic);
    if (mouse_mode()) draw_pointer(row_fb);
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
    snprintf(mouse_path, sizeof mouse_path, "/data/tic80/%s.cfg", stem);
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
    mouse_auto_frame();
    if (mouse_mode()) {
        mouse_update(pad);
        pad &= 0xC0;                         /* the D-pad and A, B are the mouse's */
    }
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

/* A block for the heap with its start rounded up and its end down to 8
   bytes (all TLSF needs; at 4 KB, as it was, the three blocks lost 13 KB:
   AHB 48 KB of 55, DTCM 100 of 102), and no more than cap */
static void *heap_block(void *p, size_t n, size_t cap, size_t *out)
{
    *out = 0;
    if (!p) return NULL;
    uintptr_t a = ((uintptr_t)p + 7) & ~(uintptr_t)7, e = ((uintptr_t)p + n) & ~(uintptr_t)7;
    if (e <= a) return NULL;
    *out = e - a < cap ? e - a : cap;
    return (void *)a;
}

/* The whole data cache written back and emptied, line by line: the M7's
   CSSELR picks the L1 data cache, CCSIDR says its shape (the H7B0's: 4 ways
   of 128 lines of 32 bytes) and each write to DCCISW does one line */
static void __attribute__((noinline)) dcache_empty(void)
{
    volatile uint32_t *const csselr = (volatile uint32_t *)0xE000ED84;
    volatile uint32_t *const ccsidr = (volatile uint32_t *)0xE000ED80;
    volatile uint32_t *const dccisw = (volatile uint32_t *)0xE000EF74;
    *csselr = 0;
    __asm volatile("dsb");
    uint32_t shape = *ccsidr;
    uint32_t line_bits = (shape & 7) + 4, last_way = (shape >> 3) & 0x3ff, last_set = (shape >> 13) & 0x7fff;
    uint32_t way_bits = last_way ? __builtin_clz(last_way) : 0;
    for (uint32_t set = 0; set <= last_set; set++)
        for (uint32_t way = 0; way <= last_way; way++) *dccisw = way << way_bits | set << line_bits;
    __asm volatile("dsb\n\tisb");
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
    /* what the ITCM has after the core's code, ~7.6 KB: Lua's objects there
       as anywhere (the M7 reads and writes data in its ITCM at full speed).
       The firmware's logo cache asks it for 8 KB blocks, which the core's
       code already leaves no room for (and it copes); itc_malloc says no
       with 0xffffffff, not NULL */
    size_t in = itc_get_free_size(), itc_n = 0;
    if (in > 4096 + 256) {
        itc_n = in - 256;
        void *p = itc_malloc(itc_n);
        if (p == (void *)0xffffffff) p = NULL;
        p = heap_block(p, itc_n, SIZE_MAX, &itc_n);
        if (!tic_heap_add(p, itc_n)) itc_n = 0;
    }
    tic_heap_size = (uint32_t)(heap_n + dtc_n + ahb_n + itc_n);
    printf("tic80: heap %u KB + DTCM %u KB (of %u free) + AHB %u KB (of %u free) + ITCM %u B\n", (unsigned)(heap_n >> 10),
           (unsigned)(dtc_n >> 10), (unsigned)(dn >> 10), (unsigned)(ahb_n >> 10), (unsigned)(an >> 10), (unsigned)itc_n);
    tic_stage = ST_HEAP;

    if (!ACTIVE_FILE || !ACTIVE_FILE->path[0]) fail("no game selected", NULL);
    uint32_t size = ACTIVE_FILE->size;
    const uint8_t *data = odroid_overlay_cache_file_in_flash(ACTIVE_FILE->path, &size, false);
    if (!data || size < 4) fail("cannot read", ACTIVE_FILE->path);
    /* A precaution, never seen in this core: a line of the data cache read
       from that flash before the copy would still hold what was there before
       (another core's first read after a copy once gave the previous game's
       header) */
    dcache_empty();
    tic_stage = ST_CACHED;

    rows_init();
    tic_blit_row_hook = take_row;
    /* BGRA8888: bytes B, G, R, A, which a little-endian word reads as
       0xAARRGGBB, what rgb565() takes (ARGB8888's bytes A, R, G, B read as
       0xBBGGRRAA: every colour came out blue) */
    lua_wdog_hook = wdog_cb;                 /* a long frame refreshes the watchdog (third_party/lua/lvm.c) */
    lua_gc_room = tic_heap_room;             /* Lua's collector starts a cycle while the heap has room for it (lgc.c) */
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
    mouse_setting = MOUSE_AUTO;
    {
        FILE *f = fopen(mouse_path, "rb");
        uint8_t b;
        if (f) {
            if (fread(&b, 1, 1, f) == 1 && b <= MOUSE_OFF) mouse_setting = b;
            fclose(f);
        }
    }
    tic_stage = ST_RUNNING;
    common_emu_enable_dwt_cycles();
    uint32_t pmem_tick = HAL_GetTick();
    for (;;) {
        wdog_refresh();
        uint32_t edges0 = dma_counter;
        /* The firmware's pacing is called for what else it does (the low
           battery, the FPS counter), not for whether to draw: it keeps the
           time a frame was late, which a core paced by its sound never
           makes up (its frames do not run faster for being skipped), so a
           single stall -- the cart's loading -- left it drawing 1 frame in
           4 for good (Balmung's title, Mario's). The sound ring says it:
           behind, it skips */
        bool fw = common_emu_frame_loop(), ahead = audio_can_draw();
        bool draw = ahead;
        tic_skip_fw += !fw;
        tic_skip_snd += !ahead;
        static int skip_run;
        if (draw || ++skip_run > 3) { draw = true; skip_run = 0; }
        odroid_gamepad_state_t joy;
        odroid_input_read_gamepad(&joy);
        snprintf(mouse_value, sizeof mouse_value, "%s", mouse_names[mouse_setting]);
        odroid_dialog_choice_t options[] = {
            { 100, "Mouse", mouse_value, 1, &mouse_cb },
            ODROID_DIALOG_CHOICE_LAST,
        };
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
