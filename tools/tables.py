#!/usr/bin/env python3
"""tables.py MAIN.DOL OUTPUT: takes the tables that are built into the game from your own disc (sys/main.dol),
as the include files that the game code expects. European (RPBP01) and American version (RPBE01).

The code uses the numbers of the European version. The American one has the announcer in one language instead of five, so
its tables have other row numbers, sound numbers and group numbers; they are turned into the European layout here."""
import hashlib, re, struct, sys
from pathlib import Path

dol = b'' if sys.argv[1] == '--empty' else open(sys.argv[1], 'rb').read(); out = Path(sys.argv[2])
config = Path(__file__).resolve().parent.parent / 'work/decomp/config/RPBP01'


def at(address, size):
    for i in range(18):
        offset, start, length = (struct.unpack_from('>I', dol, base + 4 * i)[0] for base in (0, 0x48, 0x90))
        if length and start <= address and address + size <= start + length:
            return dol[offset + address - start:][:size]
    sys.exit('Address %x is not in the program file' % address)


def rows(address, count, layout):
    return [struct.unpack_from('>' + layout, at(address, count * struct.calcsize('>' + layout)), i * struct.calcsize('>' + layout)) for i in range(count)]


symbols = {m[1]: (int(m[2], 16), int(m[3], 16)) for m in re.finditer(r'^(\S+) = \.\w+:0x(\w+);.*?size:0x(\w+)', open(config / 'symbols.txt').read(), re.M)}
headers = dict(re.findall(r'- symbol: (\S+)\n\s+header: (\S+)\n\s+header_type: raw', open(config / 'config.yml').read()))

# rows of the sound list that only the European version has: second entries for the same sounds
EXTRA = [1908, 1911, 1917, 1918, 1921, 1922, 1925, 1926, 1930, 1943, 1944, 1949, 1950, 1953, 1955, 1956, 2045, 2046, 2049, 2050, 2057, 2060, 2061,
         2064, 2065, 2068, 2069, 2074, 2075, 2079, 2080, 2083, 2084, 2087, 2088, 2091, 2092, 2095, 2096, 2100, 2101, 2104, 2105, 2108, 2109, 2112, 2113]
# lines of the announcer that the European version has twice
TWICE = [300, 310, 320, 330, 380, 395, 400, 410, 420, 430, 440, 470, 480, 500, 510, 520, 522, 524, 526, 528, 530, 540, 550, 560, 570, 580, 590, 600, 610, 612, 614]
FIRST_LANGUAGE, ALL_ROWS = 2351, 5223
# where the American version keeps the general announcements, as rows of the sound list (the code has them as numbers)
ANNOUNCEMENTS = [1637, 1852, *range(1899, 1907), 1940, 1928, 1929, 1930, 1930, 1941, 1942, 1942, 1944, 1944, 1954, 1954, 1956, 1956, *range(1883, 1888), *range(1889, 1895),
                 1907, 1907, 1897, 1898, *range(1932, 1940), 1948, 1948, 1950, 1950, 1952, 1952, 1916, 1916, 1918, 1918, 1920, 1920, 1913, 1910, 1911, 1911, 1915,
                 1959, 1960, 1961, 1962, 1922, 1922, 1924, 1924, 1926, 1926, 1896, 1914, 1966, 1963, 1964, 1965, 1975, 1970, 1971, 1972, 1645, 1641, 1646, 1642,
                 1647, 1643, 1648, 1644, 1638, 1639, 1640, 1785, 2351]


def american():
    sound = lambda n: n if n < 540 else n + 1110 if n < 3761 else n - 3221 if n < 4871 else n + 10000 if n >= 9000 else n   # also in include/pc/disc_version.hpp
    group = lambda n: n + 1 if n > 0 else n
    source = rows(0x8043DD00, 2314, 'hhBBBB'); place = {0: 0}; sounds = []; none = (-1, -1, 0, 0, 1, 208)
    left = 1
    for row in range(ALL_ROWS):
        if row in (0, 1637): sounds.append(none); continue
        if row in EXTRA: sounds.append(sounds[-1]); continue
        if FIRST_LANGUAGE <= row < ALL_ROWS - 10: sounds.append(none); continue
        if row == ALL_ROWS - 10: left = 2304
        n, g, *rest = source[left]; place[left] = row; left += 1
        sounds.append((sound(n), group(g), *rest))
    yield 'lbl_8044EA60', b''.join(struct.pack('>hhBBBB', *r) for r in sounds)
    # lines of the announcer: key, four sounds, two settings and four chances; the European version has these five times
    lines = b''
    for i, (key, a, b, c, d, u, n, *chance, v, w) in enumerate(rows(0x804426C8, 588, 'h4h8B')):
        s = [place.get(x, 0) for x in (a, b, c, d)]
        lines += (struct.pack('>h', key) + struct.pack('>4h', *s) * 5 + bytes([u, v, w]) + bytes([n, *chance]) * 5) * (2 if i >= 512 and key in TWICE else 1)
    yield 'lbl_80458F10', lines
    names = b''.join(struct.pack('>10h', *map(sound, r[:5]), *map(group, r[5:])) for r in rows(0x80445050, 494, '10h'))
    for table in ('lbl_80463888', 'lbl_80465F50', 'lbl_80468618', 'lbl_8046ACE0', 'lbl_8046D3A8'): yield table, names
    yield 'lbl_8046FA70', b''.join(struct.pack('>10h', *[sound(a) if a else 0] * 5, *[group(b)] * 5) for a, b in rows(0x80447718, 468, '2h'))
    yield 'lbl_80471F30', b''.join(struct.pack('>5h', *[r] * 5) for r in ANNOUNCEMENTS)


data = {}
if not dol:
    pass  # zeros, only to check that everything compiles
elif hashlib.sha1(dol).hexdigest() == 'ffcd539d239722b8bb27e45c9ad4aacc818c8933':
    data = {name: at(*symbols[name]) for name in headers}
elif len(dol) == 4500256 and struct.unpack('>II', at(0x8043DCD0, 8)) == (2314, 8):
    data = {'DSPInitCode': at(0x80415DA0, 0x80), 'axDspSlave': at(0x80427740, 0x2000), 'lbl_8044E5E0': at(0x8043D880, 0x244), 'lbl_8044E9E8': at(0x8043DC88, 0x43), 'lbl_80458DC8': at(0x80442580, 0x118)}
    data.update(american())
else:
    sys.exit('%s is neither the program file of the European version (RPBP01) nor of the American one (RPBE01)' % sys.argv[1])
for name, header in headers.items():
    # the rest are pictures of messages about the disc, which the port does not show
    b = data.get(name, bytes(symbols[name][1])); f = out / header; f.parent.mkdir(parents=True, exist_ok=True)
    f.write_text(''.join(', '.join('0x%02X' % x for x in b[i:i + 16]) + ',\n' for i in range(0, len(b), 16)))
print(len(headers), 'tables')
