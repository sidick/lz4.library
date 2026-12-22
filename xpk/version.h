#ifndef XPKLZ04_VERSION_H
#define XPKLZ04_VERSION_H
#define SUB_VERSION  1
#define SUB_REVISION 0
#define SUB_DATE     "22.12.2026"
#define SUB_STR2(x) #x
#define SUB_STR(x) SUB_STR2(x)
#ifdef NEEDS_68020
#define SUB_BUILD "68020"
#else
#define SUB_BUILD "68000"
#endif
#define SUB_IDSTRING "xpkLZ04.library " SUB_STR(SUB_VERSION) "." SUB_STR(SUB_REVISION) \
                     " (" SUB_DATE ") " SUB_BUILD "\r\n"
#endif
