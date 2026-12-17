/* snprintf for the engine and Lua, on the PC and on the console alike
   (glue.h sends snprintf, vsnprintf and sprintf here).

   The console's C library is the firmware's newlib-nano, built without
   long long and without floating point in printf: Lua writes every integer
   with "%lld" and every float with "%.14g", and tetris's score read
   "000000Ld". This one writes what C99 says, and the floats exactly: the
   digits come from the double's exact value (a bignum fraction, as
   Steele & White's / dragon4's fixed-precision mode), rounded half to even
   on that exact value -- what glibc writes. With the PC using it too, a PC
   run predicts the console's text to the character.

   Conversions: d i u o x X c s p % e E f F g G a A, flags - + space # 0,
   width and precision (also *), lengths hh h l ll j z t L. %n writes
   nothing. */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

#include "glue.h"

/* ------------------------------------------------------------- output */

typedef struct { char *s; size_t cap, n; } Out;

static void put(Out *o, char c)
{
    if (o->n + 1 < o->cap) o->s[o->n] = c;
    o->n++;
}

static void puts_n(Out *o, const char *s, size_t n) { while (n--) put(o, *s++); }
static void pad(Out *o, char c, int n) { while (n-- > 0) put(o, c); }

typedef struct {
    int minus, plus, space, alt, zero;
    int width, prec;                         /* prec < 0: not given */
} Spec;

/* sign/prefix, then the body, padded to the width as the flags say */
static void emit(Out *o, const Spec *sp, const char *prefix, const char *body, size_t blen, int zeros_ok)
{
    size_t plen = strlen(prefix);
    int fill = sp->width - (int)(plen + blen);
    if (sp->minus) {
        puts_n(o, prefix, plen); puts_n(o, body, blen); pad(o, ' ', fill);
    } else if (sp->zero && zeros_ok) {
        puts_n(o, prefix, plen); pad(o, '0', fill); puts_n(o, body, blen);
    } else {
        pad(o, ' ', fill); puts_n(o, prefix, plen); puts_n(o, body, blen);
    }
}

/* ------------------------------------------------------------ integers */

static void fmt_int(Out *o, Spec sp, unsigned long long u, int neg, int base, int upper, char conv)
{
    char buf[72];
    int n = 0;
    const char *dig = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    while (u) { buf[sizeof buf - 1 - n++] = dig[u % (unsigned)base]; u /= (unsigned)base; }
    int prec = sp.prec < 0 ? 1 : sp.prec;
    while (n < prec) buf[sizeof buf - 1 - n++] = '0';
    if (conv == 'o' && sp.alt && (n == 0 || buf[sizeof buf - n] != '0')) buf[sizeof buf - 1 - n++] = '0';
    char prefix[4] = "";
    if (neg) strcpy(prefix, "-");
    else if (sp.plus && (conv == 'd' || conv == 'i')) strcpy(prefix, "+");
    else if (sp.space && (conv == 'd' || conv == 'i')) strcpy(prefix, " ");
    if (sp.alt && (conv == 'x' || conv == 'X') && n && !(n == 1 && buf[sizeof buf - 1] == '0' && sp.prec == 0))
        strcpy(prefix, conv == 'x' ? "0x" : "0X");
    if ((conv == 'x' || conv == 'X') && sp.alt) {
        /* "0x" only for a non-zero value */
        int nonzero = 0;
        for (int k = 0; k < n; k++) nonzero |= buf[sizeof buf - n + k] != '0';
        if (!nonzero) prefix[0] = 0;
    }
    emit(o, &sp, prefix, buf + sizeof buf - n, (size_t)n, sp.prec < 0);
}

/* ------------------------------------------------------------- bignums */

#define BN_WORDS 96                          /* 3072 bits: 10^400 * 2^53, 2^1074 * 10^350 */
typedef struct { uint32_t w[BN_WORDS]; int n; } Big;

static void bn_set(Big *a, uint64_t v)
{
    a->n = 0;
    while (v) { a->w[a->n++] = (uint32_t)v; v >>= 32; }
}

static void bn_mul(Big *a, uint32_t m)
{
    uint64_t carry = 0;
    for (int k = 0; k < a->n; k++) {
        uint64_t t = (uint64_t)a->w[k] * m + carry;
        a->w[k] = (uint32_t)t;
        carry = t >> 32;
    }
    if (carry && a->n < BN_WORDS) a->w[a->n++] = (uint32_t)carry;
}

static void bn_pow10(Big *a, int e)
{
    while (e >= 9) { bn_mul(a, 1000000000u); e -= 9; }
    static const uint32_t p[9] = { 1, 10, 100, 1000, 10000, 100000, 1000000, 10000000, 100000000 };
    if (e > 0) bn_mul(a, p[e]);
}

