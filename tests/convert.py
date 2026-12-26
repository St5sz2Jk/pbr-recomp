#!/usr/bin/env python3
"""Converts every file of the disc to the PC's byte order with the game's own program and lists what looks wrong.
A clash: a value was read with two sizes. Outside: a pointer or list goes past the end of the file.
Usage: tests/convert.py [part of an archive's name]"""
import collections, glob, os, struct, subprocess, sys, tempfile
from multiprocessing import Pool
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, R + '/tools')
import unfsys
RUN = '. tools/env.sh; box --setenv CHECK_FILES 1 -- "$R/work/out/pbr-recomp"'
VIDEO = (0x10, 0x11)

def convert(name, files):
    """One program for the files; when it stops at one of them, another one goes on behind it."""
    out, i = [], 0
    while i < len(files):
        with tempfile.TemporaryFile() as t:
            for f, x in files[i:]:
                t.write(struct.pack('<4I', 10 if name == 'common.fsys' else 0, f, f >> 9 & 127, len(x)) + x)
            t.seek(0)
            r = subprocess.run(['bash', '-c', RUN], cwd=R, stdin=t, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
        for l in r.stdout.splitlines():
            if l == 'done': i += 1
            elif i < len(files): out.append((files[i][0] >> 9 & 127, name, f'{files[i][0]:08x}', l))
        if i < len(files):
            if not r.stdout.count('OSPanic'): out.append((files[i][0] >> 9 & 127, name, f'{files[i][0]:08x}', f'CRASH {r.returncode}'))
            i += 1
    return out

def sounds(folder):
    """The files in the sound archive and the start of each stream, as type 7f."""
    word = lambda b, o: struct.unpack_from('>I', b, o)[0]
    with open(folder + '/sound/pbr_sound.brsar', 'rb') as f:
        def part(at, size): f.seek(at); return f.read(size)
        head = part(0, 0x40)
        blocks = [part(word(head, o), word(head, o + 4)) for o in (0x10, 0x18)]
        info, found = blocks[1][8:], {}
        groups = word(info, 0x24)
        for g in range(word(info, groups)):
            group = word(info, groups + 8 + 8 * g)
            items = word(info, group + 0x24)
            for i in range(word(info, items)):
                item = word(info, items + 8 + 8 * i)
                found[word(info, group + 0x10) + word(info, item + 4)] = word(info, item + 8)
        out = blocks + [part(at, size) for at, size in sorted(found.items())]
    for p in sorted(glob.glob(folder + '/sound/sound/*.brstm')):
        with open(p, 'rb') as f: x = f.read(0x40); out.append(x + f.read(word(x, 0x10) + word(x, 0x14) - 0x40))
    return [(i << 16 | 0x7F << 9, x) for i, x in enumerate(out) if x]

def archives(paths):
    if isinstance(paths, str): x = sounds(paths); return convert('sound', x), collections.Counter({0x7F: len(x)})
    out, count = [], collections.Counter()
    for p in paths:
        files = [(f, x) for f, _, x in unfsys.entries(p) if f >> 9 & 127 not in VIDEO]
        count.update(f >> 9 & 127 for f, _ in files)
        out += convert(os.path.basename(p), files)
    return out, count

if __name__ == '__main__':
    env = subprocess.run(['bash', '-c', '. tools/env.sh; echo "$DISC"'], cwd=R, capture_output=True, text=True).stdout.strip()
    paths = sorted(p for p in glob.glob(env + '/files/**/*.fsys', recursive=True) if ''.join(sys.argv[1:]) in p)
    if os.environ.get('SAMPLE'): paths = paths[::int(os.environ['SAMPLE'])]
    n = max(1, min(12, os.cpu_count() - 4))
    paths.sort(key=os.path.getsize, reverse=True)
    total, found = collections.Counter(), []
    with Pool(n) as pool:
        for out, count in pool.imap_unordered(archives, ([] if sys.argv[1:] and sys.argv[1] != 'sound' else [env + '/files']) + [paths[i:i + 4] for i in range(0, len(paths), 4)]): found += out; total += count
    print(sum(total.values()), 'files;', ', '.join(f'type {t:x}: {c}' for t, c in sorted(total.items())))
    for t, name, f, text in sorted(found): print(f'{t:x} {name} {f}: {text}')
    print('ok  file conversion' if not found else f'{len(found)} remarks')
    sys.exit(bool(found))
