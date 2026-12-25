/* Calls every lz4.library vector and checks the results. Built for the Amiga
 * against the library, and for the host against the same sources directly.
 *   test_library              run the checks
 *   test_library write FILE   write a frame of the test data
 *   test_library read FILE    decode such a frame and compare */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __amigaos__
#include <exec/execbase.h>
#include <proto/exec.h>
#include <proto/lz4.h>
#include "version.h"
struct Library *LZ4Base;
#else
#include "lz4.h"
#include "lz4hc.h"
#include "lz4frame.h"
/* Exported by upstream but no longer in its headers. */
int LZ4_compress(const char *, char *, int);
int LZ4_compress_limitedOutput(const char *, char *, int, int);
int LZ4_compressHC(const char *, char *, int);
int LZ4_compressHC_limitedOutput(const char *, char *, int, int);
int LZ4_compressHC2(const char *, char *, int, int);
int LZ4_compressHC2_limitedOutput(const char *, char *, int, int, int);
int LZ4_compressHC_withStateHC(void *, const char *, char *, int);
int LZ4_compressHC_limitedOutput_withStateHC(void *, const char *, char *, int, int);
int LZ4_compressHC2_withStateHC(void *, const char *, char *, int, int);
int LZ4_compressHC2_limitedOutput_withStateHC(void *, const char *, char *, int, int, int);
#endif

#define N     20000
#define CAP   24000
#define DICT  4096
#define PART  5000

static int checks, failures;
#define CHECK(c) do { checks++; if (!(c)) { failures++; \
    printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static char *src, *cmp, *out;

static void make_data(void)
{
    static const char *const words[] = { "amiga ", "copper ", "blitter ", "exec ",
        "library ", "chip ram ", "guru ", "workbench " };
    unsigned r = 12345;
    int n = 0;
    while (n < N) {
        const char *w;
        r = (r * 1103515245u + 12345u) & 0x7FFFFFFFu;
        for (w = words[(r >> 16) & 7]; *w && n < N; ) src[n++] = *w++;
        if (((r >> 20) & 15) == 0 && n < N) src[n++] = (char)(r >> 8);
    }
}

/* A block of the whole data decodes to it. */
static int good(int clen)
{
    memset(out, 0, N);
    return clen > 0 && clen < N &&
           LZ4_decompress_safe(cmp, out, clen, N) == N && !memcmp(src, out, N);
}

static void test_block(void)
{
    void *state = malloc(LZ4_sizeofState());
    int bound = LZ4_compressBound(N), n, c;
    CHECK(LZ4_versionNumber() == LZ4_VERSION_NUMBER);
    CHECK(!strcmp(LZ4_versionString(), LZ4_VERSION_STRING));
    CHECK(bound > N && bound <= CAP);
    CHECK(good(LZ4_compress_default(src, cmp, N, CAP)));
    CHECK(good(LZ4_compress_fast(src, cmp, N, CAP, 8)));
    CHECK(state && good(LZ4_compress_fast_extState(state, src, cmp, N, CAP, 1)));
    free(state);
    CHECK(LZ4_compress_default(src, cmp, N, 100) == 0);
    n = N;
    c = LZ4_compress_destSize(src, cmp, &n, 2000);
    CHECK(c > 0 && c <= 2000 && n > 2000 && n < N);
    CHECK(LZ4_decompress_safe(cmp, out, c, N) == n && !memcmp(src, out, n));

    c = LZ4_compress_default(src, cmp, N, CAP);
    CHECK(LZ4_decompress_safe_partial(cmp, out, c, 1000, N) >= 1000 && !memcmp(src, out, 1000));
    CHECK(LZ4_decompress_safe(cmp, out, c, N - 1) < 0);
    CHECK(LZ4_decompress_safe(cmp, out, c - 1, N) < 0);
    CHECK(LZ4_decompress_fast(cmp, out, N) == c && !memcmp(src, out, N));
}

