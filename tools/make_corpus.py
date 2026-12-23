#!/usr/bin/env python3
"""Make the files in tests/corpus and tests/foreign. They are committed and must
not change without a reason: this records where they came from.

usage: tools/make_corpus.py [--packed]

--packed makes only corpus/packed.txt again, for a new LZ4 that packs to other
bytes. The other files stay: they check that it still reads the old data.

Needs the lz4 command (1.11.1 was used), volamos, and the 68000 build with its
tests (tools/amiga-make all; third_party/xpk). On macOS it also makes the
foreign blocks with Apple's own LZ4 encoder."""
import os
import shutil
import struct
import subprocess
import sys
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TESTS = f'{ROOT}/tests'
AMIGA = f'{ROOT}/build/amiga-68000'
APPLE = '/usr/bin/compression_tool'
WORDS = ('amiga copper blitter exec library chip ram guru workbench intuition the a of and to is '
         'screen window gadget signal task message port device interrupt disk sector track boot '
         'kickstart paula denise agnus sprite bitplane palette audio sample').split()

lines = []


def put(name, data):
    with open(f'{TESTS}/{name}', 'wb') as f:
        f.write(data)


def get(name):
    with open(f'{TESTS}/{name}', 'rb') as f:
        return f.read()


class Random:
    """A fixed generator: Python's own may change."""
    def __init__(self, seed):
        self.x = seed

    def __call__(self, n):
        self.x = (self.x * 1103515245 + 12345) & 0x7FFFFFFF
        return (self.x >> 8) % n


