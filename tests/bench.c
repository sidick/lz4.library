/* Times lz4.library at the settings the XPK packer uses. It runs on emulated
 * and real Amigas (Kickstart 2.0 up):
 *   bench [LIBRARY] [CACHES]   default lz4.library; needs bench.dat beside it
 * With CACHES it turns the CPU's caches on for the run, for a machine started
 * without SetPatch. It otherwise leaves them as they are.
 * tools/bench.py makes bench.dat and runs this under Copperline. Lines that
 * start with "#" describe the machine, the others are
 *   name, bytes in, bytes out, pack ticks, unpack ticks (E-clock) */
#include <string.h>
#include <exec/execbase.h>
#include <exec/memory.h>
#include <devices/timer.h>
#include <dos/dos.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/lz4.h>
#include <proto/timer.h>

#define CHUNK (128UL * 1024)

extern struct ExecBase *SysBase;
struct Library *LZ4Base;
struct Device *TimerBase;

static const struct { const char *name; int hc, level; } sets[] = {
    { "fast8", 0, 8 }, { "fast1", 0, 1 }, { "hc2", 1, 2 },
    { "hc3", 1, 3 }, { "hc5", 1, 5 }, { "hc10", 1, 10 }
};
#define SETS (sizeof sets / sizeof *sets)

/* dos.library's output: printf() would need the maths libraries. Every number
 * is a longword. */
#define say(fmt, ...) do { LONG a_[] = { __VA_ARGS__ }; \
    VPrintf((CONST_STRPTR)(fmt), a_); } while (0)

static unsigned long long now(ULONG *rate)
{
    struct EClockVal e;
    *rate = ReadEClock(&e);
    return (unsigned long long)e.ev_hi << 32 | e.ev_lo;
}

/* movec cacr,d0; rte. Supervisor() calls it. The bits differ between CPUs. */
static const UWORD read_cacr[] = { 0x4E7A, 0x0002, 0x4E73 };

/* Whether the CPU's own library is there, and the data cache in copyback mode:
 * on a 68040 or 68060 the speeds depend on both. The cache can still be
 * write-through for some addresses, if the MMU tables say so. */
static void say_cpu(void)
{
    static const char *const names[] = { "68060.library", "68040.library", "mmu.library" };
    ULONG cacr = CacheControl(0, 0), i;
    if (SysBase->AttnFlags & AFF_68020)
        say("# CACR register %08lx\n", Supervisor((ULONG (*)())(ULONG)read_cacr));
    say("# data cache %s, copyback %s\n", (LONG)(cacr & CACRF_EnableD ? "on" : "off"),
        (LONG)(cacr & CACRF_CopyBack ? "on" : "off"));
    for (i = 0; i < sizeof names / sizeof *names; i++) {
        struct Library *lib;
        LONG version = 0, revision = 0;
        Forbid();
        lib = (struct Library *)FindName(&SysBase->LibList, (CONST_STRPTR)names[i]);
        if (lib) { version = lib->lib_Version; revision = lib->lib_Revision; }
        Permit();
        if (lib) say("# %s %ld.%ld is loaded\n", (LONG)names[i], version, revision);
        else say("# %s is not loaded\n", (LONG)names[i]);
    }
}

int main(int argc, char **argv)
{
    static struct timerequest req;
    static struct { ULONG in, out, pack, unpack; } sum[SETS];
    ULONG rate = 0, n, i, cap, state, copied = 0, copyticks = 0;
    unsigned long long t0, t1, t2;
    char *src, *dst, *back, *st;
    int rc = 20;
    ULONG caches = CACRF_EnableI | CACRF_EnableD | CACRF_IBE | CACRF_DBE | CACRF_CopyBack, before = 0;
    BPTR f;

    LZ4Base = OpenLibrary((CONST_STRPTR)(argc > 1 ? argv[1] : "lz4.library"), 1);
    if (!LZ4Base) { say("cannot open the library\n", 0); return 20; }
    if (OpenDevice((CONST_STRPTR)TIMERNAME, UNIT_ECLOCK, (struct IORequest *)&req, 0)) return 20;
    TimerBase = req.tr_node.io_Device;
    cap = LZ4_compressBound(CHUNK);
    state = LZ4_sizeofStateHC();
    src = AllocMem(CHUNK, MEMF_PUBLIC);
    back = AllocMem(CHUNK, MEMF_PUBLIC);
    dst = AllocMem(cap, MEMF_PUBLIC);
    st = AllocMem(state, MEMF_PUBLIC);
    f = Open((CONST_STRPTR)"bench.dat", MODE_OLDFILE);
    if (argc > 2) before = CacheControl(caches, caches);
    if (!src || !back || !dst || !st) say("not enough memory\n", 0);
    else if (!f) say("cannot open bench.dat\n", 0);
    else {
        now(&rate);
        say("# %s", (LONG)LZ4Base->lib_IdString);
        say("# exec %ld.%ld attn %04lx cacr %08lx eclock %ld\n",
            SysBase->LibNode.lib_Version, SysBase->LibNode.lib_Revision,
            SysBase->AttnFlags, CacheControl(0, 0), rate);
        say_cpu();
        say("# memory: data %s at %08lx, state at %08lx, library at %08lx\n",
            (LONG)(TypeOfMem(src) & MEMF_CHIP ? "chip" : "fast"),
            (LONG)src, (LONG)st, (LONG)LZ4Base);
        rc = 0;
        while (Read(f, &n, 4) == 4 && n <= CHUNK && Read(f, src, n) == (LONG)n) {
            t0 = now(&rate);
            CopyMem(src, back, n);
            t1 = now(&rate);
            copied += n;
            copyticks += t1 - t0;
            for (i = 0; i < SETS; i++) {
                int packed, len;
                memset(back, 0, n);
                t0 = now(&rate);
                if (sets[i].hc)
                    packed = LZ4_compress_HC_extStateHC(st, src, dst, n, cap, sets[i].level);
                else
                    packed = LZ4_compress_fast_extState(st, src, dst, n, cap, sets[i].level);
                t1 = now(&rate);
                len = LZ4_decompress_safe(dst, back, packed, n);
                t2 = now(&rate);
                if (len != (int)n || memcmp(src, back, n)) {
                    say("WRONG DATA: %s\n", (LONG)sets[i].name);
                    rc = 20;
                }
                sum[i].in += n;
                sum[i].out += packed;
                sum[i].pack += t1 - t0;
                sum[i].unpack += t2 - t1;
            }
        }
        say("copymem %lu %lu %lu 0\n", copied, copied, copyticks);
        for (i = 0; i < SETS; i++)
            say("%s %lu %lu %lu %lu\n", (LONG)sets[i].name, sum[i].in, sum[i].out,
                sum[i].pack, sum[i].unpack);
    }
    if (argc > 2) CacheControl(before, caches);
    if (f) Close(f);
    if (st) FreeMem(st, state);
    if (dst) FreeMem(dst, cap);
    if (back) FreeMem(back, CHUNK);
    if (src) FreeMem(src, CHUNK);
    CloseDevice((struct IORequest *)&req);
    CloseLibrary(LZ4Base);
    return rc;
}
