/* xpkLZ04.library: LZ4 for XPK, through lz4.library.
 *
 * Format: each packed XPK chunk is one raw LZ4 block, with nothing added. XPK's
 * own chunk header holds both sizes and a checksum. Chunks are independent, so
 * they can be unpacked in any order. */
#include <exec/types.h>
#include <exec/memory.h>
#include <exec/resident.h>
#include <exec/libraries.h>
#include <exec/execbase.h>
#include <dos/dos.h>
#include <xpk/xpksub.h>
#include <proto/exec.h>
#include <proto/lz4.h>

#include "version.h"

#define NEEDS_LZ4LIB 1            /* the lz4.library this needs */

struct ExecBase *SysBase;
struct Library *LZ4Base;

struct SubBase {
    struct Library lib;
    BPTR seglist;
};

static const char libName[] = "xpkLZ04.library";
static const char libId[] = SUB_IDSTRING;
static const char verTag[] __attribute__((used)) = "$VER: " SUB_IDSTRING;

/* The packing modes. Level 10 is the top: 11 and 12 take several times as long
 * for no gain worth having. Speeds are KB/s for a 68060 at 50 MHz. They are
 * estimates from volamos, not measured on a real Amiga: docs/benchmarks.md has
 * figures from about half to nearly twice these, depending on the emulator.
 * Ratios are for the Canterbury corpus. */
#define FAST_MEM sizeof(LZ4_stream_t)
#define HC_MEM   sizeof(LZ4_streamHC_t)
#define OPT_MEM  (HC_MEM + 65584UL)  /* level 10 has a workspace as well */
#define CHUNK_K  128

static const struct ModeSetting { UBYTE hc, level; } settings[] = {
    { 0, 8 }, { 0, 1 }, { 1, 2 }, { 1, 3 }, { 1, 5 }, { 1, 10 }
};
static const struct XpkMode modes[] = {
    { (struct XpkMode *)&modes[1],  19, 0, FAST_MEM, 0, 945, 3092, 473, CHUNK_K, "fastest" },
    { (struct XpkMode *)&modes[2],  39, 0, FAST_MEM, 0, 655, 2832, 561, CHUNK_K, "fast" },
    { (struct XpkMode *)&modes[3],  59, 0, HC_MEM,   0, 230, 2799, 616, CHUNK_K, "medium" },
    { (struct XpkMode *)&modes[4],  79, 0, HC_MEM,   0, 172, 2963, 642, CHUNK_K, "good" },
    { (struct XpkMode *)&modes[5],  94, 0, HC_MEM,   0, 115, 2932, 651, CHUNK_K, "better" },
    { NULL,                        100, 0, OPT_MEM,   0,  53, 2931, 655, CHUNK_K, "best" }
};

static const struct XpkInfo info = {
    1,                               /* info version */
    SUB_VERSION,
    0,                               /* any master */
    1,                               /* modes version */
    (STRPTR)"LZ04",
    (STRPTR)"LZ4",
    (STRPTR)"Moderate compression that unpacks very quickly",
    0x4C5A3034UL,                    /* 'LZ04' */
    XPKIF_PK_CHUNK | XPKIF_UP_CHUNK | XPKIF_MODES,
    16UL * 1024 * 1024,              /* largest chunk */
    64,                              /* smallest: less is stored as it is */
    CHUNK_K * 1024UL,
    (STRPTR)"Packing", (STRPTR)"Unpacking", (STRPTR)"Packed", (STRPTR)"Unpacked",
    60,                              /* default mode */
    0,
    (struct XpkMode *)modes,
    { 0 }
};

static const struct XpkInfo *PackerInfo(void) { return &info; }

/* xsp_Sub[]: the compression state, its size (0: lz4.library allocated it), and
 * the setting it is for. */
#define STATE(p)   ((void *)(p)->xsp_Sub[0])
#define SIZE(p)    ((p)->xsp_Sub[1])
#define SETTING(p) ((p)->xsp_Sub[2])

static void PackFree(struct XpkSubParams *p __asm("a0"))
{
    if (STATE(p) && SIZE(p)) FreeMem(STATE(p), SIZE(p));
    else if (STATE(p)) LZ4_freeStreamHC(STATE(p));
    p->xsp_Sub[0] = 0;
}

static LONG PackReset(struct XpkSubParams *p __asm("a0"))
{
    (void)p;                         /* nothing carries over between chunks */
    return XPKERR_OK;
}

/* All the memory for packing is allocated here, once. For level 10 that takes a
 * stream: LZ4_compress_HC_extStateHC() would allocate a workspace for each chunk,
 * and its result does not tell a failure of that from data that does not pack.
 * The price is that the 320 KB must be in one piece. */
static int allocState(struct XpkSubParams *p, ULONG n)
{
    SETTING(p) = n;
    if (settings[n].level >= 10) {
        SIZE(p) = 0;
        p->xsp_Sub[0] = (ULONG)LZ4_createStreamHC();
    } else {
        SIZE(p) = settings[n].hc ? LZ4_sizeofStateHC() : LZ4_sizeofState();
        p->xsp_Sub[0] = (ULONG)AllocMem(SIZE(p), MEMF_PUBLIC);
    }
    return STATE(p) != NULL;
}

