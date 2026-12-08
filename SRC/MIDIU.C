/* SMF type 0/1 reader and OPL4-timed event merger for MSX-DOS 2. */
#pragma nonrec
#include <stdio.h>
#include <conio.h>
#include "MIDI.H"
#include "FILEIO.H"
#include "U32.H"
#include "OPL4.H"

extern int mtsel();
extern int mfrm2();
extern int mprun();
/* State shared with the Preparing loop in assembler (mprun, OPASM.MAC): see the table there */
static unsigned px[24];
#define mphase px[0]
#define mnow (*(U32 *)(px + 5))
#define pdel (*(U32 *)(px + 7))
#define evp px[12]
#define nev px[13]

/* UIP6 hooks: state shared with the user interface (UIP6.C) */
extern int uipoll();
extern int uiopen();
extern int uiscan();
int uabort;             /* 1 = stop requested, 2 = skip to the next song */
int upause;             /* 1 = paused */
int unotes;             /* key-ons played */
int ufmt, utrk, uppq;   /* SMF format, tracks, PPQN of the song */
int ubpm;               /* current tempo in BPM */
char uled[16];          /* channel activity LEDs: set at every key-on, decayed by the UI */
int utotn;               /* total note-ons of the file (scan at open) */
int udur;                /* length of the song in seconds (scan at open) */
char utitle[40];            /* title of the song: meta FF 03 of the first track (scan at open), empty = none */
int urs, urd, urp;           /* diagnostics: last failed FIOSEK result, last failed FIORED result, position (low word) of the failed read */
int umtmx;                   /* track slots of this machine (the MIDI engine's mtmax) */
int ulate;               /* worst late poll since the UI cleared it, jiffies */
int ulagf;               /* 1 = the event just played was more than 40 ms late: the screen is not redrawn */
int ubpm0;             /* tempo of the first tempo event, BPM (scan at open) */
int uerr;               /* why MPLAY failed: 1 open, 2 header, 3 timing, 4 track, 5 timer, 6 event order, 7 OPL4, 8 memory */

#define MTRMAX 28
#define MBUFSZ 96
#define ME_TEMPO 256
/* Playback speed in percent of the file tempo. */
#define MSPEEDPCT 100

typedef struct {
    int ready;
    U32 pos;
    U32 end;
    U32 tick;
    U32 tempo;
    char buf[MBUFSZ];
    unsigned bpos;
    unsigned bcnt;
    unsigned running;
    int kind;
    int status;
    int d1;
    int d2;
} MTRACK;

static int mtmax;           /* tracks that fit in the memory of this machine (MTRMAX at most) */
static MTRACK *mt = 0;      /* allocated in MPLAY: keeps 7 KB out of the program image */
static MTRACK *mtp[MTRMAX]; /* &mt[i] for the reading routines: no multiply by sizeof(MTRACK) per byte */
static int mfd = -1;                  /* handle of the open MIDI file, -1 = none */
static int mcount;
static int mformat;
static int mppqn;
static int mrate;
static int mfrate;
static U32 mtempo;
static U32 mratio;
static unsigned mlastj;
static unsigned mfrac;
static unsigned mpart;
static int mfeff;
static U32 mclock;
static U32 mdeadline;

/* Event queue between the file reader and the OPL4 player. Each entry holds
 * its absolute deadline, so note voices can be prepared during idle time.
 * Only a program change blocks the early preparation of later notes of the
 * same channel: volume, expression, pan and bend events refresh prepared
 * voices when they run. */
#define QN 32
#define QHORIZON 40
#define QWORKMIN 4
static U32 qdl[QN];
static int qkd[QN];       /* event kind: 128..224, so int (the MSX-C char has a sign) */
static int qch[QN];
static int qd1[QN];
static int qd2[QN];
static int qpr[QN];
static int qcn[QN];
static int qv0[QN];
static int qv1[QN];
static int qhd;
static int qn;
static int qsc;
static int mend;
static unsigned mescj;
static unsigned mflj = 0;
static unsigned mjq;
static unsigned mjr;
static int cdn[16];
static U32 mpushd;

/* New engine (Kdl-style stages, one after the other): Reading = the whole file in mapper segments (rseg),
   Preparing = the merged tracks as 4-byte events in mapper segments (eseg), Playing = MPUSHE only
   dispatches stored events. Event: [status|channel][d1][d2][delta frames 0..254]; status 240 = wait of
   d1 + 256 * d2 frames, 241 = tempo for the display (BPM in d1, d2). */
extern int mpall();
extern int mpfre();
extern int mpn();
extern int mpget();
extern int mpput();
extern int mpofs();
extern int mprdf();
#define MSEGS 16
#define SEGSZ 16384
static int rseg[MSEGS];
static int eseg[MSEGS];
static int nrs = 0;
static int nes = 0;
static char evb[128];
/* Low-memory mode (EXP128): the file is read from the disk when a track buffer empties and the merged
   events are made while the song plays (two passes: 1 = totals, nothing stored; 2 = playing).
   lowm: 0 = mapper mode (above), 1 = pass 1, 2 = playing. Used when the mapper has too few free
   segments (or when ulowf is set). */
