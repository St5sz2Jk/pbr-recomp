# syntax check of every game file for 64-bit Linux and 64-bit Windows; run from work/decomp
import subprocess,re,os,sys,collections
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
R=Path(sys.argv[1]); os.chdir(R/'work/decomp')
fl=[x for x in open(R/'tools/game-flags.txt').read().split() if x not in('-m32','-w')]+['-I'+str(R/'work/gen'),'-fsyntax-only']
fs=sorted(str(p) for p in Path('src').rglob('*') if p.suffix in('.c','.cpp'))
T={'linux64 strict':['--target=x86_64-linux-gnu'],'linux64 ms-ext':['--target=x86_64-linux-gnu','-fms-extensions'],'windows64 ms-ext':['--target=x86_64-w64-mingw32','-fms-extensions']}
def go(a):
    t,f=a
    l=['clang++','-std=gnu++98','-fno-exceptions','-fno-operator-names'] if f.endswith('.cpp') else ['clang','-std=gnu99']
    r=subprocess.run(l+fl+T[t]+[f],capture_output=True,text=True,errors='replace')
    return t,f,r.returncode,r.stderr
with ThreadPoolExecutor(os.cpu_count()) as p: res=list(p.map(go,[(t,f) for t in T for f in fs]))
for t in T:
    e=collections.Counter();w=collections.Counter();bad=[];casts=set()
    for tt,f,c,s in res:
        if tt!=t: continue
        if c: bad.append(f)
        for m in set(re.findall(r'^(\S+?:\d+:\d+): error: (.*)$',s,re.M)): e[re.sub(r"'[^']*'",'X',m[1])[:80]]+=1
        for loc,m in re.findall(r'^(\S+?:\d+):\d+: warning: (.*(?:smaller integer|loses information|smaller type|greater size|larger).*)$',s,re.M): casts.add(loc); w[re.sub(r"'[^']*'",'X',m)[:80]]+=1
    print('==',t,'compiled',len(fs)-len(bad),'of',len(fs)); print(e.most_common(6)); print('cast places',len(casts),w.most_common(4))
    if len(bad)<20: print(bad)
