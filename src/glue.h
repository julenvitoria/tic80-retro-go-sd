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