static int compress(struct XpkSubParams *p, ULONG cap)
{
    const struct ModeSetting *s = &settings[SETTING(p)];
    if (!SIZE(p)) {
        LZ4_resetStreamHC_fast(STATE(p), s->level);
        return LZ4_compress_HC_continue(STATE(p), p->xsp_InBuf, p->xsp_OutBuf, p->xsp_InLen, cap);
    }
    if (s->hc)
        return LZ4_compress_HC_extStateHC(STATE(p), p->xsp_InBuf, p->xsp_OutBuf,
                                          p->xsp_InLen, cap, s->level);
    return LZ4_compress_fast_extState(STATE(p), p->xsp_InBuf, p->xsp_OutBuf,
                                      p->xsp_InLen, cap, s->level);
}

static LONG PackChunk(struct XpkSubParams *p __asm("a0"))
{
    ULONG cap;
    int len;

    if (!STATE(p)) {
        ULONG n = 0;
        while (n < sizeof modes / sizeof *modes - 1 && p->xsp_Mode > modes[n].xm_Upto) n++;
        if (!allocState(p, n)) {
            /* Stepping down: level 5 needs less than level 10, and fast far less. */
            if (!(p->xsp_Flags & XSF_STEPDOWN) || !settings[n].hc) return XPKERR_NOMEM;
            if (!(settings[n].level >= 10 && allocState(p, n - 1)) && !allocState(p, 1))
                return XPKERR_NOMEM;
        }
    }
    /* A result no smaller than the input is no use: XPK stores that chunk. */
    if (p->xsp_InLen < 2 || p->xsp_InLen > info.xi_MaxPkInChunk) return XPKERR_EXPANSION;
    cap = p->xsp_InLen - 1;
    if (cap > p->xsp_OutBufLen) cap = p->xsp_OutBufLen;

    len = compress(p, cap);
    if (len <= 0) return XPKERR_EXPANSION;
    p->xsp_OutLen = len;
    return XPKERR_OK;
}

/* xsp_OutLen is the unpacked size. The buffer is only sure to be that long. */
static LONG UnpackChunk(struct XpkSubParams *p __asm("a0"))
{
    if ((LONG)p->xsp_InLen <= 0 || (LONG)p->xsp_OutLen < 0) return XPKERR_CORRUPTPKD;
    if (p->xsp_OutLen > p->xsp_OutBufLen) return XPKERR_SMALLBUF;
    if (LZ4_decompress_safe(p->xsp_InBuf, p->xsp_OutBuf, p->xsp_InLen, p->xsp_OutLen)
        != (LONG)p->xsp_OutLen)
        return XPKERR_CORRUPTPKD;
    return XPKERR_OK;
}

static void UnpackFree(struct XpkSubParams *p __asm("a0")) { (void)p; }

/* Open, Close and Expunge are called under Forbid(). */

static struct Library *LibOpen(struct SubBase *base __asm("a6"))
{
    base->lib.lib_OpenCnt++;
    base->lib.lib_Flags &= ~LIBF_DELEXP;
    return &base->lib;
}

static void freeBase(struct SubBase *base)
{
    FreeMem((char *)base - base->lib.lib_NegSize,
            base->lib.lib_NegSize + base->lib.lib_PosSize);
}

static BPTR LibExpunge(struct SubBase *base __asm("a6"))
{
    BPTR seg;
    if (base->lib.lib_OpenCnt) {
        base->lib.lib_Flags |= LIBF_DELEXP;
        return 0;
    }
    seg = base->seglist;
    Remove(&base->lib.lib_Node);
    CloseLibrary(LZ4Base);
    freeBase(base);
    return seg;
}

static BPTR LibClose(struct SubBase *base __asm("a6"))
{
    if (--base->lib.lib_OpenCnt == 0 && (base->lib.lib_Flags & LIBF_DELEXP))
        return LibExpunge(base);
    return 0;
}

static ULONG LibReserved(void) { return 0; }

/* As in library/lib_main.c, compiled for the 68000 to check for a 68020.
 * Without lz4.library this one does not open, and XPK says it is missing. */
static struct Library *LibInit(struct SubBase *base __asm("d0"),
                               BPTR seg __asm("a0"),
                               struct ExecBase *sys __asm("a6"))
{
    SysBase = sys;
#ifdef NEEDS_68020
    if (!(sys->AttnFlags & AFF_68020)) {
        freeBase(base);
        return NULL;
    }
#endif
    LZ4Base = OpenLibrary((CONST_STRPTR)"lz4.library", NEEDS_LZ4LIB);
    if (!LZ4Base) {
        freeBase(base);
        return NULL;
    }
    base->seglist = seg;
    base->lib.lib_Node.ln_Type = NT_LIBRARY;
    base->lib.lib_Node.ln_Name = (char *)libName;
    base->lib.lib_Flags = LIBF_SUMUSED | LIBF_CHANGED;
    base->lib.lib_Version = SUB_VERSION;
    base->lib.lib_Revision = SUB_REVISION;
    base->lib.lib_IdString = (APTR)libId;
    return &base->lib;
}

static const APTR vectors[] = {
    (APTR)LibOpen, (APTR)LibClose, (APTR)LibExpunge, (APTR)LibReserved,
    (APTR)PackerInfo, (APTR)PackChunk, (APTR)PackFree, (APTR)PackReset,
    (APTR)UnpackChunk, (APTR)UnpackFree,
    (APTR)-1
};

static const APTR initTable[4] = {
    (APTR)sizeof(struct SubBase), (APTR)vectors, NULL, (APTR)LibInit
};

const struct Resident romTag __attribute__((used)) = {
    RTC_MATCHWORD, (struct Resident *)&romTag, (APTR)(&romTag + 1),
    RTF_AUTOINIT, SUB_VERSION, NT_LIBRARY, 0,
    (char *)libName, (char *)libId, (APTR)initTable
};
