// Tiny test macros for the host tests (g++ -std=gnu++98).
#ifndef GL_CHECK_H
#define GL_CHECK_H
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static int g_fail = 0, g_n = 0;
#define CHECK(c) do { g_n++; if (!(c)) { g_fail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
#define CHECK_INT(a, b) do { g_n++; long long _a = (long long)(a), _b = (long long)(b); if (_a != _b) { g_fail++; \
    printf("FAIL %s:%d: %s == %s (got %lld, want %lld)\n", __FILE__, __LINE__, #a, #b, _a, _b); } } while (0)
#define CHECK_STR(a, b) do { g_n++; if (strcmp((a), (b)) != 0) { g_fail++; \
    printf("FAIL %s:%d: %s == %s (got \"%s\", want \"%s\")\n", __FILE__, __LINE__, #a, #b, (a), (b)); } } while (0)
#define TEST_DONE(name) do { printf("%s: %d checks, %d failed\n", name, g_n, g_fail); return g_fail ? 1 : 0; } while (0)

// whole file into memory (NULL on error)
static inline unsigned char* readFile(const char* aPath, unsigned int* aLen)
{
    FILE* f = fopen(aPath, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char* p = (unsigned char*)malloc(n > 0 ? n : 1);
    if (fread(p, 1, n, f) != (size_t)n) { free(p); fclose(f); return 0; }
    fclose(f);
    *aLen = (unsigned int)n;
    return p;
}
#endif
