lz4.library: LZ4 1.12.0 as a shared library, with an XPK packer

What has been tested

  Everything so far has been tested in emulators, not on a real Amiga. Both
  libraries pass their tests under volamos, as a 68000, 68020, 68040 and
  68060, with the real xpkmaster.library. lz4.library has also run under
  Copperline on machines from an A500 to a 68060 A4000 with its AROS ROM, and
  on an A1200 with the Kickstart 3.2 ROM. They are written for Kickstart 2.0
  and up, but no real Kickstart older than 3.2 has been tried.

Installing

  Choose the directory for your CPU:

    Libs-68000   any Amiga
    Libs-68020   68020, 68030, 68040 and 68060: faster

  Copy lz4.library from it to LIBS:
  If you use XPK, copy compressors/xpkLZ04.library to LIBS:compressors/

  Both builds do the same and make the same packed data. The 68020 build does
  not open on a 68000 or 68010. "Version lz4.library FULL" shows which build
  it is.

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

  Packing needs about 320 KB of free memory in one piece for modes 95 to 100,
  256 KB for modes 40 to 94, and 16 KB below that, besides XPK's own buffers.
  With less, XPK reports that there is not enough memory, or packs with a
  faster setting if the program allows that.

  The speeds XPK programs show for these modes are estimates for a 50 MHz 68060
  from an emulator. Take them as a guide to how the modes compare.

Writing programs

  Put Developer/include on the compiler's include path and include
  <proto/lz4.h>. Define struct Library *LZ4Base and open the library with
  OpenLibrary("lz4.library", 1). The functions are LZ4's own;
  Developer/autodocs/lz4.doc describes them. The headers are tested with gcc.

  Docs/benchmarks.md has speeds for several CPUs, all from emulators, and says
  how far to trust them.

Licence

  BSD 2-Clause: LICENSE for the library and the packer, LICENSE-LZ4 for LZ4.
