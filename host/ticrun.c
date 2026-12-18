/* ticrun: the console core's engine on the PC, without a window.

     build/ticrun CART.tic [--frames N] [--shot F[,F...]] [--out DIR]
                           [--wav FILE] [--press F:BUTTONS[,F:BUTTONS...]]
                           [--heap-cap BYTES] [--console-heap] [--pools A,B,C]
                           [--big BYTES] [--dump-bank FILE]

   Runs a cart for N frames (default 300) at a fixed clock -- time() moves
   1000/60 ms a frame, so every run of the same cart and presses gives the
   same frames -- and prints one line a frame: its number and an FNV-1a hash
   of the 240x136 picture. That line is what two builds are compared by.
   --shot writes those frames as DIR/frame_NNNNN.ppm, --wav the sound
   (44100 Hz stereo, s16). --press holds gamepad buttons from frame F on:
   "60:a,90:,120:right+b" -- letters up down left right a b x y, empty to
   let go.

   At the end it prints the memory: the engine's structures and the most
   the heap held at once (malloc is wrapped: -Wl,--wrap), which is what
   has to fit in the console's RAM. --heap-cap makes allocations past it
   fail, as on the console when its heap is full; but a cap counts bytes
   only. --console-heap runs the console's own heap instead (port/tic_heap.c,
   host/console_heap.c: TLSF in pools of the console's sizes, 540, 100 and
   48 KB), so a cart that finds no room for one block in a fragmented heap
   fails here as there (Deadly Skeltons: 494 KB was enough capped, not 688
   in pools). --pools sets the pools' sizes in KB (default 539,102,55,7, what
   the console's log line "tic80: heap ..." says); a refusal prints the frame,
   the size, and what was free then, in all and in each pool's largest
   block; --big prints every allocation of at least that many bytes. The PC
   build must be 32-bit (M32=1). --dump-bank writes bank 0 as the engine
   loaded it (tools/tic_prep.py's bank image is checked so).

   TICRUN_SEED=N sets Lua's string hash seed (src/glue.h; 0 by default). A
   cart near the heap's limit lives or dies by the order its strings are
   freed in, so one run proves nothing: Last in Space, played 2 minutes,
   died in 2 of 8 seeds, and in 6 of 8 once the command line moved the
   stack (the seed mixes in addresses). Compare an allocator change over
   many seeds, never over one run. (2026-12-18: two heaps for small and big
   blocks, a best fit within TLSF's class, a 24 KB reserve and 12 KB more
   heap all died as often or more; at its death the heap is full: 5,170
   blocks, 3,864 of 64 bytes or less, 20 KB of headers. 21 KB more heap --
   8-byte, not 4 KB, aligned blocks and the ITCM's leftover -- took Last in
   Space's deaths from 12 to 2 of 16 seeds.) TICRUN_ZERO=1 zeroes the pools
   first. A cart whose tables have objects for keys (pairs() in address
   order: Deadly Skeltons) draws otherwise with another layout of the pools;
   that is not a fault. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <malloc.h>

#include "tic80.h"
#include "api.h"
#include "core/core.h"
#include "cart.h"

/* ------------------------------------------------------------ heap count */

static size_t heap_now, heap_peak, heap_allocs, heap_cap, heap_refused;

/* --heap-cap: allocations that would take the heap past it fail, as the
   console's heap does when it is full (Lua then collects its garbage and
   tries again; an engine allocation that fails is reported) */
static int over_cap(size_t n)
{
    if (heap_cap && heap_now + n > heap_cap) { heap_refused++; return 1; }
    return 0;
}

void *__real_malloc(size_t n);
void *__real_calloc(size_t n, size_t m);
void *__real_realloc(void *p, size_t n);
void __real_free(void *p);

static void count_add(void *p)
{
    if (!p) return;
    heap_now += malloc_usable_size(p);
    if (heap_now > heap_peak) heap_peak = heap_now;
    heap_allocs++;
}
static void count_sub(void *p) { if (p) heap_now -= malloc_usable_size(p); }

