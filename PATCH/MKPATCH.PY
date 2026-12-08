"""MKPATCH.PY - builds PATCH.DAT (instrument zones) from ..\PATCH0..3.C and PATCHD.C.
File layout (little endian): 129 index entries (offset u16, count u16; program 0-127 then
128 = drums), then the 17-byte PATCH records of each program, contiguous."""
import re, struct, sys, os
here = os.path.dirname(os.path.abspath(__file__))
src = os.path.join(here, '..')
def num(s):
    return int(s, 0)
def records(text, name):
    m = re.search(r'static PATCH %s\[\] = \{(.*?)\n\};' % name, text, re.S)
    out = []
    for r in re.findall(r'\{([^{}]*)\}', m.group(1)):
        v = [num(x.strip()) for x in r.split(',')]
        assert len(v) == 14, r
        out.append(struct.pack('<BBHhBhbBBBBBBB', v[0], v[1], v[2], v[3] & 0xFFFF if False else v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], v[11], v[12], v[13]))
    return out
def arr(text, name):
    m = re.search(r'static unsigned %s\[\d+\] = \{(.*?)\};' % name, text, re.S)
    return [int(x) for x in re.findall(r'\d+', m.group(1))]
progs = []
for n in range(4):
    t = open(os.path.join(src, 'PATCH%d.C' % n)).read()
    rec = records(t, 'P%d' % n)
    S, C = arr(t, 'S%d' % n), arr(t, 'C%d' % n)
    for p in range(32):
        progs.append(rec[S[p]:S[p] + C[p]])
        assert len(progs[-1]) == C[p]
t = open(os.path.join(src, 'PATCHD.C')).read()
progs.append(records(t, 'FD'))
assert len(progs) == 129
off = 129 * 4
idx, body = b'', b''
for r in progs:
    idx += struct.pack('<HH', off + len(body), len(r))
    body += b''.join(r)
open(os.path.join(here, 'PATCH.DAT'), 'wb').write(idx + body)
print('PATCH.DAT', len(idx) + len(body), 'bytes,', sum(len(r) for r in progs), 'records, max per program', max(len(r) for r in progs))