static void bn_shl(Big *a, int bits)
{
    if (!a->n || !bits) return;
    int words = bits / 32, b = bits % 32;
    if (a->n + words + 1 > BN_WORDS) return;     /* cannot happen within the precision cap */
    a->w[a->n + words] = 0;
    for (int k = a->n - 1; k >= 0; k--) {
        uint32_t v = a->w[k];
        a->w[k + words + 1] |= b ? v >> (32 - b) : 0;
        a->w[k + words] = v << b;
    }
    for (int k = 0; k < words; k++) a->w[k] = 0;
    a->n += words + 1;
    while (a->n && !a->w[a->n - 1]) a->n--;
}

static int bn_cmp(const Big *a, const Big *b)
{
    if (a->n != b->n) return a->n < b->n ? -1 : 1;
    for (int k = a->n - 1; k >= 0; k--)
        if (a->w[k] != b->w[k]) return a->w[k] < b->w[k] ? -1 : 1;
    return 0;
}

static void bn_sub(Big *a, const Big *b)       /* a >= b */
{
    int64_t borrow = 0;
    for (int k = 0; k < a->n; k++) {
        int64_t t = (int64_t)a->w[k] - (k < b->n ? b->w[k] : 0) - borrow;
        borrow = t < 0;
        a->w[k] = (uint32_t)(t + (borrow ? (int64_t)1 << 32 : 0));
    }
    while (a->n && !a->w[a->n - 1]) a->n--;
}

/* ------------------------------------------------------------- floats */

/* The decimal digits of v (finite, > 0) from position hi down to lo (the
   digit of 10^hi first; hi >= lo), rounded half to even at lo, into d;
   returns hi, which is one more than asked when the rounding carried into
   a new leading digit (then d holds that many digits, the last a zero). */
#define MAX_PREC 400
static int exact_digits(double v, int hi, int lo, char *d)
{
    int e2;
    double m = frexp(v, &e2);                    /* v = m * 2^e2, 0.5 <= m < 1 */
    uint64_t mant = (uint64_t)ldexp(m, 53);
    e2 -= 53;                                    /* v = mant * 2^e2 */
    Big N, D;
    bn_set(&N, mant);
    bn_set(&D, 1);
    if (e2 > 0) bn_shl(&N, e2); else bn_shl(&D, -e2);
    if (hi > 0) bn_pow10(&D, hi); else bn_pow10(&N, -hi);
    /* N / D = v / 10^hi < 10 */
    int n = 0;
    for (int pos = hi; pos >= lo; pos--) {
        int dg = 0;
        while (bn_cmp(&N, &D) >= 0) { bn_sub(&N, &D); dg++; }
        d[n++] = (char)('0' + dg);
        if (pos > lo) bn_mul(&N, 10);
    }
    /* the rest, N / D, against a half */
    bn_shl(&N, 1);
    int c = bn_cmp(&N, &D);
    if (c > 0 || (c == 0 && ((d[n - 1] - '0') & 1))) {
        int k = n - 1;
        while (k >= 0 && d[k] == '9') d[k--] = '0';
        if (k >= 0) d[k]++;
        else {                                   /* 9.99 -> 10.0: a new leading digit */
            memmove(d + 1, d, (size_t)n);
            d[0] = '1';
            return hi + 1;
        }
    }
    return hi;
}

/* floor(log10(v)) for v > 0, exactly (corrected by one compare each way) */
static int exp10_of(double v)
{
    int e = (int)floor(log10(v));
    char d[2];
    /* the leading digit at 10^e, without rounding: 0 means e was too high */
    int e2;
    double m = frexp(v, &e2);
    uint64_t mant = (uint64_t)ldexp(m, 53);
    e2 -= 53;
    Big N, D;
    for (int tries = 0; tries < 3; tries++) {
        bn_set(&N, mant);
        bn_set(&D, 1);
        if (e2 > 0) bn_shl(&N, e2); else bn_shl(&D, -e2);
        if (e > 0) bn_pow10(&D, e); else bn_pow10(&N, -e);
        if (bn_cmp(&N, &D) < 0) { e--; continue; }       /* v < 10^e */
        bn_mul(&D, 10);
        if (bn_cmp(&N, &D) >= 0) { e++; continue; }      /* v >= 10^(e+1) */
        break;
    }
    (void)d;
    return e;
}

