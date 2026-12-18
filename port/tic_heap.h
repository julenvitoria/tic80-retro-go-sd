#pragma once
#include <stdbool.h>
#include <stddef.h>

/* The core's heap (tic_heap.c): size bytes at mem, given once at start */
bool tic_heap_init(void *mem, size_t size);
/* more memory for it (DTCM, AHB): false if refused */
bool tic_heap_add(void *mem, size_t size);
/* the pool's size, the bytes in blocks now and at most so far (TLSF block
   sizes, so a little over what was asked) */
void tic_heap_stats(size_t *size, size_t *used, size_t *peak);
/* the largest free block of region k (0: the first, given to tic_heap_init),
   walking its blocks: for a refusal, or a probe, not for every call */
size_t tic_heap_largest_free(int k);
int tic_heap_regions(void);
/* the bytes the heap can still give, less a margin: Lua's collector starts
   its next cycle early enough to stay inside (LUA_GC_ROOM) */
ptrdiff_t tic_heap_room(void);
