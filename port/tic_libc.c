/* The few C library calls the engine and Lua make that neither the firmware
   ABI (through the SDK bridge) nor the toolchain's libm provides -- what the
   linker reported missing. Lua's io and os libraries are not built (TIC-80
   does not open them); these serve the rest: loadfile/dofile reading a file
   (getc), error messages, number parsing and printing. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>

char *strdup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *d = malloc(n);
    if (d) memcpy(d, s, n);
    return d;
}

int getc(FILE *f) { return fgetc(f); }

int fflush(FILE *f) { (void)f; return 0; }

/* luaL_loadfilex reopens a file in binary mode after reading its first
   line: not needed here (fopen has no text mode), so the reopen "fails"
   and Lua reports the file unreadable -- loadfile of a script from the
   card is not something a cart can rely on anyway */
FILE *freopen(const char *path, const char *mode, FILE *f)
{
    (void)path; (void)mode; (void)f;
    return NULL;
}

char *strerror(int e) { (void)e; return "I/O error"; }

size_t strspn(const char *s, const char *accept)
{
    size_t n = 0;
    while (s[n] && strchr(accept, s[n])) n++;
    return n;
}

char *strpbrk(const char *s, const char *accept)
{
    for (; *s; s++)
        if (strchr(accept, *s)) return (char *)s;
    return NULL;
}

int strcoll(const char *a, const char *b) { return strcmp(a, b); }

struct lconv *localeconv(void)
{
    static struct lconv c = { .decimal_point = "." };
    return &c;
}