def text(n, r):
    out = ''
    while len(out) < n:
        # The square makes some words much more common than others.
        out += WORDS[r(len(WORDS)) * r(len(WORDS)) // len(WORDS)]
        out += '.\n' if r(12) == 0 else ', ' if r(9) == 0 else ' '
    return out[:n].encode()


def noise(n, r):
    return bytes(r(256) for _ in range(n))


def records(n, r):
    """Like a table of structures: big-endian longs, with small steps."""
    out, address, count = b'', 0x07E00000, 0
    while len(out) < n:
        address += 4 * r(64)
        count += 1
        out += struct.pack('>IHHI', address, count & 0xFFFF, r(5), 0)
    return out[:n]


def length(n):
    return b'' if n < 15 else b'\xff' * ((n - 15) // 255) + bytes([(n - 15) % 255])


def seq(lit, offset=None, match=0):
    """One LZ4 sequence, written from the format description."""
    token = min(len(lit), 15) << 4 | (min(match - 4, 15) if offset is not None else 0)
    out = bytes([token]) + length(len(lit)) + lit
    return out if offset is None else out + struct.pack('<H', offset) + length(match - 4)


def expand(parts):
    out = bytearray()
    for lit, *m in parts:
        out += lit
        if m:
            for _ in range(m[1]):
                out.append(out[-m[0]])
    return bytes(out)


def xxh32(data):
    """For frame headers, which are shorter than 16 bytes."""
    p1, p2, p3, p4, p5 = 2654435761, 2246822519, 3266489917, 668265263, 374761393
    m = 0xFFFFFFFF
    def rot(x, n): return (x << n | x >> (32 - n)) & m
    h = p5 + len(data) & m
    while len(data) >= 4:
        h = rot(h + struct.unpack('<I', data[:4])[0] * p3 & m, 17) * p4 & m
        data = data[4:]
    for b in data:
        h = rot(h + b * p5 & m, 11) * p1 & m
    h = (h ^ h >> 15) * p2 & m
    h = (h ^ h >> 13) * p3 & m
    return h ^ h >> 16


def flip(data, at, bits=0x40):
    data = bytearray(data)
    data[at] ^= bits
    return bytes(data)


def lz4(name, *args):
    return subprocess.run(['lz4', '-q', '-c', '-z', *args, f'{TESTS}/{name}'], check=True,
                          stdin=subprocess.DEVNULL, stdout=subprocess.PIPE).stdout


def amiga(*args):
    done = subprocess.run(['volamos', '--cpu', '68000', '--libs-dir', '.', '-V', 'WORK:.',
                           '-V', f'TESTS:{TESTS}', '--cwd', 'WORK:', 'test_corpus', 'TESTS:', *args],
                          cwd=AMIGA, stdout=subprocess.PIPE)
    if done.returncode:
        raise SystemExit(f'test_corpus {args}: {done.returncode}: {done.stdout}')
    return done.stdout


def packed():
    # A library left from before the update would give the old results.
    subprocess.run([f'{ROOT}/tools/amiga-make', 'CPU=68000', 'all'], check=True)
    shutil.copy(f'{ROOT}/third_party/xpk/xpkmaster.library', AMIGA)
    put('corpus/packed.txt', b'# What the 68000 build packs: file, setting, size, CRC-32.\n' + amiga('golden'))


def plains():
    r = Random(1)
    mixed = (text(30000, r) + noise(9000, r) + bytes(20000) + records(20000, r) +
             text(30000, r))                      # over 64 KB, so matches reach their limit
    for name, data in [('empty', b''), ('one', b'A'), ('short', b'amiga amiga amiga amiga!'),
                       ('zeros', bytes(70000)), ('noise', noise(3000, r)), ('text', text(40000, r)),
                       ('mixed', mixed)]:
        put(f'corpus/{name}.bin', data)
        lines.append(f'plain corpus/{name}.bin {len(data)} {zlib.crc32(data):08x}')


def block(name, data, plain):
    put(f'corpus/{name}.blk', data)
    lines.append(f'block corpus/{name}.blk corpus/{plain}.bin')


def blocks():
    # The single block of a frame from the lz4 command: 7 bytes of header first.
    for plain in ('short', 'zeros', 'text', 'mixed'):
        for level in ('1', '12'):
            f = lz4(f'corpus/{plain}.bin', f'-{level}', '-B7', '--no-frame-crc')
            size = struct.unpack('<I', f[7:11])[0]
            if size >> 31:                        # stored
                continue
            assert f[11 + size:] == bytes(4)
            block(f'{plain}-{level}', f[11:11 + size], plain)
    block('empty', b'\0', 'empty')
    block('one', seq(b'A'), 'one')
    block('noise-stored', seq(get('corpus/noise.bin')), 'noise')
    tail = b'12345'
    r = Random(2)
    by_hand = {
        # Every offset from 1 to 20, where copies overlap in different ways.
        'overlap': [(noise(20, r), 1, 4)] + [(b'', o, 4 + o * 3) for o in range(1, 21)] + [(tail,)],
        # Lengths on both sides of each extra length byte.
        'lengths': [(noise(n, r), 1, m) for n, m in
                    zip((14, 15, 16, 269, 270, 271, 524, 525), (18, 19, 20, 273, 274, 275, 528, 529))]
                   + [(tail,)],
        # The largest offset, 65535, and one byte less.
        'far': [(noise(8, r), 1, 65527), (b'', 65535, 8), (b'', 65534, 40), (tail,)],
    }
    for name, parts in by_hand.items():
        data = expand(parts)
        put(f'corpus/{name}.bin', data)
        lines.append(f'plain corpus/{name}.bin {len(data)} {zlib.crc32(data):08x}')
        block(name, b''.join(seq(*p) for p in parts), name)


def bad(kind, name, data, room, error=''):
    ext = {'badblock': 'blk', 'badframe': 'lz4', 'badxpk': 'xpk'}[kind]
    put(f'corpus/bad-{name}.{ext}', data)
    lines.append(f'{kind} corpus/bad-{name}.{ext} {room} {error}'.rstrip())


def bad_blocks():
    tail = b'12345'
    start = seq(b'amiga', 5, 20)
    good = start + seq(tail)
    bad('badblock', 'nothing', b'', 100)
    bad('badblock', 'offset-before-start', seq(b'amiga', 6, 20) + seq(tail), 100)
    bad('badblock', 'offset-65535', seq(b'amiga', 65535, 20) + seq(tail), 100)
    bad('badblock', 'literals-missing', b'\x50ami', 100)
    bad('badblock', 'literal-length-endless', b'\xf0' + b'\xff' * 300, 1000)
    bad('badblock', 'literal-length-huge', b'\xf0' + b'\xff' * 300 + b'\0' + bytes(50), 100000)
    bad('badblock', 'match-length-endless', b'\x5famiga\x05\0' + b'\xff' * 300, 1000)
    bad('badblock', 'match-length-huge', b'\x5famiga\x05\0' + b'\xff' * 300 + b'\0' + seq(tail), 1000)
    bad('badblock', 'offset-half', b'\x50amiga\x05', 100)
    bad('badblock', 'ends-with-match', start, 25)
    bad('badblock', 'more-after-end', good + b'\0', 30)
    bad('badblock', 'output-full', good, 29)


def frames():
    def frame(name, data, plain):
        put(f'corpus/{name}.lz4', data)
        lines.append(f'frame corpus/{name}.lz4 corpus/{plain}.bin')
        return data
    frame('empty', lz4('corpus/empty.bin'), 'empty')
    frame('one', lz4('corpus/one.bin'), 'one')
    frame('noise', lz4('corpus/noise.bin'), 'noise')
    frame('mixed-b4', lz4('corpus/mixed.bin', '-1', '-B4', '-BX', '--content-size'), 'mixed')
    frame('mixed-linked', lz4('corpus/mixed.bin', '-9', '-B4', '-BD'), 'mixed')
    frame('mixed-b1000', lz4('corpus/mixed.bin', '-12', '-B1000', '-BD', '-BX'), 'mixed')
    frame('text-nocrc', lz4('corpus/text.bin', '-9', '--no-frame-crc'), 'text')
    f = lz4('corpus/text.bin', '-9', '-B4', '-BX', '--content-size')
    skip = struct.pack('<II', 0x184D2A53, 11) + b'hello amiga'
    frame('text-skippable', skip + f, 'text')
    half = len(get('corpus/text.bin'))

    size = struct.unpack('<I', f[15:19])[0]       # 4 magic, FLG, BD, 8 size, check
    def header(flg=f[4], bd=f[5], content=f[6:14]):
        h = bytes([flg, bd]) + content
        return f[:4] + h + bytes([xxh32(h) >> 8 & 255])
    assert header() == f[:15]                     # so the checksum above is right
    room = 2 * half
    bad('badframe', 'magic', flip(f, 0), room)
    bad('badframe', 'header-check', flip(f, 14), room)
    bad('badframe', 'version', header(flg=f[4] ^ 0xC0) + f[15:], room)
    bad('badframe', 'reserved-bit', header(flg=f[4] | 2) + f[15:], room)
    bad('badframe', 'block-size-code', header(bd=0x30) + f[15:], room)
    bad('badframe', 'content-size', header(content=struct.pack('<Q', half + 1)) + f[15:], room)
    bad('badframe', 'block-too-big', f[:15] + struct.pack('<I', 0x7FFFFFFF) + f[19:], room)
    bad('badframe', 'block-check', flip(f, 19 + size), room)
    bad('badframe', 'block-data', flip(f, 19 + size // 2), room)
    bad('badframe', 'content-check', flip(f, len(f) - 1), room)
    bad('badframe', 'cut-header', f[:10], room)
    bad('badframe', 'cut-block', f[:19 + size // 2], room)
    bad('badframe', 'cut-end', f[:-5], room)
    bad('badframe', 'legacy', lz4('corpus/text.bin', '-l'), room)   # liblz4 does not read these


def xor16(data):
    data += bytes(len(data) & 1)
    x = 0
    for i in range(0, len(data), 2):
        x ^= data[i] << 8 | data[i + 1]
    return x


def xpk():
    def pack(name, plain, mode, chunk):
        amiga('xpk', str(mode), str(chunk), f'corpus/{plain}.bin', f'corpus/{name}.xpk')
        lines.append(f'xpk corpus/{name}.xpk corpus/{plain}.bin')
        return get(f'corpus/{name}.xpk')
    pack('mixed', 'mixed', 60, 0)
    pack('mixed-chunks', 'mixed', 100, 4096)      # the noise makes stored chunks
    pack('noise', 'noise', 60, 0)
    f = pack('text', 'text', 30, 0)
    # 36 bytes of file header, then type, check, data check, packed and unpacked size.
    long = f[32] & 1
    data = 36 + (12 if long else 8)
    size = struct.unpack('>I', f[40:44])[0] if long else struct.unpack('>H', f[40:42])[0]
    assert f[36] == 1 and xor16(f[data:data + (size + 3 & ~3)]) == struct.unpack('>H', f[38:40])[0]

    def damaged(at, new):
        """Damage the LZ4 data and correct both checksums, so that only the
        packer can notice."""
        b = bytearray(f)
        b[at:at + len(new)] = new
        b[38:40] = struct.pack('>H', xor16(bytes(b[data:data + (size + 3 & ~3)])))
        b[37] = 0
        for x in b[36:37] + b[38:data]:
            b[37] ^= x
        return bytes(b)
    assert damaged(data, f[data:data + 1]) == f
    CHECKSUM, CORRUPT = 5, 14
    room = 40000
    bad('badxpk', 'file-header', flip(f, 12), room, CHECKSUM)
    bad('badxpk', 'chunk-header', flip(f, 41), room, CHECKSUM)
    bad('badxpk', 'data', flip(f, data + size // 2), room, CHECKSUM)
    bad('badxpk', 'literal-length', damaged(data, b'\xff' * 200), room, CORRUPT)
    first, at = f[data] >> 4, data + 1            # literals before the first match
    more = first == 15
    while more:
        first, more, at = first + f[at], f[at] == 255, at + 1
    bad('badxpk', 'offset', damaged(at + first, b'\xff\xff'), room, CORRUPT)


def foreign():
    if not os.path.exists(APPLE):
        print('no Apple encoder here: tests/foreign is unchanged')
        return
    out = ['# Made by tools/make_corpus.py. README.md says where each file is from.']
    for plain in ('text', 'mixed', 'zeros'):
        subprocess.run([APPLE, '-encode', '-a', 'lz4_raw', '-i', f'{TESTS}/corpus/{plain}.bin',
                        '-o', f'{TESTS}/foreign/apple-{plain}.blk'], check=True)
        out.append(f'block foreign/apple-{plain}.blk corpus/{plain}.bin')
    put('foreign/manifest.txt', ('\n'.join(out) + '\n').encode())


def main():
    shutil.copy(f'{ROOT}/third_party/xpk/xpkmaster.library', AMIGA)
    for name in os.listdir(f'{TESTS}/corpus'):
        if name.endswith(('.bin', '.blk', '.lz4', '.xpk')):
            os.remove(f'{TESTS}/corpus/{name}')
    plains()
    blocks()
    bad_blocks()
    frames()
    xpk()
    foreign()
    put('corpus/packed.txt', b'')
    put('corpus/manifest.txt', ('# Made by tools/make_corpus.py. README.md describes the lines.\n' +
                                '\n'.join(lines) + '\n<corpus/packed.txt\n<foreign/manifest.txt\n').encode())
    packed()


if sys.argv[1:] == ['--packed']:
    packed()
elif sys.argv[1:]:
    raise SystemExit('usage: tools/make_corpus.py [--packed]')
else:
    main()