/* --console-heap: the console's own heap (host/console_heap.c) in pools of
   the console's sizes, instead of the PC's with a cap */
void *th_malloc(size_t n);
void *th_calloc(size_t n, size_t m);
void *th_realloc(void *p, size_t n);
void th_free(void *p);
bool tic_heap_init(void *mem, size_t size);
bool tic_heap_add(void *mem, size_t size);
void tic_heap_stats(size_t *size, size_t *used, size_t *peak);
size_t tic_heap_largest_free(int k);
int tic_heap_regions(void);
ptrdiff_t tic_heap_room(void);
#if defined(LUA_GC_ROOM)
extern ptrdiff_t (*lua_gc_room)(void);
#endif
extern volatile uint32_t tic_heap_fails, tic_heap_fail_size, tic_heap_fail_free, tic_heap_fail_largest;
static int console_heap;
static uint64_t frame_no;
unsigned int ticrun_seed;                   /* Lua's hash seed (src/glue.h): TICRUN_SEED */
static size_t big_alloc;                    /* --big: allocations this large are printed */
static size_t pool_kb[4] = {539, 102, 55, 7};   /* --pools, KB (the console's log line) */

struct th_census { size_t used_n, used_b, free_n, free_b, small_n, small_b; size_t by16[9]; };
void th_census(struct th_census *c);

/* a refusal since the last call: when, how large, and what was free then */
static void report_refusals(void)
{
    static uint32_t seen;
    if (!console_heap || tic_heap_fails == seen) return;
    size_t hs, hu, hp;
    tic_heap_stats(&hs, &hu, &hp);
    fprintf(stderr, "frame %llu: %u refused, the last %u B with %u B free (largest block %u B); now used %zu B, pools' largest:",
            (unsigned long long)frame_no, (unsigned)(tic_heap_fails - seen), (unsigned)tic_heap_fail_size,
            (unsigned)tic_heap_fail_free, (unsigned)tic_heap_fail_largest, hu);
    for (int k = 0; k < tic_heap_regions(); k++) fprintf(stderr, " %zu", tic_heap_largest_free(k));
    struct th_census c;
    th_census(&c);
    fprintf(stderr, "\n  blocks: %zu used (%zu B, %zu B of headers), of them %zu of <= 64 B (%zu B); %zu free (%zu B)\n  used by size (16 B steps, last >= 128):",
            c.used_n, c.used_b, c.used_n * 4, c.small_n, c.small_b, c.free_n, c.free_b);
    for (int k = 0; k < 9; k++) fprintf(stderr, " %zu", c.by16[k]);
    fprintf(stderr, "\n");
    seen = tic_heap_fails;
}

static void note_big(const char *what, size_t n, void *p)
{
    if (big_alloc && n >= big_alloc)
        fprintf(stderr, "frame %llu: %s %zu B -> %s\n", (unsigned long long)frame_no, what, n, p ? "ok" : "REFUSED");
}

void *__wrap_malloc(size_t n)
{
    if (console_heap) { heap_allocs++; void *p = th_malloc(n); note_big("malloc", n, p); return p; }
    if (over_cap(n)) return NULL;
    void *p = __real_malloc(n);
    count_add(p);
    return p;
}
void *__wrap_calloc(size_t n, size_t m)
{
    if (console_heap) { heap_allocs++; void *p = th_calloc(n, m); note_big("calloc", n * m, p); return p; }
    if (over_cap(n * m)) return NULL;
    void *p = __real_calloc(n, m);
    count_add(p);
    return p;
}
void __wrap_free(void *p)
{
    if (console_heap) { th_free(p); return; }
    count_sub(p);
    __real_free(p);
}
void *__wrap_realloc(void *p, size_t n)
{
    if (console_heap) { heap_allocs++; void *q = th_realloc(p, n); note_big("realloc", n, q); return q; }
    size_t old = p ? malloc_usable_size(p) : 0;
    if (n > old && over_cap(n - old)) return NULL;
    count_sub(p);
    void *q = __real_realloc(p, n);
    if (q) count_add(q);
    else if (p && n) count_add(p);          /* failed: the old block stays */
    return q;
}