static void fmt_float(Out *o, Spec sp, double v, char conv)
{
    int upper = conv == 'E' || conv == 'F' || conv == 'G' || conv == 'A';
    char lc = (char)(conv | 0x20);
    int neg = signbit(v) != 0;
    char prefix[4] = "";
    if (neg) strcpy(prefix, "-");
    else if (sp.plus) strcpy(prefix, "+");
    else if (sp.space) strcpy(prefix, " ");
    if (isnan(v) || isinf(v)) {
        const char *t = isnan(v) ? (upper ? "NAN" : "nan") : (upper ? "INF" : "inf");
        emit(o, &sp, prefix, t, 3, 0);
        return;
    }
    v = fabs(v);
    static char body[MAX_PREC + 360];
    static char d[MAX_PREC + 360];
    size_t bl = 0;

    if (lc == 'a') {                             /* hex: 0x1.hhhp+e */
        int e2 = 0;
        uint64_t frac = 0;
        int lead = 0;
        if (v != 0) {
            double m = frexp(v, &e2);            /* v = m * 2^e2 */
            if (e2 < -1021) {                    /* subnormal: 0x0.xxxp-1022 */
                frac = (uint64_t)ldexp(v, 1074);
                e2 = -1022;
                lead = 0;
            } else {
                uint64_t mant = (uint64_t)ldexp(m, 53);
                lead = 1;
                frac = mant & ((1ull << 52) - 1);
                e2 -= 1;
            }
        }
        int digits = 13;
        if (sp.prec >= 0 && sp.prec < 13) {     /* round the 52 bits to prec hex digits, half to even */
            int drop = (13 - sp.prec) * 4;
            uint64_t rest = frac & ((1ull << drop) - 1), half = 1ull << (drop - 1);
            frac >>= drop;
            int odd = sp.prec ? (int)(frac & 1) : lead & 1;   /* the last digit kept */
            if (rest > half || (rest == half && odd)) {
                frac++;
                if (frac >> (sp.prec * 4)) { frac = 0; lead++; }
            }
            digits = sp.prec;
        } else if (sp.prec < 0) {
            while (digits > 0 && !(frac & 15)) { frac >>= 4; digits--; }
        }
        const char *hx = upper ? "0123456789ABCDEF" : "0123456789abcdef";
        char pre[6];
        strcpy(pre, prefix);
        strcat(pre, upper ? "0X" : "0x");
        body[bl++] = (char)('0' + lead);
        if (digits > 0 || sp.alt) body[bl++] = '.';
        for (int k = digits - 1; k >= 0; k--) body[bl++] = hx[(frac >> (4 * k)) & 15];
        int ex = e2;
        body[bl++] = upper ? 'P' : 'p';
        body[bl++] = ex < 0 ? '-' : '+';
        if (ex < 0) ex = -ex;
        char eb[8];
        int en = 0;
        do { eb[en++] = (char)('0' + ex % 10); ex /= 10; } while (ex);
        while (en) body[bl++] = eb[--en];
        emit(o, &sp, pre, body, bl, 1);
        return;
    }

    int prec = sp.prec < 0 ? 6 : sp.prec > MAX_PREC ? MAX_PREC : sp.prec;
    int strip = 0;
    if (lc == 'g') {
        int P = prec == 0 ? 1 : prec;
        int X = 0;
        if (v != 0) {
            int e = exp10_of(v);
            X = exact_digits(v, e, e - (P - 1), d);   /* the exponent after rounding to P digits */
        }
        if (P > X && X >= -4) { lc = 'f'; prec = P - 1 - X; }
        else { lc = 'e'; prec = P - 1; }
        strip = !sp.alt;
    }
    if (lc == 'e') {
        int e = 0;
        if (v == 0) memset(d, '0', (size_t)prec + 1);
        else {
            e = exp10_of(v);
            int top = exact_digits(v, e, e - prec, d);
            e = top;                             /* a carry made 9.99 into 10.0: 1.00e+1 */
        }
        body[bl++] = d[0];
        int fl = prec;
        if (strip) while (fl > 0 && d[fl] == '0') fl--;
        if (fl > 0 || sp.alt) body[bl++] = '.';
        for (int k = 1; k <= fl; k++) body[bl++] = d[k];
        body[bl++] = upper ? 'E' : 'e';
        body[bl++] = e < 0 ? '-' : '+';
        int ae = e < 0 ? -e : e;
        if (ae < 10) body[bl++] = '0';
        char eb[8];
        int en = 0;
        do { eb[en++] = (char)('0' + ae % 10); ae /= 10; } while (ae);
        while (en) body[bl++] = eb[--en];
    } else {                                     /* f */
        int hi = 0;
        int n;
        if (v == 0) { n = prec + 1; memset(d, '0', (size_t)n); hi = 0; }
        else {
            int e = exp10_of(v);
            int top = e > 0 ? e : 0;            /* at least the units digit */
            int got = exact_digits(v, top, -prec, d);
            n = got + prec + 1;
            hi = got;
        }
        /* d: digits of 10^hi .. 10^-prec */
        int intd = hi + 1, k = 0;
        for (; k < intd; k++) body[bl++] = d[k];
        int fl = prec;
        if (strip) while (fl > 0 && d[intd + fl - 1] == '0') fl--;
        if (fl > 0 || sp.alt) body[bl++] = '.';
        for (int j = 0; j < fl; j++) body[bl++] = d[intd + j];
        (void)n;
    }
    emit(o, &sp, prefix, body, bl, 1);
}