static void test_block_stream(void)
{
    LZ4_stream_t *s = LZ4_createStream(), *d = LZ4_createStream();
    LZ4_streamDecode_t *sd = LZ4_createStreamDecode();
    const char *body = src + DICT;
    int blen = N - DICT, c, pos;
    char *save = malloc(65536);
    CHECK(s && d && sd && save);
    if (!s || !d || !sd || !save) return;

    CHECK(LZ4_initStream(s, sizeof *s) == s);
    CHECK(LZ4_loadDict(s, src, DICT) == DICT);
    c = LZ4_compress_fast_continue(s, body, cmp, blen, CAP, 1);
    CHECK(c > 0 && LZ4_decompress_safe_usingDict(cmp, out, c, N, src, DICT) == blen);
    CHECK(!memcmp(body, out, blen));
    CHECK(LZ4_decompress_safe_partial_usingDict(cmp, out, c, 1000, N, src, DICT) >= 1000);
    CHECK(!memcmp(body, out, 1000));
    CHECK(LZ4_saveDict(s, save, 65536) > 0);

    CHECK(LZ4_loadDictSlow(d, src, DICT) == DICT);
    LZ4_resetStream_fast(s);
    LZ4_attach_dictionary(s, d);
    c = LZ4_compress_fast_continue(s, body, cmp, blen, CAP, 1);
    CHECK(c > 0 && LZ4_decompress_safe_usingDict(cmp, out, c, N, src, DICT) == blen);
    CHECK(!memcmp(body, out, blen));

    CHECK(LZ4_decoderRingBufferSize(PART) > PART);
    CHECK(LZ4_setStreamDecode(sd, NULL, 0) == 1);
    LZ4_resetStream_fast(s);
    for (pos = 0; pos < N; pos += PART) {
        c = LZ4_compress_fast_continue(s, src + pos, cmp, PART, CAP, 1);
        CHECK(c > 0 && LZ4_decompress_safe_continue(sd, cmp, out + pos, c, PART) == PART);
    }
    CHECK(!memcmp(src, out, N));
    free(save);
    CHECK(LZ4_freeStream(s) == 0 && LZ4_freeStream(d) == 0);
    CHECK(LZ4_freeStreamDecode(sd) == 0);
}

static void test_hc(void)
{
    void *state = malloc(LZ4_sizeofStateHC());
    LZ4_streamHC_t *s = LZ4_createStreamHC(), *d = LZ4_createStreamHC();
    LZ4_streamDecode_t *sd = LZ4_createStreamDecode();
    const char *body = src + DICT;
    int blen = N - DICT, level, c, n, pos;
    char *save = malloc(65536);
    CHECK(state && s && d && sd && save);
    if (!state || !s || !d || !sd || !save) return;

    for (level = LZ4HC_CLEVEL_MIN; level <= LZ4HC_CLEVEL_MAX; level++)
        CHECK(good(LZ4_compress_HC(src, cmp, N, CAP, level)));
    CHECK(good(LZ4_compress_HC_extStateHC(state, src, cmp, N, CAP, 9)));
    n = N;
    c = LZ4_compress_HC_destSize(state, src, cmp, &n, 2000, 9);
    CHECK(c > 0 && c <= 2000 && n > 2000 && n < N);
    CHECK(LZ4_decompress_safe(cmp, out, c, N) == n && !memcmp(src, out, n));

    CHECK(LZ4_initStreamHC(s, sizeof *s) == s);
    LZ4_resetStreamHC_fast(s, 9);
    CHECK(LZ4_loadDictHC(s, src, DICT) == DICT);
    c = LZ4_compress_HC_continue(s, body, cmp, blen, CAP);
    CHECK(c > 0 && LZ4_decompress_safe_usingDict(cmp, out, c, N, src, DICT) == blen);
    CHECK(!memcmp(body, out, blen));
    CHECK(LZ4_saveDictHC(s, save, 65536) > 0);

    CHECK(LZ4_loadDictHC(d, src, DICT) == DICT);
    LZ4_resetStreamHC_fast(s, 9);
    LZ4_attach_HC_dictionary(s, d);
    c = LZ4_compress_HC_continue(s, body, cmp, blen, CAP);
    CHECK(c > 0 && LZ4_decompress_safe_usingDict(cmp, out, c, N, src, DICT) == blen);
    CHECK(!memcmp(body, out, blen));

    LZ4_resetStreamHC_fast(s, 9);
    CHECK(LZ4_setStreamDecode(sd, NULL, 0) == 1);
    for (pos = 0; pos < N; pos += n) {
        n = N - pos;
        c = LZ4_compress_HC_continue_destSize(s, src + pos, cmp, &n, 1000);
        CHECK(c > 0 && c <= 1000 && n > 0);
        if (c <= 0 || n <= 0) break;
        CHECK(LZ4_decompress_safe_continue(sd, cmp, out + pos, c, N - pos) == n);
    }
    CHECK(!memcmp(src, out, N));

    CHECK(good(LZ4_compressHC_withStateHC(state, src, cmp, N)));
    CHECK(good(LZ4_compressHC_limitedOutput_withStateHC(state, src, cmp, N, CAP)));
    CHECK(good(LZ4_compressHC2_withStateHC(state, src, cmp, N, 4)));
    CHECK(good(LZ4_compressHC2_limitedOutput_withStateHC(state, src, cmp, N, CAP, 4)));
    CHECK(good(LZ4_compressHC(src, cmp, N)));
    CHECK(good(LZ4_compressHC_limitedOutput(src, cmp, N, CAP)));
    CHECK(good(LZ4_compressHC2(src, cmp, N, 4)));
    CHECK(good(LZ4_compressHC2_limitedOutput(src, cmp, N, CAP, 4)));
    CHECK(good(LZ4_compress(src, cmp, N)));
    CHECK(good(LZ4_compress_limitedOutput(src, cmp, N, CAP)));
    CHECK(LZ4_freeStreamHC(s) == 0 && LZ4_freeStreamHC(d) == 0);
    LZ4_freeStreamDecode(sd);
    free(save);
    free(state);
}

