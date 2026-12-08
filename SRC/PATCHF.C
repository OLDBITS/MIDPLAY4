/* GM program-to-YRW801 zone lookup for UIP6: the instrument tables are read
   from PATCH.DAT (MKPATCH.PY) instead of being linked into the program. The whole
   file (10.9 KB) lives in a segment of the memory mapper (MAPPER2.MAC); a program is
   copied from the segment the first time it is used and kept in a pool in RAM;
   when the pool is full it is emptied and refilled on demand. */
#pragma nonrec
#include "PATCH.H"
#include "FILEIO.H"
#include "U32.H"
#include <stdio.h>

extern int PFIND();
extern PATCH *pscan();          /* OPASM.MAC: zone search and block copy in assembler */
extern int psleft();
extern int ocopy();
extern int genv();
extern int mpall();
extern int mpfre();
extern int mpn();
extern int mpget();
extern int mpofs();
extern int mprdf();

/* opens a data file in the current folder or, failing that, in the folder of the program
   (MSX-DOS 2 environment item PROGRAM = full path of the running .COM) */
int FIOPNP(name)
char *name;
{
    char b[80];
    int fd, n, i;

    fd = FIOPEN(name);
    if (fd >= 0)
        return fd;
    b[0] = 0;
    genv("PROGRAM", b, 60);
    for (n = 0; b[n]; n++)
        ;
    while (n > 0 && b[n - 1] != 92 && b[n - 1] != 58)
        n--;
    if (n == 0)
        return -1;
    for (i = 0; name[i]; i++)
        b[n + i] = name[i];
    b[n + i] = 0;
    return FIOPEN(b);
}

#define PNCACHE 32
#define PPOOL 2000

int pfd = -1;                           /* R08: pfd, pseg, pool, pslot and pclr are global: PINIT is in overlay 8 (UIPSP.C) */
int pseg;                               /* mapper segment with PATCH.DAT: 129 x (offset, count), then the records */
char *pool;
static unsigned pused;
static int pn;
int *pslot;                             /* program -> slot, -1 = not loaded (allocated in PINIT) */
static unsigned poff[PNCACHE];
static unsigned pcnt[PNCACHE];

int pclr()
{
    int i;

    pn = 0;
    pused = 0;
    for (i = 0; i < 129; i++)
        pslot[i] = -1;
    return 0;
}

int PDONE()
{
    if (pseg >= 0)
        mpfre(pseg);
    pseg = -1;
    if (pfd >= 0)
        FIOCLS(pfd);
    pfd = -1;
    return 0;
}

/* n bytes of PATCH.DAT at offset o into dst: from the mapper segment or, without one, from the disk */
static int pread(o, dst, n)
unsigned o;
char *dst;
int n;
{
    U32 pos;
    int got;

    if (pseg >= 0) {
        mpn(n);
        mpget(pseg, o, (int)dst);
        return 0;
    }
    pos.lo = o;
    pos.hi = 0;
    if (FIOSEK(pfd, &pos, FIO_SET) != FIO_OK || FIORED(pfd, dst, n) != n)
        for (got = 0; got < n; got++)
            dst[got] = 0;
    return 0;
}
int PCOPY(dst, src)
PATCH *dst;
PATCH *src;
{
    ocopy(dst, src, 17);                /* sizeof(PATCH): the records are the bytes of PATCH.DAT */
    return 0;
}

int PFIND(data, start, count, note, out, drums)
PATCH *data;
unsigned start;
unsigned count;
int note;
PATCH *out;
int drums;
{
    PATCH *p;
    PATCH *best;
    unsigned i;
    int dist;
    int bestdist;
    int found;

    if (data == 0 || out == 0 || count == 0)
        return 0;

    found = 0;
    p = pscan(data + start, count, note);       /* the first two zones that hold the note */
    if (p != 0) {
        PCOPY(&out[0], p);
        found = 1;
        i = psleft();
        if (i != 0) {
            p = pscan(p + 1, i, note);
            if (p != 0) {
                PCOPY(&out[1], p);
                found = 2;
            }
        }
    }
    if (found != 0 || drums)
        return found;

    best = data + start;
    bestdist = 32767;
    p = best;
    for (i = 0; i < count; i++, p++) {
        if (note < p->keymin)
            dist = p->keymin - note;
        else
            dist = note - p->keymax;
        if (dist < bestdist) {
            best = p;
            bestdist = dist;
        }
    }
    PCOPY(&out[0], best);
    return 1;
}

/* slot of a program in the pool, copying it from the mapper segment when it is new */
static int PLOAD(program)
int program;
{
    unsigned n, cnt, o;
    unsigned ib[2];
    char *d;
    int c;

    if (pslot[program] >= 0)
        return pslot[program];
    pread(program * 4, (char *)ib, 4);
    cnt = ib[1];
    n = cnt * 17;
    if (pn >= PNCACHE || pused + n > PPOOL)
        pclr();
    o = ib[0];
    d = pool + pused;
    while (n > 0) {
        c = n > 128 ? 128 : (int)n;
        pread(o, d, c);
        d += c;
        o += c;
        n -= c;
    }
    pslot[program] = pn;
    poff[pn] = pused;
    pcnt[pn] = cnt;
    pused += cnt * 17;
    pn++;
    return pn - 1;
}
int PGET(program, note, out)
int program;
int note;
PATCH *out;
{
    int s;

    if (program != 128 && (program < 0 || program > 127))
        program = 0;
    s = PLOAD(program);
    if (s < 0)
        return 0;
    return PFIND((PATCH *)(pool + poff[s]), 0, pcnt[s], note, out,
        program == 128);
}
