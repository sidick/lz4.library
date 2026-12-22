#ifndef LZ4_LIBRARY_VERSION_H
#define LZ4_LIBRARY_VERSION_H
/* The version is LZ4's minor number, so OpenLibrary("lz4.library", 11) asks for
 * LZ4 1.11 or later. The revision is the library's own: 0 for the first release
 * on a minor version, then one more for each. The date is day.month.year. */
#define LIB_VERSION  11
#define LIB_REVISION 0
#define LIB_DATE     "22.12.2026"

#define LIB_STR2(x) #x
#define LIB_STR(x) LIB_STR2(x)
/* Needs lz4.h. */
#define LIB_IDSTRING "lz4.library " LIB_STR(LIB_VERSION) "." LIB_STR(LIB_REVISION) \
                     " (" LIB_DATE ") LZ4 " LZ4_VERSION_STRING "\r\n"
#if defined(LZ4_VERSION_MINOR) && (LZ4_VERSION_MAJOR != 1 || LZ4_VERSION_MINOR != LIB_VERSION)
# error "LIB_VERSION is not the minor version of this LZ4"
#endif
#endif
