/* UIPOL - overlay module (part of the former UIPOV.C: SETTINGS, HELP or the start-up read of MIDPLAY4.CFG),
   moved out of UIP6.C (R31, phase 0: still linked into the program, no overlay yet).
   The variables they share with UIP6.C are ordinary globals there (the "static" was removed);
   the UIP6.C functions they call are exported the same way. */
extern int FIORED();
extern int FIOPEN();
extern int FIOCLS();
extern int opgain;
extern int cwin;
extern int chil;

/* R06: the variables cleared at the start (moved here from main of UIP6.C to give the bytes to the track slots) */
#define QW 64
#define TOTAL 300
extern char uled[16], ledon[16], ppn[16], qbad[14], qpath[14][QW], pmsg[76], lerr[76], curname[41];
extern int pprg[16], pvl[16];
extern int nd, wt, stopmsg, secs, smin, ssec, bar, bacc, acc, dur, psec, pbar, qexit, helpseg, hfd, helpnl, helptop, helperr;
extern int uabort, upause, vpeak, ustl, ulate, bfl, engine, wantplay, unotes, utotn, udur, ubpm0, ufmt, utrk, uppq, ubpm;
extern int npl, qi, loading, nf, top, cur, kx;
extern int smsg, putchar();
int loadcfg()
{
    char b[12];
    int fd, n, k;
    char *s;

    if (smsg) {                         /* R07: a start-up failure message (main of UIP6.C) */
        if (smsg == 1)
            s = "MIDPLAY4: needs a memory mapper with 128K RAM (MSX-DOS 2).\r\n";
        else if (smsg == 2)
            s = "MIDPLAY4: OPL4 (YMF278B + YRW801) not detected.\r\n";
        else
            s = "MIDPLAY4: PATCH.DAT not found (looked in the current folder and in the folder of MIDPLAY4.COM).\r\nCopy PATCH.DAT (and GMNAMES.DAT) to the folder of MIDPLAY4.COM and run it again.\r\n";
        for (; *s; s++)
            putchar(*s);
        return 1;
    }
    /* MSX-C does not clear static variables: set every one used by the panels */
    for (k = 0; k < 14; k++) {
        qpath[k][0] = 0;
        qbad[k] = 0;
    }
    nd = 0;
    wt = -1;
    for (k = 0; k < 16; k++) {
        uled[k] = 0;
        ledon[k] = 0;
        pprg[k] = -1;
        pvl[k] = -1;
        ppn[k] = 0;
    }
    stopmsg = 0;
    pmsg[0] = 0;
    lerr[0] = 0;
    secs = 0;
    smin = 0;
    ssec = 0;
    bar = 0;
    bacc = 0;
    acc = 0;
    dur = TOTAL;
    psec = 0;
    pbar = 0;
    qexit = 0;
    helpseg = -1;
    hfd = -1;
    helpnl = 0;
    helptop = 0;
    helperr = 0;
    uabort = 0;
    upause = 0;
    vpeak = 0;
    ustl = 0;
    ulate = 0;
    bfl = 0;
    curname[0] = 0;
    engine = 0;
    wantplay = 0;
    unotes = 0;
    utotn = 0;
    udur = 0;
    ubpm0 = 120;
    ufmt = 0;
    utrk = 0;
    uppq = 0;
    ubpm = 120;
    npl = 0;
    qi = 0;
    loading = 0;
    nf = 0;
    top = 0;
    cur = 0;
    kx = 1;

    fd = FIOPEN("MIDPLAY4.CFG");
    if (fd < 0)
        return 0;
    n = FIORED(fd, b, 7);
    FIOCLS(fd);
    if (n >= 4 && b[0] == 'W' && b[2] == 'H') {
        if (b[1] >= '0' && b[1] <= '6')
            cwin = b[1] - '0';
        if (b[3] >= '0' && b[3] <= '6')
            chil = b[3] - '0';
    }
    if (n >= 7 && b[4] == 'G' && b[5] >= '0' && b[5] <= '4' && b[6] >= '0' && b[6] <= '9') {
        opgain = (b[5] - '0') * 10 + (b[6] - '0');
        if (opgain > 40)
            opgain = 40;
    }
    return 0;
}
