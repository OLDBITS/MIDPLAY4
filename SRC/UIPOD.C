/* UIPOD - V2 overlay 5: the fixed parts of the PLAY window (they are drawn only when the
   window is entered). Moved out of UIP6.C to give the heap (= the track slots) its memory back. */
#define W 80
#define ROWS 13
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
extern int pbarr();
extern int vuseg();
extern int updvox();
extern int bpath();
extern int bscroll();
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

static int dyn()
{
    int i;
    char num[20];

    txc(2, 6, "Tempo", C_LBL);
    ink(C_WHT, C_BLK);
    putn(num, ubpm0, 3);
    vwr(6 * W + 9, (int)num, 3);
    txt(13, 6, "BPM");
    txc(25, 6, "Notes", C_LBL);
    ink(C_WHT, C_BLK);
    putn(num, utotn, 5);
    vwr(6 * W + 31, (int)num, 5);
    txc(2, 7, "Time", C_LBL);
    ink(C_CYN, C_BLK);
    clktxt(num);
    vwr(7 * W + 9, (int)num, 5);
    pbarr(168, C_GRY);                  /* R05: the progress bar without rect4 (see UIP6.C) */
    pbarr(bar * 6, C_GRN);
    txc(52, 6, "L", C_GRN);
    txc(52, 7, "R", C_CYN);
    for (i = 0; i < 23; i++) {
        vuseg(0, i, 0);
        vuseg(1, i, 0);
    }
    vul[0] = vul[1] = 0;
    vact = -1;
    updvox(1);
    psec = secs;
    pbar = bar;
    return 0;
}

int drawplay()
{
    int c, x, y;
    char num[4];

    setrows(1);
    htitle();
    txc(2, 4, "File", C_LBL);
    ink(C_WHT, C_BLK);
    txtn(9, 4, curname[0] ? curname : nonestr, 38);
    txc(2, 5, "Format", C_LBL);
    txc(9, 5, "SMF", C_WHT);
    txc(16, 5, "Tracks", C_LBL);
    txc(31, 5, "PPQN", C_LBL);
    fmtnum();
    dyn();
    txc(2, 10, "CH   Program                  Vol Pan", C_LBL);
    txc(41, 10, "CH   Program                  Vol Pan", C_LBL);
    for (c = 0; c < 16; c++) {
        x = 2;
        y = 11 + c;
        if (c >= 8) {
            x = 41;
            y = y - 8;
        }
        putz(num, c + 1, 2);
        ink(c == 9 ? C_ORG : C_LGR, C_BLK);
        vwr(y * W + x, (int)num, 2);
        ledput(c, uled[c] > 0);
        chrow(c, 1);
    }
    qline();
    hstate(stxt());
    pkeys();
    return 0;
}

