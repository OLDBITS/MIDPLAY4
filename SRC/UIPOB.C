/* UIPOB - V2 overlay 6: the fixed parts of the BROWSE window (they are drawn only when the
   window is entered). Moved out of UIP6.C to give the heap (= the track slots) its memory back. */
#define W 80
#define ROWS 15
#define C_BLK 1
#define C_LGR 2
#define C_GRY 3
#define C_WHT 4
#define C_GRN 6
#define C_ORG 8
#define C_CYN 10
#define C_LBL 11
#define PX(c) (16 + 6 * (c))
#define rect(x, y, w, h, c) rect4(x, y, w, (h) | ((c) << 12))
extern int setrows();
extern int clr();
extern int header();
extern int box_title();
extern int box_dbl();
extern int htitle();
extern int txc();
extern int ink();
extern int txt();
extern int txtn();
extern int vwr();
extern int fmtnum();
extern int putz();
extern int putn();
extern int ledput();
extern int chrow();
extern int qline();
extern int hstate();
extern char *stxt();
extern int pkeys();
extern int clktxt();
extern int rect4();
extern int vuseg();
extern int updvox();
extern int bpath();
extern int bscroll();
extern int bpage();
extern int hmark();
extern int brtxt();
extern int bqueue();
extern int bmsg();
extern int keys();
extern char curname[16];
extern char *nonestr;
extern char uled[16];
extern char rowy[24];
extern int ubpm0, utotn, bar, secs, psec, pbar, vact, top, cur, bfl;
extern int vul[2];

extern char *blab[7];                   /* R08: the labels and keys of the buttons are resident (UIP6.C): */
extern char bkk[7], kz[8];              /* the button of a pressed key is drawn again after other overlays came in */

/* the fixed parts (panels, titles, labels, keys) and the whole list: only when the window is entered */
int drawbrowse()
{
    int r;

    setrows(0);
    for (r = 6; r < 21; r++)            /* R14: 2 px of room under the line of Name / Size */
        rowy[r] += 2;
    rowy[22] = 165;                     /* R14: the "Queue n of 14" line */
    txc(2, 4, "Path", C_LBL);
    txc(36, 4, "Filter", C_LBL);
    txc(43, 4, "*.MID", C_WHT);
    txc(2, 5, "Name", C_LBL);
    txc(44, 5, "Size", C_LBL);
    rect(PX(0) + 1, 48, PX(50) - PX(0) - 2, 1, C_GRY);    /* after the labels: their 8th row is empty */
    bpath();
    bscroll();
    for (r = 0; r < ROWS; r++) {
        if (top + r == cur)
            hmark(6 + r, 2, 47);
        brtxt(r);
    }
    txc(52, 4, "N\370  Name", C_LBL);       /* R03: N + F8h (the degree sign of FONT.MAC) */
    bqueue();
    bmsg();
    bpage();
    keys(7, blab, kz, bkk);
    bfl = 0;
    return 0;
}

/* the hourglass: 2 sprites 16 x 16 (black, white) in the middle of the screen; shown by vfrz() */
extern int vraw();
static char hgp[64] = {
    0x3F, 0x20, 0x3F, 0x10, 0x17, 0x0B, 0x05, 0x02, 0x02, 0x04, 0x08, 0x10, 0x13, 0x3F, 0x20, 0x3F,
    0xFC, 0x04, 0xFC, 0x08, 0xE8, 0xD0, 0xA0, 0xC0, 0xC0, 0xA0, 0x90, 0x08, 0xC8, 0xFC, 0x04, 0xFC,
    0x00, 0x1F, 0x00, 0x0F, 0x08, 0x04, 0x02, 0x01, 0x01, 0x03, 0x07, 0x0F, 0x0C, 0x00, 0x1F, 0x00,
    0x00, 0xF8, 0x00, 0xF0, 0x10, 0x20, 0x40, 0x00, 0x00, 0x40, 0x60, 0xF0, 0x30, 0x00, 0xF8, 0x00
};
static char hga[9] = { 97, 120, 0, 0, 97, 120, 4, 0, 216 };
static char hgc[32];
int hginit()
{
    int i;

    for (i = 0; i < 32; i++)
        hgc[i] = i < 16 ? 1 : 4;
    vraw(0x1C00, hgp, 64);              /* patterns 0F000h */
    vraw(0x2400, hgc, 32);              /* colours 0F800h */
    vraw(0x2600, hga, 9);               /* attributes 0FA00h */
    *(char *)0xF3E0 |= 2;               /* RG1SAV: 16 x 16 sprites */
    return 0;
}