/* ------------------------------------------------------------- driver */

int tic_vsnprintf(char *s, size_t cap, const char *f, va_list ap)
{
    Out o = { s, cap, 0 };
    while (*f) {
        if (*f != '%') { put(&o, *f++); continue; }
        f++;
        Spec sp = { 0, 0, 0, 0, 0, 0, -1 };
        for (;; f++) {
            if (*f == '-') sp.minus = 1;
            else if (*f == '+') sp.plus = 1;
            else if (*f == ' ') sp.space = 1;
            else if (*f == '#') sp.alt = 1;
            else if (*f == '0') sp.zero = 1;
            else break;
        }
        if (*f == '*') { sp.width = va_arg(ap, int); if (sp.width < 0) { sp.minus = 1; sp.width = -sp.width; } f++; }
        else while (*f >= '0' && *f <= '9') sp.width = sp.width * 10 + (*f++ - '0');
        if (*f == '.') {
            f++;
            sp.prec = 0;
            if (*f == '*') { sp.prec = va_arg(ap, int); f++; }
            else while (*f >= '0' && *f <= '9') sp.prec = sp.prec * 10 + (*f++ - '0');
        }
        int len = 0;                             /* 1 l, 2 ll, -1 h, -2 hh, 3 j/z/t */
        if (*f == 'h') { len = -1; f++; if (*f == 'h') { len = -2; f++; } }
        else if (*f == 'l') { len = 1; f++; if (*f == 'l') { len = 2; f++; } }
        else if (*f == 'j' || *f == 'z' || *f == 't') { len = *f == 'j' ? 2 : 3; f++; }
        else if (*f == 'L') f++;
        char c = *f ? *f++ : 0;
        switch (c) {
        case 'd': case 'i': {
            long long v = len == 2 ? va_arg(ap, long long) : len == 1 ? va_arg(ap, long)
                        : len == 3 ? (long long)va_arg(ap, ptrdiff_t) : va_arg(ap, int);
            if (len == -1) v = (short)v;
            if (len == -2) v = (signed char)v;
            unsigned long long u = v < 0 ? 0ull - (unsigned long long)v : (unsigned long long)v;
            fmt_int(&o, sp, u, v < 0, 10, 0, c);
            break;
        }
        case 'u': case 'o': case 'x': case 'X': {
            unsigned long long u = len == 2 ? va_arg(ap, unsigned long long) : len == 1 ? va_arg(ap, unsigned long)
                                 : len == 3 ? (unsigned long long)va_arg(ap, size_t) : va_arg(ap, unsigned);
            if (len == -1) u = (unsigned short)u;
            if (len == -2) u = (unsigned char)u;
            fmt_int(&o, sp, u, 0, c == 'o' ? 8 : c == 'u' ? 10 : 16, c == 'X', c);
            break;
        }
        case 'p': {
            uintptr_t p = (uintptr_t)va_arg(ap, void *);
            sp.alt = 1;
            fmt_int(&o, sp, p, 0, 16, 0, 'x');
            break;
        }
        case 'c': {
            char ch = (char)va_arg(ap, int);
            emit(&o, &sp, "", &ch, 1, 0);
            break;
        }
        case 's': {
            const char *str = va_arg(ap, const char *);
            if (!str) str = "(null)";
            size_t n = 0;                        /* strnlen: not in the console's library */
            while ((sp.prec < 0 || n < (size_t)sp.prec) && str[n]) n++;
            emit(&o, &sp, "", str, n, 0);
            break;
        }
        case 'e': case 'E': case 'f': case 'F': case 'g': case 'G': case 'a': case 'A':
            fmt_float(&o, sp, va_arg(ap, double), c);
            break;
        case 'n':
            (void)va_arg(ap, void *);
            break;
        case '%':
            put(&o, '%');
            break;
        default:                                 /* unknown: written as it was */
            put(&o, '%');
            if (c) put(&o, c);
            break;
        }
    }
    if (cap) s[o.n < cap ? o.n : cap - 1] = 0;
    return (int)o.n;
}

int tic_snprintf(char *s, size_t cap, const char *f, ...)
{
    va_list ap;
    va_start(ap, f);
    int n = tic_vsnprintf(s, cap, f, ap);
    va_end(ap);
    return n;
}

int tic_sprintf(char *s, const char *f, ...)
{
    va_list ap;
    va_start(ap, f);
    int n = tic_vsnprintf(s, (size_t)1 << 20, f, ap);
    va_end(ap);
    return n;
}
