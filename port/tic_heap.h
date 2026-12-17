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
