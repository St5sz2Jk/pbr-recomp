#!/usr/bin/env python3
"""japanese.py DISC_FILES OUTPUT: the code is that of the European version, which looks for some things in archives that the
Japanese disc does not have. This makes those archives out of your own Japanese disc, and the list of archives (GSfsys.toc)."""
import re, struct, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from unfsys import lzss
from japanese_texts import CODES, COUNT, TEXTS

disc, out = Path(sys.argv[1]), Path(sys.argv[2])
KINDS = {0x00: 0, 0x02: 2, 0x0C: 6, 0x16: 11, 0x18: 12}  # last byte but one of a file's number, and the kind of file it is


def entries(name):
    """number: [kind, unpacked size, flags, data as it is in the archive]"""
    d = (disc / (name + '.fsys')).read_bytes(); u = lambda o: struct.unpack_from('>I', d, o)[0]; r = {}
    for k in range(u(0xC)):
        e = u(u(u(0x18)) + 4 * k); r[u(e)] = [u(e + 0x20), u(e + 8), u(e + 0xC), d[u(e + 4):][:u(e + 0x14)]]
    return r


def archive(name, files, flags=0x80000000):
    align = lambda n, a: -(-n // a) * a
    names = 0x60 + align(4 * len(files), 16); first = names + align(7 * len(files), 16); start = align(first + 0x70 * len(files), 32)
    b = bytearray(start); b[:0x20] = struct.pack('>4s7I', b'FSYS', 0x251, 0, len(files), flags, 3, 0x40, start)
    struct.pack_into('>3I', b, 0x40, 0x60, names, start)
    for i, (number, (kind, size, packed, data)) in enumerate(files.items()):
        e = first + 0x70 * i; struct.pack_into('>I', b, 0x60 + 4 * i, e); b[names + 7 * i:names + 7 * i + 7] = b'(null)\0'
        struct.pack_into('>10I', b, e, number, len(b), size, packed, 0, len(data), 0, 0, kind, names + 7 * i)
        b += data; b += bytes(-len(b) % 32)
    b += bytes(28) + b'FSYS'; struct.pack_into('>I', b, 0x20, len(b)); (out / (name + '.fsys')).write_bytes(b)


def raw(number, data): return {number: [KINDS[number >> 8 & 255], len(data), 0, data]}


def renamed(source, pairs): return {new: [KINDS[new >> 8 & 255], *source[old][1:]] for new, old in pairs}


def empty_picture(w, h):
    """transparent, in the format RGB5A3 with blocks of 4x4"""
    return struct.pack('>HH4BI28xI', w, h, 16, 1, 0, 0, 0x43, 0x80).ljust(0x80, b'\0') + bytes((w + 3) // 4 * ((h + 3) // 4) * 32)


def wider(file, change):
    """a data table with longer rows"""
    data = lzss(file[3][16:], file[1]); count, size, start = struct.unpack_from('>3I', data)
    rows = b''.join(change(data[start + i * size:][:size]) for i in range(count)); size = len(rows) // count
    b = bytearray(data[:start] + rows); b += bytes(-len(b) % 16); struct.pack_into('>I', b, 4, size); struct.pack_into('>2I', b, 0x14, len(rows), len(b))
    return [file[0], len(b), 0, bytes(b)]


def unpacked(file): return lzss(file[3][16:], file[1]) if file[3][:4] == b'LZSS' else file[3]


def more_parts(file, count):
    """A layout of a screen with parts that only the later versions have, so that the others get the numbers that the code knows:
    a small picture after that of each Pokemon (49x49), and some at the end. They belong to no node, so they never show."""
    b = bytearray(unpacked(file)); u = lambda o: struct.unpack_from('>I', b, o)[0]; old = struct.unpack_from('>H', b, 8)[0]
    parts, number = [], []
    for i in range(old):
        part = b[u(0x1C) + 0x2C * i:][:0x2C]; number.append(len(parts)); parts.append(part)
        picture, box = struct.unpack_from('>h', part, 8)[0], struct.unpack_from('>I', part, 0x24)[0]
        if count - old >= 6 and picture == -1 and box and [round(v) for v in struct.unpack_from('>2f', b, box + 8)] == [49, 49]: parts.append(part[:5] + b'\0' + part[6:])
    parts += [parts[-1][:5] + b'\0' + parts[-1][6:]] * (count - len(parts)); assert len(parts) == count
    def node(o):
        n, children, _, used, child = struct.unpack_from('>2H3I', b, o + 4)
        for i in range(n): struct.pack_into('>H', b, used + 2 * i, number[struct.unpack_from('>H', b, used + 2 * i)[0]])
        for i in range(children): node(child + 0xA0 * i)
    node(u(0x10)); b += bytes(-len(b) % 32); struct.pack_into('>H', b, 8, count); struct.pack_into('>I', b, 0x1C, len(b))
    for i, part in enumerate(parts): b += struct.pack('>H', i) + part[2:]
    return [file[0], len(b), 0, bytes(b)]


def text_field(file, places):
    """The Japanese field for a name of 5 letters, with one for each of the places (x, y) instead. Each letter is a node with
    three below it: a box, the letter and the cursor, one part each."""
    b = bytearray(unpacked(file)); b += bytes(-len(b) % 4); u = lambda o: struct.unpack_from('>I', b, o)[0]
    def copy(o, size): b.extend(b[o:o + size]); return len(b) - size
    root, parts = u(0x10), u(0x1C); title = u(root + 0x10); letter = title + 0xA0
    nodes = len(b); b += bytes(0xA0 * (len(places) + 1)); b[nodes:nodes + 0xA0] = b[title:title + 0xA0]
    new = len(b); b += b[parts:parts + 2 * 0x2C] + bytes(3 * 0x2C * len(places))
    for i, place in enumerate(places):
        n = nodes + 0xA0 * (i + 1); b[n:n + 0xA0] = b[letter:letter + 0xA0]; struct.pack_into('>2f', b, n + 0x20, *place)
        children = copy(u(letter + 0x10), 3 * 0xA0); struct.pack_into('>I', b, n + 0x10, children)
        for k in range(3):
            c, part = children + 0xA0 * k, 2 + 3 * i + k; channels, used, leaf = copy(u(c + 8), 8), len(b), 0
            b += struct.pack('>2H', part, 0); leaf = copy(u(c + 0x10), 0xA0); struct.pack_into('>3I', b, c + 8, channels, used, leaf)
            old, e = parts + 0x2C * (2 + k), new + 0x2C * part; b[e:e + 0x2C] = b[old:old + 0x2C]; struct.pack_into('>H', b, e, part)
            for field, size in ((0x20, 32), (0x24, 16)):
                if u(old + field): struct.pack_into('>I', b, e + field, copy(u(old + field), size))
    struct.pack_into('>H', b, root + 6, len(places) + 1); struct.pack_into('>I', b, root + 0x10, nodes)
    struct.pack_into('>H', b, 8, 2 + 3 * len(places)); struct.pack_into('>I', b, 0x1C, new); b += bytes(-len(b) % 32)
    return [file[0], len(b), 0, bytes(b)]


def line(count, step, y): return [(round((i - (count - 1) / 2) * step), y) for i in range(count)]


def renumber(table, b, bank):
    """The codes of CODES in the texts of one file"""
    for number, codes in CODES.items():
        file, entry = struct.unpack_from('>2H', table, 4 + 4 * number)
        if file != bank: continue
        o = struct.unpack_from('>I', b, 12 + 4 * entry)[0]
        while b[o:o + 4] != b'\xff' * 4:
            if b[o:o + 2] == b'\xff\xff': o += 2; c = struct.unpack_from('>H', b, o)[0]; struct.pack_into('>H', b, o, codes.get(c, c))
            o += 2


def more_texts(table, texts):
    """The texts of japanese_texts.py behind those of the disc. table: for each number, the file of its text and the place in it."""
    table, b = bytearray(unpacked(table)), bytearray(unpacked(texts)); old, count = struct.unpack_from('>I', table, 4)[0], struct.unpack_from('>I', b, 4)[0]
    table = table[:8 + 4 * old] + bytes(4 * (COUNT - old)); struct.pack_into('>I', table, 4, COUNT); new = []
    def coded(text):
        r = b''
        for piece in re.split(r'({[0-9a-f]+}|/)', text):
            if piece[:1] == '{': r += struct.pack('>2H', 0xFFFF, int(piece[1:-1], 16))
            elif piece == '/': r += b'\xff\xff\xff\xfe'
            else: r += piece.encode('utf-16-be')
        return r
    renumber(table, b, 1)
    for number in range(old + 1, COUNT + 1):
        text = TEXTS.get(number, '{f001}')
        if isinstance(text, tuple):
            o = struct.unpack_from('>I', b, 12 + 4 * struct.unpack_from('>H', table, 4 + 4 * text[0] + 2)[0])[0]; end = o
            while b[end:end + 4] != b'\xff' * 4: end += 2
            body = b[o:end] + coded(text[1])
        else: body = coded(text[:6] + '{f101}' + text[6:])
        new.append(body + b'\xff' * 4); struct.pack_into('>2H', table, 4 + 4 * number, 1, count + len(new))
    offsets = [v + 4 * len(new) for v in struct.unpack_from(f'>{count}I', b, 16)]; at = len(b) + 4 * len(new)
    for body in new: offsets.append(at); at += len(body)
    b = b[:4] + struct.pack('>I', count + len(new)) + b[8:16] + struct.pack(f'>{len(offsets)}I', *offsets) + b[16 + 4 * count:] + b''.join(new); b += bytes(-len(b) % 32)
    return [0, len(table), 0, bytes(table)], [texts[0], len(b), 0, b]


# Drawn here: the labels of the wheel, and the circles for the players with a DS
LETTERS = {'A': '01110 10001 10001 11111 10001 10001 10001', 'L': '10000 10000 10000 10000 10000 10000 11111', 'O': '01110 10001 10001 10001 10001 10001 01110',
           'N': '10001 11001 10101 10101 10011 10001 10001', 'E': '11111 10000 10000 11110 10000 10000 11111', 'K': '10001 10010 10100 11000 10100 10010 10001',
           'P': '11110 10001 10001 11110 10000 10000 10000', 'D': '11110 10001 10001 10001 10001 10001 11110', 'S': '01111 10000 10000 01110 00001 00001 11110',
           '1': '00100 01100 00100 00100 00100 00100 01110', '2': '01110 10001 00001 00010 00100 01000 11111'}


def drawn(w, h, color):
    """color(x, y): (red, green, blue) of 0 to 31, or None for transparent"""
    b = bytearray(empty_picture(w, h))
    for i in range((w + 3) // 4 * ((h + 3) // 4) * 16):
        x, y = i // 16 % ((w + 3) // 4) * 4 + i % 4, i // 16 // ((w + 3) // 4) * 4 + i // 4 % 4; c = color(x, y) if x < w and y < h else None
        if c: struct.pack_into('>H', b, 0x80 + 2 * i, 0x8000 | c[0] << 10 | c[1] << 5 | c[2])
    return bytes(b)


def written(text, x, y, size):
    """whether the letter of a text in the middle of x = 0 covers a point"""
    column, row = (x + (6 * len(text) - 1) * size / 2) // size, y // size
    return 0 <= row < 7 and 0 <= column < 6 * len(text) - 1 and column % 6 < 5 and LETTERS[text[int(column // 6)]].split()[int(row)][int(column % 6)] == '1'


def label(text, color):
    corner = lambda x, y: min(x, 63 - x) + min(y, 17 - y) < 3
    return drawn(64, 18, lambda x, y: None if corner(x, y) else (31, 31, 31) if written(text, x - 32, y - 2, 2) else color)


def circle(top, player, color, ring):
    def at(x, y):
        r = (x - 39.5) ** 2 + (y - 39.5) ** 2
        return None if r > 1560 else ring if r > 1250 else (31, 31, 31) if written(top, x - 40, y - 18, 4) or written(player, x - 40, y - 54, 2) else color
    return drawn(80, 80, at)


out.mkdir(parents=True, exist_ok=True)
common, menu, strap = entries('common'), entries('menu_root2'), entries('title')
# Two tables have a column for each of five languages
common[0x0BB70200] = wider(common[0x0BB70200], lambda r: r[:0x6A] + b'\0\xff' * 5 + r[0x6A:])
common[0x21150200] = wider(common[0x21150200], lambda r: r[:8] + r[8:0x28] * 5 + r[0x28:])
# The data of a Pokemon have the number of its name in Japanese behind that in the language of the game
common[0x00810200] = wider(common[0x00810200], lambda r: r[:0x1A] + r[0x18:0x1A] + r[0x1A:-2])
kind = common[0x008B0000][0]; common[0x008B0000], common[0x008C1800] = more_texts(common[0x008B0000], common[0x008C1800]); common[0x008B0000][0] = kind
PARTS = {0x0B9B1A00: 17, 0x0BCA1A00: 63, 0x16791A00: 52, 0x1BF91A00: 61, 0x1BFA1A00: 61, 0x1CF51A00: 135, 0x21471A00: 39, 0x275F1A00: 78, 0x27981A00: 61, 0x27991A00: 61}
for name in ('menu_name', 'menu_colosseum2', 'menu_root', 'menu_ds', 'menu_wifi', 'menu_comvs'):
    files = entries(name)
    if name == 'menu_name':  # fields for longer texts, which the Japanese version does not have
        for number, places in ((0x27D31A00, line(7, 30, 143)), (0x27D11A00, line(24, 24, 143)), (0x27D01A00, line(12, 30, 146) + line(12, 30, 115)),
                               (0x27D21A00, line(24, 24, 161) + line(24, 24, 130))): files[number] = text_field(files[0x00E31A00], places)
    if files.keys() & PARTS.keys(): archive(name, {n: more_parts(f, PARTS[n]) if n in PARTS else f for n, f in files.items()}, 0x80000001)
tournament = {n: more_parts(f, PARTS[n]) if n in PARTS else f for n, f in {**entries('menu_comvs'), **entries('menu_colosseum2')}.items()}
new = {
    0x5DC: ('mes_common', renamed(common, [(0x27C00000, 0x891600), (0x27C10000, 0x8C1800)])),
    0x4BA: ('mng_commone', renamed(common, [(0x2A9E0C00 + (i << 16), 0x219E0C00 + (i << 16)) for i in range(24)])),
    0x4C4: ('menu_root2e', renamed(menu, [(0x2A490C00 + (i << 16), 0x214A0C00 + (i << 16)) for i in range(17)])),
    0x4B0: ('strape', renamed(strap, [(n, 0x20740C00) for n in (0x2B230C00, 0x2B170C00, 0x2B180C00)])),
    0x40A: ('menu_colo1', {n: tournament[n] for n in (0x1CF41A00, 0x19941A00, 0x12CB1A00, 0x12CC1A00, 0x163B1A00, 0x163C1A00, 0x163D1A00, 0xBC81A00, 0x1CD81A00, 0x23541A00)}),
}
COLO2 = [int(x, 16) for x in '21331A00 1AB51A00 1BD21A00 16791A00 BCA1A00 122C1A00 276E1A00 27831A00 27BC1A00 1CF51A00 1C0D1A00 1BF91A00 1BFA1A00 274D1A00 BCC1A00 23531A00'.split()]
new[0x40B] = ('menu_colo2', {n: tournament[n] for n in COLO2})
WHEEL = ((20, 12, 29), (27, 9, 24), (0, 20, 17), (12, 25, 0), (13, 14, 26), (8, 22, 28), (23, 21, 0), (27, 29, 3), (29, 13, 11), (31, 21, 24))
new[0x4CE] = ('menu_roulette_e', {k: v for i in range(10) for k, v in raw(0x2B240C00 + (i << 16), label(('ALL', 'ONE')[i % 2], WHEEL[i])).items()})
fight, blue, red = entries('menu_fight'), ((3, 8, 14), (10, 18, 25)), ((12, 4, 5), (22, 8, 10))
new[0x4D8] = ('menu_g_fight_e', renamed(fight, [(0x2B560C00, 0x20FF0C00), (0x2B570C00, 0x21020C00), (0x2B580C00, 0x004F0C00)]))
for i, c in ((0x66, ('DS', 'P1', *blue)), (0x67, ('OK', 'P1', *blue)), (0x68, ('DS', 'P2', *red)), (0x69, ('OK', 'P2', *red)), (0x6A, ('', 'P2', *red))): new[0x4D8][1].update(raw(0x2B000C00 + (i << 16), circle(*c)))
archive('common', {n: f for n, f in common.items() if n not in (0x891600, 0x8C1800)}, 0x80000001)
for name in ('menu_bpass2', 'menu_fight_s'):  # the texts of the battles
    files = entries(name); b = bytearray(unpacked(files[0x24C1800])); renumber(unpacked(common[0x008B0000]), b, 2)
    files[0x24C1800] = [files[0x24C1800][0], len(b), 0, bytes(b)]; archive(name, files, struct.unpack_from('>I', (disc / (name + '.fsys')).read_bytes(), 0x10)[0])
# The texts of these are in the archives of the menus and battles already, which bring them along
for number, name in ((0x5F0, 'mes_fight_e'), (0x5FA, 'mes_name_e'), (0x4E2, 'mes_bpass_e'), (0x5E6, 'menu_btutorial')):
    new[number] = (name, raw(0x7F000C00 + (number << 16 & 0xFF0000), empty_picture(4, 4)))  # the game waits forever for an archive without files
toc = (disc / 'GSfsys.toc').read_bytes(); version, count, _, table, names = struct.unpack_from('>5I', toc, 4)
rows = [struct.unpack_from('>2I', toc, table + 16 * i) for i in range(count)]
b = bytearray(toc[:table].rstrip(b'\0') + b'\0')
for number, (name, files) in new.items():
    rows.append((number, len(b))); b += name.encode() + b'\0'; archive(name, files)
b += bytes(-len(b) % 32); struct.pack_into('>4I', b, 8, len(rows), 0, len(b), names)
for r in rows: b += struct.pack('>4I', *r, 0, 0)
b += bytes(-len(b) % 32 + 32); (out / 'GSfsys.toc').write_bytes(b)
