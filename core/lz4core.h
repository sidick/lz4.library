/* Portable wrapper over upstream LZ4: allocation hooks, size checks, error
 * mapping. No AmigaOS calls; the Amiga glue installs exec-backed hooks. */
#ifndef LZ4CORE_H
#define LZ4CORE_H

#include <stddef.h>

typedef enum {
    LZ4C_OK = 0,
    LZ4C_ERR_PARAM,     /* NULL pointer or invalid argument */
    LZ4C_ERR_TOOBIG,    /* input larger than LZ4 supports */
    LZ4C_ERR_DST_SMALL, /* output buffer too small */
    LZ4C_ERR_CORRUPT,   /* malformed compressed data */
    LZ4C_ERR_NOMEM      /* allocation failed */
} lz4c_status;

typedef struct {
    void *(*alloc)(size_t size);  /* NULL on failure */
    void  (*release)(void *ptr);
} lz4c_allocator;

/* Install allocation hooks. Call once before any other call, never while
 * other tasks are inside the codec. NULL restores the C library,
 * or with LZ4C_NO_STDLIB makes every allocation fail. */
void lz4c_set_allocator(const lz4c_allocator *a);

/* Compress src into dst; *outLen receives the compressed size.
 * acceleration <= 1 is the default; larger is faster and compresses less. */
lz4c_status lz4c_compress(const void *src, size_t srcLen,
                          void *dst, size_t dstCap,
                          int acceleration, size_t *outLen);

/* Compress with LZ4HC at the given level (clamped to 3..12). */
lz4c_status lz4c_compress_hc(const void *src, size_t srcLen,
                             void *dst, size_t dstCap,
                             int level, size_t *outLen);

/* Decompress one raw block. Never reads or writes out of bounds. */
lz4c_status lz4c_decompress(const void *src, size_t srcLen,
                            void *dst, size_t dstCap, size_t *outLen);

/* Worst-case compressed size for srcLen, or 0 if srcLen is too big. */
size_t lz4c_bound(size_t srcLen);

#endif
