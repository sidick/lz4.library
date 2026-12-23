#!/usr/bin/env python3
"""Is there a newer LZ4 release than the one in upstream/?

usage: tools/check_lz4.py [--create] [--releases FILE]

Needs gh. Prints the title and text of an issue about the newest release, if it is
newer than ours. --create opens that issue, unless there is one with the same
title and the label "enhancement", open or closed. Only maintainers can set labels,
so nobody else can keep the issue from being opened. --releases reads a saved answer from GitHub's API.
It fails if it cannot read the releases or our own is not among them, so that a
change over there does not look like "nothing new"."""
import argparse
import json
import os
import re
import subprocess
import sys

UPSTREAM = 'lz4/lz4'
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

BODY = '''LZ4 {new} has been released. We have {ours}.

[Release notes]({url})

To update:

- Replace the files in `upstream/`, unmodified, and the version and commit
  in `upstream/VERSION`.
- Without new functions, raise `LIB_REVISION` in `library/version.h`. With new ones,
  raise `LIB_VERSION` and set `LIB_REVISION` to 0. Change `LIB_DATE` in both cases.
- New functions that we want go at the end of `library/sfd/lz4_lib.sfd`, under a
  `==version` equal to the new `LIB_VERSION`, and in `autodocs/lz4.txt`. The order
  of the others is fixed.
- Change the LZ4 version in the readmes and docs.
- Run all the tests. If only `tests/corpus/packed.txt` differs, because packing gives
  other bytes than before, `tools/make_corpus.py --packed` makes it again. Without
  `--packed` it would replace the old packed files, which must stay readable.
'''


def gh(*args):
    return subprocess.run(('gh',) + args, check=True, stdout=subprocess.PIPE, text=True, cwd=ROOT).stdout


def dotted(version):
    return '.'.join(map(str, version))


def our_version():
    with open(f'{ROOT}/upstream/lz4.h') as f:
        text = f.read()
    return tuple(int(re.search(rf'^#define LZ4_VERSION_{part}\s+(\d+)\b', text, re.M)[1])
                 for part in ('MAJOR', 'MINOR', 'RELEASE'))


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--create', action='store_true')
    p.add_argument('--releases')
    a = p.parse_args()

    if a.releases:
        with open(a.releases) as f:
            releases = json.load(f)
    else:
        releases = json.loads(gh('api', f'repos/{UPSTREAM}/releases?per_page=100'))
    ours = our_version()
    known, found = False, {ours: None}
    for r in releases:
        m = re.fullmatch(r'v(\d+(?:\.\d+){2,3})', r['tag_name'])      # there was a v1.8.1.2
        if m and not r['draft']:
            version = tuple(map(int, m[1].split('.')))
            known = known or version == ours
            if not r['prerelease']:
                found[version] = r['html_url']
    if not known:
        sys.exit(f'check_lz4: LZ4 {dotted(ours)}, which we have, is not among the releases of {UPSTREAM}')
    new = max(found)
    if new == ours:
        print(f'LZ4 {dotted(ours)} is the newest')
        return

    title = f'Update to LZ4 {dotted(new)}'
    body = BODY.format(new=dotted(new), ours=dotted(ours), url=found[new])
    if not a.create:
        print(f'{title}\n\n{body}')
        return
    issues = json.loads(gh('issue', 'list', '--state', 'all', '--label', 'enhancement',
                           '--limit', '10000', '--json', 'title,url,state'))
    for i in issues:
        if i['title'] == title:
            print(f'there is an issue for LZ4 {dotted(new)}: {i["url"]}')
            return
    for i in issues:
        if i['state'] == 'OPEN' and re.fullmatch(r'Update to LZ4 [\d.]+', i['title']):
            body += f'\nThis replaces {i["url"]}\n'
    print(gh('issue', 'create', '--title', title, '--body', body, '--label', 'enhancement').strip())


if __name__ == '__main__':
    main()
