# Test corpus

Fixed files for `test_corpus`, which runs them through the codec on the host and,
with `lz4.library` and XPK, on the Amiga. A later backend must give the same
results. `tools/make_corpus.py` made them and records how; don't regenerate them
without a reason.

Lines in `manifest.txt` (paths are relative to `tests/`):

| Line | Meaning |
|---|---|
| `plain FILE SIZE CRC32` | Unpacked data |
| `block FILE PLAIN` | A raw LZ4 block that decodes to PLAIN |
| `frame FILE PLAIN` | One or more LZ4 frames that decode to PLAIN |
| `xpk FILE PLAIN` | An XPK file that unpacks to PLAIN |
| `badblock FILE ROOM`, `badframe FILE ROOM` | Must give an error, with ROOM bytes for the output |
| `badxpk FILE ROOM ERROR` | Must give XPK error -ERROR |
| `pack PLAIN SETTING SIZE CRC32` | What packing PLAIN must produce, to the byte |
| `<FILE` | Read more lines from FILE |

The `pack` lines, in `packed.txt`, are from the 68000 build and hold for every
68k build. LZ4 on a little-endian or 64-bit host finds other matches, so its
packed data differs; the host skips these lines and the XPK ones.

The good blocks and frames are from the `lz4` 1.11.1 command, and some blocks are
written by hand from the format description. The plain data is all generated.
