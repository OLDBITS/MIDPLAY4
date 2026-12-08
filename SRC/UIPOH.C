/* UIPOH - overlay module (part of the former UIPOV.C: SETTINGS, HELP or the start-up read of MIDPLAY4.CFG),
   moved out of UIP6.C (R31, phase 0: still linked into the program, no overlay yet).
   The variables they share with UIP6.C are ordinary globals there (the "static" was removed);
   the UIP6.C functions they call are exported the same way. */
extern int FIOSEK();
extern int FIORED();
extern int FIOCLS();
extern int FIOPNP();
extern int vwr();
extern int vfl();
extern int umtmx;
#include "REL.H"
#define W 80
#define HLW 76                          /* characters of a line of MIDPLAY4.HLP (records, no CR/LF) */
#define HLR 17                          /* lines on the screen (R05: 17, rows 4-20) */
extern int hback;
extern int helperr;
extern int helpnl;
extern int hfd;
extern int helptop;
extern int mpf0;
extern int p;
extern int header();
extern int txt();
extern int catn();
extern int box_dbl();
extern int box_title();
extern int ink();
extern int keys();
extern char *strcpy();
extern char *strcat();
int helpload()
{
    int fd, got, seg;
    char tmp[HLW];

    if (helpnl > 0)
        return 0;
    helperr = 0;
    fd = FIOPNP("MIDPLAY4.HLP");
    if (fd < 0) {
        helperr = 1;
        return -1;
    }
    seg = 0;                            /* the lines of the file, counted; the file stays open while the Help window is shown */
    while (FIORED(fd, tmp, HLW) == HLW)
        seg++;
    if (seg < 1) {
        FIOCLS(fd);
        helperr = 1;
        return -1;
    }
    hfd = fd;
    helpnl = seg;
    return 0;
}

static int helpshow()
{
    int r, i, k, fd;
    char b[HLW + 2];
    unsigned pos[2];

    ink(4, 1);
    fd = hfd;
    if (fd >= 0) {
        pos[0] = helptop * HLW;
        pos[1] = 0;
        if (FIOSEK(fd, pos, 0) != 0)
            fd = -1;
    }
    for (r = 0; r < HLR; r++) {
        i = helptop + r;
        if (i >= helpnl || fd < 0 || FIORED(fd, b, HLW) != HLW)
            for (k = 0; k < HLW; k++)
                b[k] = ' ';
        vwr((4 + r) * W + 2, (int)b, HLW);
    }
    return 0;
}

extern char *hlab[3];                   /* R08: resident (UIP6.C) */
extern char hkk[3], kz[8];

/* V2: the HELP window in SCREEN 7 (the caller cleared the screen and set the rows) */
int drawhelp()
{
    char b[80];

    ink(4, 1);
    vfl(21 * W + 2, ' ', 76);
    if (helpnl > 0) {
        helpshow();
        strcpy(b, "UP/DOWN, LEFT/RIGHT: scroll  ESC: back  (mapper free ");
        catn(b, mpf0 > 3 ? mpf0 - 3 : 0);
        strcat(b, ", track slots ");
        catn(b, umtmx);
        strcat(b, ")");
        txt(2, 21, b);
    } else
        txt(2, 21, "MIDPLAY4.HLP not found");     /* R03: shorter (the overlay region is smaller) */
    keys(3, hlab, kz, hkk);
    return 0;
}
int helpkey(k)
int k;
{
    int d, t, mx;

    if (k == 27) {
        if (hfd >= 0)
            FIOCLS(hfd);
        hfd = -1;
        helpnl = 0;
        p = hback;
        return 1;
    }
    if (k == 31)
        d = 1;
    else if (k == 30)
        d = -1;
    else if (k == 28)                   /* RIGHT: a page down */
        d = HLR;
    else if (k == 29)                   /* LEFT: a page up */
        d = -HLR;
    else
        return 0;
    mx = helpnl > HLR ? helpnl - HLR : 0;
    t = helptop + d;
    if (t > mx)
        t = mx;
    if (t < 0)
        t = 0;
    if (t != helptop && helpnl > 0) {
        helptop = t;
        helpshow();
    }
    return 0;
}