int ulowf = 0;                          /* 1 = always low-memory mode (test); 0 = automatic: only when the mapper is too small */
static int lowm = 0;
static char evc[128];                   /* second event block: the generator fills one while the player reads the other */
static char *gbp = evb;                 /* block being filled */
static char *rdb = evb;                 /* block being read by MPUSHE */
static char *rdy = 0;                   /* full block ready for MPUSHE (low-memory mode) */
static int genend = 0;                  /* the tracks are finished */
static unsigned rdp = 128;              /* read position in rdb (bytes) */
static unsigned evtot = 0;              /* events of the song (from pass 1 / the mapper preparation) */
static unsigned evi = 0;                /* events played */
static int efl = 0;                     /* 128-byte blocks written to the event segments */

/* closes the file once and forgets the handle: nothing stays open from one song to the next;
   gives the mapper segments of the song back */
static int MFREEM();

static int MCLOSE()
{
    if (mfd >= 0)
        FIOCLS(mfd);
    mfd = -1;
    return MFREEM();
}

static int MBYTE(ti)
int ti;
{
    MTRACK *t;
    U32 rem;
    unsigned want;
    int got;
    int value;
    int x;

    t = mtp[ti];
    if (t->bpos < t->bcnt) {            /* fast path: a byte of the buffer (it never goes past the end of the track) */
        value = t->buf[t->bpos++] & 255;
        t->pos.lo++;
        if (t->pos.lo == 0)
            t->pos.hi++;
        return value;
    }
    if (t->pos.hi > t->end.hi ||
        (t->pos.hi == t->end.hi && t->pos.lo >= t->end.lo))
        return -1;
    if (t->bpos >= t->bcnt) {
        rem.lo = t->end.lo;
        rem.hi = t->end.hi;
        if (USUB(&rem, &t->pos) != 0)
            return -1;
        if (rem.hi != 0 || rem.lo > MBUFSZ)
            want = MBUFSZ;
        else
            want = rem.lo;
        if (want == 0)
            return -1;
        /* the file is in the mapper segments (MREAD): a block never crosses a segment */
        if (lowm) {                     /* low-memory mode: straight from the disk */
            if (FIOSEK(mfd, &t->pos, FIO_SET) != FIO_OK)
                return -1;
            got = FIORED(mfd, t->buf, want);
            if (got <= 0)
                return -1;
        } else {
        x = (int)((t->pos.hi << 2) | (t->pos.lo >> 14));
        got = (int)(t->pos.lo & 16383);
        if (want > SEGSZ - got)
            want = SEGSZ - got;
        if (x >= nrs) {
            urp = (int)t->pos.lo;
            return -1;
        }
        mpn(want);
        mpget(rseg[x], got, (int)t->buf);
        got = want;
        }
        t->bpos = 0;
        t->bcnt = got;
    }
    value = t->buf[t->bpos++] & 255;
    t->pos.lo++;
    if (t->pos.lo == 0)
        t->pos.hi++;
    return value;
}

static int MSKIP(ti, length)
int ti;
U32 *length;
{
    U32 next;
    MTRACK *t;

    t = mtp[ti];
    next.lo = t->pos.lo;
    next.hi = t->pos.hi;
    if (UADD(&next, length) != 0 || UCMP(&next, &t->end) > 0)
        return -1;
    t->pos.lo = next.lo;
    t->pos.hi = next.hi;
    t->bpos = t->bcnt;
    return 0;
}

static int MVLQ(ti, value)
int ti;
U32 *value;
{
    int i;
    int j;
    int b;
    unsigned carry;

    b = MBYTE(ti);
    if (b < 0)
        return -1;
    value->hi = 0;
    value->lo = b & 127;
    if ((b & 128) == 0)
        return 0;
    for (i = 1; i < 4; i++) {
        b = MBYTE(ti);
        if (b < 0)
            return -1;
        for (j = 0; j < 7 && (value->hi | value->lo) != 0; j++) {
            carry = value->lo >= 32768;
            value->hi = value->hi * 2 + carry;
            value->lo = value->lo * 2;
        }
        value->lo = value->lo + (unsigned)(b & 127);
        if ((b & 128) == 0)
            return 0;
    }
    return -1;
}

extern int mfast();

