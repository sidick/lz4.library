#!/usr/bin/env python3
"""Time lz4.library on emulated Amigas and print a Markdown table.

usage: tools/bench.py [-j JOBS] [-o DIR] [MACHINE...]

Needs both library builds and test programs (tools/amiga-make CPU=... all),
copperline and volamos. The data is the start, up to 128 KB, of each file of the
Canterbury corpus, one XPK chunk each. To time a real Amiga, copy bench,
bench.dat and an lz4.library from DIR to one directory there and run bench."""
import argparse
import concurrent.futures
import hashlib
import os
import re
import shutil
import struct
import subprocess
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CORPUS = ('https://raw.githubusercontent.com/pfalcon/canterbury-corpus/'
          'c380ef9dc1dc62691757fdfeebdc2f85710e1e46/canterbury/')
FILES = ['alice29.txt', 'asyoulik.txt', 'cp.html', 'fields.c', 'grammar.lsp', 'kennedy.xls',
         'lcet10.txt', 'plrabn12.txt', 'ptt5', 'sum', 'xargs.1']
SHA256 = '8ce16ef44d16d509a81a9db7fd70af9b61db52612c581df777f78bc883a8def0'

# name: (label, emulator arguments, builds). The volamos memory times are those
# of real cards, measured by Copperline's timing-test/accelprobe.asm.
C, V = 'copperline', 'volamos'
MACHINES = {
    'a500':     ('A500, 68000 7 MHz, 8 MB Zorro II', C,
                 '--model A500 --fast 8M', ['68000']),
    'a1200':    ('A1200, 68EC020 14 MHz, chip RAM only', C,
                 '--model A1200', ['68000', '68020']),
    'a1200f':   ('A1200, 68EC020 14 MHz, 8 MB fast', C,
                 '--model A1200 --fast 8M', ['68000', '68020']),
    '030':      ('A3000, 68030 25 MHz', C, '--model A3000', ['68000', '68020']),
    '030-50':   ('A3000, 68030 50 MHz', C, '--model A3000 --cpu-clock 50', ['68000', '68020']),
    '040':      ('A4000, 68040 25 MHz', C, '--model A4000', ['68000', '68020']),
    '060':      ('A4000, 68060 50 MHz', C, '--model A4000 --cpu 68060 --cpu-clock 50',
                 ['68000', '68020']),
    '040-v':    ('68040 25 MHz, A3640 memory times', V,
                 '--cpu 68040 --clock-mhz 25 --cache --mem-wait a3640', ['68000', '68020']),
    '060-v':    ('68060 50 MHz, BFG9060 memory times', V,
                 '--cpu 68060 --clock-mhz 50 --cache --mem-wait 263ns,182ns', ['68000', '68020']),
}


def make_data(path):
    if not os.path.exists(path):
        data = b''
        for name in FILES:
            with urllib.request.urlopen(CORPUS + name, timeout=60) as r:
                part = r.read()[:131072]
            data += struct.pack('>I', len(part)) + part
        got = hashlib.sha256(data).hexdigest()
        if got != SHA256:
            raise SystemExit(f'bench.dat: SHA-256 is {got}, expected {SHA256}')
        with open(path, 'wb') as f:
            f.write(data)


def run(out, name, build):
    label, emulator, args, _ = MACHINES[name]
    d = os.path.join(out, f'{name}-{build}')
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    shutil.copy(f'{ROOT}/build/amiga-68000/bench', d)
    shutil.copy(f'{ROOT}/build/amiga-{build}/lz4.library', d)
    shutil.copy(f'{out}/bench.dat', d)
    if emulator == C:
        # AROS leaves the data cache of a 68030 and up off; SetPatch would turn it on.
        cmd = [C, '--factory', *args.split(), '--run', f'{d}/bench',
               '--run-args', '>out.txt lz4.library caches',
               '--exit-on-return', '--noaudio']
        with open(f'{d}/log.txt', 'w') as log:
            code = subprocess.run(cmd, stdout=log, stderr=log, cwd=d).returncode
    else:
        cmd = [V, *args.split(), '--libs-dir', '.', '-V', 'WORK:.', '--cwd', 'WORK:', 'bench']
        with open(f'{d}/log.txt', 'w') as log, open(f'{d}/out.txt', 'w') as f:
            code = subprocess.run(cmd, stdout=f, stderr=log, cwd=d).returncode
    text = open(f'{d}/out.txt', encoding='latin-1').read()
    if code or 'WRONG' in text:
        raise RuntimeError(f'{name}-{build}: exit {code}: {text}')
    if name[0] == '0' and 'data cache on' not in text:
        raise RuntimeError(f'{name}-{build}: the data cache is off')
    rate = int(re.search(r'eclock (\d+)', text)[1])
    rows = re.findall(r'^(\w+) (\d+) (\d+) (\d+) (\d+)$', text, re.M)
    result = {}
    for key, n, packed, t1, t2 in rows:
        speed = [int(n) * rate / 1024 / int(t) if int(t) else None for t in (t1, t2)]
        result[key] = (1 - int(packed) / int(n), *speed)
    print(f'{name}-{build} done', flush=True)
    return result


def main():
    p = argparse.ArgumentParser()
    p.add_argument('-j', type=int, default=4)
    p.add_argument('-o', default=f'{ROOT}/build/bench')
    p.add_argument('machines', nargs='*', default=list(MACHINES))
    a = p.parse_args()
    out = os.path.abspath(a.o)
    os.makedirs(out, exist_ok=True)
    make_data(f'{out}/bench.dat')
    with concurrent.futures.ThreadPoolExecutor(a.j) as pool:
        jobs = {(m, b): pool.submit(run, out, m, b) for m in a.machines for b in MACHINES[m][3]}
    sets = ['fast8', 'fast1', 'hc2', 'hc3', 'hc5', 'hc10']
    lines = ['Speeds in KB/s: packing at each setting, then unpacking (hc3).', '',
             '| Machine | Build | ' + ' | '.join(sets) + ' | Unpack |',
             '|---|---|' + '---:|' * (len(sets) + 1)]
    for (m, b), job in jobs.items():
        r = job.result()
        cells = [f'{r[s][1]:.0f}' if r[s][1] >= 10 else f'{r[s][1]:.1f}' for s in sets]
        lines.append(f'| {MACHINES[m][0]} ({MACHINES[m][1]}) | {b} | ' + ' | '.join(cells) +
                     f' | {r["hc3"][2]:.0f} |')
    ratio = next(iter(jobs.values())).result()
    lines.append('| Space saved | | ' + ' | '.join(f'{ratio[s][0]:.1%}' for s in sets) + ' | |')
    print('\n'.join(lines))
    with open(f'{out}/results.md', 'w') as f:
        f.write('\n'.join(lines) + '\n')


main()
