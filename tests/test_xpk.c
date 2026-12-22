/* Packs and unpacks through the real xpkmaster.library.
 *   test_xpk            run the checks
 *   test_xpk sanitized  the same less the leak check: volamos --sanitize keeps
 *                       freed memory back, so AvailMem() falls
 *   test_xpk missing    lz4.library is not installed: XPK must say so */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <exec/memory.h>
#include <proto/exec.h>
#include <proto/lz4.h>
#include <xpk/xpk.h>
#include <proto/xpkmaster.h>

struct Library *LZ4Base, *XpkBase;

#define N 150000

static int checks, failures;
#define CHECK(c) do { checks++; if (!(c)) { failures++; \
    printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static UBYTE src[N], packed[2 * N], out[N + XPK_MARGIN], block[N];

static void make_data(int random)
{
    static const char text[] = "The xpkmaster library calls a packer library for each chunk. ";
    ULONG r = 1, i;
    for (i = 0; i < N; i++) {
        r = r * 1103515245UL + 12345UL;
        src[i] = random || ((r >> 16) & 31) == 0 ? (UBYTE)(r >> 20) : text[i % (sizeof text - 1)];
    }
}

/* The master takes NoCRC and StepDown as set if the tag is there at all. */
static LONG pack(ULONG len, ULONG mode, ULONG chunk, BOOL stepdown, ULONG *plen)
{
    *plen = 0;
    return XpkPackTags(XPK_InBuf, (ULONG)src, XPK_InLen, len,
                       XPK_OutBuf, (ULONG)packed, XPK_OutBufLen, sizeof packed,
                       XPK_GetOutLen, (ULONG)plen, XPK_PackMethod, (ULONG)"LZ04",
                       XPK_PackMode, mode, stepdown ? XPK_StepDown : XPK_Ignore, TRUE,
                       chunk ? XPK_ChunkSize : XPK_Ignore, chunk, TAG_DONE);
}

static LONG unpack(ULONG plen, BOOL nocrc, ULONG *len)
{
    *len = 0;
    memset(out, 0, sizeof out);
    return XpkUnpackTags(XPK_InBuf, (ULONG)packed, XPK_InLen, plen,
                         XPK_OutBuf, (ULONG)out, XPK_OutBufLen, sizeof out,
                         XPK_GetOutLen, (ULONG)len, nocrc ? XPK_NoCRC : XPK_Ignore, TRUE, TAG_DONE);
}

static ULONG get(const UBYTE *p, int n)
{
    ULONG v = 0;
    while (n--) v = v << 8 | *p++;
    return v;
}

/* The format is one raw LZ4 block per packed chunk: decode them without XPK. */
static int raw_blocks(ULONG len)
{
    const UBYTE *p = packed + 36;
    int wide = packed[32] & 1, n = 0;
    ULONG done = 0;
    if (memcmp(packed, "XPKF", 4) || memcmp(packed + 8, "LZ04", 4)) return 0;
    while (p[0] != 15) {
        ULONG c = wide ? get(p + 4, 4) : get(p + 4, 2);
        ULONG u = wide ? get(p + 8, 4) : get(p + 6, 2);
        int type = p[0];
        p += wide ? 12 : 8;
        if (u > N - done) return 0;
        if (type == 1) {
            if (LZ4_decompress_safe((const char *)p, (char *)block, c, u) != (int)u) return 0;
            if (memcmp(block, src + done, u)) return 0;
            n++;
        } else if (memcmp(p, src + done, u)) return 0;
        done += u;
        p += (c + 3) & ~3UL;
    }
    return done == len ? n : 0;
}

static void test_modes(void)
{
    static const ULONG sizes[] = { 1, 63, 64, 65, 1000, 65000, N };
    static const ULONG chunks[] = { 0, 100, 4096, 65000 };
    ULONG mode, i, plen, len, last = 0;
    for (mode = 0; mode <= 100; mode += 10) {
        CHECK(pack(N, mode, 0, FALSE, &plen) == XPKERR_OK && plen < N / 2);
        CHECK(raw_blocks(N) == 2);
        CHECK(!last || plen <= last);         /* a higher mode packs no worse */
        last = plen;
        CHECK(unpack(plen, FALSE, &len) == XPKERR_OK && len == N && !memcmp(src, out, N));
    }
    for (i = 0; i < sizeof sizes / sizeof *sizes; i++) {
        CHECK(pack(sizes[i], 50, 0, FALSE, &plen) == XPKERR_OK);
        CHECK(unpack(plen, FALSE, &len) == XPKERR_OK && len == sizes[i] && !memcmp(src, out, len));
    }
    for (i = 0; i < sizeof chunks / sizeof *chunks; i++) {
        CHECK(pack(N, 30, chunks[i], FALSE, &plen) == XPKERR_OK && raw_blocks(N) > 1);
        CHECK(unpack(plen, FALSE, &len) == XPKERR_OK && len == N && !memcmp(src, out, N));
    }
    make_data(1);                             /* does not pack: stored */
    CHECK(pack(N, 100, 0, FALSE, &plen) == XPKERR_OK && plen < N + 200);
    CHECK(unpack(plen, FALSE, &len) == XPKERR_OK && len == N && !memcmp(src, out, N));
    make_data(0);
}

