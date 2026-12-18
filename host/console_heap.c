/* The console's heap (port/tic_heap.c: TLSF over RAM_EMU, DTCM and the AHB
   part, in pools of those sizes) for ticrun --console-heap: its malloc,
   calloc, realloc and free renamed th_*, which ticrun's wrappers call. A
   heap cap counts the bytes in use; this one also keeps the console's
   layout, so a cart that runs out of room for one block in a fragmented
   heap does so here too. */
#define malloc th_malloc
#define calloc th_calloc
#define realloc th_realloc
#define free th_free
#include "../port/tic_heap.c"

/* ticrun: what the pools hold, block by block -- used and free blocks, and
   the used ones by size (how much of a full heap is the 4 bytes TLSF keeps
   before every block, and how much is small objects) */
struct th_census { size_t used_n, used_b, free_n, free_b, small_n, small_b; size_t by16[9]; };

static void th_census_walk(void *ptr, size_t size, int used, void *user)
{
    (void)ptr;
    struct th_census *c = user;
    if (used) {
        c->used_n++; c->used_b += size;
        if (size <= 64) { c->small_n++; c->small_b += size; }
        size_t k = size / 16; if (k > 8) k = 8;
        c->by16[k]++;
    } else { c->free_n++; c->free_b += size; }
}

void th_census(struct th_census *c)
{
    memset(c, 0, sizeof *c);
    for (int k = 0; k < nregions; k++) tlsf_walk_pool(pools[k], th_census_walk, c);
}
