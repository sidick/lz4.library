#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lz4core.h"
#include "lz4frame.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static unsigned rng = 12345;
static unsigned next(void) { rng = rng * 1664525u + 1013904223u; return rng >> 8; }

static size_t make(unsigned char *b, size_t n, int kind)
{
    size_t i;
    for (i = 0; i < n; i++)
        b[i] = kind == 0 ? 0 : kind == 1 ? (unsigned char)next() : (unsigned char)("abcabcabd"[i % 9] + (next() % 16 == 0));
    return n;
}

static int allocs_left = -1, live;
static void *test_alloc(size_t s)
{
    void *p;
    if (allocs_left == 0) return NULL;
    if (allocs_left > 0) allocs_left--;
    p = calloc(1, s); if (p) live++; return p;
}
static void test_release(void *p) { if (p) live--; free(p); }

static void roundtrip(size_t n, int kind, int hc)
{
    unsigned char *src = malloc(n + 1), *cmp, *out = malloc(n + 1);
    size_t bound = lz4c_bound(n), clen = 0, dlen = 0;
    cmp = malloc(bound + 1);
    make(src, n, kind);
    CHECK((hc ? lz4c_compress_hc(src, n, cmp, bound, 9, &clen)
              : lz4c_compress(src, n, cmp, bound, 1, &clen)) == LZ4C_OK);
    CHECK(lz4c_decompress(cmp, clen, out, n, &dlen) == LZ4C_OK);
    CHECK(dlen == n && memcmp(src, out, n) == 0);
    free(src); free(cmp); free(out);
}

static void malformed(void)
{
    unsigned char src[4096], cmp[5000], out[4096], bad[5000];
    size_t clen, dlen, i;
    make(src, sizeof src, 2);
    CHECK(lz4c_compress(src, sizeof src, cmp, sizeof cmp, 1, &clen) == LZ4C_OK);
    for (i = 0; i < clen; i++) /* every truncation must error or stay in bounds */
        (void)lz4c_decompress(cmp, i, out, sizeof out, &dlen);
    CHECK(lz4c_decompress(cmp, clen, out, sizeof out - 1, &dlen) == LZ4C_ERR_CORRUPT);
    for (i = 0; i < 20000; i++) { /* random corruption: must not crash */
        memcpy(bad, cmp, clen);
        bad[next() % clen] ^= (unsigned char)(1 + next() % 255);
        (void)lz4c_decompress(bad, clen, out, sizeof out, &dlen);
    }
    CHECK(lz4c_decompress(NULL, 4, out, sizeof out, &dlen) == LZ4C_ERR_PARAM);
}

static void alloc_failure(void)
{
    static const lz4c_allocator a = { test_alloc, test_release };
    unsigned char src[2048], cmp[3000];
    size_t clen, bound = lz4c_bound(sizeof src);
    make(src, sizeof src, 2);
    lz4c_set_allocator(&a);
    allocs_left = 0;
    CHECK(lz4c_compress(src, sizeof src, cmp, bound, 1, &clen) == LZ4C_ERR_NOMEM);
    CHECK(lz4c_compress_hc(src, sizeof src, cmp, bound, 9, &clen) == LZ4C_ERR_NOMEM);
    allocs_left = -1;
    CHECK(lz4c_compress(src, sizeof src, cmp, bound, 1, &clen) == LZ4C_OK);
    CHECK(lz4c_compress_hc(src, sizeof src, cmp, bound, 9, &clen) == LZ4C_OK);
    CHECK(live == 0); /* nothing leaked */
    CHECK(lz4c_compress(src, sizeof src, cmp, 8, 1, &clen) == LZ4C_ERR_DST_SMALL);
    lz4c_set_allocator(NULL);
}

static size_t unframe(const unsigned char *in, size_t len, unsigned char *out, size_t cap)
{
    LZ4F_dctx *d = NULL;
    size_t r = LZ4F_createDecompressionContext(&d, LZ4F_VERSION), os = cap;
    if (!LZ4F_isError(r)) r = LZ4F_decompress(d, out, &os, in, &len, NULL);
    LZ4F_freeDecompressionContext(d);
    return r == 0 ? os : (size_t)-1;
}

static void frames(void)
{
    static const lz4c_allocator a = { test_alloc, test_release };
    static unsigned char src[100000], cmp[110000], out[100000], bad[110000];
    LZ4F_preferences_t p;
    size_t clen, n, i;
    int level;
    memset(&p, 0, sizeof p);
    p.frameInfo.contentChecksumFlag = LZ4F_contentChecksumEnabled;
    make(src, sizeof src, 2);
    lz4c_set_allocator(&a);
    for (level = 0; level <= 12; level += 6) {
        p.compressionLevel = level;
        clen = LZ4F_compressFrame(cmp, sizeof cmp, src, sizeof src, &p);
        CHECK(!LZ4F_isError(clen));
        CHECK(unframe(cmp, clen, out, sizeof out) == sizeof src && !memcmp(src, out, sizeof src));
        for (i = 0; i < 50; i++) { /* fail each allocation in turn */
            allocs_left = (int)i;
            n = LZ4F_compressFrame(bad, sizeof bad, src, sizeof src, &p);
            if (allocs_left != 0) break;
            CHECK(LZ4F_isError(n) || n > 0);
            CHECK(live == 0);
        }
        CHECK(i > 0 && i < 50);
        for (i = 0; i < 50; i++) {
            allocs_left = (int)i;
            n = unframe(cmp, clen, out, sizeof out);
            CHECK(live == 0);
            if (allocs_left != 0) break;
            CHECK(n == (size_t)-1 || n == sizeof src);
        }
        CHECK(i > 0 && i < 50);
        allocs_left = -1;
    }
    for (i = 0; i < clen; i += 1 + clen / 500)
        CHECK(unframe(cmp, i, out, sizeof out) == (size_t)-1);
    for (i = 0; i < 2000; i++) { /* the content checksum catches these */
        memcpy(bad, cmp, clen);
        bad[7 + next() % (clen - 7)] ^= (unsigned char)(1 + next() % 255);
        CHECK(unframe(bad, clen, out, sizeof out) == (size_t)-1);
    }
    CHECK(live == 0);
    lz4c_set_allocator(NULL);
}

int main(void)
{
    static const size_t sizes[] = { 0, 1, 11, 12, 13, 255, 256, 4096, 65535, 65536, 1000000 };
    size_t i; int k, hc;
    for (i = 0; i < sizeof sizes / sizeof *sizes; i++)
        for (k = 0; k < 3; k++)
            for (hc = 0; hc < 2; hc++) roundtrip(sizes[i], k, hc);
    malformed();
    alloc_failure();
    frames();
    printf(failures ? "%d FAILURES\n" : "all tests passed\n", failures);
    return failures != 0;
}
