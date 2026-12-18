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
