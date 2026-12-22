lz4.library: LZ4 1.11.1 as a shared library, with an XPK packer

Installing

  Choose the directory for your CPU:

    Libs-68000   any Amiga
    Libs-68020   68020, 68030, 68040 and 68060: faster

  Copy lz4.library from it to LIBS:
  Copy compressors/xpkLZ04.library from it to LIBS:compressors/ if you use XPK.

  Both builds do the same and make the same packed data. The 68020 build does not
  open on a 68000 or 68010. "Version lz4.library FULL" shows which build it is.

  xpkLZ04.library needs lz4.library, and XPK's xpkmaster.library, which is not
  in this archive.

Using it from XPK

  The packer is called LZ04. Higher modes pack smaller and slower; unpacking is
  fast for all of them.

    0-19    fastest
    20-39   fast
    40-59   high compression, level 2
    60-79   high compression, level 3 (the default is 60)
    80-94   high compression, level 5
    95-100  high compression, level 10

Writing programs

  Put Developer/include on the compiler's include path and include
  <proto/lz4.h>. Define struct Library *LZ4Base and open the library with
  OpenLibrary("lz4.library", 1). The functions are LZ4's own;
  Developer/autodocs/lz4.doc describes them. The headers are tested with gcc.

  Docs/benchmarks.md has speeds, from emulators so far.

Licence

  BSD 2-Clause: LICENSE for the library and the packer, LICENSE-LZ4 for LZ4.
