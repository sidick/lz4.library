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
| | 68020 | 95 | 70 | 18 | 14 | 9.1 | 4.9 | 346 |
| A3000, 68030 25 MHz | 68000 | 128 | 94 | 22 | 20 | 13 | 7.3 | 393 |
| | 68020 | 162 | 119 | 32 | 25 | 16 | 8.6 | 571 |
| A3000, 68030 50 MHz | 68000 | 146 | 108 | 28 | 23 | 14 | 8.8 | 444 |
| | 68020 | 203 | 150 | 41 | 31 | 20 | 11 | 714 |
| A4000, 68040 25 MHz | 68000 | 211 | 157 | 44 | 34 | 21 | 14 | 520 |
| | 68020 | 339 | 252 | 87 | 52 | 36 | 20 | 994 |
| A4000, 68060 50 MHz | 68000 | 241 | 181 | 66 | 41 | 26 | 16 | 560 |
| | 68020 | 495 | 370 | 126 | 70 | 48 | 25 | 1163 |
| Space saved | | 42.9% | 50.7% | 57.5% | 60.7% | 62.0% | 62.5% | |

## volamos, with the memory times of real cards

| Machine | Build | fast 8 | fast | hc2 | hc3 | hc5 | hc10 | Unpack |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| 68040 25 MHz, A3640 | 68000 | 395 | 290 | 60 | 51 | 35 | 20 | 1172 |
| | 68020 | 404 | 295 | 81 | 59 | 39 | 21 | 1407 |
| 68060 50 MHz, BFG9060 | 68000 | 1190 | 882 | 249 | 199 | 125 | 75 | 3926 |
| | 68020 | 1684 | 1271 | 414 | 278 | 181 | 88 | 4915 |

## How far to trust them

- **68000 and 68020:** Copperline's timing for these is checked against test
  vectors and a real A1200, so they should be the closest.
- **68030:** Copperline uses the 68020's tables and is close to a real 25 MHz
  board in its own tests. The 50 MHz machine is not a real configuration.
- **68040:** the two emulators are within about 45% of each other for the 68020
  build, but up to 2.3 times apart for the 68000 build.
- **68060:** they are 3 to 7 times apart. They model caches and memory very
  differently, and LZ4 is mostly memory access. Only a real 68060 can settle it.

The emulated machines run Copperline's own AROS ROM. An A1200 with 8 MB fast RAM
and Kickstart 3.2 gave results within 2% of it.

## Running them

    tools/amiga-make CPU=68000 all
    tools/amiga-make CPU=68020 all
    tools/bench.py

On a real Amiga, put `bench`, `bench.dat` and `lz4.library` from one of the
directories in `build/bench` together and run `bench`. It needs Kickstart 2.0
and about 700 KB of free memory.
