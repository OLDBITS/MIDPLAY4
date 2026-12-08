/* UIP4 - prototype of the MIDI OPL4 INTERFACE panels on the MSX (80x24 text),
   with the real directory (find first/next), folders (ENTER on a folder, ".."
   goes up), drive change (D) and the colour choice kept in MIDPLAY4.CFG:
   F1 PLAY, F2 BROWSE (multi-select, play queue), F3 SETTINGS (colours).
   Standalone test program: it does not use or change MIDPLAY4. Run MODE 80
   first. Keys 1, 2 and 3 work like F1, F2 and F3.
   Colours: SCREEN 0 has no colour per character; as in the UFTP (BLINK.MAC),
   the BLINK table of the VDP (VRAM 0800h, R#13 = F0h: no blinking) marks the cells that
   use the highlight colours of R#12; the two colour pairs are set by
   redefining palette entries (15/4 window, 1/8 highlight).
   VRAM: name table 0000h, pattern table 1000h (FONT.MAC), blink table 0800h. */
/* the few library functions used are declared here instead of stdio.h: the parser's
   symbol table (CF, 4266 entries) cannot hold this program with the whole header */
extern int putchar();
extern char *strcpy();
extern char *strcat();
/* also instead of conio.h and FILEIO.H/U32.H */
extern int outp();
extern int inp();
typedef struct {
    unsigned lo;
    unsigned hi;
} U32;
extern int FIOSEK();
extern int FIORED();
extern int FIOPEN();
extern int FIOCLS();
extern int FIOPNP();
/* R31: window code moved to UIPOV.C */
extern int helpload();
extern int drawhelp();
extern int helpkey();
extern int loadcfg();
extern int uexit();                     /* R08: overlay 8 */
extern int drawplay();                  /* V2: overlay 5 (UIPOD.C) */
extern int drawbrowse();
#define FIO_SET 0
#define FIO_OK 0
#include "REL.H"

#define W 80
#define H 24

#define SV  0x16
#define SH  0x17
#define SLT 0x18
#define SRT 0x19
#define SLB 0x1A
#define SRB 0x1B
#define STL 0x13
#define STR 0x14
#define DTL 0x8B                       /* U03: delimiters of a title in a double frame */
#define DTR 0x8C
#define DH  0x80
#define DV  0x81
#define DLT 0x82
#define DRT 0x83
#define DLB 0x89
#define DRB 0x8A
#define LEDOFF 0x84                      /* same glyph as the Japanese ROM font; FONT.MAC redefines it elsewhere */
#define LEDON  0x85
#define FULL 0x90                       /* progress bar of the TIME: the full block (FONT.MAC, the same in every font), in the window colour; the note 0Eh stays defined */
#define LITE 0xD7
#define VOX  0x88

extern int fntld();
extern int lfnscan();                   /* V2 R02: overlay 7 (LFN.MAC), the long names of the folder */
extern int bgload();                    /* overlay 8 (BGL.MAC): the fixed layer of a window */
extern int splash();                    /* overlay 8 (UIPSP.C): SCREEN 7, palette, F-keys (R09: no picture) */
extern int errfn();                     /* V2 R02: overlay 9 (UIPOE.C), the messages of a failed song */
extern char utitle[40];               /* title of the MIDI (MIDIU.C) */
extern int vwr();
extern int vfl();
extern int scr0();                      /* UIPSYS.MAC (R34): CHGMOD(0) at exit, the ROM font is back in the VRAM */
extern int vdi();
extern int vei();
extern int ffirst();
extern int fnext();
/* V2: SCREEN 7 (SC7.MAC). The cells (row * 80 + column) are drawn as 6 x 8 glyphs at x = 16 + 6 * column,
   y = rowy[row]; vink = colours of new cells, vhl = colours of the highlighted cells (btab) */
extern char vink, vhl, vrc, vmarg;
extern char rowy[24];
extern int vrx, vry, vrw, vrh, vmsx, vmsy;
extern int vbox(), vhmmm(), vtxy(), vrend(), vcopy(), s7on(), vwait(), vscr(), vfrz(), hginit();
char btab[150];                   /* highlight bits of the rows 6-20 (R03): bit 7 = leftmost cell; cell 480 = bit 0 */

int kx;
int cwin;                /* V2: kept for MIDPLAY4.CFG (W, H are read and ignored) */
int chil;
char oldcol[3];                         /* FORCLR, BAKCLR, BDRCLR of the DOS (R08: global, restored by uexit, overlay 8) */

/* ---- V2 palette (index: R, G, B 0..7) - the colours of the VGMPLAY2 player panels ---- */
#define C_BLK 1
#define C_LGR 2
#define C_GRY 3
#define C_WHT 4
#define C_BTN 5
#define C_GRN 6
#define C_YEL 7
#define C_ORG 8
#define C_RED 9
#define C_CYN 10
#define C_LBL 11
#define C_STR 12
#define C_SEL 13
#define C_BG  14
#define C_KEY 15
/* R08: the palettes (V2 and the MSX2 default) and setpal are in overlay 8 (UIPSP.C: splash, uexit) */
/* the colours of the next cells */
int ink(f, b)
int f, b;
{
    vink = (f << 4) | b;
    return 0;
}

/* a filled rectangle (LMMV); h = height | colour << 12. V2: 4 arguments only - with 5 the MSX-C call mixed them up */
int rect4(x, y, w, h)
int x, y, w, h;
{
    vrc = (h >> 12) & 15;               /* the colour travels in the bits 15-12 of h */
    h = h & 0x0FFF;
    if (w <= 0 || h <= 0)
        return 0;
    vrx = x;
    vry = y;
    vrw = w;
    vrh = h;
    vbox();
    return 0;
}
#define rect(x, y, w, h, c) rect4(x, y, w, (h) | ((c) << 12))

/* ---- screen buffer ---- */
int txt(x, y, s)
int x, y;
char *s;
{
    int n;

    for (n = 0; s[n]; n++)
        ;
    if (x + n > W)
        n = W - x;
    if (n > 0)
        vwr(y * W + x, (int)s, n);
    return 0;
}

/* text in colour f on the panel black */
int txc(x, y, s, f)
int x, y, f;
char *s;
{
    ink(f, C_BLK);
    return txt(x, y, s);
}

/* text padded with blanks to n characters */
int txtn(x, y, s, n)
int x, y;
char *s;
int n;
{
    int i;
    char b[48];

    for (i = 0; i < n; i++) {
        if (*s)
            b[i] = *s++;
        else
            b[i] = ' ';
    }
    if (*s && n > 6)                    /* V2 R02: a text that does not fit ends with ... */
        b[n - 1] = b[n - 2] = b[n - 3] = '.';
    vwr(y * W + x, (int)b, n);
    return 0;
}

/* highlight a run of cells of one line (into btab: drawn by bsend / show) */
int bclr();
int bsend();
int hmark(y, x1, x2)
int y, x1, x2;
{
    int n;

    if (y < 6 || y > 20)
        return 0;
    for (n = (y - 6) * W + x1; n <= (y - 6) * W + x2; n++)
        btab[n >> 3] |= (char)(0x80 >> (n & 7));
    return 0;
}

int slen(s)
char *s;
{
    int n;

    for (n = 0; s[n]; n++)
        ;
    return n;
}

/* pixel x of column c */
#define PX(c) (16 + 6 * (c))

/* V2: the key buttons (raised, OPL4_SAMPLER style): n labels, state 0 normal, 1 lit (orange), 2 off (flat).
   R08: at rest no button is lit; the button of a pressed key is lit for 0.2 s (kpress / kend). keys() keeps the
   labels, keys, states and x of the bar (all resident: the overlays that drew the bar may be gone). */
static char **klab;
static char *kst;
static char *kkp;
static int kn, kfi, kft;
char *blab[7] = { "SPACE Add", "BS Remove", "ENTER Open/Play", "C Clear", "D Drive", "F1 Play", "ESC Back" };
char bkk[7] = { ' ', 8, 13, 'C', 'D', 0xF1, 27 };
char *hlab[3] = { "UP/DOWN Line", "LEFT/RIGHT Page", "ESC Back" };
char hkk[3] = { 0x1E, 0x1C, 27 };       /* up/down, right/left, ESC */
char kz[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };    /* the states of the BROWSE and HELP buttons: all normal */
static int kxp[8];
static int kbtn(i, s)
int i, s;
{
    int w, x;
    char *q;

    x = kxp[i];
    w = slen(klab[i]) * 6 + 12;
    if (s == 2) {
        rect(x, 197, w, 12, C_BTN);
        rect(x + 1, 198, w - 2, 10, C_BG);
        ink(C_BTN, C_BG);
    } else {
        rect(x, 197, w, 12, s ? C_WHT : C_GRY);
        rect(x + 1, 198, w - 1, 11, C_BLK);
        rect(x + 1, 198, w - 2, 10, s ? C_SEL : C_BTN);
        ink(s ? C_BLK : C_WHT, s ? C_SEL : C_BTN);
    }
    vtxy(x + 6, 199, klab[i]);
    if (s == 0) {                       /* R10: the key name in blue over the white label */
        for (q = klab[i]; *q && *q != ' '; q++)
            ;
        if (*q) {
            *q = 0;
            ink(C_KEY, C_BTN);
            vtxy(x + 6, 199, klab[i]);
            *q = ' ';
        }
    }
    ink(C_WHT, C_BLK);
    return 0;
}

