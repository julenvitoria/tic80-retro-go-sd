/* tic_printf.c against the C library's printf, on the PC: thousands of
   formats and values, every output compared.

     make printf-test        (builds and runs build/printf_test)

   glibc's printf is the reference: the console has none that writes long
   long or floats, and tic_printf.c is what writes them there. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <float.h>

int tic_snprintf(char *s, size_t n, const char *fmt, ...);

static int fails, runs;

#define CHECK(fmt, v) do { \
    char a[1200], b[1200]; \
    __typeof__(v) v_ = (v); \
    snprintf(a, sizeof a, fmt, v_); \
    tic_snprintf(b, sizeof b, fmt, v_); \
    runs++; \
    if (strcmp(a, b)) { if (fails++ < 25) printf("%-8s glibc [%s] ours [%s]\n", fmt, a, b); } \
} while (0)

static uint64_t rng = 88172645463325252ull;
static uint64_t next(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return rng; }

int main(void)
{
    static const char *ffmt[] = { "%.14g", "%g", "%e", "%f", "%.0f", "%.3f", "%.17g", "%.20e", "%10.4f",
                                  "%-12.3e", "%+g", "% .5g", "%#g", "%#.0f", "%#.0e", "%G", "%E", "%.1g",
                                  "%a", "%A", "%.3a", "%.0a", "%#a", "%012.4f", "%.30f", "%.50e", "%5.1f" };
    static const double fixed[] = { 0, -0.0, 1, -1, 0.1, 0.5, 1.5, 2.5, 0.05, 0.15, 0.25, 0.35, 9.5, 99.5,
                                    999.9999999, 123456789012345678.0, 1e22, 1e23, 1e-5, 1e-4, 123.456,
                                    DBL_MAX, DBL_MIN, 5e-324, 4.9406564584124654e-324, 2.2250738585072009e-308,
                                    1e300, 1e-300, 0.1 + 0.2, 1.0 / 3, 2.0 / 3, M_PI, 1e15, 1e16, 9007199254740993.0,
                                    0.000123456, 65535, 4294967296.0, -123.5, 1e100, INFINITY, -INFINITY, NAN };
    for (size_t f = 0; f < sizeof ffmt / sizeof *ffmt; f++) {
        for (size_t k = 0; k < sizeof fixed / sizeof *fixed; k++) CHECK(ffmt[f], fixed[k]);
        for (int k = 0; k < 4000; k++) {
            uint64_t bits = next();
            double v;
            memcpy(&v, &bits, 8);
            if (isnan(v)) continue;
            CHECK(ffmt[f], v);
            double w = (double)(int64_t)(next() % 2000000) / 1000.0;   /* ordinary game numbers */
            CHECK(ffmt[f], w);
            CHECK(ffmt[f], w / 7.0);
        }
    }
    static const char *ifmt[] = { "%lld", "%5lld", "%-5lld|", "%05lld", "%+lld", "% lld", "%.3lld", "%llx",
                                  "%#llx", "%llX", "%llo", "%#llo", "%llu", "%.0lld" };
    static const long long ints[] = { 0, 1, -1, 42, -42, 1000000, INT64_MAX, INT64_MIN, 255, 4096 };
    for (size_t f = 0; f < sizeof ifmt / sizeof *ifmt; f++) {
        for (size_t k = 0; k < sizeof ints / sizeof *ints; k++) CHECK(ifmt[f], ints[k]);
        for (int k = 0; k < 2000; k++) CHECK(ifmt[f], (long long)next());
    }
    static const char *dfmt[] = { "%d", "%06d", "%-6d|", "%x", "%02X", "%c", "%u", "%hhd", "%hd", "%i", "%%d %d" };
    for (size_t f = 0; f < sizeof dfmt / sizeof *dfmt; f++)
        for (int k = 0; k < 500; k++) CHECK(dfmt[f], (int)(next() % 100000) - 50000);
    CHECK("%s", "hello");
    CHECK("%10s|", "hi");
    CHECK("%-10s|", "hi");
    CHECK("%.3s", "abcdef");
    CHECK("%5.1s|", "xyz");
    printf("%d of %d differ\n", fails, runs);
    return fails != 0;
}
