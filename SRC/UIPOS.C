/* UIPOS - overlay module (part of the former UIPOV.C: SETTINGS, HELP or the start-up read of MIDPLAY4.CFG),
   moved out of UIP6.C (R31, phase 0: still linked into the program, no overlay yet).
   The variables they share with UIP6.C are ordinary globals there (the "static" was removed);
   the UIP6.C functions they call are exported the same way. */
extern int putchar();
extern int creat();
extern int write();
extern char *strcpy();
extern char *strcat();
extern int outp();
extern int inp();
extern int FIOSEK();
extern int FIORED();
extern int FIOPEN();
extern int FIOCLS();
extern int FIOPNP();
extern int vwr();
extern int vfl();
extern int mpall();
extern int mpfre();
extern int mpofs();
extern int mprdf();
extern int opgain;
extern int mpn();
extern int mpget();
extern int umtmx;
#include "REL.H"
extern int pback;
extern char *smsg;
#define W 80
#define H 24
#define HLW 76                          /* characters of a line of MIDPLAY4.HLP (records, no CR/LF) */
#define HLR 15                          /* lines on the screen */
extern int bar;
extern int chil;
extern int cwin;
extern int hback;
extern int helperr;
extern int helpnl;
extern int helpseg;
extern int hfd;
extern int helptop;
extern char *hnam[7];
extern char hrgb[7][6];
extern int kx;
extern int mpf0;
extern int p;
extern int scol;
extern int shil;
extern int swin;
extern char *wnam[7];
extern char wrgb[7][6];
extern int apply();
extern int bclr();
extern int blank();
extern int bsend();
extern int clr();
extern int header();
extern int hmark();
extern int kb();
extern int txt();
extern int txtn();
extern int catn();
extern int box_dbl();
extern int box_title();

/* UFTP scbad: the highlight background would be (almost) the window background */
static int scbad(w, h)
int w, h;
{
    int d, i;

    d = 0;
    for (i = 3; i < 6; i++) {
        if (hrgb[h][i] > wrgb[w][i])
            d += hrgb[h][i] - wrgb[w][i];
        else
            d += wrgb[w][i] - hrgb[h][i];
    }
    return d < 4;
}

/* item i of column c: "(*)" marks the current scheme, the blink bar the focus */
static int slin(c, i)
int c, i;
{
    char b[8];
    int x, sel;

    x = c ? 42 : 2;
    sel = c ? chil : cwin;
    strcpy(b, i == sel ? "(*) " : "( ) ");
    txt(x, 4 + i, b);
    txtn(x + 4, 4 + i, c ? hnam[i] : wnam[i], 18);
    bclr(4 + i, x - 1, x + 21);
    if (c == scol && i == sel)
        hmark(4 + i, x - 1, x + 21);
    bsend(4 + i, x - 1, x + 21);
    return 0;
}

static int slmsg()
{
    smsg = scbad(cwin, chil) ? "Selection bar would not be visible"
        : "Arrows: choose   LEFT/RIGHT/TAB: column   ENTER: save   ESC: back";
    vfl(21 * W + 2, ' ', 76);
    txt(2, 21, smsg);
    return 0;
}

int drawsettings()
{
    int i;

    clr();
    blank(1, 4, 38, 8);
    blank(41, 4, 38, 8);
    blank(1, 14, 78, 5);
    blank(0, 23, 80, 1);
    header("SETTINGS");
    box_title(0, 3, 39, 12, "Window colours", 'L');
    box_title(40, 3, 79, 12, "Highlight colours", 'L');
    for (i = 0; i < 7; i++) {
        slin(0, i);
        slin(1, i);
    }
    box_title(0, 13, 79, 19, "Preview", 'L');
    txt(2, 14, "Window text and borders use the window colours.");
    txt(2, 15, " Selected line (highlight colours)");
    hmark(15, 2, 55);
    txt(2, 16, "Menu bar and key letters:");
    txt(28, 16, " F1 ");
    hmark(16, 28, 31);
    txt(33, 16, " SPACE ");
    hmark(16, 33, 39);
    txt(2, 17, "Two colour pairs are available on the text screen: window and highlight.");
    txt(2, 18, "Each pair = text colour + background colour, from the MSX2 palette.");
    box_dbl(0, 20, 79, 22);
    slmsg();
    kx = 1;
    kb("UP/DOWN", "Choose");
    kb("LEFT/RIGHT", "Column");
    kb("ENTER", "Save");
    kb("ESC", "Back");
    return 0;
}

/* the same low-level calls the file helpers use: no stdio buffering code in the program */
static int savecfg()
{
    char b[12];
    int fd;

    fd = creat("MIDPLAY4.CFG");
    if (fd < 0)
        return 0;
    b[0] = 'W';
    b[1] = '0' + cwin;
    b[2] = 'H';
    b[3] = '0' + chil;
    b[4] = 'G';
    b[5] = '0' + opgain / 10;
    b[6] = '0' + opgain % 10;
    b[7] = 13;
    b[8] = 10;
    write(fd, b, 9);
    FIOCLS(fd);
    return 1;
}

/* returns 1 when the SETTINGS were left (the caller redraws the window it returns to) */
int sekey(k)
int k;
{
    int o, n, c;

    if (k == 27) {                      /* ESC: discard and go back to the window that called */
        cwin = swin;
        chil = shil;
        apply();
        p = pback;
        return 1;
    }
    if (k == 13) {                      /* ENTER: save, unless the bar would be invisible */
        if (scbad(cwin, chil)) {
            slmsg();
            return 0;
        }
        swin = cwin;
        shil = chil;
        smsg = savecfg() ? "Saved colour schemes in MIDPLAY4.CFG" : "Cannot write MIDPLAY4.CFG";
        vfl(21 * W + 2, ' ', 76);
        txt(2, 21, smsg);
        return 0;
    }
    if (k == 9 || k == 28 || k == 29) { /* TAB, LEFT, RIGHT: the other column */
        o = scol;
        scol = 1 - scol;
        slin(o, o ? chil : cwin);
        slin(scol, scol ? chil : cwin);
        return 0;
    }
    if (k == 30 || k == 31) {           /* UP/DOWN: inside the column that has the focus */
        c = scol;
        o = c ? chil : cwin;
        n = o + (k == 31 ? 1 : -1);
        if (n < 0 || n > 6)
            return 0;
        if (c)
            chil = n;
        else
            cwin = n;
        apply();
        slin(c, o);
        slin(c, n);
        slmsg();
    }
    return 0;
}