int keys(n, lab, st, kk)
int n;
char **lab;
char *st;
char *kk;
{
    int i, x, tot;

    klab = lab;
    kst = st;
    kkp = kk;
    kn = n;
    kfi = -1;
    rect(2, 195, 508, 15, C_BG);
    tot = 0;
    for (i = 0; i < n; i++)
        tot += slen(lab[i]) * 6 + 12 + 6;
    x = (16 + (480 - tot + 6) / 2) & 0xFFFE;
    for (i = 0; i < n; i++) {
        kxp[i] = x;
        kbtn(i, st[i]);
        x += slen(lab[i]) * 6 + 18;
    }
    return 0;
}

/* R08: the button of key k (kkp: the key of each button; 1Eh = up/down, 1Ch = right/left), -1 = none or off */
static int kidx(k)
int k;
{
    int i;

    if (k >= 'a' && k <= 'z')
        k -= 32;
    if (k == 0x1F || k == 0x1D)
        k--;
    for (i = 0; i < kn; i++)
        if ((kkp[i] & 255) == k)
            return kst[i] == 2 ? -1 : i;
    return -1;
}
/* R08: the lit button back to normal */
static int kend()
{
    if (kfi >= 0)
        kbtn(kfi, kst[kfi]);
    kfi = -1;
    return 0;
}

/* V2: the state word at the right of the status line (columns 68..77), coloured, no highlight. PLAY only. */
int hstate(sub)
char *sub;
{
    int c;

    c = C_LGR;
    if (sub[0] == 'P')
        c = sub[1] == 'L' ? C_GRN : C_YEL;
    else if (sub[0] == 'L')
        c = C_CYN;
    ink(C_WHT, C_BLK);
    vfl(21 * W + 71, ' ', 7);          /* R11: the STATUS panel (columns 70..79) */
    txc(78 - slen(sub), 21, sub, c);
    return 0;
}

/* V2: the title of the song: first line of the MUSIC MIDI panel (row 3) */
int htitle()
{
    txc(2, 3, "Title", C_LBL);
    ink(C_WHT, C_BLK);
    txtn(9, 3, utitle, 38);
    return 0;
}

int bclr(y, x1, x2)
int y, x1, x2;
{
    int n;

    if (y < 6 || y > 20)
        return 0;
    for (n = (y - 6) * W + x1; n <= (y - 6) * W + x2; n++)
        btab[n >> 3] &= (char)~(0x80 >> (n & 7));
    return 0;
}

/* V2: the cells of a row segment are drawn again (highlighted or not) */
int bsend(y, x1, x2)
int y, x1, x2;
{
    vrend(y * W + x1, x2 - x1 + 1);
    return 0;
}

/* ======================================================= PLAY === */
extern char uled[16];                   /* set by the engine at every key-on (MIDIU.C) */
char ledon[16];                  /* the LED state shown on the screen */
int psec, pbar;                  /* clock and bar cells shown */
extern int UGUSE();
extern int ustl, ulate;                 /* engine: voices stolen, worst late poll (jiffies) */
static char vdot[24];                   /* voice dots shown: 0 free, 1 busy */
int vact, vpeak, vstl, vlate;    /* Voices box values shown */
static int pvpk;                        /* peak shown */
char *nonestr = "(none - F2 BROWSE chooses, SPACE plays)";
int updvox();
int mpf0 = 0;                        /* free mapper segments when the program started */
static int quiet;                       /* 1 = V pressed: the channels and the voices are not redrawn while playing (test) */
static int lw;                          /* second of the song when the Late window of 5 s started */
static int updfk();
int loading;                     /* 1 while the file is read (word LOADING) */
int qexit;                       /* 1 = ESC asked "Exit? Y/N" and waits for the answer */
static char *vbar[4] = { "-  ", "\221  ", "\221\222 ", "\221\222\223" };   /* R30: the volume bar, glyphs 91h..93h */
static char *pnbar[4] = { "___", "\224\227\227", "\227\225\227", "\227\227\226" };   /* R30: pan: none, left, centre, right (94h..97h) */
char ppn[16];                   /* R30: pan state shown per channel (0 = none yet) */
int pprg[16], pvl[16];           /* program and volume shown per channel (-1 = none yet) */
int stopmsg;
char pmsg[76];                   /* message of the PLAY status line (errors, queue finished) */
char lerr[76];                   /* the last error of the queue */
int gmfd;                        /* GMNAMES.DAT: 129 names of 24 characters */
/* engine (MIDIU.C = the MIDPLAY4 R05 player with hooks) and its shared state */
extern int MPLAY();
extern int MTALL();
extern char *MTBUF();
extern int OPINIT();
extern int OPSHUT();
extern int PINIT();
extern int PDONE();
extern int UGPRG();
extern int UGGOT();
extern char *alloc();
extern int rsvstk();
extern int getcd();
extern int urs, urd, urp, umtmx;
extern int mpini();
extern int mpall();
extern int mpfre();
extern int mpn();
extern int mpget();
extern int mpofs();
extern int mprdf();
extern int mpput();
extern int UGVOL();
extern int UGPAN();
extern int uabort, upause, unotes, ufmt, utrk, uppq, ubpm, uerr, utotn, udur, ubpm0;
extern int ulagf;
#define TOTAL 300                       /* length of the bar when the file has no length */
int p, run, engine, wantplay, qi;
int qs;                                 /* R14: the ">" of the queue (GRAPH + up/down); stopped it is qi too */
int secs, acc, last, dur;
/* the clock kept as minutes, seconds and bar cells: no divide in the refresh
   (a 16-bit divide is a 16-step library loop; ~200 of them per refresh took
   half of the CPU and starved the engine) */
int smin, ssec, bar, bacc;
char curname[41];                /* name of the song: long name, else NAME.EXT */

/* V2: the pixel rows of the windows. PLAY: MUSIC MIDI rows 3-7, VOICES rows 4-7, CHANNELS rows 10-18,
   status row 21. BROWSE / HELP: rows 4-18 in one panel. */
int setrows(pl)
int pl;
{
    int r;

    for (r = 0; r < 24; r++)
        rowy[r] = 0;
    if (pl) {
        for (r = 3; r < 9; r++)
            rowy[r] = 32 + (r - 3) * 8;
        for (r = 10; r < 20; r++)
            rowy[r] = (r == 10 ? 92 : 96) + (r - 10) * 8;
    } else
        for (r = 4; r < 21; r++)
            rowy[r] = 32 + (r - 4) * 8;
    rowy[21] = 181;
    return 0;
}

/* V2: the key buttons of PLAY (F2 BROWSE and F3 HELP are off while a song plays, as in R34) */
static char *pk0 = "SPACE Play";
static char *pk1 = "SPACE Pause";
static char *plab[6];
static char pst[6];
static char pkk[6] = { ' ', 'P', 'N', 27, 0xF2, 0xF3 };   /* R08: the key of each button */
int pkeys()
{
    int on;

    on = engine && !upause;
    plab[0] = on ? pk1 : pk0;
    pst[0] = 0;                         /* R08: no orange at rest (the pressed key flashes: kflash) */
    plab[1] = "P Prev";
    plab[2] = "N Next";
    plab[3] = engine ? "ESC Stop" : "ESC Exit";
    plab[4] = "F2 Browse";
    plab[5] = "F3 Help";
    pst[1] = pst[2] = pst[3] = 0;
    pst[4] = pst[5] = on ? 2 : 0;
    keys(6, plab, pst, pkk);
    return 0;
}

char *stxt()
{
    if (!engine)
        return "STOPPED";
    if (loading)
        return "LOADING";
    return upause ? "PAUSED" : "PLAYING";
}

/* the LEDs fade: lit for 1-2 refreshes after a key-on, which makes them flicker */
static int tick()
{
    int c;

    for (c = 0; c < 16; c++)
        if (uled[c] > 0)
            uled[c]--;
    return 0;
}

int qline();

int putn();
int putz();

