#!/usr/bin/env python3
"""Make lz4.doc, a standard Amiga autodoc, from the SFD and autodocs/lz4.txt.

usage: make_autodoc.py SFD TEXT OUTPUT

Prototypes, registers and versions come from the SFD. The text file holds the
rest. An entry starts with "== NAME RESULT" ("-" when there is no result) and a
summary line; "== --name--" starts a general section, which is copied as it is,
as are examples. Other text is wrapped to fit. It is an error if a
function or an argument is not documented, or if a function is mentioned that
the library does not have."""
import re
import sys
import textwrap

SECTIONS = {'FUNCTION', 'INPUTS', 'RESULT', 'EXAMPLE', 'NOTES', 'BUGS', 'SEE ALSO'}
WIDTH = 78
LIB = 'lz4.library'


def read_sfd(path):
    funcs, version = {}, 1
    for line in open(path):
        line = line.strip()
        if line.startswith('==version'):
            version = int(line.split()[1])
        if not line or line[0] in '=*':
            continue
        ret, name, args, regs = re.match(r'(.*?)(\w+)\((.*)\)\((.*)\)$', line).groups()
        args = [] if args == 'void' else args.split(', ')
        split = [re.match(r'(.*?)(\w+)$', a).groups() for a in args]
        funcs[name] = dict(ret=ret.strip(), names=[n for _, n in split],
                           types=[t.strip() for t, _ in split],
                           regs=regs.upper().split(',') if regs else [], version=version)
    return funcs


def read_text(path):
    entries, cur = [], None
    for line in open(path):
        line = line.rstrip()
        if line.startswith('== '):
            cur = [line[3:].split(), []]
            entries.append(cur)
        elif cur:
            cur[1].append(line)
    return entries


def fill(text, first='', rest=''):
    return textwrap.wrap(text, WIDTH - 8, initial_indent=first, subsequent_indent=rest,
                         break_on_hyphens=False, break_long_words=False)


def reflow(section, lines):
    """Wrap paragraphs. In INPUTS and RESULT, "name - text" starts an item, and
    may have items inside it, indented by 4."""
    items, listing = [], section in ('INPUTS', 'RESULT')
    for line in lines:
        text = line.strip()
        depth = len(line) - len(line.lstrip())
        inner = depth == 4 and re.match(r'-\d  |[\w ]{1,16} - ', text)
        if not text:
            items.append(None)
        elif (not items or items[-1] is None or (listing and (depth == 0 or inner))
              or depth < items[-1][2]):
            items.append([text, depth, depth + (4 if listing and (depth == 0 or inner) else 0)])
        else:
            items[-1][0] += ' ' + text
    out = []
    for item in items:
        out += fill(item[0], ' ' * item[1], ' ' * item[2]) if item else ['']
    return out


def wrap(first, items, last, indent):
    """Join items with commas; continuation lines start at the indent."""
    lines, cur = [], first
    for i, item in enumerate(items):
        piece = item + (',' if i < len(items) - 1 else last)
        if len(cur) + len(piece) + 1 > WIDTH and cur.strip():
            lines.append(cur.rstrip())
            cur = ' ' * indent
        cur += piece + ' '
    lines.append(cur.rstrip())
    return lines


def synopsis(name, result, f):
    call = '\t'.expandtabs(8) + (result + ' = ' if result != '-' else '') + name + '('
    indent = min(len(call), 28)
    out = []
    lines = wrap(call, f['names'], ')', indent) if f['names'] else [call + ')']
    todo = list(zip(f['names'], f['regs']))
    for i, line in enumerate(lines):
        regs = [' '] * (WIDTH + 8)
        if i == 0 and result != '-':
            regs[8:10] = 'D0'
        pos = len(call) if i == 0 else 0
        while todo and (m := re.compile(r'\b%s\b' % todo[0][0]).search(line, pos)):
            regs[m.start():m.start() + 2] = todo[0][1]
            pos = m.end()
            todo.pop(0)
        out += [line, ''.join(regs).rstrip()]
    assert not todo, name
    ret = f['ret'] if f['ret'].endswith('*') else f['ret'] + ' '
    proto = '        ' + ret + name + '('
    types = [re.sub(r' \*', ' *', t) for t in f['types']] or ['void']
    return out + [''] + wrap(proto, types, ');', 12)


def main(sfd, text, output):
    funcs, entries, errors = read_sfd(sfd), read_text(text), []
    seen, pages = set(), {}
    for head, body in entries:
        name = head[0]
        while body and not body[-1]:
            body.pop()
        if name in seen:
            errors.append(f'{name}: documented twice')
        seen.add(name)
        for used in re.findall(r'\b(LZ4F?_\w+)\(\)', '\n'.join(body)):
            if used not in funcs:
                errors.append(f'{name}: mentions {used}(), which is not in the library')
        page = []
        if name.startswith('--'):
            page = ['    ' + b if b else '' for b in body]
        elif name not in funcs or len(head) != 2:
            errors.append(f'{name}: not in the SFD, or no result name')
            continue
        else:
            f = funcs[name]
            if (head[1] == '-') != (f['ret'] == 'void'):
                errors.append(f'{name}: result name does not match the SFD')
            page = ['    NAME'] + ['        ' + x for x in
                    fill(f'{name} -- {body[0]} (V{f["version"]})', '', '    ')]
            page += ['', '    SYNOPSIS'] + synopsis(name, head[1], f)
            found = {}
            for line in body[1:]:
                if line in SECTIONS:
                    section = found[line] = []
                else:
                    section.append(line)
            for title, lines in found.items():
                while lines and not lines[-1]:
                    lines.pop()
                if title != 'EXAMPLE':
                    lines = reflow(title, lines)
                page += ['', '    ' + title] + ['        ' + x if x else '' for x in lines]
            inputs = '\n'.join(found.get('INPUTS', []))
            for arg in f['names']:
                if not re.search(r'^(\w+, )*%s\b' % arg, inputs, re.M):
                    errors.append(f'{name}: argument {arg} is not documented')
            for need in ['FUNCTION'] + (['RESULT'] if f['ret'] != 'void' else []):
                if need not in found:
                    errors.append(f'{name}: no {need}')
        for line in page:
            if len(line) > WIDTH + 1 or not line.isascii():
                errors.append(f'{name}: too long or not ASCII: {line.strip()}')
        pages[name] = page
    errors += [f'{n}: not documented' for n in funcs if n not in seen]
    if errors:
        sys.exit('\n'.join(errors))

    order = sorted(pages, key=lambda n: (not n.startswith('--'), n if n[0] != '-' else ''))
    with open(output, 'w', newline='\n') as out:
        out.write('TABLE OF CONTENTS\n\n')
        out.writelines(f'{LIB}/{n}\n' for n in order)
        for n in order:
            title = f'{LIB}/{n}'
            gap = max(3, WIDTH - 2 * len(title))
            out.write(f'\f{title}{" " * gap}{title}\n\n' + '\n'.join(pages[n]) + '\n\n')
    print(f'{output}: {len(funcs)} functions')


main(*sys.argv[1:])
