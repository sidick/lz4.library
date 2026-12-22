#ifndef LZ4C_NO_STDLIB
#include <stdlib.h>
#endif
#include <limits.h>
#include <string.h>

#include "lz4core.h"
#include "lz4.h"
#include "lz4hc.h"

static lz4c_allocator hooks;

/* Upstream memory entry points (LZ4_USER_MEMORY_FUNCTIONS). */
void *LZ4_malloc(size_t s)
{
    if (hooks.alloc) return hooks.alloc(s);
#ifdef LZ4C_NO_STDLIB
    return NULL;
#else
    return malloc(s);
#endif
}
void *LZ4_calloc(size_t n, size_t s)
{
    size_t total = n * s;
    void *p;
    if (s && n > (size_t)-1 / s) return NULL;
    p = LZ4_malloc(total);
    if (p) memset(p, 0, total);
    return p;
}
void LZ4_free(void *p)
{
    if (hooks.release) hooks.release(p);
#ifndef LZ4C_NO_STDLIB
    else free(p);
#endif
}

void lz4c_set_allocator(const lz4c_allocator *a)
{
    if (a && a->alloc && a->release) hooks = *a;
    else memset(&hooks, 0, sizeof hooks);
}

size_t lz4c_bound(size_t srcLen)
{
    int b;
    if (srcLen > (size_t)LZ4_MAX_INPUT_SIZE) return 0;
    b = LZ4_compressBound((int)srcLen);
    return b > 0 ? (size_t)b : 0;
}

static lz4c_status finish(int n, size_t srcLen, size_t dstCap, size_t *outLen)
{
    if (n > 0) { *outLen = (size_t)n; return LZ4C_OK; }
    /* Upstream returns 0 for both "dst too small" and allocation failure.
     * A destination of at least the bound cannot be too small. */
    return dstCap >= lz4c_bound(srcLen) ? LZ4C_ERR_NOMEM : LZ4C_ERR_DST_SMALL;
}

static lz4c_status check(const void *src, size_t srcLen, void *dst, size_t dstCap,
                         size_t *outLen)
{
    if (!outLen || (srcLen && !src) || (dstCap && !dst)) return LZ4C_ERR_PARAM;
    if (srcLen > (size_t)LZ4_MAX_INPUT_SIZE || dstCap > (size_t)INT_MAX)
        return LZ4C_ERR_TOOBIG;
    return LZ4C_OK;
}

lz4c_status lz4c_compress(const void *src, size_t srcLen, void *dst, size_t dstCap,
                          int acceleration, size_t *outLen)
{
    lz4c_status st = check(src, srcLen, dst, dstCap, outLen);
    if (st != LZ4C_OK) return st;
    return finish(LZ4_compress_fast((const char *)src, (char *)dst, (int)srcLen,
                                    (int)dstCap, acceleration),
                  srcLen, dstCap, outLen);
}

lz4c_status lz4c_compress_hc(const void *src, size_t srcLen, void *dst, size_t dstCap,
                             int level, size_t *outLen)
{
    lz4c_status st = check(src, srcLen, dst, dstCap, outLen);
    if (st != LZ4C_OK) return st;
    if (level < LZ4HC_CLEVEL_MIN) level = LZ4HC_CLEVEL_MIN;
    if (level > LZ4HC_CLEVEL_MAX) level = LZ4HC_CLEVEL_MAX;
    return finish(LZ4_compress_HC((const char *)src, (char *)dst, (int)srcLen,
                                  (int)dstCap, level),
                  srcLen, dstCap, outLen);
}

lz4c_status lz4c_decompress(const void *src, size_t srcLen, void *dst, size_t dstCap,
                            size_t *outLen)
{
    int n;
    if (!outLen || !src || (dstCap && !dst)) return LZ4C_ERR_PARAM;
    if (srcLen > (size_t)INT_MAX || dstCap > (size_t)INT_MAX) return LZ4C_ERR_TOOBIG;
    n = LZ4_decompress_safe((const char *)src, (char *)dst, (int)srcLen, (int)dstCap);
    if (n < 0) return LZ4C_ERR_CORRUPT; /* also covers output overflow */
    *outLen = (size_t)n;
    return LZ4C_OK;
}
