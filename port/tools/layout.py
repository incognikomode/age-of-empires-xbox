"""The original compiler never puts a derived class's members into the unused tail of its base class; this one does.
Finds every base class with an uneven end and adds explicit padding to its definition. Run until it reports 0."""
import os, re, glob, subprocess, concurrent.futures as cf, collections
sh = open('port/tools/try.sh').read(); flags = re.search(r'FL=\((.*?)\)\n', sh, re.S)[1].replace('$KIT', 'C:/Program Files (x86)/Windows Kits/10/Include/10.0.26100.0')
import shlex; flags = shlex.split(flags); cc = os.path.abspath('deps/wasi/bin/clang++.exe')
def dump(f):
    t = subprocess.run([cc, *flags, '-std=gnu++98', '-fsyntax-only', '-Xclang', '-fdump-record-layouts-complete', f], capture_output=True, text=True, errors='replace').stdout
    need = {}; bases = set(re.findall(r'\|\s+(?:class|struct) (\w+) \((?:primary )?base\)', t))
    for m in re.finditer(r'\n\s+0 \| (?:class|struct) (\w+)\n(?:.*\n)*?\s+\| \[sizeof=(\d+), dsize=(\d+), align=(\d+),\s*(?:\n\s+\|\s+)?nvsize=(\d+)', t):
        if m[1] in bases and m[5] != m[2]: need[m[1]] = int(m[2]) - int(m[5])
    return need
need = {}
with cf.ThreadPoolExecutor(10) as ex:
    for d in ex.map(dump, glob.glob('src/*.cpp')):
        for k, v in d.items():
            if need.setdefault(k, v) != v: print('differs between files:', k, need[k], v); need[k] = min(need[k], v)
print(len(need), need); done = collections.Counter()
for f in glob.glob('include/*.h') + glob.glob('src/*.cpp'):
    s = b = open(f, 'rb').read().decode('latin1')
    for k, v in need.items():
        for m in list(re.finditer(rf'^(?:class|struct) {k}\b[^;{{]*\{{.*?^\}};', s, re.M | re.S))[::-1]:
            if 'abi_tail' in m[0]: continue
            s = s[:m.end() - 2] + f'\n  protected:\n    char abi_tail_{k}[{v}]; // see port/tools/layout.py\n' + s[m.end() - 2:]; done[k] += 1
    if s != b: open(f, 'wb').write(s.encode('latin1'))
print('patched', dict(done), 'not found', set(need) - set(done))
