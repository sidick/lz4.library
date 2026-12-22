# Foreign samples

Data packed by other LZ4 implementations, to check that it unpacks here. The
lines in `manifest.txt` are those of `tests/corpus/README.md`.

| Files | Packed by |
|---|---|
| `apple-*.blk` | Apple's own encoder: `compression_tool -a lz4_raw`, macOS 27 |

Wanted: a file packed by the OS4 `xpkLZ40.library`. If its chunks turn out to be
plain LZ4 blocks, `LZ40` can become a second ID for `xpkLZ04.library`. Add such a
sample only if it may be published.
