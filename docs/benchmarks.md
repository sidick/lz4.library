# Benchmarks

`lz4.library` 1.2 (LZ4 1.12.0) on emulated Amigas, December 2026. **Nothing
here has been measured on a real Amiga yet.**

Speeds are in KB/s of unpacked data. The data is the start, up to 128 KB, of
each file of the Canterbury corpus. The columns are the settings of the six XPK
modes; "Unpack" is for data packed at hc3 (the others differ little).

## Copperline

| Machine | Build | fast 8 | fast | hc2 | hc3 | hc5 | hc10 | Unpack |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| A500, 68000 7 MHz, 8 MB Zorro II | 68000 | 23 | 17 | 3.7 | 3.9 | 2.5 | 1.4 | 74 |
| A1200, 68EC020 14 MHz, chip RAM only | 68000 | 48 | 36 | 9.1 | 8.9 | 5.7 | 4.0 | 178 |
| | 68020 | 68 | 50 | 14 | 12 | 7.9 | 5.2 | 375 |
| A1200, 68EC020 14 MHz, 8 MB fast | 68000 | 80 | 59 | 13 | 14 | 8.9 | 5.7 | 299 |
| | 68020 | 98 | 71 | 19 | 17 | 11 | 6.6 | 391 |
| A3000, 68030 25 MHz | 68000 | 144 | 106 | 23 | 25 | 16 | 10 | 539 |
| | 68020 | 171 | 125 | 33 | 30 | 20 | 12 | 712 |
| A3000, 68030 50 MHz | 68000 | 179 | 132 | 32 | 32 | 21 | 14 | 798 |
| | 68020 | 245 | 181 | 48 | 43 | 29 | 19 | 1012 |
| A4000, 68040 25 MHz | 68000 | 341 | 254 | 67 | 61 | 40 | 25 | 949 |
| | 68020 | 601 | 445 | 123 | 92 | 63 | 39 | 1347 |
| A4000, 68060 50 MHz | 68000 | 419 | 313 | 131 | 85 | 54 | 37 | 1100 |
| | 68020 | 974 | 733 | 239 | 163 | 112 | 67 | 1728 |
| Space saved | | 42.9% | 50.7% | 57.5% | 60.7% | 62.0% | 62.5% | |

## volamos, with the memory times of real cards

| Machine | Build | fast 8 | fast | hc2 | hc3 | hc5 | hc10 | Unpack |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| 68040 25 MHz, A3640 | 68000 | 402 | 295 | 63 | 66 | 43 | 23 | 1172 |
| | 68020 | 403 | 294 | 83 | 72 | 45 | 25 | 1410 |
| 68060 50 MHz, BFG9060 | 68000 | 1176 | 875 | 255 | 218 | 138 | 87 | 3871 |
| | 68020 | 1728 | 1302 | 425 | 309 | 197 | 109 | 5071 |

## How far to trust them

- **68000 and 68020:** Copperline's timing for these is checked against test
  vectors and a real A1200, so they should be the closest.
- **68030:** Copperline uses the 68020's tables and is close to a real 25 MHz
  board in its own tests. The 50 MHz machine is not a real configuration.
- **68040:** the two emulators are within a factor of 1.6 of each other.
- **68060:** volamos is 1.6 to 3.5 times faster than Copperline. They model
  caches and memory differently, which may be why. Only a real 68060 can settle
  it.

The CPU's caches are on in every run, as they are after `SetPatch`. The first
version of this page had the data cache off for the 68030, 68040 and 68060 under
Copperline, and so gave speeds that were too low.

The emulated machines run Copperline's own AROS ROM. An A1200 with 8 MB fast RAM
and Kickstart 3.2 gave results within 2% of it (68020 build of 1.0).

## Running them

    tools/crosstools cmake --preset amiga
    tools/crosstools cmake --build --preset amiga
    tools/bench.py

On a real Amiga, put `bench`, `bench.dat` and `lz4.library` from one of the
directories in `build/bench` together and run `bench`. It needs Kickstart 2.0
and about 700 KB of free memory. On a 68040 or 68060, run it after `SetPatch`: it
also reports whether `68040.library` or `68060.library` is loaded and whether the
data cache is in copyback mode, which the speeds depend on.
