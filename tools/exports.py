"""exports.py EXPORTS.TXT < output of nm: writes the .def file with the names of the list that the program has.
A name that is no code gets DATA, so that a mod reaches the variable itself."""
import sys
wanted = {l.strip(' ";\n') for l in open(sys.argv[1])}
found = {p[2]: p[1] for p in map(str.split, sys.stdin) if len(p) == 3 and p[2] in wanted}
print('LIBRARY pbr-recomp.exe\nEXPORTS')
for name in sorted(found):
    print('    "%s"%s' % (name, '' if found[name] in 'tT' else ' DATA'))
print(len(found), 'names for mods', file=sys.stderr)