static int MLOAD(ti)
int ti;
{
    MTRACK *t;
    U32 delta;
    U32 length;
    int b;
    int status;
    int d1;
    int d2;
    int meta;
    int a;
    int c;
    int x;

    t = mtp[ti];
    t->ready = 0;
    if (mfast(t))                       /* the usual event, decoded from the buffer in assembler (OPASM.MAC) */
        return 1;
    while (t->pos.hi < t->end.hi ||
           (t->pos.hi == t->end.hi && t->pos.lo < t->end.lo)) {
        if (MVLQ(ti, &delta) != 0)
            return -1;
        t->tick.lo = t->tick.lo + delta.lo;
        if (t->tick.lo < delta.lo)
            t->tick.hi++;
        t->tick.hi = t->tick.hi + delta.hi;
        b = MBYTE(ti);
        if (b < 0)
            return -1;
        if (b < 128) {
            if (t->running < 128 || t->running >= 240)
                return -1;
            status = t->running;
            d1 = b;
        } else {
            status = b;
            d1 = -1;
        }

        if (status == 255) {
            meta = MBYTE(ti);
            if (meta < 0 || MVLQ(ti, &length) != 0)
                return -1;
            if (meta == 47) {
                if (MSKIP(ti, &length) != 0)
                    return -1;
                return 0;
            }
            if (meta == 81 && length.hi == 0 && length.lo == 3) {
                a = MBYTE(ti);
                c = MBYTE(ti);
                x = MBYTE(ti);
                if (a < 0 || c < 0 || x < 0)
                    return -1;
                t->tempo.hi = a;
                t->tempo.lo = (unsigned)c * 256 + (unsigned)x;
                t->kind = ME_TEMPO;
                t->ready = 1;
                return 1;
            }
            if (MSKIP(ti, &length) != 0)
                return -1;
            continue;
        }

        if (status == 240 || status == 247) {
            t->running = 0;
            if (MVLQ(ti, &length) != 0 || MSKIP(ti, &length) != 0)
                return -1;
            continue;
        }
        if (status < 128 || status >= 240)
            return -1;
        if (d1 < 0) {
            t->running = status;
            d1 = MBYTE(ti);
            if (d1 < 0 || d1 >= 128)
                return -1;
        }
        if ((status & 240) == 192 || (status & 240) == 208)
            d2 = 0;
        else {
            d2 = MBYTE(ti);
            if (d2 < 0 || d2 >= 128)
                return -1;
        }
        t->kind = status & 240;
        t->status = status;
        t->d1 = d1;
        t->d2 = d2;
        t->ready = 1;
        return 1;
    }
    return 0;
}

/* a track that ends in the middle of an event is treated as ended, not as an error */
static int MLOADT(ti)
int ti;
{
    int rc;
    MTRACK *t;

    rc = MLOAD(ti);
    if (rc < 0) {
        t = mtp[ti];
        t->pos.lo = t->end.lo;
        t->pos.hi = t->end.hi;
        t->bpos = t->bcnt;
        t->ready = 0;
        rc = 0;
    }
    return rc;
}

static int M32(buf, offset, value)
char *buf;
int offset;
U32 *value;
{
    int a;
    int b;
    int c;
    int d;
    a = buf[offset] & 255;
    b = buf[offset + 1] & 255;
    c = buf[offset + 2] & 255;
    d = buf[offset + 3] & 255;
    value->hi = (unsigned)a * 256 + (unsigned)b;
    value->lo = (unsigned)c * 256 + (unsigned)d;
    return 0;
}

static int MCHUNK(pos, tag, length, start, end)
U32 *pos;
char *tag;
U32 *length;
U32 *start;
U32 *end;
{
    char head[8];
    int got;
    U32 eight;

    if (FIOSEK(mfd, pos, FIO_SET) != FIO_OK)
        return -1;
    got = FIORED(mfd, head, (unsigned)8);
    if (got != 8)
        return -1;
    if ((head[0] & 255) != tag[0] || (head[1] & 255) != tag[1] ||
        (head[2] & 255) != tag[2] || (head[3] & 255) != tag[3])
        return -1;
    M32(head, 4, length);
    USET(&eight, (unsigned)8);
    start->lo = pos->lo;
    start->hi = pos->hi;
    if (UADD(start, &eight) != 0)
        return -1;
    end->lo = start->lo;
    end->hi = start->hi;
    if (UADD(end, length) != 0)
        return -1;
    return 0;
}

/* 1 = an MTrk chunk starts at pos, 2 = pos is exactly the end of the file,
   0 = neither (the declared chunk length is wrong) */
static int MTAG(pos)
U32 *pos;
{
    char h[4];
    U32 p;
    int got;

    if (FIOSEK(mfd, pos, FIO_SET) != FIO_OK)
        return 0;
    got = FIORED(mfd, h, (unsigned)4);
    if (got == 4)
        return ((h[0] & 255) == 77 && (h[1] & 255) == 84 &&
                (h[2] & 255) == 114 && (h[3] & 255) == 107) ? 1 : 0;
    if (got != 0)
        return 0;
    p.lo = pos->lo;
    p.hi = pos->hi;
    if (USU16(&p, (unsigned)1) != 0)
        return 0;
    if (FIOSEK(mfd, &p, FIO_SET) != FIO_OK)
        return 0;
    return FIORED(mfd, h, (unsigned)1) == 1 ? 2 : 0;
}

static char mtg[4] = { 77, 84, 114, 107 };      /* "MTrk" */

/* Some files have a wrong track length (too short or past the end of the file).
   Find the real end: the next "MTrk" after from, or the end of the file. One
   sequential pass; only used when a declared length does not lead to a chunk. */
static int MFIND(from, out)
U32 *from;
U32 *out;
{
    char sb[160];
    U32 p;
    int got;
    int i;
    int m;
    int b;

    p.lo = from->lo;
    p.hi = from->hi;
    if (FIOSEK(mfd, &p, FIO_SET) != FIO_OK)
        return -1;
    m = 0;
    while (1) {
        got = FIORED(mfd, sb, (unsigned)160);
        if (got <= 0) {
            out->lo = p.lo;
            out->hi = p.hi;
            return 0;
        }
        for (i = 0; i < got; i++) {
            b = sb[i] & 255;
            if (b == mtg[m])
                m++;
            else
                m = (b == 77) ? 1 : 0;
            if (m == 4) {
                out->lo = p.lo;
                out->hi = p.hi;
                if (i >= 3) {
                    if (UAD16(out, (unsigned)(i - 3)) != 0)
                        return -1;
                } else if (USU16(out, (unsigned)(3 - i)) != 0)
                    return -1;
                return 0;
            }
        }
        if (UAD16(&p, (unsigned)got) != 0)
            return -1;
    }
}

