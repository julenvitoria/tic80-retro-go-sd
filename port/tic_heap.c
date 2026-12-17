/* The core's heap on the console: TLSF (third_party/tlsf) over what is left
   of RAM_EMU after the core's code and BSS, with DTCM and part of the AHB
   heap added (tic_main.c).

   The SDK's malloc is the firmware's AHB newlib heap, ~56 KB; the engine
   needs a few hundred KB at start (its state, the cart, the RAM) and Lua
   allocates and frees all the time, which the RAM_EMU bump pool (ram_malloc,
   no free) cannot serve. TLSF: O(1) malloc and free, 4 bytes a block.

   A request that does not fit returns NULL. Lua copes with that: it collects
   its garbage and tries again, and raises "not enough memory" only if that
   did not free enough -- the error then shows on the console, as TIC-80
   shows a script's errors. The engine's own allocations happen at start,
   and tic_main.c checks them.

   The names malloc/calloc/realloc/free defined here are renamed to core_*
   by the SDK's objcopy step like every call to them, so they meet; the
   Makefile sets GW_CORE_BRIDGE_DISABLE_SDK_MALLOC so the bridge defines
   neither. Blocks are 4-byte aligned on a 32-bit build, which is all a
   Cortex-M7 needs for a double (VLDR/LDRD take any word address). */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define tlsf_assert(x) ((void)0)
#include "../third_party/tlsf/tlsf.c"

#include "tic_heap.h"

static tlsf_t heap;
static size_t heap_size, heap_used, heap_peak;
#define MAX_REGIONS 4
static int nregions;
/* for a probe: allocations refused, and the size of the last one */
volatile uint32_t tic_heap_fails, tic_heap_fail_size;

static void *refused(size_t n)
{
    tic_heap_fails++;
    tic_heap_fail_size = (uint32_t)n;
    return NULL;
}

bool tic_heap_init(void *mem, size_t size)
{
    heap = tlsf_create_with_pool(mem, size);
    heap_size = heap ? size : 0;
    heap_used = heap_peak = 0;
    nregions = heap ? 1 : 0;
    return heap != NULL;
}

static void count(void *p, int sign)
{
    if (!p) return;
    size_t n = tlsf_block_size(p);
    if (sign > 0) {
        heap_used += n;
        if (heap_used > heap_peak) heap_peak = heap_used;
    } else heap_used -= n;
}

bool tic_heap_add(void *mem, size_t size)
{
    if (!heap || !mem || size < 4096 || nregions == MAX_REGIONS) return false;
    if (!tlsf_add_pool(heap, mem, size)) return false;
    nregions++;
    heap_size += size;
    return true;
}

void *malloc(size_t n)
{
    if (!heap) return NULL;
    void *p = tlsf_malloc(heap, n ? n : 1);
    if (!p) return refused(n);
    count(p, 1);
    return p;
}

void free(void *p)
{
    if (!p || !heap) return;
    count(p, -1);
    tlsf_free(heap, p);
}

/* tlsf_malloc, not malloc: GCC turns malloc + memset(0) into a call to
   calloc, which here is this function -- an endless tail call */
void *calloc(size_t a, size_t b)
{
    if (!heap || (b && a > SIZE_MAX / b)) return NULL;
    size_t n = a * b;
    void *p = tlsf_malloc(heap, n ? n : 1);
    if (!p) return refused(n);
    count(p, 1);
    memset(p, 0, n);
    return p;
}

void *realloc(void *p, size_t n)
{
    if (!heap) return NULL;
    if (!p) return malloc(n);
    if (!n) { free(p); return NULL; }
    size_t old = tlsf_block_size(p);
    void *q = tlsf_realloc(heap, p, n);
    if (!q) return refused(n);               /* the old block stays, as C says */
    heap_used -= old;
    count(q, 1);
    return q;
}

void tic_heap_stats(size_t *size, size_t *used, size_t *peak)
{
    *size = heap_size;
    *used = heap_used;
    *peak = heap_peak;
}