static void test_query(void)
{
    static struct XpkPackerInfo pi;
    static struct XpkMode mode;
    LONG err = XpkQueryTags(XPK_PackMethod, (ULONG)"LZ04", XPK_PackerQuery, (ULONG)&pi, TAG_DONE);
    CHECK(err == XPKERR_OK && !strcmp((char *)pi.xpi_Name, "LZ04") && pi.xpi_DefMode == 60);
    err = XpkQueryTags(XPK_PackMethod, (ULONG)"LZ04", XPK_PackMode, 100,
                       XPK_ModeQuery, (ULONG)&mode, TAG_DONE);
    CHECK(err == XPKERR_OK && mode.xm_Upto == 100 && !strcmp((char *)mode.xm_Description, "best"));
}

/* With the checksums off, damage reaches the sublibrary: an error or wrong
 * bytes, but nothing outside the buffers (volamos --sanitize watches). */
static void test_corrupt(void)
{
    ULONG plen, len, i, r = 7, errors = 0;
    UBYTE keep;
    CHECK(pack(20000, 60, 0, FALSE, &plen) == XPKERR_OK);
    for (i = 0; i < 300; i++) {
        ULONG at;
        r = r * 1103515245UL + 12345UL;
        at = 44 + (r >> 8) % (plen - 60);
        keep = packed[at];
        packed[at] ^= 1 + (r >> 4) % 255;
        if (unpack(plen, FALSE, &len) == XPKERR_OK) CHECK(!"checksum missed the damage");
        if (unpack(plen, TRUE, &len) == XPKERR_CORRUPTPKD) errors++;
        packed[at] = keep;
    }
    CHECK(errors > 0);
    CHECK(unpack(plen, FALSE, &len) == XPKERR_OK && len == 20000);
}

/* Pack with only "room" bytes free, in one piece. */
static LONG pack_tight(ULONG room, ULONG mode, BOOL stepdown, ULONG *plen)
{
    struct Hog { struct Hog *next; ULONG size; } *hogs = NULL, *h;
    ULONG size;
    LONG err;
    APTR spare = AllocMem(room, MEMF_PUBLIC);
    if (!spare) return XPKERR_UNKNOWN;
    for (size = 1UL << 24; size >= 1024; size >>= 1)
        while ((h = AllocMem(size, MEMF_PUBLIC))) {
            h->next = hogs;
            h->size = size;
            hogs = h;
        }
    FreeMem(spare, room);
    err = pack(20000, mode, 4096, stepdown, plen);
    while ((h = hogs)) {
        hogs = h->next;
        FreeMem(h, h->size);
    }
    return err;
}

/* Too little memory for the HC tables, or for what level 10 needs besides: an
 * error, or a faster setting if allowed. Never quietly stored. */
static void test_memory(void)
{
    ULONG room, plen, len, full;
    LONG err;
    CHECK(pack(20000, 100, 4096, FALSE, &full) == XPKERR_OK);
    CHECK(pack_tight(120000, 100, FALSE, &plen) == XPKERR_NOMEM);
    for (room = 120000; room <= 400000; room += 20000) {
        err = pack_tight(room, 100, FALSE, &plen);
        CHECK(err == XPKERR_NOMEM || (err == XPKERR_OK && plen == full));
        CHECK(pack_tight(room, 100, TRUE, &plen) == XPKERR_OK && plen >= full && plen < 10000);
        CHECK(unpack(plen, FALSE, &len) == XPKERR_OK && len == 20000 && !memcmp(src, out, len));
    }
}

int main(int argc, char **argv)
{
    ULONG plen, before, after;
    XpkBase = OpenLibrary((CONST_STRPTR)"xpkmaster.library", 0);
    if (!XpkBase) { printf("cannot open xpkmaster.library\n"); return 20; }
    make_data(0);
    if (argc > 1 && !strcmp(argv[1], "missing")) {
        CHECK(pack(1000, 50, 0, FALSE, &plen) == XPKERR_MISSINGLIB);
    } else {
        LZ4Base = OpenLibrary((CONST_STRPTR)"lz4.library", 1);
        if (!LZ4Base) { printf("cannot open lz4.library\n"); return 20; }
        test_query();
        test_modes();
        before = AvailMem(MEMF_PUBLIC);
        test_corrupt();
        test_memory();
        CHECK(pack(N, 100, 0, FALSE, &plen) == XPKERR_OK);
        after = AvailMem(MEMF_PUBLIC);
        CHECK(before == after || (argc > 1 && !strcmp(argv[1], "sanitized")));
        CloseLibrary(LZ4Base);
    }
    CloseLibrary(XpkBase);
    printf("xpk: %d checks, %d failures\n", checks, failures);
    return failures ? 20 : 0;
}