static int MHDR()
{
    char head[14];
    char tag[4];
    U32 hlen;
    U32 pos;
    U32 length;
    U32 start;
    U32 end;
    U32 eight;
    int got;
    int tracks;
    int division;
    int i;

    UZERO(&mnow);
    if (FIOSEK(mfd, &mnow, FIO_SET) != FIO_OK)
        return -1;
    got = FIORED(mfd, head, (unsigned)14);    if (got != 14)
        return -1;
    if ((head[0] & 255) != 77 || (head[1] & 255) != 84 ||
        (head[2] & 255) != 104 || (head[3] & 255) != 100)
        return -1;
    M32(head, 4, &hlen);    if (hlen.hi != 0 || hlen.lo < 6)
        return -1;
    if ((head[8] & 255) != 0 || (head[9] & 255) > 1)
        return -1;
    mformat = head[9] & 255;
    if ((head[10] & 255) != 0)
        return -1;
    tracks = head[11] & 255;    if (tracks < 1 || tracks > MTRMAX)
        return -1;
    if (tracks > mtmax) {               /* the real machine had less free memory */
        utrk = tracks;                  /* the UI says how many tracks and how many fit */
        uerr = 8;
        return -1;
    }
    if (mformat == 0 && tracks != 1)
        return -1;
    if ((int)head[12] & 128)
        return -1;
    division = ((int)head[12] & 127) * 256;
    division = division + (head[13] & 255);
    if (division == 0)
        return -1;
    mppqn = division;
    mcount = tracks;

    USET(&pos, (unsigned)8);
    if (UADD(&pos, &hlen) != 0)
        return -1;
    tag[0] = 'M';
    tag[1] = 'T';
    tag[2] = 'r';
    tag[3] = 'k';
    USET(&eight, (unsigned)8);
    for (i = 0; i < mcount; i++) {
        if (MCHUNK(&pos, tag, &length, &start, &end) != 0) {
            if (i > 0) {                /* fewer chunks than the header says */
                mcount = i;
                break;
            }
            return -1;
        }
        if (MTAG(&end) == 0 && MFIND(&start, &end) != 0)
            return -1;                  /* wrong length: use the real end */
        mt[i].pos.lo = start.lo;
        mt[i].pos.hi = start.hi;
        mt[i].end.lo = end.lo;
        mt[i].end.hi = end.hi;
        UZERO(&mt[i].tick);
        UZERO(&mt[i].tempo);
        mt[i].running = 0;
        mt[i].bpos = 0;
        mt[i].bcnt = 0;
        mt[i].ready = 0;
        pos.lo = end.lo;
        pos.hi = end.hi;
    }
    return 0;
}

static unsigned MJIF()
{
    unsigned *clock;
    unsigned jfa;
    unsigned jfb;

    clock = (unsigned *)0xFC9E;
    jfa = *clock;
    jfb = *clock;
    while (jfa != jfb) {
        jfa = jfb;
        jfb = *clock;
    }
    return jfa;
}

/* SPACE pauses until the next SPACE (ESC still exits). Sounding notes are
   damped; the clock restarts from the moment of the resume. */
static int MPAUSE()
{
    OPSIL();
    while (upause && !uabort)
        uipoll();
    mlastj = MJIF();
    mescj = mlastj;
    return uabort;
}

/* UIP6: the user interface polls the keys; nonzero = stop or skip the song */
static int MESC()
{
    uipoll();
    if (upause)
        return MPAUSE();
    return uabort;
}


static int MFRATE()
{
    char *p;
    p = (char *)0x002D;
    if (*p == 0) {
        p = (char *)0x002B;
        if (*p & 128)
            return 50;
        return 60;
    }
    p = (char *)0xFFE8;
    if (*p & 2)
        return 50;
    return 60;
}

static int MTIME()
{
    unsigned now;
    unsigned elapsed;
    unsigned whole;
    int rc;

    now = MJIF();
    elapsed = now - mlastj;
    if (elapsed == 0)
        return 0;

    rc = OPTICK();
    if (rc < 0)
        return -1;
    if (rc > 0) {
        if (UAD16(&mclock, (unsigned)1) != 0)
            return -1;
        mpart++;
    }

    mlastj = now;
    if (elapsed > 1 && (int)(elapsed - 1) > ulate)
        ulate = elapsed - 1;            /* UI: worst delay of the clock poll, in jiffies */
    if (elapsed > 4000)
        elapsed = 4000;
    /* frames per jiffy = mrate / mfrate: add the whole part (mjq) and carry
       the remainder (mjr) jiffy by jiffy. No 32-bit multiply or divide: those
       library routines took a third of the time of a plain Z80. */
    whole = 0;
    while (elapsed != 0) {
        whole = whole + mjq;
        mfrac = mfrac + mjr;
        if (mfrac >= (unsigned)mfrate) {
            mfrac = mfrac - (unsigned)mfrate;
            whole++;
        }
        elapsed--;
    }
    if (whole >= mpart)
        whole = whole - mpart;
    else
        whole = 0;
    if (UAD16(&mclock, whole) != 0)
        return -1;
    mpart = 0;
    return 0;
}
static int MNAME(name, out)
char *name;
char *out;
{
    int i;
    int n;

    n = 0;
    while (name[n] != '\0')
        n++;
    if (n <= 27) {
        for (i = 0; i < n; i++)
            out[i] = name[i];
        out[i] = '\0';
        return 0;
    }
    out[0] = '.';
    out[1] = '.';
    out[2] = '.';
    for (i = 3; i < 27; i++)
        out[i] = name[n - 24 + i - 3];
    out[27] = '\0';
    return 0;
}