/* "mm:ss" of the clock in b (5 characters) */
int clktxt(b)
char *b;
{
    int i, c;

    putz(b, smin, 2);
    b[2] = ':';
    i = ssec;
    c = 0;
    while (i >= 10) {
        i -= 10;
        c++;
    }
    b[3] = '0' + c;
    b[4] = '0' + i;
    return 0;
}

/* V2: the LED of channel c (a 4 x 4 square, red = lit) between the channel number and the name */
int ledput(c, on)
int c, on;
{
    int x, y;

    x = 5;
    y = 11 + c;
    if (c >= 8) {
        x = 44;
        y = y - 8;
    }
    rect(PX(x) + 1, rowy[y] + 2, 4, 4, on ? C_RED : C_GRY);
    ledon[c] = on;
    return 0;
}

static int pw10[5] = { 10000, 1000, 100, 10, 1 };

/* n right-aligned in w columns (w <= 5) into b, digits by subtraction */
int putn(b, n, w)
char *b;
int n, w;
{
    int i, d, started;

    started = 0;
    for (i = 5 - w; i < 5; i++) {
        d = 0;
        while (n >= pw10[i]) {
            n -= pw10[i];
            d++;
        }
        if (d > 0 || started || i == 4) {
            *b++ = '0' + d;
            started = 1;
        } else
            *b++ = ' ';
    }
    return 0;
}

/* the same with zero padding */
int putz(b, n, w)
char *b;
int n, w;
{
    int i;

    putn(b, n, w);
    for (i = 0; i < w - 1 && b[i] == ' '; i++)
        b[i] = '0';
    return 0;
}

/* appends the decimal number n to the string s */
int catn(s, n)
char *s;
int n;
{
    char t[6];
    int i;

    putn(t, n, 5);
    t[5] = 0;
    for (i = 0; t[i] == ' '; i++)
        ;
    strcat(s, t + i);
    return 0;
}

/* the numbers of the "Format" line (the words are fixed text) */
int fmtnum()
{
    char b[6];

    ink(C_WHT, C_BLK);
    putn(b, ufmt, 1);
    vwr(5 * W + 13, (int)b, 1);
    putn(b, utrk, 2);
    vwr(5 * W + 23, (int)b, 2);
    putn(b, uppq, 5);
    vwr(5 * W + 36, (int)b, 5);
    return 0;
}

/* the name of a GM program (128 = drum kit) from GMNAMES.DAT, 24 characters */
static int gmname(prg, b)
int prg;
char *b;
{
    U32 off;
    int i;

    if (gmfd >= 0) {
        off.lo = prg * 24;
        off.hi = 0;
        if (FIOSEK(gmfd, &off, FIO_SET) == FIO_OK && FIORED(gmfd, b, 24) == 24)
            return 0;
    }
    for (i = 0; i < 24; i++)
        b[i] = ' ';
    strcpy(b, "Program ");
    putn(b + 8, prg + 1, 3);
    return 0;
}

static int nbud;                        /* V2: names that may still be drawn in this refresh */
/* program name, volume bar and pan mark of channel c on its row. A channel shows underscores until the
   song sends its program change / volume; when the song stops the last values stay.
   force = 0 writes only what changed. V2: volume = a bar of 16 pixels, pan = a mark on a line. */
int chrow(c, force)
int c, force;
{
    int x, y, g, v, f, py;
    char b[28];

    if (!engine && !force)
        return 0;
    x = 2;
    y = 11 + c;
    if (c >= 8) {
        x = 41;
        y = y - 8;
    }
    py = rowy[y];
    if (engine) {
        f = UGGOT(c);
        g = (f & 1) ? (c == 9 ? 128 : UGPRG(c)) : -1;
        v = (f & 2) ? UGVOL(c) : -1;
    } else {
        f = 0;
        g = pprg[c];
        v = pvl[c];
    }
    if (g != pprg[c] && !force && nbud <= 0)
        g = pprg[c];                    /* V2: at most nbud names per refresh while playing (disk + pixels) */
    if (force || g != pprg[c]) {
        nbud--;
        if (g >= 0) {
            gmname(g, b);
            ink(C_WHT, C_BLK);
            vwr(y * W + x + 5, (int)b, 24);
        } else {
            ink(C_GRY, C_BLK);
            vfl(y * W + x + 5, '_', 24);
        }
        pprg[c] = g;
    }
    if (force || v != pvl[c]) {
        rect(PX(x + 30), py + 2, 16, 4, C_GRY);
        if (v > 0)
            rect(PX(x + 30), py + 2, (v >> 3) + 1, 4, v > 110 ? C_ORG : C_GRN);
        pvl[c] = v;
    }
    if (engine)                         /* pan 0..127 -> 1..16 (0 = none until the channel is active) */
        v = (f & 3) ? (UGPAN(c) >> 3) + 1 : 0;
    else
        v = ppn[c];
    if (force || v != ppn[c]) {
        rect(PX(x + 34), py + 1, 20, 6, C_BLK);
        rect(PX(x + 34), py + 3, 20, 2, C_GRY);
        if (v > 0)
            rect(PX(x + 34) + v - 1, py + 1, 3, 6, C_LBL);
        ppn[c] = v;
    }
    return 0;
}

/* V2: the stereo VU in the VOICES panel (rows 6 and 7): 23 segments, level shown per side */
int vul[2];
int vuseg(s, i, on)
int s, i, on;
{
    int c;

    c = C_GRY;
    if (on)
        c = i >= 21 ? C_RED : (i >= 18 ? C_ORG : (i >= 13 ? C_YEL : C_GRN));
    rect(PX(54) + i * 6, rowy[6 + s] + 1, 4, 6, c);
    return 0;
}

/* ===================================================== BROWSE === */
#define ROWS 15                         /* R03: 15 rows (6-20): the panel had room for 2 more */
#define QW 64                           /* bytes of a queue path (MSX-DOS paths have up to 63 characters) */
#define PMAX 62                         /* longest "path\name" accepted */
static char wname[ROWS][13];            /* the window: NAME.EXT of the rows on the screen, read from the directory */
static int wsize[ROWS];                 /* KB */
static char wdir[ROWS];                 /* 1 = folder */
int wt;                          /* index (in the folder) of the entry in row 0 of the window */
static int dseg = -1;                  /* mapper segment with the entries of the folder */
static int dup;                        /* 1 = the folder has the '..' entry (index 0, not stored) */
int nd;                          /* entries that are folders (the ".." included) */
int nf;                          /* entries of the folder: nd + the .MID files */
static int bgo;                         /* ENTER on a file: it is played (handle() starts it) */
static char spath[QW];                  /* R06: the single file of ENTER (not in the queue); its long name = slot 1038 */
static int sgl, sglw;                   /* R06: 1 = playq plays spath; sglw = the next playq plays it */
static int dsel;                        /* 1 = D pressed: the next key is a drive letter */
static char cpath[64];                  /* current folder, e.g. A:\MIDI (root = A:) */
char qpath[14][QW];              /* the queue keeps full paths (R05: 14 entries = the rows of the Queue box) */
char qbad[14];                   /* 1 = this item of the queue failed when it was played */
static int qfull, qlong;                /* what refused a file in qput: queue full, path too long */
static char fbuf[64];                   /* MSX-DOS 2 find entry buffer */
int npl;
int cur = 1;
int top;
static char msg[76] = "SPACE adds, GRAPH+arrows move >, BS removes, ENTER plays, F3 help";
/* what a key changed in the BROWSE panel: 1 list rows, 2 queue box, 4 message, 8 path */
int bfl;
static int bcur, btop;               /* cursor and first row before the key */
static int setmsg(s)
char *s;
{
    int i;

    for (i = 0; i < 74 && s[i]; i++)
        msg[i] = s[i];
    msg[i] = 0;
    bfl |= 4;
    return 0;
}

/* last component of a path */
char *bname(s)
char *s;
{
    char *p;

    p = s;
    while (*s) {
        if (*s == '\\')
            p = s + 1;
        s++;
    }
    return p;
}

/* the folder is read ONCE (one pass with the find calls) into a segment of the memory mapper:
   16 bytes per entry (name 13, 1 = folder, size in KB 2 bytes). Folders from offset 0 (128 at most),
   .MID files from offset 2048 (896 at most). Rolling the list only copies 13 entries. */
#define DFILES 2048

static int ismid(n)
char *n;
{
    int l;

    l = slen(n);
    return l > 4 && n[l - 4] == '.' && n[l - 3] == 'M' && n[l - 2] == 'I' && n[l - 1] == 'D';
}

/* the entry of the last find call (fbuf) into the segment at off */
static int dput(off, isdir)
int off, isdir;
{
    char e[16];
    int i, kb;

    for (i = 0; i < 13; i++)
        e[i] = 0;
    for (i = 0; i < 12 && fbuf[1 + i]; i++)
        e[i] = fbuf[1 + i];
    e[13] = isdir;
    kb = isdir ? 0 : (((fbuf[22] & 255) >> 2) | ((fbuf[23] & 255) << 6));
    e[14] = kb;
    e[15] = kb >> 8;
    mpn(16);
    mpput(dseg, off, (int)e);
    return 0;
}

