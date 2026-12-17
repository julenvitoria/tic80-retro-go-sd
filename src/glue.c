/* Lua's random numbers, the same on the PC and on the console (glue.h).
   xorshift32: 2^32 - 1 states, 31 bits a draw. */
#include "glue.h"

static unsigned int state = 2463534242u;

unsigned int tic_rand(void)
{
    unsigned int x = state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    state = x;
    return x >> 1;
}

void tic_srand(unsigned int seed)
{
    state = seed ? seed : 2463534242u;
    for (int k = 0; k < 8; k++) tic_rand();     /* nearby seeds part ways */
}