static int MUI(name)
char *name;
{
    ufmt = mformat;
    utrk = mcount;
    uppq = mppqn;
    unotes = 0;
    ubpm = 120;
    uiopen();
    return 0;
}
static int MTEMPO(ti)
int ti;
{
    MTRACK *t;

    t = mtp[ti];
    if (t->tempo.lo == 0 && t->tempo.hi == 0)
        return -1;
    mtempo.lo = t->tempo.lo;
    mtempo.hi = t->tempo.hi;
    if (mtempo.hi < 1024)
        ubpm = 58593 / ((mtempo.hi << 6) | (mtempo.lo >> 10) | 1);
    return URATIO(&mtempo, mfeff, mppqn, &mratio);
}

/* Reading: the whole file into mapper segments. 0 = ok, -1 = error (uerr set) */
static int MREAD()
{
    U32 z;
    int s;
    int got;

    UZERO(&z);
    if (FIOSEK(mfd, &z, FIO_SET) != FIO_OK) {
        uerr = 2;
        return -1;
    }
    nrs = 0;
    while (1) {
        if (nrs >= MSEGS || (s = mpall()) < 0) {
            uerr = 8;
            return -1;
        }
        rseg[nrs++] = s;
        mpofs(0);
        got = mprdf(s, mfd, SEGSZ);
        if (got <= 0) {
            nrs--;
            mpfre(s);
            if (nrs == 0)
                uerr = 2;
            return nrs == 0 ? -1 : 0;
        }
        if (got < SEGSZ)
            return 0;
    }
}

/* writes the staging block (128 bytes = 32 events) to the event segments */
static int EFLUSH()
{
    int s;

    if (lowm) {                         /* pass 1: discarded; playing: the block goes to the player */
        efl++;
        if (lowm == 2) {
            rdy = gbp;
            gbp = gbp == evb ? evc : evb;
            px[11] = (unsigned)gbp;
        }
        evp = 0;
        return 0;
    }
    s = efl >> 7;
    if (s >= nes) {
        if (nes >= MSEGS || (s = mpall()) < 0) {
            uerr = 8;
            return -1;
        }
        eseg[nes++] = s;
        s = efl >> 7;
    }
    mpn(128);
    mpput(eseg[s], (efl & 127) * 128, (int)evb);
    efl++;
    evp = 0;
    return 0;
}

static int EPUT(b0, b1, b2, b3)
int b0;
int b1;
int b2;
int b3;
{
    gbp[evp] = b0;
    gbp[evp + 1] = b1;
    gbp[evp + 2] = b2;
    gbp[evp + 3] = b3;
    evp += 4;
    nev++;
    if (evp >= 128)
        return EFLUSH();
    return 0;
}

/* stores one event after the frames in pdel (long gaps become wait events) */
static int EEMIT(b0, b1, b2)
int b0;
int b1;
int b2;
{
    unsigned w;

    while (pdel.hi != 0 || pdel.lo > 254) {
        w = pdel.hi != 0 ? 65535 : pdel.lo;
        if (EPUT(240, (int)(w & 255), (int)(w >> 8), 0) != 0)
            return -1;
        USU16(&pdel, w);
    }
    w = pdel.lo;
    UZERO(&pdel);
    return EPUT(b0, b1, b2, (int)w);
}

/* Preparing: the tracks merged by time into the event segments, tempo changes applied to the
   frames. The loop for the usual events is in assembler (mprun, OPASM.MAC); this function handles what
   it hands back. Also gives the UI the totals the old file scan gave: notes, length, first tempo.
   0 = ok, 1 = stopped by the user, -1 = error (uerr set) */
static int MPINIT()
{
    UZERO(&mnow);
    UZERO(&pdel);
    px[0] = 0;
    px[1] = mratio.lo;
    px[2] = mratio.hi;
    UZERO((U32 *)(px + 9));
    gbp = evb;
    px[11] = (unsigned)gbp;
    px[14] = 0;
    px[15] = (unsigned)mt;
    px[16] = mcount;
    nev = 0;
    efl = 0;
    evp = 0;
    return 0;
}

/* Preparing (lowm 0/1: the whole song) or, while playing in low-memory mode (lowm 2), the next full block of events.
   0 = ok, 1 = stopped by the user, -1 = error (uerr set) */