/* ---------------------------------------------------------------- picture */

/* The picture: the engine's own buffer, or -- built as the console is, with
   TIC_BLIT_ROWS -- the rows it hands over one at a time, put together here */
#if defined(TIC_BLIT_ROWS)
static u32 rows[TIC80_FULLWIDTH * TIC80_FULLHEIGHT];
static void take_row(s32 row, const u32 *pixels)
{
    if (row >= 0 && row < TIC80_FULLHEIGHT) memcpy(rows + row * TIC80_FULLWIDTH, pixels, TIC80_FULLWIDTH * 4);
}
#define PICTURE(tic) ((const u32 *)rows)
#else
#define PICTURE(tic) ((const u32 *)(tic)->screen)
#endif

/* ------------------------------------------------------------------ clock */

static u64 counter(void *d) { (void)d; return frame_no * 1000 / 60; }
static u64 freq(void *d) { (void)d; return 1000; }

/* ------------------------------------------------------------------ input */

typedef struct { long frame; u8 buttons; } Press;

static u8 parse_buttons(const char *s, const char *end)
{
    static const char *names[8] = { "up", "down", "left", "right", "a", "b", "x", "y" };
    u8 b = 0;
    while (s < end) {
        const char *e = s;
        while (e < end && *e != '+') e++;
        for (int k = 0; k < 8; k++)
            if ((size_t)(e - s) == strlen(names[k]) && !strncmp(s, names[k], (size_t)(e - s))) b |= (u8)(1u << k);
        s = e < end ? e + 1 : e;
    }
    return b;
}

static int parse_presses(const char *arg, Press *out, int max)
{
    int n = 0;
    while (*arg && n < max) {
        const char *e = strchr(arg, ',');
        if (!e) e = arg + strlen(arg);
        const char *colon = memchr(arg, ':', (size_t)(e - arg));
        if (colon) {
            out[n].frame = strtol(arg, NULL, 10);
            out[n].buttons = parse_buttons(colon + 1, e);
            n++;
        }
        arg = *e ? e + 1 : e;
    }
    return n;
}

/* ----------------------------------------------------------------- output */

static uint32_t picture_hash(const u32 *screen)
{
    uint32_t h = 2166136261u;
    for (int y = 0; y < TIC80_HEIGHT; y++) {
        const u32 *row = screen + (y + TIC80_MARGIN_TOP) * TIC80_FULLWIDTH + TIC80_MARGIN_LEFT;
        for (int x = 0; x < TIC80_WIDTH; x++) {
            h = (h ^ (row[x] & 0xFFFFFF)) * 16777619u;
        }
    }
    return h;
}

static void write_ppm(const char *dir, long f, const u32 *screen)
{
    char path[512];
    snprintf(path, sizeof path, "%s/frame_%05ld.ppm", dir, f);
    FILE *o = fopen(path, "wb");
    if (!o) { perror(path); return; }
    fprintf(o, "P6\n%d %d\n255\n", TIC80_WIDTH, TIC80_HEIGHT);
    for (int y = 0; y < TIC80_HEIGHT; y++) {
        const u32 *row = screen + (y + TIC80_MARGIN_TOP) * TIC80_FULLWIDTH + TIC80_MARGIN_LEFT;
        for (int x = 0; x < TIC80_WIDTH; x++) {
            u32 c = row[x];                  /* BGRA8888's bytes: 0xAARRGGBB */
            u8 rgb[3] = { (u8)(c >> 16), (u8)(c >> 8), (u8)c };
            fwrite(rgb, 1, 3, o);
        }
    }
    fclose(o);
}

