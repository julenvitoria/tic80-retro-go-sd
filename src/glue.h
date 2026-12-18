/* Included before every file of the engine and of Lua (-include), on the PC
   and on the console alike.

   Lua's math.random draws from l_rand(): the C library's rand() unless
   told otherwise. The console's rand() is the firmware's and has no
   srand() for math.randomseed, and the PC's is glibc's, so the two would
   never draw the same numbers. Both draw from tic_rand() (src/glue.c)
   instead: the same sequence from the same seed, and a PC run that
   predicts the console's frames. Lua's table.sort picks its pivots from
   the clock (l_randomizePivot); fixed here for the same reason. */
#pragma once

#include <stddef.h>
#include <stdarg.h>

/* snprintf, vsnprintf and sprintf are src/tic_printf.c's: the console's C
   library writes neither long long ("%lld", every Lua integer) nor floats
   ("%.14g", every Lua float) */
int tic_snprintf(char *s, size_t n, const char *fmt, ...);
int tic_vsnprintf(char *s, size_t n, const char *fmt, va_list ap);
int tic_sprintf(char *s, const char *fmt, ...);
#define snprintf tic_snprintf
#define vsnprintf tic_vsnprintf
#define sprintf tic_sprintf

unsigned int tic_rand(void);
void tic_srand(unsigned int seed);

#define l_rand()            ((int)tic_rand())
#define l_srand(x)          tic_srand(x)
#define L_RANDMAX           2147483647
#define l_randomizePivot()  0u

/* TIC_FAST_I2D (the console's builds). Lua's integers are 64 bits (long
   long), its floats doubles, and the ARM has no instruction to turn one
   into the other: libgcc does it in software (__aeabi_l2d, __aeabi_d2lz).
   An integer meets a float in every comparison or sum that mixes them and
   in every lua_tonumber of an integer -- TIC-80's API reads all its
   arguments so --, and a float becomes an integer in every table index and
   math.floor: 4.6 % of Balmung's time on the console went to l2d alone.
   A value that fits in 32 bits, nearly all of them, goes through the FPU's
   VCVT instead, and comes out the same. */
#ifdef TIC_FAST_I2D
#include <stdint.h>

static inline double tic_i2d(long long i)
{
    int32_t w = (int32_t)i;
    return (long long)w == i ? (double)w : (double)i;
}

/* lua_numbertointeger: n truncated into *p if it fits a lua_Integer */
static inline int tic_d2i(double n, long long *p)
{
    if (n > -2147483649.0 && n < 2147483648.0) {
        *p = (int32_t)n;
        return 1;
    }
    if (n >= -9223372036854775808.0 && n < 9223372036854775808.0) {
        *p = (long long)n;
        return 1;
    }
    return 0;
}

#define cast_num(i) _Generic((i), long long: tic_i2d((long long)(i)), default: ((double)(i)))
#define lua_numbertointeger(n, p) tic_d2i((n), (p))
#endif

/* ticrun (Makefile, TICRUN_FIXED_SEED): Lua's string hash seed without the
   time in it, so that a run repeats -- how a short heap fails depends on the
   order the strings are freed in (third_party/lua/lstate.c) */
#if defined(TICRUN_FIXED_SEED)
extern unsigned int ticrun_seed;            /* host/ticrun.c: TICRUN_SEED, 0 by default */
#define luai_makeseed() ticrun_seed
#endif