/* Decode a frame in small pieces; the decoded size, or -1. */
static long unframe(LZ4F_dctx *dctx, const char *in, size_t len, const char *dict, size_t dictLen)
{
    size_t ip = 0, op = 0, r = 1;
    while (ip < len && r != 0) {
        size_t is = len - ip < 777 ? len - ip : 777, os = N - op;
        r = dict ? LZ4F_decompress_usingDict(dctx, out + op, &os, in + ip, &is, dict, dictLen, NULL)
                 : LZ4F_decompress(dctx, out + op, &os, in + ip, &is, NULL);
        if (LZ4F_isError(r)) return -1;
        ip += is;
        op += os;
    }
    return r == 0 ? (long)op : -1;
}

static void test_frame(void)
{
    LZ4F_cctx *cctx = NULL;
    LZ4F_dctx *dctx = NULL;
    LZ4F_CDict *cdict;
    LZ4F_preferences_t p;
    LZ4F_frameInfo_t info;
    size_t c, n, i;
    const char *body = src + DICT;
    size_t blen = N - DICT;

    memset(&p, 0, sizeof p);
    p.frameInfo.contentChecksumFlag = LZ4F_contentChecksumEnabled;
    p.frameInfo.blockChecksumFlag = LZ4F_blockChecksumEnabled;
    p.frameInfo.contentSize = N;

    CHECK(LZ4F_getVersion() == LZ4F_VERSION);
    CHECK(LZ4F_compressionLevel_max() == LZ4HC_CLEVEL_MAX);
    CHECK(!LZ4F_isError(LZ4F_createCompressionContext(&cctx, LZ4F_VERSION)));
    CHECK(!LZ4F_isError(LZ4F_createDecompressionContext(&dctx, LZ4F_VERSION)));
    if (!cctx || !dctx) return;

    CHECK(LZ4F_compressFrameBound(N, &p) <= CAP);
    for (i = 0; i <= 12; i += 3) {
        p.compressionLevel = (int)i;
        c = LZ4F_compressFrame(cmp, CAP, src, N, &p);
        CHECK(!LZ4F_isError(c) && c < N);
        CHECK(unframe(dctx, cmp, c, NULL, 0) == N && !memcmp(src, out, N));
    }
    p.compressionLevel = 0;
    n = LZ4F_headerSize(cmp, c);
    CHECK(!LZ4F_isError(n) && n <= LZ4F_HEADER_SIZE_MAX);
    n = c;
    memset(&info, 0, sizeof info);
    CHECK(!LZ4F_isError(LZ4F_getFrameInfo(dctx, &info, cmp, &n)));
    CHECK(info.contentSize == N && info.contentChecksumFlag == LZ4F_contentChecksumEnabled);
    LZ4F_resetDecompressionContext(dctx);

    cmp[c / 2] ^= 0x55;
    n = LZ4F_compressFrame(cmp, 10, src, N, &p);
    CHECK(LZ4F_isError(n) && !strncmp(LZ4F_getErrorName(n), "ERROR_", 6));
    c = LZ4F_compressFrame(cmp, CAP, src, N, &p);
    cmp[c / 2] ^= 0x55;
    CHECK(unframe(dctx, cmp, c, NULL, 0) == -1);
    /* The context gives errors until it is reset, also for a good frame. */
    cmp[c / 2] ^= 0x55;
    CHECK(unframe(dctx, cmp, c, NULL, 0) == -1);
    LZ4F_resetDecompressionContext(dctx);
    CHECK(unframe(dctx, cmp, c, NULL, 0) == N && !memcmp(src, out, N));
    /* The frame that has just ended can still be asked about. */
    n = 0;
    memset(&info, 0, sizeof info);
    CHECK(LZ4F_getFrameInfo(dctx, &info, cmp, &n) == 0 && info.contentSize == N);

    CHECK(LZ4F_compressBound(PART, &p) > PART);
    c = LZ4F_compressBegin(cctx, cmp, CAP, &p);
    for (i = 0; i < N && !LZ4F_isError(c); i += PART) {
        n = LZ4F_compressUpdate(cctx, cmp + c, CAP - c, src + i, PART, NULL);
        CHECK(!LZ4F_isError(n));
        c += n;
        n = LZ4F_flush(cctx, cmp + c, CAP - c, NULL);
        CHECK(!LZ4F_isError(n));
        c += n;
    }
    n = LZ4F_compressEnd(cctx, cmp + c, CAP - c, NULL);
    CHECK(!LZ4F_isError(n));
    CHECK(unframe(dctx, cmp, c + n, NULL, 0) == N && !memcmp(src, out, N));

    p.frameInfo.contentSize = blen;
    cdict = LZ4F_createCDict(src, DICT);
    CHECK(cdict != NULL);
    c = LZ4F_compressFrame_usingCDict(cctx, cmp, CAP, body, blen, cdict, &p);
    CHECK(!LZ4F_isError(c));
    CHECK(unframe(dctx, cmp, c, src, DICT) == (long)blen && !memcmp(body, out, blen));
    for (i = 0; i < 2; i++) {
        c = i ? LZ4F_compressBegin_usingCDict(cctx, cmp, CAP, cdict, &p)
              : LZ4F_compressBegin_usingDict(cctx, cmp, CAP, src, DICT, &p);
        CHECK(!LZ4F_isError(c));
        if (LZ4F_isError(c)) continue;
        n = LZ4F_compressUpdate(cctx, cmp + c, CAP - c, body, blen, NULL);
        CHECK(!LZ4F_isError(n));
        c += n;
        n = LZ4F_compressEnd(cctx, cmp + c, CAP - c, NULL);
        CHECK(!LZ4F_isError(n));
        CHECK(unframe(dctx, cmp, c + n, src, DICT) == (long)blen && !memcmp(body, out, blen));
    }
    LZ4F_freeCDict(cdict);
    CHECK(!LZ4F_isError(LZ4F_freeCompressionContext(cctx)));
    CHECK(!LZ4F_isError(LZ4F_freeDecompressionContext(dctx)));
}