static int MPREPARE()
{
    MTRACK *bt;
    int bi;
    int rc;
    unsigned rem;
    U32 secs;

    if (lowm != 2) {
        MPINIT();
        ubpm0 = 0;
        mescj = MJIF();
    }
    rdy = 0;
    while (1) {
        if (genend) {
            rdy = gbp;
            break;
        }
        if (evp >= 128 && EFLUSH() != 0)
            return -1;
        if (rdy)
            break;
        px[18] = 64;
        rc = mprun(px);
        if (rc == 0) {
            if (lowm != 2)
                break;
            genend = 1;
            continue;
        }
        if (rc < 0) {
            uerr = 6;
            return -1;
        }
        bi = px[17];
        bt = mtp[bi];
        if (rc == 1) {
            if (bt->kind == ME_TEMPO) {
                if (MTEMPO(bi) != 0) {
                    uerr = 6;
                    return -1;
                }
                px[1] = mratio.lo;
                px[2] = mratio.hi;
                if (ubpm0 == 0)
                    ubpm0 = ubpm;
                if (EEMIT(241, ubpm & 255, ubpm >> 8) != 0)
                    return -1;
            }
        } else if (rc == 2) {
            if (bt->kind == 144 && bt->d2 > 0)
                px[14]++;
            if (EEMIT(bt->status, bt->d1, bt->d2) != 0)
                return -1;
        }
        if (rc <= 3 && MLOADT(bi) < 0) {
            uerr = 6;
            return -1;
        }
        if (lowm != 2 && MJIF() != mescj) {
            mescj = MJIF();
            if (MESC())
                return 1;
        }
    }
    if (lowm == 2) {
        rdb = rdy;
        return 0;
    }
    if (evp > 0 && EFLUSH() != 0)
        return -1;
    if (ubpm0 == 0)
        ubpm0 = 120;
    utotn = px[14];
    UDIVS((U32 *)(px + 9), (unsigned)mrate, &secs, &rem);
    udur = secs.hi != 0 || secs.lo > 32767 ? 32767 : secs.lo;
    return 0;
}
/* Playing: the next stored event into the queue (the same queue the R22 engine filled). 1 = queued,
   0 = end of the song */
static int MPUSHE()
{
    int slot;
    int b0;
    int b1;
    int b2;
    int b3;
    int k;

    while (1) {
        if (evi >= evtot) {
            mend = 1;
            return 0;
        }
        if (rdp >= 128) {
            if (lowm == 2) {
                if (MPREPARE() != 0)
                    return -1;
            } else {
                k = (int)(evi >> 5);
                mpn(128);
                mpget(eseg[k >> 7], (k & 127) * 128, (int)evb);
            }
            rdp = 0;
        }
        b0 = rdb[rdp] & 255;
        b1 = rdb[rdp + 1] & 255;
        b2 = rdb[rdp + 2] & 255;
        b3 = rdb[rdp + 3] & 255;
        rdp += 4;
        evi++;
        if (b0 == 240) {
            UAD16(&mpushd, (unsigned)(b1 + b2 * 256));
            continue;
        }
        if (b3 != 0)
            UAD16(&mpushd, (unsigned)b3);
        if (b0 == 241) {
            ubpm = b1 + b2 * 256;
            continue;
        }
        slot = qhd + qn;
        if (slot >= QN)
            slot = slot - QN;
        qdl[slot].lo = mpushd.lo;
        qdl[slot].hi = mpushd.hi;
        qkd[slot] = b0 & 240;
        qch[slot] = b0 & 15;
        qd1[slot] = b1;
        qd2[slot] = b2;
        qpr[slot] = 0;
        qcn[slot] = 0;
        qn++;
        return 1;
    }
}

/* Frames left until a deadline (0 when it has passed, capped at 65535). */
static unsigned MLEFT(deadline)
U32 *deadline;
{
    U32 d;

    d.lo = deadline->lo;
    d.hi = deadline->hi;
    if (USUB(&d, &mclock) != 0)
        return 0;
    if (d.hi != 0)
        return 65535;
    return d.lo;
}

/* Prepare the voices of the queued note at slot h. */
static int MPREP(h)
int h;
{
    int vis[2];
    int n;

    n = OPPREP(qch[h], qd1[h], qd2[h], vis, 0);
    if (n == -1)
        return -1;
    if (n == -2) {
        qpr[h] = 2;
        return 0;
    }
    if (n == 0) {
        qpr[h] = 3;
        return 0;
    }
    qpr[h] = 1;
    qcn[h] = n;
    qv0[h] = vis[0];
    qv1[h] = n > 1 ? vis[1] : 0;
    return 0;
}

/* One small unit of idle work: prepare a near note, else read ahead. */
static int MWORK()
{
    int h;
    int c;
    int n;
    unsigned limlo;
    unsigned limhi;

    if (qsc < qn) {
        h = qhd + qsc;
        if (h >= QN)
            h = h - QN;
        limlo = mclock.lo + QHORIZON;
        limhi = mclock.hi;
        if (limlo < mclock.lo)
            limhi++;
        if (qdl[h].hi < limhi ||
            (qdl[h].hi == limhi && qdl[h].lo <= limlo)) {
            c = qch[h];
            if (qkd[h] == 144 && qd2[h] > 0) {
                if (qpr[h] == 0 && cdn[c] == 0)
                    if (MPREP(h) != 0)
                        return -1;
            } else if (qkd[h] == 192)
                cdn[c]++;
            qsc++;
            return 0;
        }
    }
    if (qn < QN && !mend) {
        n = MPUSHE();
        if (n < 0)
            return -1;
    }
    return 0;
}

