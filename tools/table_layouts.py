"""Writes work/gen/table_layouts.inc: how the rows of each data table are laid out, taken from the decomp's structures.

Each layout is a list of numbers: 1,n = n bytes stay; 2,n = n 16-bit values; 4,n = n 32-bit values; 3,k,w1..wk = a run of k
bit-fields with these widths (the Wii's compiler starts with the highest bit, the PC's with the lowest)."""
import re, sys, glob
D = sys.argv[1]
read = lambda p: open(p, encoding='utf8').read()
SIZES = dict(u8=1, s8=1, u16=2, s16=2, u32=4, s32=4, f32=4)
src = read(D + '/include/.unsorted/8038F424.hpp') + read(D + '/include/.unsorted/8000AAC4.hpp') + ''.join(read(p) for p in glob.glob(D + '/include/types/*Deck.hpp') + [D + '/include/.unsorted/800559D4.hpp', D + '/include/.unsorted/8016A25C.hpp'])
def layout(name):
    """The numbers, the size and the alignment"""
    m = re.search(r'struct %s \{\n(.*?)\n\};' % name, src, re.S)
    if not m: sys.exit(f'table_layouts: no structure {name}')
    body = re.sub(r'\n    [^\n]*\([^\n]*\{\n.*?\n    \}', '', m[1], flags=re.S) # no methods
    body = re.sub(r'    union \{\n    (    [^\n]*)\n.*?\n    \};', r'\1', body, flags=re.S) # the first view of a union stands for all
    ops, bits, at, most = [], [], 0, 1
    def flush():
        nonlocal bits, at
        if bits:
            ops.extend([3, len(bits)] + bits); at += (sum(bits) + 7) // 8; bits = []
    def pad(size):
        nonlocal at
        if -at % size: ops.extend([1, -at % size]); at += -at % size
    for line in body.split('\n'):
        line = line.split('//')[0].strip()
        if not line or '(' in line: continue
        f = re.fullmatch(r'/\* 0x(\w+) \*/ (\w+) \w+((?:\[\w+\])*)(?: : (\d+))?;', line)
        if not f: sys.exit(f'table_layouts: {name}: cannot read "{line}"')
        if f[4]: bits.append(int(f[4])); most = max(most, SIZES[f[2]]); continue
        flush(); n = 1
        for d in re.findall(r'\[(\w+)\]', f[3]): n *= int(d, 0)
        inner, size, align = ([], SIZES[f[2]], SIZES[f[2]]) if f[2] in SIZES else layout(f[2])
        pad(align); most = max(most, align)
        if at != int(f[1], 16): sys.exit(f'table_layouts: {name}: offset {at:x} instead of {f[1]}')
        ops += inner * n if inner else [size, n]
        at += size * n
    flush(); pad(most)
    return ops, at, most
rows = {} # class::function that opens a table -> row structure
for p in glob.glob(D + '/src/.unsorted/80*.cpp'):
    for m in re.finditer(r's32 (\w+)::(\w+)\(DataTableHeader \*data\) \{.*?rowSize != sizeof\((\w+)\)', read(p), re.S): rows[m[2]] = rows[m[1]] = m[3]
out, seen = ['// Written by tools/table_layouts.py'], set()
def emit(row):
    if row not in seen: seen.add(row); out.append(f'static const u8 layout_{row}[] = {{{", ".join(map(str, layout(row)[0]))}, 0}};\ntypedef char size_{row}[sizeof({row}) == {layout(row)[1]} ? 1 : -1];')
files = re.findall(r'case (0x\w+): lbl_8063CE34\.\w+\.(\w+)\(\(DataTableHeader', read(D + '/src/.unsorted/80007AC4.cpp').replace('\n            ', ' '))
inside = re.findall(r'new (\w+)\(&(lbl_\w+)\)', read(D + '/src/.unsorted/8000ADC0.cpp') + read(D + '/src/.unsorted/80024924.cpp'))
floor = re.search(r'// Row of the table lbl_8044E5B0\..*?struct (\w+)', read(D + '/include/.unsorted/8000AAC4.hpp'), re.S)[1]
inside = [(rows[c], l) for c, l in inside] + [(floor, 'lbl_8044E5B0')]
for r in [rows[f] for _, f in files] + [r for r, _ in inside]: emit(r)
DECKS = ['PokemonDeckEntry', 'TrainerDeckEntry', 'Unk8048CD90']
for r in DECKS: emit(r)
out += [f'extern DataTableHeader {l};' for _, l in inside]
out += ['static const struct { u32 fileId; u32 rowSize; const u8 *layout; } sFileTables[] = {'] + [f'    {{{i}, sizeof({rows[f]}), layout_{rows[f]}}},' for i, f in files] + ['};']
out += ['static const struct { DataTableHeader *table; u32 rowSize; const u8 *layout; } sBuiltInTables[] = {'] + [f'    {{&{l}, sizeof({r}), layout_{r}}},' for r, l in inside] + ['};']
open(sys.argv[2], 'w').write('\n'.join(out) + '\n')
print(f'{len(files)} file tables, {len(inside)} built-in tables')