#ifdef __amigaos__
/* Only d0, d1, a0 and a1 may change across a call. Uses a call that takes
 * arguments in a2 and d2, so the library has them to spoil. */
static int registers_kept(void)
{
    ULONG before[10], after[10];
    int i;
    for (i = 0; i < 10; i++) before[i] = 0x11110000UL + i;
    before[0] = 100;              /* d2: acceleration */
    __asm volatile (
        "movem.l d2-d7/a2-a6,-(sp)\n\t"
        "move.l %1,-(sp)\n\t"
        "move.l %5,-(sp)\n\t"
        "move.l %3,-(sp)\n\t"
        "move.l %2,-(sp)\n\t"
        "move.l %4,-(sp)\n\t"
        "move.l %0,a0\n\t"
        "move.l (sp)+,a6\n\t"
        "movem.l (a0),d2-d7/a2-a5\n\t"
        "move.l (sp)+,a0\n\t"
        "move.l (sp)+,a1\n\t"
        "move.l #20000,d0\n\t"
        "move.l (sp)+,d1\n\t"
        "jsr -54(a6)\n\t"          /* LZ4_compress_fast */
        "move.l (sp)+,a0\n\t"
        "movem.l d2-d7/a2-a5,(a0)\n\t"
        "movem.l (sp)+,d2-d7/a2-a6"
        : : "g" (before), "g" (after), "g" (src), "g" (cmp), "g" (LZ4Base), "g" ((LONG)CAP)
        : "d0", "d1", "a0", "a1", "memory", "cc");
    return !memcmp(before, after, sizeof before);
}