/* the event just played was more than 40 ms late: UIP6 does not redraw the screen meanwhile */
static int MLATE(deadline)
U32 *deadline;
{
    ulagf = mclock.hi != deadline->hi || (mclock.lo - deadline->lo) > (unsigned)20;
    return 0;
}

/* start of a song: no late event yet; 1 = MTRACK has another size (mfast) */
static int MRESET()
{
    ulagf = 0;
    return sizeof(MTRACK) != 128;
}

static int MWAITQ(deadline)
U32 *deadline;
{
    int rc;
    unsigned jw;

    while (1) {
        if (MTIME() != 0) {
            uerr = 9;
            return -1;
        }
        if (mclock.hi > deadline->hi ||
            (mclock.hi == deadline->hi && mclock.lo >= deadline->lo))
            return 0;
        OPFLUSH();
        jw = MJIF();
        if (jw != mescj) {
            mescj = jw;
            if (MESC())
                return 1;
        }
        rc = OPTICK();
        if (rc < 0) {
            uerr = 11;
            return -1;
        }
        if (rc > 0) {
            if (UAD16(&mclock, (unsigned)1) != 0)
                return -1;
            mpart++;
        }
        if (deadline->hi != mclock.hi ||
            deadline->lo - mclock.lo >= QWORKMIN)
            if (MWORK() != 0) {
                uerr = 10;
                return -1;
            }
    }
}

static int MEXEC(h)
int h;
{
    int kind;
    int ch;

    kind = qkd[h];
    ch = qch[h];
    if (kind == 128 || kind == 144) {
        /* late: the refresh of volume, pan and bend of the sounding voices may wait, 4 jiffies at most */
        if (!ulagf || (unsigned)(MJIF() - mflj) >= 4) {
            OPFLUSH();
            mflj = MJIF();
        }
    }
    if (kind == 128)
        return OPNOFF(ch, qd1[h]);
    if (kind == 144) {
        if (qd2[h] <= 0)
            return OPNOFF(ch, qd1[h]);
        unotes++;
        uled[ch] = 2;
        if (qpr[h] == 1)
            return OPKEY(qcn[h], qv0[h], qv1[h]);
        if (qpr[h] == 3)
            return 0;
        return OPNOTE(ch, qd1[h], qd2[h]);
    }
    if (kind == 176)
        return OPCTRL(ch, qd1[h], qd2[h]);
    if (kind == 192)
        return OPPROG(ch, qd1[h]);
    if (kind == 224)
        return OPBEND(ch, qd1[h], qd2[h]);
    return 0;
}

/* title of the song: text meta (FF 03) in the first events of the first track (empty = none) */
static int MTITLE()
{
    char b[128];
    int x;
    int o;
    int n;
    int i;
    int k;
    int len;
    unsigned rem;

    utitle[0] = 0;
    x = (int)((mt[0].pos.hi << 2) | (mt[0].pos.lo >> 14));
    o = (int)(mt[0].pos.lo & 16383);
    if (!lowm && x >= nrs)
        return 0;
    n = 128;                            /* mpget copies through the 128-byte MPBUF of MAPPER2.MAC: never more */
    if (!lowm && n > SEGSZ - o)
        n = SEGSZ - o;
    if (mt[0].end.hi == mt[0].pos.hi && mt[0].end.lo - mt[0].pos.lo < (unsigned)n)
        n = (int)(mt[0].end.lo - mt[0].pos.lo);
    if (lowm) {
        if (FIOSEK(mfd, &mt[0].pos, FIO_SET) != FIO_OK)
            return 0;
        n = FIORED(mfd, b, n);
        if (n <= 0)
            return 0;
    } else {
        mpn(n);
        mpget(rseg[x], o, (int)b);
    }
    i = 0;
    while (i < n) {
        while (i < n && (b[i] & 128))   /* delta time */
            i++;
        i++;
        if (i + 2 >= n || (b[i] & 255) != 255)
            return 0;
        len = b[i + 2] & 255;
        if (len > 127)
            return 0;
        if ((b[i + 1] & 255) == 3) {
            for (k = 0; k < len && k < 39 && i + 3 + k < n; k++) {
                x = b[i + 3 + k] & 255;
                utitle[k] = (x < 32 || x > 126) ? 32 : x;
                utitle[k + 1] = 0;
            }
            return 0;
        }
        i = i + 3 + len;
    }
    return 0;
}

/* queue, clock and delay state at the start of a song */
static int MQINIT()
{
    int i;

    qhd = 0;
    qn = 0;
    qsc = 0;
    mend = 0;
    mpart = 0;
    mfrac = 0;
    UZERO(&mclock);
    UZERO(&mdeadline);
    UZERO(&mpushd);
    for (i = 0; i < 16; i++)
        cdn[i] = 0;
    return 0;
}

/* gives the mapper segments of the song back (the file stays open) */
static int MFREEM()
{
    int i;

    for (i = 0; i < nrs; i++)
        mpfre(rseg[i]);
    nrs = 0;
    for (i = 0; i < nes; i++)
        mpfre(eseg[i]);
    nes = 0;
    return 0;
}