/* V2 R02: long names (40 bytes each) in 3 mapper segments: slot n = folder n, 128 + n = .MID file n,
   1024 + k = item k of the queue. A segment that could not be allocated = no long names there. */
int lseg[3];
int lfnput(s, nm)
int s;
char *nm;
{
    int g;

    g = lseg[s / 409];
    if (g >= 0) {
        mpn(40);
        mpput(g, (s % 409) * 40, (int)nm);
    }
    return 0;
}

char *lfnget(s, b)
int s;
char *b;
{
    int g;

    b[0] = 0;
    g = lseg[s / 409];
    if (g >= 0) {
        mpn(40);
        mpget(g, (s % 409) * 40, (int)b);
        b[39] = 0;
        if (b[38])                      /* 39 characters: the name was probably cut */
            b[36] = b[37] = b[38] = '.';
    }
    return b;
}

/* the slot of entry i of the folder (-1 = "..") */
static int lslot(i)
int i;
{
    if (i < nd)
        return dup && i == 0 ? -1 : i - dup;
    return 128 + i - nd;
}

/* the name of queue item k: its long name, else NAME.EXT */
static char *qnm(k, b)
int k;
char *b;
{
    if (sgl) {                          /* R06: the single file */
        lfnget(1038, b);
        if (b[0] == 0)
            strcpy(b, bname(spath));
        return b;
    }
    lfnget(1024 + k, b);
    if (b[0] == 0)
        strcpy(b, bname(qpath[k]));
    return b;
}

/* the window: the ROWS entries from index t of the folder */
static int wload(t)
int t;
{
    int r, idx, off, lo, hi;
    char e[16];

    wt = t;
    for (r = 0; r < ROWS; r++) {
        wname[r][0] = 0;
        wdir[r] = 0;
        wsize[r] = 0;
        idx = t + r;
        if (idx >= nf)
            continue;
        if (dup && idx == 0) {
            strcpy(wname[r], "..");
            wdir[r] = 1;
            continue;
        }
        if (idx < nd)
            off = (idx - dup) * 16;
        else
            off = DFILES + (idx - nd) * 16;
        mpn(16);
        mpget(dseg, off, (int)e);
        strcpy(wname[r], e);
        wdir[r] = e[13];
        lo = e[14];
        hi = e[15];
        lo &= 255;
        hi &= 255;
        wsize[r] = lo + hi * 256;
    }
    return 0;
}

/* the window follows the first row of the list */
static int wsync()
{
    if (wt != top)
        wload(top);
    return 0;
}

/* a new folder: one pass over it into the segment, first window (the marks live in the queue and stay) */
static int loaddir()
{
    int r, d, f;
    char *hp;
    char spec[72];

    dup = slen(cpath) > 2 ? 1 : 0;
    d = 0;
    f = 0;
    strcpy(spec, cpath);
    strcat(spec, "\\*.*");
    r = ffirst(spec, (int)fbuf, 0x10);
    while (r == 0) {
        if (fbuf[14] & 0x10) {
            if (fbuf[1] != '.' && d < 128) {
                dput(d * 16, 1);
                d++;
            }
        } else if (ismid(fbuf + 1) && f < 896) {
            dput(DFILES + f * 16, 0);
            f++;
        }
        r = fnext((int)fbuf);
    }
    nd = dup + d;
    nf = nd + f;
    spec[0] = 0;                        /* V2 R02: the long names (slots without one stay empty) */
    for (r = 0; r < f; r++)
        lfnput(128 + r, spec);
    for (r = 0; r < d; r++)
        lfnput(r, spec);
    hp = MTBUF();                       /* R04: the track slots (3.5 KB) are free while no song is loaded: no heap block
                                           (on the Expert3, TPA D606h, alloc(640) went past the TPA and crashed the DOS) */
    if (hp && !engine && umtmx >= 5)    /* sector 512 + FIB 64 + long name 41 = 617 bytes; paused: 8.3 names */
        lfnscan(cpath, hp);
    cur = (dup && nf > 1) ? 1 : 0;
    top = 0;
    wload(0);
    return 0;
}
/* R30: the browser starts in the current folder of the DOS (where the program was called): no .CFG, no fixed folder.
   getcd writes "X:\" before it asks the DOS, so if the path call fails the root of the current drive is used */
static int inidir()
{
    char wd[68];
    int n;

    wd[3] = 0;
    getcd(wd);
    n = slen(wd);
    if (n == 3)
        wd[2] = 0;                      /* the root: "A:\" of the DOS is "A:" in cpath */
    else if (wd[n - 1] == '\\')
        wd[n - 1] = 0;
    strcpy(cpath, wd);
    return 0;
}
/* ENTER on a folder: down into it, or up for ".." (the entry is in the window) */
static int enterdir()
{
    int n;
    char *nm;

    nm = wname[cur - top];
    if (nm[0] == '.') {
        n = slen(cpath);
        while (n > 2 && cpath[n - 1] != '\\')
            n--;
        if (n > 2)
            cpath[n - 1] = 0;
        else
            cpath[2] = 0;
    } else {
        if (slen(cpath) + slen(nm) + 1 > PMAX) {
            setmsg("Path too long");
            return 0;
        }
        strcat(cpath, "\\");
        strcat(cpath, nm);
    }
    loaddir();
    bfl |= 9;
    setmsg("Folder changed");
    return 0;
}
/* D asks for a drive letter (A to H). The drives are NOT enumerated: any DOS call
   that does it (login vector 18h, select disk 0Eh) makes MSX-DOS 2 test every
   drive and ask "Not ready reading drive C: Abort or Retry?" for the ones
   without a disk. The chosen drive is probed with a find; if it fails the
   previous folder stays. A chosen drive without a disk still makes MSX-DOS ask
   (a handler that avoids it would need a non-local exit from the DOS error
   path: not used). */
static int askdrive()
{
    setmsg("Drive letter (A-H), ESC cancels");
    dsel = 1;
    return 0;
}

static int gotodrive(k)
int k;
{
    int d, r;
    char spec[8];

    dsel = 0;
    if (k >= 'a' && k <= 'z')
        k = k - 32;
    d = k - 'A';
    if (k == 27) {
        setmsg("Drive change cancelled");
        return 1;
    }
    if (d < 0 || d > 7) {
        setmsg("That drive letter is not valid");
        return 1;
    }
    spec[0] = k;
    spec[1] = ':';
    spec[2] = '\\';
    spec[3] = '*';
    spec[4] = '.';
    spec[5] = '*';
    spec[6] = 0;
    r = ffirst(spec, (int)fbuf, 0x10);
    if (r != 0 && r != 0xD7) {
        setmsg("That drive is not available");
        return 1;
    }
    cpath[0] = k;
    cpath[1] = ':';
    cpath[2] = 0;
    loaddir();
    bfl |= 9;
    setmsg("Drive changed");
    return 1;
}
/* scroll rule of the list: the cursor stays inside the 13 rows */
int bscroll()
{
    top = cur - cur % ROWS;             /* R14: pages, no scrolling */
    wsync();                            /* the rows of the window are the ones of the list from top */
    return 0;
}

/* the selection bar of list row r: only its blink bits (UFTP hilite) */
static int brbar(r, on)
int r, on;
{
    int y;

    y = 6 + r;
    bclr(y, 2, 47);
    if (on)
        hmark(y, 2, 47);
    bsend(y, 2, 47);
    return 0;
}

/* the text of list row r (V2: no queue marks; name from column 2, size / <DIR> right aligned at column 47) */
int brtxt(r)
int r;
{
    int i, y, s;
    char num[12];
    char lb[41];

    i = top + r;
    y = 6 + r;
    ink(C_WHT, C_BLK);
    if (i >= nf) {
        vfl(y * W + 2, ' ', 46);
        return 0;
    }
    s = lslot(i);
    if (s < 0 || !lfnget(s, lb)[0])
        strcpy(lb, wname[r]);
    if (wdir[r]) {
        ink(C_YEL, C_BLK);
        txtn(2, y, lb, 40);
        txt(42, y, " <DIR>");
    } else {
        txtn(2, y, lb, 40);
        putn(num, wsize[r], 5);
        num[5] = 'K';
        num[6] = 0;
        ink(C_CYN, C_BLK);
        txt(42, y, num);
    }
    return 0;
}

