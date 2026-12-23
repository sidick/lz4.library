# lz4.library

[LZ4](https://lz4.org) 1.11.1 as a shared library for classic AmigaOS (68000 and
up), with `xpkLZ04.library`, an XPK packer that uses it.

Download it from the
[releases page](https://github.com/sidick/lz4.library/releases). All testing so
far is in emulators,
[volamos](https://github.com/sidick/volamos) and Copperline: **it has not run on a
real Amiga**. `release/README.txt` says what was tested.

- `lz4.library` has LZ4's block, streaming, HC and frame functions under their
  usual names. The build makes an autodoc, `build/amiga/gen/lz4.doc`, from
  `library/sfd/lz4_lib.sfd` and `autodocs/lz4.txt`. The library's version number
  is its own, starting at 1.0; the LZ4 version is in the ID string.
- `xpkLZ04.library` goes in `LIBS:compressors/` and needs `lz4.library`.

## XPK format

The packer ID is `LZ04`. Each packed XPK chunk is one raw LZ4 block, with
nothing added: XPK's own chunk header holds the packed and unpacked sizes and a
checksum. Chunks are independent of each other.

| Mode | LZ4 setting |
|---|---|
| 0-19 | fast, acceleration 8 |
| 20-39 | fast |
| 40-59 | HC level 2 |
| 60-79 (default 60) | HC level 3 |
| 80-94 | HC level 5 |
| 95-100 | HC level 10 |

The speeds XPK shows for these modes are estimates for a 50 MHz 68060 from an
emulator, not measurements.

## Building

The build uses CMake 3.21 or later and Ninja. On the host it builds and tests the portable
core:

    cmake --preset host
    cmake --build --preset host
    ctest --preset host

The preset `asan` does the same with memory checking.

The Amiga libraries need a cross compiler, GCC 16.2. `tools/crosstools` runs a command in
AmigaPorts' `amigadev/crosstools` container, which has it, and needs Docker. The container
is fixed to one build of the compiler. The XPK headers and master library are needed once,
and getting them needs `lha`:

    tools/fetch-xpk.sh
    tools/crosstools cmake --preset amiga
    tools/crosstools cmake --build --preset amiga
    ctest --preset amiga -j 8

The second command fetches
[AmigaPorts' common CMake functions](https://github.com/AmigaPorts/cmake-amiga-common-library)
into `external`. The tests run outside the container. They need the host build above and
[volamos](https://github.com/sidick/volamos) 0.28 or later. With a toolchain of your own,
leave out `tools/crosstools`, put its `bin` in `PATH`, and give the second command
`--toolchain`, with a file from
[AmigaCMakeCrossToolchains](https://github.com/AmigaPorts/AmigaCMakeCrossToolchains).

The libraries end up in `build/amiga/68000` and `build/amiga/68020`, and the release archive
has both. The 68000 one runs on any Amiga. The 68020 one is faster, also runs on the 68030,
68040 and 68060, and does not open on anything older. Both pack to the same bytes.

This makes the release archive, `build/amiga/dist/lz4_library.lha`, and tests it:

    tools/crosstools cmake --build --preset dist
    tools/crosstools cmake -G Ninja -S tests/dist -B build/dist-test
    tools/crosstools cmake --build build/dist-test
    ctest --test-dir build/dist-test -j 8

The tests include the fixed files in `tests/corpus` (good and damaged blocks,
frames and XPK files) and `tests/foreign` (data packed by other LZ4
implementations).

A daily job, `tools/check_lz4.py`, opens an issue when there is a newer LZ4.

## Speed

See `docs/benchmarks.md`. Every figure is from an emulator, and the two
emulators disagree about the 68060 by a factor of 1.8 to 3.6.

## Licence

BSD 2-Clause: see `LICENSE`. LZ4 is by Yann Collet, under the same licence; its
source is in `upstream/`, unmodified, with its own `LICENSE`.