/* tempo and the first event of every track; 0 = ok, -1 = error (uerr set) */
static int MSTART()
{
    int i;

    mtempo.lo = 41248;
    mtempo.hi = 7;
    mphase = 0;
    if (URATIO(&mtempo, mfeff, mppqn, &mratio) != 0) {
        uerr = 3;
        return -1;
    }
    UZERO(&mnow);
    mtsel(0, 0, 0);
    for (i = 0; i < mcount; i++) {
        if (MLOADT(i) < 0) {
            uerr = 4;
            return -1;
        }
    }
    return 0;
}

/* the track slots take as many bytes as the free memory allows; 0 = ok */
static int MALLOC()
{
    int i;

    if (mt == 0) {
        mtmax = MTRMAX;
        while (mtmax >= 4) {
            mt = (MTRACK *)alloc(sizeof(MTRACK) * mtmax);
            if (mt != 0)
                break;
            mtmax -= 2;
        }
        if (mt != 0)
            for (i = 0; i < mtmax; i++)
                mtp[i] = &mt[i];
    }
    umtmx = mtmax;
    if (mt == 0) {
        uerr = 8;
        return -1;
    }
    return 0;
}

/* V2 R03: the track slots at the start of the program, before any other allocation (a freed block
   in front of them would cut the room in two) */
int MTALL()
{
    return MALLOC();
}

/* V2 R04: the track slots as a work buffer while no song is loaded (the long-name reader of the BROWSE) */
char *MTBUF()
{
    return (char *)mt;
}

int MPLAY(name)
char *name;
{
    int i;
    int rc;
    int h;
    unsigned jf;

    uerr = 0;
    urs = 0;
    urd = 0;
    urp = 0;
    if (MRESET()) {                     /* sizeof(MTRACK) is not what mfast (OPASM.MAC) expects */
        uerr = 4;
        return -1;
    }
    MCLOSE();                           /* a handle left open by an earlier song is closed first */
    mtsel(0, 0, 0);                     /* mtsel keeps a sorted list of the ready tracks in OPASM.MAC: forget the one of the song before (count 0) */
    MQINIT();
    UZERO(&mnow);
    if (MALLOC() != 0)
        return -1;
    mfd = FIOPEN(name);    if (mfd < 0) {
        uerr = 1;
        return -1;
    }
    if (MHDR() != 0) {
        if (uerr == 0)
            uerr = 2;
        MCLOSE();
        return -1;
    }
    uiscan();                           /* "reading the file" on the screen */
    lowm = ulowf;
    if (!lowm && MREAD() != 0) {        /* Reading: the file in mapper segments */
        if (uerr != 8) {
            MCLOSE();
            return -1;
        }
        MFREEM();                       /* too few segments: low-memory mode */
        lowm = 1;
        uerr = 0;
    }
    MTITLE();
    mrate = 495;
    mfeff = (int)(((unsigned)mrate * 100) / MSPEEDPCT);
    mfrate = MFRATE();
    mjq = (unsigned)mrate / (unsigned)mfrate;
    mjr = (unsigned)mrate % (unsigned)mfrate;
    if (MSTART() != 0) {
        MCLOSE();
        return -1;
    }
    rc = MPREPARE();                    /* Preparing: the event buffer (low-memory mode: pass 1, only the totals) */
    if (rc < 0 && uerr == 8 && !lowm) { /* the events did not fit: start again in low-memory mode */
        MFREEM();
        lowm = 1;
        uerr = 0;
        if (MHDR() != 0 || MSTART() != 0) {
            if (uerr == 0)
                uerr = 2;
            MCLOSE();
            return -1;
        }
        rc = MPREPARE();
    }
    if (rc != 0) {
        MCLOSE();
        return rc > 0 ? 1 : -1;
    }
    evtot = nev;
    rdb = evb;
    rdp = 128;
    if (lowm) {                         /* pass 2: the tracks again from the start, events made while playing */
        lowm = 2;
        genend = 0;
        rdy = 0;
        if (MHDR() != 0 || MSTART() != 0) {
            if (uerr == 0)
                uerr = 2;
            MCLOSE();
            return -1;
        }
        MPINIT();
    }
    if (OPRST() != OP_OK) {
        uerr = 5;
        MCLOSE();
        return -1;
    }
    MUI(name);
    evi = 0;
    mlastj = MJIF();
    MQINIT();
    mescj = MJIF();

    while (1) {
        while (qn == 0 && !mend) {
            rc = MPUSHE();
            if (rc < 0) {
                uerr = 6;
                MCLOSE();
                return -1;
            }
        }
        if (qn == 0)
            break;
        h = qhd;
        /* ESC is read once per 1/60 s even when the player is late */
        jf = MJIF();
        if (jf != mescj) {
            mescj = jf;
            if (MESC()) {
                MCLOSE();
                return 1;
            }
        }
        rc = MWAITQ(&qdl[h]);
        if (rc != 0) {
            MCLOSE();
            return rc > 0 ? 1 : -1;
        }
        MLATE(&qdl[h]);
        if (MEXEC(h) != 0) {
            uerr = 7;
            MCLOSE();
            return -1;
        }
        if (qkd[h] == 192) {
            qsc = 0;
            for (i = 0; i < 16; i++)
                cdn[i] = 0;
        } else if (qsc > 0)
            qsc--;
        qhd++;
        if (qhd >= QN)
            qhd = 0;
        qn--;
    }
    MCLOSE();
    return 0;
}