int bpath()
{
    int n;

    ink(C_CYN, C_BLK);
    n = slen(cpath);
    vfl(4 * W + 8, ' ', 27);
    if (n > 26) {
        txt(8, 4, "...");
        txt(11, 4, cpath + n - 23);
    } else {
        txt(8, 4, cpath);
        if (n == 2)
            txt(10, 4, "\\");
    }
    return 0;
}

/* the queue rows and the two counters */
static int bqn;                         /* R08: rows of the QUEUE box with an item on the screen (draw() sets 0) */
int bqueue()
{
    int r;
    char num[12];
    char lb[41];

    for (r = 0; r < 14; r++) {
        if (r >= npl && r >= bqn)
            continue;                   /* R08: blank before and after: not drawn again */
        ink(C_WHT, C_BLK);
        vfl((6 + r) * W + 51, ' ', 27);
        if (r < npl) {
            if (r == qs)
                txc(51, 6 + r, ">", C_SEL);   /* the selected / playing item */
            putz(num, r + 1, 2);
            num[2] = ' ';
            num[3] = qbad[r] ? '!' : ' ';
            num[4] = 0;
            txc(52, 6 + r, num, qbad[r] ? C_RED : C_LGR);
            ink(C_WHT, C_BLK);
            txtn(56, 6 + r, qnm(r, lb), 22);
        }
    }
    bqn = npl;
    txc(52, 22, "Queue", C_LBL);       /* R14: row 22 = near the bottom of the panel (UIPOB.C) */
    ink(C_WHT, C_BLK);
    strcpy(num, "   of 14");
    putn(num, npl, 2);
    num[2] = ' ';
    txt(58, 22, num);
    return 0;
}

/* R14: "Page n/m" in the right panel of the message line */
int bpage()
{
    char num[16];

    strcpy(num, "Page ");
    catn(num, top / ROWS + 1);
    strcat(num, "/");
    catn(num, nf > 0 ? (nf - 1) / ROWS + 1 : 1);
    rect(432, 181, 62, 8, C_BLK);
    ink(C_WHT, C_BLK);
    vtxy((463 - slen(num) * 3) & 0xFFFE, 181, num);
    return 0;
}

int bmsg()
{
    ink(C_WHT, C_BLK);
    vfl(21 * W + 2, ' ', 66);
    txt(2, 21, msg);
    return 0;
}

/* after a key, as UFTP pnmove: bar off, scroll one row inside the VRAM and draw only the
   row that enters, bar on; the whole list only for a jump or a new folder */
static int updbrowse()
{
    int r;

    bscroll();
    if ((bfl & 1) || top != btop) {     /* V2: the highlight bits first, then each row is drawn once */
        for (r = 0; r < ROWS; r++) {
            bclr(6 + r, 2, 47);
            if (top + r == cur)
                hmark(6 + r, 2, 47);
            brtxt(r);
        }
        bpage();
    } else {
        r = bcur - top;
        if (r >= 0 && r < ROWS)
            brbar(r, 0);                /* R07: the row is in the copy already: no brtxt (it drew it twice) */
        brbar(cur - top, 1);
    }
    if (bfl & 8)
        bpath();
    if (bfl & 2)
        bqueue();

    if (bfl & 4)
        bmsg();
    bfl = 0;
    return 0;
}

/* adds cpath\name to the queue: 1 = added, 0 = refused (queue full or path too long: qfull, qlong) */
static int qput(name)
char *name;
{
    char lb[41];

    if (npl >= 14) {
        qfull = 1;
        return 0;
    }
    if (slen(cpath) + slen(name) + 1 > PMAX) {
        qlong = 1;
        return 0;
    }
    strcpy(qpath[npl], cpath);
    strcat(qpath[npl], "\\");
    strcat(qpath[npl], name);
    lfnput(1024 + npl, lfnget(lslot(cur), lb));   /* V2 R02: the long name goes with it */
    qbad[npl] = 0;
    npl++;
    return 1;
}

/* takes item i out of the queue; the next ones move up */
static int qdel(i)
int i;
{
    int k;
    char lb[41];

    for (k = i; k + 1 < npl; k++) {
        lfnput(1024 + k, lfnget(1025 + k, lb));
        strcpy(qpath[k], qpath[k + 1]);
        qbad[k] = qbad[k + 1];
    }
    npl--;
    if (i < qi)
        qi--;
    if (qi >= npl)
        qi = npl > 0 ? npl - 1 : 0;
    if (qs >= npl)
        qs = npl > 0 ? npl - 1 : 0;
    return 0;
}

/* SPACE on a file: marks it (it goes to the end of the queue) or unmarks it (it leaves the queue) */
static int qmark(name)
char *name;
{
    int i;

    char b[64];

    qfull = 0;
    qlong = 0;
    i = 0;
    if (qput(name)) {                   /* V2: SPACE always adds (the same file may be queued again) */
        qnm(npl - 1, b);
        strcat(b, " added to the queue (");
        catn(b, npl);
        strcat(b, ")");
        setmsg(b);
    } else
        setmsg(qfull ? "Queue full (14 files)" : "Path too long");
    bfl |= 2;                       /* R08: only the queue (the list has no marks since V2) */
    return 0;
}

/* R06: the file under the bar as the single file (spath, long name in slot 1038); 0 = path too long */
static int sglset()
{
    char lb[41];

    if (slen(cpath) + slen(wname[cur - top]) + 1 > PMAX)
        return 0;
    strcpy(spath, cpath);
    strcat(spath, "\\");
    strcat(spath, wname[cur - top]);
    lfnput(1038, lfnget(lslot(cur), lb));
    return 1;
}

/* R06: ENTER on a file plays THAT file, alone; the queue is not touched (only SPACE adds to it) */
static int bplay()
{
    if (npl == 0 && !sglset()) {        /* R07: with files in the queue, ENTER plays the queue */
        setmsg("Path too long");
        return 0;
    }
    bgo = 1;
    return 0;
}

/* a letter: the bar goes to the next entry (in the order of the folder) whose name starts with it */
static int jumpto(c)
int c;
{
    int n, idx, off, k;
    char e[16];

    if (c >= 'a' && c <= 'z')
        c = c - 32;
    for (n = 1; n < nf; n++) {
        idx = cur + n;
        if (idx >= nf)
            idx = idx - nf;
        if (dup && idx == 0)
            continue;
        if (idx < nd)
            off = (idx - dup) * 16;
        else
            off = DFILES + (idx - nd) * 16;
        mpn(2);
        mpget(dseg, off, (int)e);
        k = e[0];
        if (k >= 'a' && k <= 'z')
            k = k - 32;
        if (k == c) {
            cur = idx;
            bfl |= 1;
            return 1;
        }
    }
    return 0;
}

/* returns 1 when the key was used */
/* R14: moves the ">" by d: only the two marks are drawn */
static int qmove(d)
int d;
{
    d += qs;
    if (d >= 0 && d < npl) {
        txc(51, 6 + qs, " ", C_SEL);
        qs = d;
        txc(51, 6 + qs, ">", C_SEL);
        if (!engine)
            qi = d;
    }
    return 0;
}

static int brkey(k)
int k;
{

    if (dsel)
        return gotodrive(k);
    if ((k == 30 || k == 31) && !(*(char *)0xFBEB & 4))
        return qmove(k == 30 ? -1 : 1);     /* R14: GRAPH + up/down */
    if (k == 28 || k == 29) {           /* RIGHT / LEFT: a page */
        cur += k == 28 ? ROWS : -ROWS;
        if (cur >= nf)
            cur = nf - 1;
        if (cur < 0)
            cur = 0;
    } else if (k == 11)
        cur = 0;                        /* HOME: the first entry */
    else if (k == 24)
        cur = nf > 0 ? nf - 1 : 0;      /* SELECT: the last entry (the MSX has no END key) */
    else if (k == 31 && cur < nf - 1)
        cur++;
    else if (k == 30 && cur > 0)
        cur--;
    else if (k == 32) {
        if (cur >= nd)
            qmark(wname[cur - top]);
        if (cur < nf - 1)
            cur++;
    } else if (k == 8) {                /* R14: BS takes the marked item out; the song being played is locked */
        if (npl > 0 && !(engine && !sgl && qs == qi)) {
            qdel(qs);
            setmsg("Removed from the queue");
        } else
            setmsg(npl > 0 ? "That song is playing: locked" : "The queue is empty");
        bfl |= 2;                       /* R08: only the queue (the list has no marks since V2) */
    } else if (k == 'c' || k == 'C') {
        npl = 0;
        qi = 0;
        qs = 0;
        bfl |= 2;                       /* R08: only the queue (the list has no marks since V2) */
        setmsg("Queue cleared");
    } else if (k == 13) {
        if (cur < nd)
            enterdir();
        else
            bplay();
    } else if (k == 'd' || k == 'D')
        askdrive();
    else if ((k >= 'a' && k <= 'z') || (k >= 'A' && k <= 'Z'))
        jumpto(k);
    else
        return 0;
    return 1;
}
/* ==================================================== SETTINGS === */



