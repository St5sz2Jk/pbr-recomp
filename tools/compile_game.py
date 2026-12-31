"""Compiles the game files of work/decomp, with the sound library and its driver, and packs them into work/out/libgame.a.
Files in tools/not-compiled.txt are expected to fail; any other failure is an error."""
import os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

root = Path(__file__).resolve().parent.parent
windows = '--windows' in sys.argv  # objects and library in work/win instead
base = root / ('work/win' if windows else 'work')
tree, obj, out = root / 'work/decomp', base / 'obj', base / 'out'
obj.mkdir(parents=True, exist_ok=True); out.mkdir(parents=True, exist_ok=True)
expected = {l.split('#')[0].strip() for l in open(root / 'tools/not-compiled.txt')} - {''}
flags = open(root / 'tools/game-flags.txt').read().split() + ['-I' + str(root / 'work/gen')]
if windows:
    flags += ['--target=x86_64-w64-mingw32', '-mno-ms-bitfields']


def build(f):
    o = obj / (f.as_posix().replace('/', '__') + '.o')
    o.unlink(missing_ok=True)
    lang = ['clang++', '-std=gnu++98', '-fno-exceptions', '-fno-operator-names'] if f.suffix == '.cpp' else ['clang', '-std=gnu99', '-Ilibs/RVL_SDK/include/private']
    r = subprocess.run(lang + flags + ['-c', f.as_posix(), '-o', o.as_posix()], cwd=tree, capture_output=True, text=True, errors='replace')
    return f.as_posix(), o, r


libraries = ['nw4r/src/snd/*.cpp', 'nw4r/src/ut/ut_*Stream.cpp', 'nw4r/src/ut/ut_LinkList.cpp', 'RVL_SDK/src/ax/*.c', 'RVL_SDK/src/axfx/*.c']
files = sorted(p.relative_to(tree) for p in (tree / 'src').rglob('*') if p.suffix in ('.c', '.cpp'))
files += sorted(p.relative_to(tree) for l in libraries for p in (tree / 'libs').glob(l) if p.name != 'ut_CharStrmReader.cpp')
with ThreadPoolExecutor(os.cpu_count()) as pool:
    results = list(pool.map(build, files))
good = [o.as_posix() for _, o, r in results if r.returncode == 0]
bad = {f: r for f, _, r in results if r.returncode}
print(len(good), 'of', len(files), 'game files compiled')
for f in sorted(expected - set(bad)):
    print('compiles now, remove it from not-compiled.txt:', f)
for f in sorted(set(bad) - expected):
    print('NEW FAILURE', f, '\n  ', '\n   '.join(re.findall(r'.*error:.*', bad[f].stderr)[:5]))
lib = out / 'libgame.a'
lib.unlink(missing_ok=True)
# as a list in a file: Windows does not allow such long commands
names = out / 'libgame.txt'
names.write_text('\n'.join('"%s"' % o for o in good))
subprocess.run(['ar', 'rcs', lib.as_posix(), '@' + names.as_posix()], check=True)
sys.exit(bool(set(bad) - expected))