static void test_base(void)
{
    struct Library *again;
    CHECK(LZ4Base->lib_Version == LIB_VERSION && LZ4Base->lib_Revision == LIB_REVISION);
    CHECK(LZ4Base->lib_Node.ln_Type == NT_LIBRARY);
    CHECK(!strncmp((char *)LZ4Base->lib_IdString, "lz4.library ", 12));
    CHECK(LZ4Base->lib_OpenCnt == 1);
    again = OpenLibrary((CONST_STRPTR)"lz4.library", LIB_VERSION);
    CHECK(again == LZ4Base && LZ4Base->lib_OpenCnt == 2);
    if (again) CloseLibrary(again);
    CHECK(LZ4Base->lib_OpenCnt == 1);
    CHECK(OpenLibrary((CONST_STRPTR)"lz4.library", LIB_VERSION + 1) == NULL);
}

/* An expunge waits for the last close, then takes the library off the list. */
static void test_expunge(void)
{
    struct Node *n;
    Forbid();
    RemLibrary(LZ4Base);
    n = FindName(&SysBase->LibList, (CONST_STRPTR)"lz4.library");
    CHECK(n == &LZ4Base->lib_Node && (LZ4Base->lib_Flags & LIBF_DELEXP));
    CloseLibrary(LZ4Base);
    n = FindName(&SysBase->LibList, (CONST_STRPTR)"lz4.library");
    Permit();
    CHECK(n == NULL);
    LZ4Base = OpenLibrary((CONST_STRPTR)"lz4.library", LIB_VERSION);
    CHECK(LZ4Base != NULL);
}
#endif

static int file_mode(const char *mode, const char *name)
{
    FILE *f = fopen(name, *mode == 'w' ? "wb" : "rb");
    size_t c;
    int ok = 0;
    if (!f) return 0;
    if (*mode == 'w') {
        LZ4F_preferences_t p;
        memset(&p, 0, sizeof p);
        p.frameInfo.contentChecksumFlag = LZ4F_contentChecksumEnabled;
        p.frameInfo.contentSize = N;
        c = LZ4F_compressFrame(cmp, CAP, src, N, &p);
        ok = !LZ4F_isError(c) && fwrite(cmp, 1, c, f) == c;
    } else {
        LZ4F_dctx *dctx = NULL;
        c = fread(cmp, 1, CAP, f);
        if (!LZ4F_isError(LZ4F_createDecompressionContext(&dctx, LZ4F_VERSION))) {
            ok = unframe(dctx, cmp, c, NULL, 0) == N && !memcmp(src, out, N);
            LZ4F_freeDecompressionContext(dctx);
        }
    }
    if (fclose(f)) ok = 0;
    printf("%s %s: %s\n", mode, name, ok ? "ok" : "FAILED");
    return ok;
}

int main(int argc, char **argv)
{
    int rc = 1;
#ifdef __amigaos__
    LZ4Base = OpenLibrary((CONST_STRPTR)"lz4.library", LIB_VERSION);
    if (!LZ4Base) { printf("cannot open lz4.library\n"); return 20; }
#endif
    src = malloc(N);
    cmp = malloc(CAP);
    out = malloc(N);
    if (src && cmp && out) {
        make_data();
        if (argc == 3) {
            rc = !file_mode(argv[1], argv[2]);
        } else {
#ifdef __amigaos__
            test_base();
            test_expunge();
            if (!LZ4Base) return 20;
            CHECK(registers_kept());
#endif
            test_block();
            test_block_stream();
            test_hc();
            test_frame();
            printf("%d checks, %d failures\n", checks, failures);
            rc = failures != 0;
        }
    }
    free(src);
    free(cmp);
    free(out);
#ifdef __amigaos__
    CloseLibrary(LZ4Base);
#endif
    return rc ? 20 : 0;
}