/* MIDPLAY4.CFG: one line "W<window scheme>H<highlight scheme>G<gain, 2 digits>" (G is optional; anything after it is ignored) */
extern int opgain;



/* ======================================================= main === */
#define FNKSTR ((char *)0xF87F)
/* R03: the F-key texts of the DOS are kept in the VRAM (page 0, row 236 = 0EC00h), not in 160 bytes of RAM */
extern int vraw(), vrd();

static int draw(p)
int p;
{
    vfrz(1);                            /* the old window stays on the screen while the new one is drawn */
    bqn = 0;                            /* R08: the QUEUE box is drawn empty first */
    bgload(p);                          /* R10: turns the display on and paints the fixed layer */
    if (p == 0)
        drawplay();
    else if (p == 1)
        drawbrowse();
    else if (p == 3) {
        setrows(0);
        drawhelp();
    }
    vwait();
    vscr(1);
    vfrz(0);
    return 0;
}

/* JIFFY (FC9Eh) is a 16-bit counter bumped by the ISR: read until stable */
static int jiffy()
{
    unsigned *jp;
    unsigned a, b;

    jp = (unsigned *)0xFC9E;
    do {
        a = *jp;
        b = *jp;
    } while (a != b);
    return a;
}

static int keyready()
{
    return *(unsigned *)0xF3FA != *(unsigned *)0xF3F8;
}

/* next key from the BIOS keyboard buffer (FBF0h..FC17h): GETPNT F3FAh is the
   read pointer, PUTPNT F3F8h the write pointer; the ISR fills the buffer */
static int getkey()
{
    unsigned *hd, *tl;
    char *p;
    int c;

    hd = (unsigned *)0xF3FA;            /* GETPNT: read pointer */
    tl = (unsigned *)0xF3F8;            /* PUTPNT: write pointer */
    while (*hd == *tl)
        ;
    p = (char *)*hd;
    c = *p & 255;
    *hd = *hd + 1;
    if (*hd >= 0xFC18)
        *hd = 0xFBF0;
    return c;
}

/* V2: the VOICES panel: 24 dots (big green = busy voice, small grey = free), the count in the title
   strip, and the stereo VU from the channels that had a key-on (uled): volume shown on the side of
   its pan (centre = both). Each dot / segment is drawn only when it changed. */
/* R03: the dots and the count (part 6 of the refresh) */
int upddot(force)
int force;
{
    int i, n, ms, x, y;
    char b[8];

    n = 0;
    for (i = 0; i < 24; i++) {
        ms = UGUSE(i) != 0;
        n = n + ms;
        if (force || ms != vdot[i]) {
            x = PX(53 + (i % 12) * 2);
            y = rowy[4 + i / 12] - 4;   /* R08: 4 pixels up, inside the frame (UIPOD.C) */
            rect(x, y + 1, 6, 6, C_BLK);
            if (ms)
                rect(x + 1, y + 2, 4, 4, C_GRN);
            else
                rect(x + 2, y + 3, 2, 2, C_GRY);
            vdot[i] = ms;
        }
    }
    return 0;
}

/* R03: the stereo VU (part 7 of the refresh) */
int updvu()
{
    int i, c, v, s, lv[2];

    lv[0] = lv[1] = 0;
    if (engine && !upause)
        for (c = 0; c < 16; c++)
            if (uled[c] > 0) {
                v = pvl[c] >= 0 ? pvl[c] : 100;
                if (ppn[c] == 0 || ppn[c] <= 10)    /* R03: pan 0-79 = left, 56-127 = right: the centre on both */
                    lv[0] += v;
                if (ppn[c] == 0 || ppn[c] >= 8)
                    lv[1] += v;
            }
    for (s = 0; s < 2; s++) {
        v = lv[s] >> 5;
        if (v > 23)
            v = 23;
        if (v > vul[s]) {
            for (i = vul[s]; i < v; i++)
                vuseg(s, i, 1);
            vul[s] = v;
        } else if (vul[s] > v) {             /* falls 1 segment per refresh (about 7 per second) */
            vul[s]--;
            vuseg(s, vul[s], 0);
        }
    }
    return 0;
}

int updvox(force)
int force;
{
    upddot(force);
    return updvu();
}

/* ---- PLAY panel refresh. During the music only these fields are rewritten, each one
   only when its value changed: Time and the progress bar, the 16 LEDs, the channels, the voices. ---- */
/* R05: the progress bar of the PLAY: straight into the VDP variables, no rect4 */
int pbarr(w, c)
int w, c;
{
    if (w <= 0)
        return 0;
    vrx = PX(20);
    vry = rowy[7];
    vry += 2;
    vrw = w;
    vrh = 4;
    vrc = c;
    vbox();
    return 0;
}

static int uph;                         /* R03: the next part of the refresh */
static int updplay(force)
int force;
{
    int c, i;
    char b[8];

    if (!force) {                       /* R03: one small part per jiffy (8 parts): the MIDI engine waits less */
        c = uph;
        uph = (uph + 1) & 7;
        if (c == 1) {
            for (c = 0; c < 16; c++)
                if ((uled[c] > 0) != ledon[c])
                    ledput(c, uled[c] > 0);
        } else if (c >= 2 && c <= 5) {
            if (!quiet) {
                nbud = 1;
                i = (c - 2) * 4;
                for (c = i; c < i + 4; c++)
                    chrow(c, 0);
            }
        } else if (c == 6) {
            if (!quiet)
                upddot(0);
        } else if (c == 7) {
            if (!quiet)
                updvu();
        }
        if (c != 0)
            return 0;
    }
    if (secs < 3)
        ulate = 0;
    else if (secs - lw >= 5 || secs < lw) {
        lw = secs;
        ulate = 0;
    }
    if (force || secs != psec) {
        clktxt(b);
        ink(C_CYN, C_BLK);
        vwr(7 * W + 9, (int)b, 5);
        psec = secs;
    }
    if (force || bar != pbar) {
        if (force || bar < pbar)        /* R05: the bar without arguments: through rect4 its y arrived wrong here
                                           (MSX-C) and the bar was drawn into the font atlas = the green blocks */
            pbarr(168, C_GRY);
        pbarr(bar * 6, C_GRN);
        pbar = bar;
    }
    if (!force)
        return 0;
    nbud = 2;
    for (c = 0; c < 16; c++) {
        if (force || (uled[c] > 0) != ledon[c])
            ledput(c, uled[c] > 0);
        if (!quiet)
            chrow(c, force);
    }
    if (!quiet)
        updvox(force);
    return 0;
}

/* a message of the status box: at most 66 columns, the state word owns the rest */
static int qtxt(s)
char *s;
{
    char t[68];
    int i;

    for (i = 0; i < 66 && s[i]; i++)
        t[i] = s[i];
    t[i] = 0;
    txt(2, 21, t);
    return 0;
}

/* the line of the status box */
int qline()
{
    char b[72];
    char lb[41];

    ink(C_WHT, C_BLK);
    vfl(21 * W + 2, ' ', 66);           /* the state word owns columns 68..77 */
    if (qexit) {
        txt(2, 21, "Exit MIDPLAY4? Y/N (ENTER = N)");
        return 0;
    }
    if (!engine) {
        if (pmsg[0])
            qtxt(pmsg);
        else if (npl > 0) {
            strcpy(b, "Queue ");
            catn(b, qi + 1);
            strcat(b, " of ");
            catn(b, npl);
            strcat(b, "   selected: ");
            strcat(b, qnm(qi, lb));
            qtxt(b);
        } else
            qtxt("SPACE plays the queue (empty: the file under the BROWSE bar)");
        return 0;
    }
    if (sgl) {                          /* R06: a single file (ENTER in BROWSE): no queue numbers */
        strcpy(b, upause ? "Paused - SPACE to continue   (single file)" : "Single file (not in the queue)");
        qtxt(b);
        return 0;
    }
    if (upause)
        strcpy(b, "Paused - SPACE to continue   Queue ");
    else
        strcpy(b, "Queue ");
    catn(b, qi + 1);
    strcat(b, " of ");
    catn(b, npl);
    if (!upause) {
        strcat(b, "   next: ");
        strcat(b, qi + 1 < npl ? qnm(qi + 1, lb) : "(end)");
    }
    qtxt(b);
    return 0;
}

/* V2: the key buttons and the state follow engine / pause */
static int updfk()
{
    if (p == 0)
        pkeys();
    return 0;
}

static int updesc()
{
    return updfk();
}

/* pause / resume: only the state word of the header and the status line change */
static int updstate()
{
    hstate(stxt());
    qline();
    updfk();
    return 0;
}