static void wav_header(FILE *o, uint32_t samples)
{
    uint32_t data = samples * 2 * 2, rate = TIC80_SAMPLERATE, brate = rate * 4;
    uint16_t ch = 2, bits = 16, fmt = 1, align = 4;
    uint32_t riff = 36 + data, fmtlen = 16;
    fwrite("RIFF", 1, 4, o); fwrite(&riff, 4, 1, o); fwrite("WAVEfmt ", 1, 8, o);
    fwrite(&fmtlen, 4, 1, o); fwrite(&fmt, 2, 1, o); fwrite(&ch, 2, 1, o);
    fwrite(&rate, 4, 1, o); fwrite(&brate, 4, 1, o); fwrite(&align, 2, 1, o); fwrite(&bits, 2, 1, o);
    fwrite("data", 1, 4, o); fwrite(&data, 4, 1, o);
}

/* ------------------------------------------------------------------- main */

static void on_trace(const char *text, u8 color) { (void)color; fprintf(stderr, "trace: %s\n", text); }
static void on_error(const char *info) { fprintf(stderr, "error: %s\n", info); }
static int exited;
static void on_exit_cb(void) { exited = 1; }

int main(int argc, char **argv)
{
    const char *cart = NULL, *outdir = ".", *wav = NULL, *dump_bank = NULL;
    long frames = 300;
    long shots[64];
    int nshots = 0;
    Press presses[64];
    int npress = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = strtol(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--out") && i + 1 < argc) outdir = argv[++i];
        else if (!strcmp(argv[i], "--wav") && i + 1 < argc) wav = argv[++i];
        else if (!strcmp(argv[i], "--heap-cap") && i + 1 < argc) heap_cap = (size_t)strtoul(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--console-heap")) console_heap = 1;
        else if (!strcmp(argv[i], "--pools") && i + 1 < argc) {
            char *s = argv[++i];
            for (int k = 0; k < 4; k++) pool_kb[k] = 0;
            for (int k = 0; k < 4 && *s; k++) {
                pool_kb[k] = strtoul(s, &s, 10);
                if (*s == ',') s++;
            }
        }
        else if (!strcmp(argv[i], "--big") && i + 1 < argc) big_alloc = (size_t)strtoul(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--dump-bank") && i + 1 < argc) dump_bank = argv[++i];
        else if (!strcmp(argv[i], "--press") && i + 1 < argc) npress = parse_presses(argv[++i], presses, 64);
        else if (!strcmp(argv[i], "--shot") && i + 1 < argc) {
            for (char *s = argv[++i]; *s && nshots < 64;) {
                shots[nshots++] = strtol(s, &s, 10);
                if (*s == ',') s++;
            }
        } else if (argv[i][0] != '-') cart = argv[i];
        else { fprintf(stderr, "unknown option %s\n", argv[i]); return 2; }
    }
    if (getenv("TICRUN_SEED")) ticrun_seed = (unsigned)strtoul(getenv("TICRUN_SEED"), NULL, 0);
    if (!cart) {
        fprintf(stderr, "usage: ticrun CART.tic [--frames N] [--shot F,..] [--out DIR] [--wav FILE] [--press F:BUTTONS,..]\n");
        return 2;
    }
    FILE *f = fopen(cart, "rb");
    if (!f) { perror(cart); return 1; }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (console_heap) {
        /* RAM_EMU's block, DTCM's and the AHB part, as the console has them
           (its log: 539 KB + 102 KB + 55 KB + the ITCM's 7 KB), each 4 KB aligned */
        size_t sz[4];
        for (int k = 0; k < 4; k++) sz[k] = pool_kb[k] * 1024;
        for (int k = 0; k < 4 && sz[k]; k++) {
            uintptr_t a = ((uintptr_t)__real_malloc(sz[k] + 4096) + 4095) & ~(uintptr_t)4095;
            if (getenv("TICRUN_ZERO")) memset((void *)a, 0, sz[k]);   /* (a cart reading memory never written) */
            if (!(k == 0 ? tic_heap_init((void *)a, sz[k]) : tic_heap_add((void *)a, sz[k]))) {
                fprintf(stderr, "console heap: pool %d refused\n", k);
                return 1;
            }
        }
    }
#if defined(LUA_GC_ROOM)
    if (console_heap) lua_gc_room = tic_heap_room;   /* as the console's port sets it */
#endif
    /* outside the counted heap: the console reads the cart where the
       firmware maps it, from the flash, not from its heap */
    void *data = __real_malloc((size_t)size);
    if (fread(data, 1, (size_t)size, f) != (size_t)size) { perror(cart); return 1; }
    fclose(f);

#if defined(TIC_BLIT_ROWS)
    tic_blit_row_hook = take_row;
#endif
    size_t before = heap_now;
    tic80 *tic = tic80_create(TIC80_SAMPLERATE, TIC80_PIXEL_COLOR_BGRA8888);
    tic->callback.trace = on_trace;
    tic->callback.error = on_error;
    tic->callback.exit = on_exit_cb;
    size_t created = heap_now - before;
    tic80_load(tic, data, (s32)size);
    report_refusals();
    /* not freed: built as the console is (TIC_CART_CODE_EXTERNAL), the engine
       reads the cart's code where it was loaded, as from the console's flash */

    if (dump_bank) {                          /* bank 0 as the engine loaded it */
        tic_mem *mem = (tic_mem *)tic;
        FILE *o = fopen(dump_bank, "wb");
        if (!o) { perror(dump_bank); return 1; }
#if defined(TIC_CART_BANK_EXTERNAL)
        for (size_t off = 0; off < sizeof(tic_bank); off++)
            fputc(tic_cart_bank_at(&mem->cart, (s32)off) ? *tic_cart_bank_at(&mem->cart, (s32)off) : 0, o);
#else
        fwrite(&mem->cart.banks[0], 1, sizeof(tic_bank), o);
#endif
        fclose(o);
    }

    FILE *w = wav ? fopen(wav, "wb") : NULL;
    uint32_t wav_samples = 0;
    if (w) wav_header(w, 0);

    tic80_input input;
    memset(&input, 0, sizeof input);
    int pi = 0;
    for (frame_no = 0; (long)frame_no < frames && !exited; frame_no++) {
        while (pi < npress && presses[pi].frame <= (long)frame_no) input.gamepads.first.data = presses[pi++].buttons;
        tic80_tick(tic, input, counter, freq);
        tic80_sound(tic);
        report_refusals();
        printf("%ld %08x\n", (long)frame_no, picture_hash(PICTURE(tic)));
        for (int s = 0; s < nshots; s++)
            if (shots[s] == (long)frame_no) write_ppm(outdir, (long)frame_no, PICTURE(tic));
        if (w) {
            fwrite(tic->samples.buffer, sizeof(s16), (size_t)tic->samples.count, w);
            wav_samples += (uint32_t)tic->samples.count / 2;
        }
    }
    if (w) { fseek(w, 0, SEEK_SET); wav_header(w, wav_samples); fclose(w); }

    if (console_heap) {
        size_t hs, hu, hp;
        tic_heap_stats(&hs, &hu, &hp);
        heap_peak = hp;
        heap_refused = tic_heap_fails;
    }
    fprintf(stderr, "memory: tic_core %zu B, tic_mem %zu B (cart %zu, ram %zu); "
            "created %zu B; heap peak %zu B in %zu allocations; %zu refused\n",
            sizeof(tic_core), sizeof(tic_mem), sizeof(tic_cartridge), sizeof(tic_ram),
            created, heap_peak, heap_allocs, heap_refused);
#if defined(LUA_CODE_IN_PLACE)
    {
        extern size_t luaU_code_kept, luaU_code_copied;
        fprintf(stderr, "lua code: %zu B used in place, %zu B copied\n", luaU_code_kept, luaU_code_copied);
    }
#endif
    tic80_delete(tic);
    return 0;
}
