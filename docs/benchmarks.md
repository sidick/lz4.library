# Benchmarks

`lz4.library` 1.0 (LZ4 1.11.1) on emulated Amigas, December 2026. **Nothing
here has been measured on a real Amiga yet.**

Speeds are in KB/s of unpacked data. The data is the start, up to 128 KB, of
each file of the Canterbury corpus. The columns are the settings of the six XPK
modes; "Unpack" is for data packed at hc3 (the others differ little).

## Copperline

| Machine | Build | fast 8 | fast | hc2 | hc3 | hc5 | hc10 | Unpack |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| A500, 68000 7 MHz, 8 MB Zorro II | 68000 | 22 | 16 | 3.6 | 3.4 | 2.1 | 1.2 | 73 |
| A1200, 68EC020 14 MHz, chip RAM only | 68000 | 47 | 34 | 8.8 | 7.6 | 4.7 | 2.8 | 146 |
| | 68020 | 64 | 47 | 13 | 9.9 | 6.5 | 3.6 | 274 |
| A1200, 68EC020 14 MHz, 8 MB fast | 68000 | 78 | 57 | 13 | 12 | 7.2 | 4.2 | 259 |
| | 68020 | 95 | 70 | 19 | 14 | 9.1 | 4.9 | 347 |
| A3000, 68030 25 MHz | 68000 | 141 | 104 | 23 | 22 | 14 | 7.7 | 461 |
| | 68020 | 166 | 121 | 33 | 26 | 17 | 8.8 | 613 |
| A3000, 68030 50 MHz | 68000 | 174 | 128 | 31 | 27 | 17 | 10 | 612 |
| | 68020 | 232 | 171 | 47 | 36 | 24 | 13 | 804 |
| A4000, 68040 25 MHz | 68000 | 336 | 247 | 57 | 47 | 30 | 20 | 942 |
| | 68020 | 483 | 359 | 118 | 73 | 52 | 28 | 1334 |
| A4000, 68060 50 MHz | 68000 | 427 | 316 | 107 | 63 | 41 | 27 | 1100 |
| | 68020 | 936 | 708 | 219 | 123 | 93 | 47 | 1730 |
| Space saved | | 42.9% | 50.7% | 57.5% | 60.7% | 62.0% | 62.5% | |

## volamos, with the memory times of real cards

| Machine | Build | fast 8 | fast | hc2 | hc3 | hc5 | hc10 | Unpack |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| 68040 25 MHz, A3640 | 68000 | 394 | 289 | 60 | 51 | 35 | 20 | 1171 |
| | 68020 | 404 | 295 | 81 | 59 | 39 | 21 | 1408 |
| 68060 50 MHz, BFG9060 | 68000 | 1190 | 881 | 249 | 199 | 125 | 75 | 3925 |
| | 68020 | 1683 | 1272 | 414 | 278 | 181 | 88 | 4917 |

## How far to trust them

- **68000 and 68020:** Copperline's timing for these is checked against test
  vectors and a real A1200, so they should be the closest.
- **68030:** Copperline uses the 68020's tables and is close to a real 25 MHz
  board in its own tests. The 50 MHz machine is not a real configuration.
- **68040:** the two emulators are within a factor of 1.5 of each other.
- **68060:** volamos is 1.8 to 3.6 times faster than Copperline. They model
  caches and memory differently, which may be why. Only a real 68060 can settle
  it.

The CPU's caches are on in every run, as they are after `SetPatch`. The first
version of this page had the data cache off for the 68030, 68040 and 68060 under
Copperline, and so gave speeds that were too low.

The emulated machines run Copperline's own AROS ROM. An A1200 with 8 MB fast RAM
and Kickstart 3.2 gave results within 2% of it (68020 build).

## Running them

    tools/crosstools cmake --preset amiga
    tools/crosstools cmake --build --preset amiga
    tools/bench.py

On a real Amiga, put `bench`, `bench.dat` and `lz4.library` from one of the
directories in `build/bench` together and run `bench`. It needs Kickstart 2.0
and about 700 KB of free memory. On a 68040 or 68060, run it after `SetPatch`: it
also reports whether `68040.library` or `68060.library` is loaded and whether the
data cache is in copyback mode, which the speeds depend on.