/* a new song of the queue: the file lines, the queue line and the fields */
static int updsong()
{
    char num[40];

    ink(C_WHT, C_BLK);
    txtn(9, 4, curname[0] ? curname : nonestr, 38);
    fmtnum();
    ink(C_WHT, C_BLK);
    putn(num, ubpm0, 3);
    vwr(6 * W + 9, (int)num, 3);
    putn(num, utotn, 5);
    vwr(6 * W + 31, (int)num, 5);
    htitle();
    qline();
    updplay(1);
    updfk();                            /* V2: the buttons follow the new song (after N / P / the end of a song) */
    return 0;
}

/* the queue starts: state word, ESC label, file name, status line */
static int ustart()
{
    hstate(stxt());
    updesc();
    ink(C_WHT, C_BLK);
    txtn(9, 4, curname, 38);
    qline();
    return 0;
}

/* the queue ended or was stopped: state word, ESC label, status line, LEDs off */
static int updend()
{
    int c;

    hstate(stxt());
    updesc();
    qline();
    for (c = 0; c < 16; c++)
        if (ledon[c])
            ledput(c, 0);
    return 0;
}

/* P02: the seconds elapsed after "Reading the file ..." in the status line, so a long wait
   does not look like a freeze (the engine polls the UI). Kept small: the heap is tight. */
static int lsec;                        /* seconds since the load began */
static int lacc;                        /* jiffies not yet counted as a second */

/* "reading the file": the scan at open can take a few seconds on a plain Z80 */
int uiscan()
{
    int c;

    for (c = 0; c < 16; c++) {          /* the scan blocks the screen: LEDs off first */
        uled[c] = 0;
        if (p == 0 && ledon[c])
            ledput(c, 0);
    }
    loading = 1;
    utitle[0] = 0;
    lsec = 0;
    lacc = 0;
    last = jiffy();                     /* the count of the seconds starts now */
    if (p == 0) {
        hstate(stxt());
        htitle();
        ink(C_WHT, C_BLK);
        vfl(21 * W + 2, ' ', 66);
        txt(2, 21, "Reading the file ...      s");   /* the seconds go to columns 23..26 (uipoll) */
    }
    return 0;
}

/* ===================================================== HELP === */
#define HLW 76                          /* characters of a line of MIDPLAY4.HLP (records, no CR/LF) */
#define HLR 17                          /* lines on the screen (R05) */
int hfd = -1;                         /* handle of MIDPLAY4.HLP while the Help window is open (the lines are read from the disk) */
int helpseg;                     /* mapper segment with the text, -1 = none */
int hback;                       /* window that opened the help */
int helpnl;                      /* lines loaded */
int helptop;                     /* first line on the screen */
int helperr;                     /* 0 ok, 1 file not found, 2 no free mapper segment */
/* one key of the user: panels, play/pause, stop, next.
   Returns 1 when the whole screen must be redrawn, 2 when only the state changed,
   3 when only the changing parts of the BROWSE panel changed, 0 when nothing
   visible changed. */
static int handle(k)
int k;
{
    int old, r;

    old = p;
    r = 0;
    if (qexit) {                        /* answer of "Exit? Y/N": only Y leaves */
        qexit = 0;
        if (k == 'y' || k == 'Y')
            run = 0;
        return 2;
    }
    if (engine && !upause && (k == 0xF2 || k == 0xF3))
        return 0;                       /* U01: BROWSE and HELP only with the song paused or stopped */
    if (k == 0xF3) {                    /* V2: HELP is F3; R06: the keys 1, 2, 3 have no function */
        if (p == 0 || p == 1) {
            hback = p;
            p = 3;
            helptop = 0;
            helpload();
            r = 1;
        }
    } else if (k == 0xF1 || k == 0xF2) {
        p = k == 0xF1 ? 0 : 1;          /* R06: F1 only goes back to PLAY (no play, no queue) */
        r = (p != old);    } else if (p == 0) {
        if (k == 32) {
            if (engine) {
                upause = !upause;
                r = 2;
            } else
                wantplay = 1;
        } else if (k == 'v' || k == 'V') {      /* test: stop the drawing of channels and voices */
            quiet = !quiet;
            if (!quiet && engine)
                updplay(1);
        } else if (k == 'n' || k == 'N' || k == 'p' || k == 'P') {
            if (engine) {                   /* 2 = next, 3 = previous */
                uabort = (k == 'n' || k == 'N') ? 2 : 3;
                upause = 0;
            } else if (npl > 0) {           /* stopped: only moves the selection */
                if (k == 'n' || k == 'N')
                    qi = qi + 1 < npl ? qi + 1 : 0;
                else if (qi > 0)
                    qi--;
                qs = qi;
                pmsg[0] = 0;
                r = 2;
            }
        } else if (k == 27) {
            if (engine) {
                uabort = 1;
                upause = 0;
            } else {
                qexit = 1;
                r = 2;
            }
        }
    } else if (p == 1) {
        if (k == 27) {
            p = 0;
            r = 1;
        } else {
            bcur = cur;
            btop = top;
            if (brkey(k))
                r = 3;
            if (bgo) {                      /* R06: ENTER on a file: PLAY that file (a paused song is stopped first) */
                bgo = 0;
                p = 0;
                if (engine) {
                    uabort = 1;
                    upause = 0;
                }
                sglw = npl ? 2 : 1;         /* R07: 2 = the queue from its first file, 1 = the file alone */
                wantplay = 1;
                r = 1;
            }
        }
    } else if (p == 3)
        r = helpkey(k);
    return r;
}

/* the engine has read the song: the file lines, the first tempo, the total of
   notes and the length of the song are known now */
int uiopen()
{
    dur = udur > 0 ? udur : TOTAL;
    bacc = 0;
    ulate = 0;
    lw = 0;
    vpeak = 0;
    loading = 0;
    if (p == 0) {
        updsong();
        hstate(stxt());
        htitle();
    }
    return 0;
}

/* called by the main loop and, once per jiffy, by the engine (MESC) */
static int pj;                          /* R03: the jiffy of the last part of the refresh */
int uipoll()
{
    int j, d, r;
    char nb[6];

    if (keyready()) {
        kend();                         /* R08: a lit button goes out first */
        d = getkey();
        r = handle(d);
        if (run) {
            if (r == 1)
                draw(p);
            else if (r == 2 && p == 0)
                updstate();
            else if (r == 3 && p == 1)
                updbrowse();
            if (r != 1 && (kfi = kidx(d)) >= 0) {
                kbtn(kfi, 1);           /* R08: the button of the key is lit for 0.2 s */
                kft = jiffy();
            }
        }
        return 0;
    }
    j = jiffy();
    if (kfi >= 0 && j - kft >= 12)
        kend();
    d = j - last;
    if (d >= 30) {
        last = j;
        if (engine && !upause && !loading) {   /* the clock starts when the music does, not while the file is read */
            acc += d;
            while (acc >= 60) {
                acc -= 60;
                secs++;
                ssec++;
                if (ssec >= 60) {
                    ssec = 0;
                    smin++;
                }
                bacc += 28;
                while (bacc >= dur) {
                    bacc -= dur;
                    if (bar < 28)
                        bar++;
                }
            }
        }
        if (loading) {
            lacc += d;
            while (lacc >= 60) {
                lacc -= 60;
                lsec++;
            }
            if (p == 0) {
                putn(nb, lsec, 4);
                ink(C_WHT, C_BLK);
                vwr(21 * W + 23, (int)nb, 4);
            }
        }
        tick();
    }
    if (j != pj) {                      /* R03: a small part of the PLAY refresh every jiffy */
        pj = j;
        if (p == 0 && (!ulagf || upause || !engine))
            updplay(0);                 /* not while the player is late: the music comes first */
    }
    return 0;
}

/* plays the queue from the selected entry (the first when it was never moved); with an empty
   queue, the file under the BROWSE cursor. The queue stays in memory when the music ends. */
/* R06: the end of playq (moved out of it: the code generator had no room for playq) */
static int pqend(bad, sq)
int bad, sq;
{
    int i;

    engine = 0;
    upause = 0;
    unotes = 0;
    for (i = 0; i < 16; i++)
        uled[i] = 0;
    if (uabort == 1) {
        stopmsg = 1;
        strcpy(pmsg, "Stopped by user");
    } else if (bad > 0) {
        strcpy(pmsg, lerr);
        if (bad > 1) {
            strcat(pmsg, " (");
            catn(pmsg, bad);
            strcat(pmsg, " failed)");
        }
    } else
        strcpy(pmsg, sgl ? "Finished" : "Queue finished");
    if (sgl)
        qi = qs;                        /* R06: the selection of the queue as it was */
    if (qi >= npl || qi < 0)
        qi = 0;                         /* the queue stays in memory; the selection goes back to the first */
    qs = qi;
    sgl = 0;
    setmsg(pmsg);
    if (p == 0)
        updend();
    else if (p == 1) {
        bfl |= 2;
        updbrowse();
    }
    return 0;
}

