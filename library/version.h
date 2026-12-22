#ifndef LZ4_LIBRARY_VERSION_H
#define LZ4_LIBRARY_VERSION_H
/* The library's own numbers, not LZ4's. The version goes up only when functions
 * are added, so OpenLibrary("lz4.library", n) guarantees those of version n. The
 * revision goes up for every other release, LZ4 updates included, and restarts
 * at 0 with a new version. The date is day.month.year. */
#define LIB_VERSION  1
#define LIB_REVISION 1
#define LIB_DATE     "22.12.2026"

#define LIB_STR2(x) #x
#define LIB_STR(x) LIB_STR2(x)
#ifdef NEEDS_68020
#define LIB_BUILD "68020"
#else
#define LIB_BUILD "68000"
#endif
/* Needs lz4.h. */
#define LIB_IDSTRING "lz4.library " LIB_STR(LIB_VERSION) "." LIB_STR(LIB_REVISION) \
                     " (" LIB_DATE ") LZ4 " LZ4_VERSION_STRING " " LIB_BUILD "\r\n"
#endif
