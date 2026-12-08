import re, sys
# RESSYM.MAC from UIP6.MAP: the resident symbols as absolute EQUs for the overlay links (R31 rules)
mp, dst = sys.argv[1], sys.argv[2]
m = open(mp, encoding='latin-1').read()
body = m.split('ABSOLUTE')[0]
pairs = re.findall(r'(\S+)\s+([0-9A-F]{4})(?=\s|$)', body)
skip = {'OVTAB', 'OVSZ@', 'OVREG', '@MAIN@', 'XMAIN', 'LINK', '1.31'} | set(sys.argv[3].split(',') if len(sys.argv) > 3 else
       ['HELPLO', 'DRAWHE', 'HELPKE', 'LOADCF', 'DRAWPL', 'DRAWBR', 'FNTLD@', 'LFNSCA', 'SPLASH', 'ERRFN@', 'PINIT@', 'UEXIT@', 'BGLOAD', 'HGINIT'])
seen = set(); out = []
for name, addr in pairs:
    if name in skip or name in seen or name.startswith('@'): continue
    seen.add(name); out.append((name, addr))
helpers = ['?CPSHD','?DVIHD','?LAUHL','?LAUT2','?LAUT4','?LAUT6','?LAUT8','?SAUHL','?SAUT2','?SAUT4','?SAUT8']
ov = dict(pairs)
for i, h in enumerate(helpers):
    out.append((h, '%04X' % (int(ov['OVTAB'], 16) + 3 * i)))
lines = ['; RESSYM.MAC - generated from UIP6.MAP (resident link): resident symbols as absolute EQUs.', '\t.z80']
for n, a in out: lines.append('\tpublic\t%s' % n)
for n, a in out: lines.append('%s\tequ\t0%sh' % (n, a))
lines.append('\tend')
open(dst, 'wb').write(('\r\n'.join(lines) + '\r\n').encode('ascii'))
print('RESSYM: %d symbols' % len(out))