static int playq()
{
    int i, bad, rc, fail, retry, first, sq;

    bad = 0;
    retry = 0;
    first = 1;
    if (sglw == 2) {                    /* R07: ENTER with files in the queue: from the first one */
        qi = 0;
        sglw = 0;
    }
    sq = qi;
    if (!sglw && npl == 0) {            /* R06: SPACE in PLAY with an empty queue: the file under the BROWSE bar, alone */
        if (nf > 0 && cur >= nd && sglset())
            sglw = 1;
    }
    sgl = sglw;
    sglw = 0;
    if (sgl)
        qi = 0;                         /* the single file is item 0 of a list of 1; the queue selection comes back after */
    if (!sgl && npl == 0) {
        qi = 0;
        if (1) {
            strcpy(pmsg, "Nothing to play: choose a .MID file in BROWSE");
            setmsg(pmsg);
            if (p == 0)
                qline();
            else if (p == 1)
                updbrowse();
            return 0;
        }
    }
    pmsg[0] = 0;
    lerr[0] = 0;
    engine = 1;
    if (qi >= npl || qi < 0)
        qi = 0;
    for (; qi < (sgl ? 1 : npl) && run; qi++) {
        uabort = 0;
        upause = 0;
        stopmsg = 0;
        secs = 0;
        smin = 0;
        ssec = 0;
        bar = 0;
        bacc = 0;
        acc = 0;
        unotes = 0;
        utotn = 0;
        ubpm0 = 120;
        ufmt = 0;
        utrk = 0;
        uppq = 0;
        qnm(qi, curname);
        if (p == 1 && !sgl)
            bqueue();                   /* the > mark follows the song */
        if (p == 0) {
            if (first)
                ustart();
            else
                updsong();
        }
        first = 0;
        if (!sgl) {
            qbad[qi] = 0;
            qs = qi;
        }
        rc = MPLAY(sgl ? spath : qpath[qi]);
        loading = 0;
        fail = 0;
        if (rc >= 0 && uabort == 0 && secs == 0 && unotes == 0) {   /* the song ended at once: say why */
            fail = 1;
        } else if (rc < 0)
            fail = 2;
        if (fail)
            errfn(fail == 2 ? uerr : 0, bname(sgl ? spath : qpath[qi]));
        /* a skipped or failed song leaves voices armed/sounding and the channel
           state set: silence everything and start the OPL4 state from scratch */
        OPSHUT();
        if (OPINIT() != 0) {
            strcpy(lerr, "OPL4 reset failed");
            bad++;
            break;
        }
        if (fail && !retry) {           /* one more try, after the full reset of the engine */
            retry = 1;
            qi--;
            continue;
        }
        retry = 0;
        if (fail) {                     /* a failure is only this item: the queue goes on */
            bad++;
            if (!sgl)
                qbad[qi] = 1;
        }
        if (uabort == 3)                /* previous: qi - 1 after the qi++ of the loop */
            qi = qi > 0 ? qi - 2 : -1;
        else if (uabort == 2 && qi + 1 >= npl)
            qi = -1;                    /* next after the last one: back to the first */
        if (uabort == 1 || (sgl && uabort))
            break;                      /* R06: N / P on the single file: it ends */
    }
    return pqend(bad, sq);
}

/* text on the DOS console, before the UI starts (MSX-C puts() adds only LF) */
static int say(s)
char *s;
{
    while (*s)
        putchar(*s++);
    return 0;
}

/* R07: the start-up failure messages are in overlay 3 (loadcfg with smsg = 1-3): their text costs no resident bytes */
int smsg;
static int stmsg(n)
int n;
{
    smsg = n;
    if (loadcfg() < 0)
        say("MIDPLAY4: cannot start (UI.OVL not found)\r\n");
    smsg = 0;
    return 0;
}

/* ---- R31: overlays (SETTINGS = 1, HELP = 2, loadcfg = 3) ----
   The region OVREG (OVL.MAC) is at 0128h, right after CK. Overlay n is the file UIPOVn.OVL, found like
   PATCH.DAT (current folder, then the folder of the .COM). DRLINK [P0128] writes the image from 0100h,
   so the first OVBASE-0100h bytes are filler and are skipped. The read goes through a buffer on the
   stack: the DOS cannot read straight into pages 0 and 1. */
#define OVBASE 0x0128
extern int ovsz;                        /* bytes of the region (OVL.MAC) */
int ovcur;                              /* overlay now in the region (0 = none) */
/* R04: all the overlays are in UI.OVL (made by OVLPACK.COM): a table of 8 entries (offset, bytes) for the
   overlays 2-9, then their code without the 40 bytes of filler. The table is read once. */
static unsigned ovt[16];
static int ovtok;
int ovld(n)
int n;
{
    char buf[128];
    char *d;
    int h, k, i, len;
    U32 off;

    if (n == ovcur)
        return 0;
    ovcur = 0;
    if (n < 2 || n > 9)
        return -1;
    h = FIOPNP("UI.OVL");
    if (h < 0)
        return -1;
    if (!ovtok) {
        if (FIORED(h, (char *)ovt, 32) != 32) {
            FIOCLS(h);
            return -1;
        }
        ovtok = 1;
    }
    i = (n - 2) * 2;
    off.lo = ovt[i];
    off.hi = 0;
    len = ovt[i + 1];
    if (len > ovsz)                     /* the end of the last 128-byte block is filler */
        len = ovsz;
    if (len <= 0 || FIOSEK(h, &off, FIO_SET) != FIO_OK) {
        FIOCLS(h);
        return -1;
    }
    d = (char *)OVBASE;
    while (len > 0) {
        k = FIORED(h, buf, len > 128 ? 128 : len);
        if (k <= 0) {
            FIOCLS(h);
            return -1;
        }
        for (i = 0; i < k; i++)
            *d++ = buf[i];
        len -= k;
    }
    FIOCLS(h);
    ovcur = n;
    return 0;
}int main()
{
    int k;

    rsvstk(400);                        /* R04: back to 400 (320 left the heap touching the stack) */                      /* R30: the stack needs ~230 bytes below the allocations (measured), not the 1000 default: the rest is heap = track slots */
    smsg = 0;                           /* R07: loadcfg = the normal start (1-3 = a failure message) */
    ovtok = 0;                          /* R04: the table of UI.OVL is read at the first overlay; R08: before any */
    ovcur = 0;                          /* overlay call (PINIT is in overlay 8, the failure messages in overlay 3) */
    mpf0 = mpini();
    if (mpf0 < 1 || (dseg = mpall()) < 0) {
        stmsg(1);
        return 1;
    }
    for (k = 0; k < 3; k++)              /* V2 R02: the long names only with mapper to spare (48 KB), else none */
        lseg[k] = mpf0 >= 12 ? mpall() : -1;
    if (OPINIT() != 0) {
        stmsg(2);
        OPSHUT();
        return 1;
    }
    if (PINIT() != 0) {
        stmsg(3);
        OPSHUT();
        return 1;
    }
    MTALL();                            /* R03: the track slots first (see MIDIU.C) */
    quiet = 0;
    lw = 0;
    gmfd = FIOPNP("GMNAMES.DAT");       /* optional: without it the names are "Program n" */
    oldcol[0] = *(char *)0xF3E9;        /* V2: FORCLR, BAKCLR, BDRCLR of the DOS, back at the exit */
    oldcol[1] = *(char *)0xF3EA;
    oldcol[2] = *(char *)0xF3EB;
    cwin = 5;
    chil = 0;
    loadcfg();                          /* R06: also clears the variables of the panels (moved out of main) */
    last = jiffy();                     /* R06: the clearing of the variables is in loadcfg (overlay 3) */
    inidir();
    loaddir();
    dsel = 0;
    splash();                           /* overlay 8: SCREEN 7, palette, rows 212-255 clear, F-keys (R09: no SPLASH.SC5) */
    hginit();                           /* overlay 6: the hourglass sprites */
    fntld();                            /* FONT.MAC -> the copy at 0E400h (overlay 4) */
    vhl = (C_BLK << 4) | C_WHT;         /* R07: the FILES bar = black letters on white (was on orange C_SEL) */
    p = 1;                              /* the BROWSE is the first window */
    run = 1;
    draw(p);
    while (run) {
        if (wantplay) {
            wantplay = 0;
            playq();
            continue;
        }
        uipoll();
    }
    uexit();                            /* R08: back to the DOS (overlay 8, UIPSP.C) */
    return 0;
}
