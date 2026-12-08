/* UIPSP - V2 overlay 8. R09: the SPLASH.SC5 picture (inherited from VGMPLAY2) is gone; splash() only sets
   SCREEN 7, the V2 palette and the F-keys at start-up. */
extern int FIORED();
extern int FIOCLS();
extern int FIOPNP();
extern int s7on();
extern int vdi();
extern int vei();
extern int outp();

/* R08: overlay 8 also holds what runs once at start-up and at the exit (resident bytes = track slots):
   splash() = SCREEN 7, the V2 palette and the F-keys; pinit8() = PINIT (PATCH.DAT into the mapper,
   moved from PATCHF.C); uexit8() = back to the DOS. Entries: OVH8.MAC; stubs SPLASH, PINIT, UEXIT@ (OVL.MAC). */
extern int vscr();
extern int vwait();
extern int rect4();
extern int vrd();
extern int vraw();
extern int scr0();
extern int OPSHUT();
extern int PDONE();
extern int alloc();
extern int pclr();
extern int mpall();
extern int mpfre();
extern int mpofs();
extern int mprdf();
extern int pfd, pseg, gmfd;
extern char *pool;
extern int *pslot;
extern char oldcol[3];
#define FNKSTR ((char *)0xF87F)
#define rect(x, y, w, h, c) rect4(x, y, w, (h) | ((c) << 12))

static char pals[32] = {               /* as the VDP takes them: R << 4 | B, G */
    0x00, 0, 0x00, 0, 0x55, 5, 0x33, 3, 0x77, 7, 0x22, 2, 0x22, 7, 0x72, 6,
    0x60, 3, 0x50, 0, 0x05, 5, 0x36, 4, 0x13, 1, 0x71, 4, 0x11, 1, 0x17, 5
};
static char palm[32] = {               /* the MSX2 default palette, back at the exit */
    0x00, 0, 0x00, 0, 0x11, 6, 0x33, 7, 0x17, 1, 0x27, 3, 0x51, 1, 0x27, 6,
    0x71, 1, 0x73, 3, 0x61, 6, 0x64, 6, 0x11, 4, 0x65, 2, 0x55, 5, 0x77, 7
};

static int setpal(t)
char *t;
{
    int i;

    vdi();
    outp(0x99, 0);
    outp(0x99, 0x90);                   /* R#16: palette index 0, then 16 entries */
    for (i = 0; i < 32; i++)
        outp(0x9A, t[i]);
    vei();
    return 0;
}
int splash()
{
    int i;
    char *p;

    s7on(7);                            /* SCREEN 7 (CHGMOD), black border, sprites off */
    vscr(0);                            /* on again when the first window is complete */
    setpal(pals);
    rect(0, 212, 512, 44, 0);           /* the cell copy and the font (rows 212-255 of the page 0) */
    vwait();
    vraw(0x1800, FNKSTR, 80);           /* the F-key texts kept in the VRAM (back at the exit), then each F-key */
    vraw(0x1850, FNKSTR + 80, 80);      /* gives its own code (F1 = F1h ...) - was fkinit in UIP6.C */
    for (i = 0; i < 10; i++) {
        p = FNKSTR + i * 16;
        p[0] = (char)(0xF1 + i);
        p[1] = (char)0;
    }
    return 0;
}

/* 0 = PATCH.DAT read into a mapper segment (was PINIT in PATCHF.C) */
int pinit8()
{
    int got;

    pseg = -1;
    pslot = (int *)alloc(129 * 2);
    pool = (char *)alloc(2000);
    if (pslot == 0 || pool == 0)
        return -1;
    pclr();
    pseg = mpall();
    pfd = FIOPNP("PATCH.DAT");
    if (pfd < 0) {
        if (pseg >= 0)
            mpfre(pseg);
        pseg = -1;
        return -1;
    }
    if (pseg < 0)                       /* no free segment (128K machine): PATCH.DAT stays open and is read from the disk */
        return 0;
    mpofs(0);
    got = mprdf(pseg, pfd, 16000);
    FIOCLS(pfd);
    pfd = -1;
    if (got < 129 * 4) {
        mpfre(pseg);
        pseg = -1;
        return -1;
    }
    return 0;
}

/* back to the DOS: MSX2 palette, the DOS colours, the F-keys, then SCREEN 0 (CHGMOD) with the ROM font */
int uexit8()
{
    OPSHUT();
    PDONE();
    if (gmfd >= 0)
        FIOCLS(gmfd);
    setpal(palm);
    *(char *)0xF3E9 = oldcol[0];
    *(char *)0xF3EA = oldcol[1];
    *(char *)0xF3EB = oldcol[2];
    vrd(0x1800, FNKSTR, 80);
    vrd(0x1850, FNKSTR + 80, 80);
    scr0();
    *(char *)0xF3DC = 1;
    *(char *)0xF3DD = 1;
    return 0;
}