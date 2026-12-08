/* 24-voice PCM player for the YMF278B and the YRW801 ROM. */
#pragma nonrec
#include <conio.h>
#include "OPL4.H"
#include "OPL4PT.H"
#include "PATCH.H"
extern char *alloc();

/* OPASM.MAC: wave register write and status read in assembly (the C
 * library inp/outp calls are slow on a plain Z80). */
extern int owreg();
extern int ostat();
extern int ovscan();
extern int uppfa();
extern int ofnext();
extern int ofree();
extern int ofarm();
extern int fmw1();

/* The field offsets and the 64-byte size are used by ovscan (OPASM.MAC):
   channel 0, note 2, used 6, armed 10. OPINIT checks the size. */
typedef struct {
    int channel;
    int note;
    int velocity;
    int used;
    int held;
    int armed;
    int lastvol;
    unsigned regmis;
    PATCH patch;
    char pad[31];
} VOICE;

/* Global gain: TL steps of 0.375 dB removed from every voice (32 = 12 dB). Any gain makes the
   loud notes hit the chip maximum (TL 0) and sound equal: the default is 0 (all the dynamics of
   the file); MIDPLAY4.CFG can raise it (G0..G40). */
int opgain = 0;

static VOICE *voices = 0;            /* allocated in OPINIT: 1.5 KB less in the program image (UIP6) */
static char cprog[16];
static char cvol[16];
static char cgot[16];                 /* UI: 1 = program change received, 2 = volume (CC7) received */
static char cexp[16];
static char cpan[16];
static char csus[16];
static char crng[16];
static char crpn[16];
static char crpl[16];
static unsigned cbend[16];
static int nextv;
int ustl;                            /* UI: voices stolen in this song */
/* Channels whose volume (cdv), pan (cdp) or pitch bend (cdb) changed: the
   voices are refreshed once by OPFLUSH instead of once per controller. */
static unsigned cdv;
static unsigned cdp;
static unsigned cdb;
static unsigned cbit[16] = {
    1, 2, 4, 8, 16, 32, 64, 128,
    256, 512, 1024, 2048, 4096, 8192, 16384, 0x8000};
static int pend[O4_VOICE];
static int npend;
static int waveon;
static int timeron;
static char vtab[128] = {
    255,224,192,173,160,150,141,134,
    128,122,117,113,109,105,102,99,
    96,93,90,88,85,83,81,79,
    77,75,73,71,70,68,67,65,
    64,62,61,59,58,57,56,54,
    53,52,51,50,49,48,47,46,
    45,44,43,42,41,40,39,39,
    38,37,36,35,34,34,33,32,
    31,31,30,29,29,28,27,27,
    26,25,25,24,24,23,22,22,
    21,21,20,19,19,18,18,17,
    17,16,16,15,15,14,14,13,
    13,12,12,11,11,10,10,9,
    9,9,8,8,7,7,6,6,
    6,5,5,4,4,4,3,3,
    2,2,2,1,1,0,0,0
};
/* TL steps for volfac / 8 (centre of each range of 8): round(53.33 * log10(254 / volfac)) */
static char vfoff[32] = {
    96,71,59,51,45,41,37,33,31,28,26,24,22,20,18,17,
    15,14,13,11,10,9,8,7,6,5,4,3,3,2,1,0
};
static unsigned fntab[13] = {
    0,61,126,194,267,343,424,509,598,694,796,905,1024
};

static int OPWAI()
{
    int i;
    for (i = 0; i < 256; i++)
        if ((inp(O4_STAT) & 255 & O4_BUSY) == 0)
            return OP_OK;
    return OP_ERR;
}

static int FM2W(reg, value)
int reg;
int value;
{
    if (OPWAI() != OP_OK)
        return OP_ERR;
    outp(O4_FM2A, (char)reg);
    if (OPWAI() != OP_OK)
        return OP_ERR;
    outp(O4_FM2D, (char)value);
    return OPWAI();
}

static int FM1W(reg, value)
int reg;
int value;
{
    return fmw1(reg, value);            /* OPASM.MAC */
}
static int OPTHLT()
{
    if (FM1W(O4_TIMCTL, O4_TIMMASK) != OP_OK ||
        FM1W(O4_TIMCTL, O4_TIMRST) != OP_OK)
        return OP_ERR;
    timeron = 0;
    return OP_OK;
}

int OPRST()
{
    if (!waveon || OPTHLT() != OP_OK)
        return OP_ERR;
    if (FM1W(O4_TIMER1, O4_TIMER1_PRESET) != OP_OK ||
        FM1W(O4_TIMCTL, O4_TIMRST) != OP_OK ||
        FM1W(O4_TIMCTL, O4_TIMRUN1) != OP_OK)
        return OP_ERR;
    timeron = 1;
    return OP_OK;
}

int OPTICK()
{
    int status;
    if (!timeron)
        return OP_ERR;
    status = ostat();
    if ((status & O4_TIMFLAG) == 0)
        return 0;
    if (FM1W(O4_TIMCTL, O4_TIMACK1) != OP_OK)
        return OP_ERR;
    return 1;
}

static int WREG(reg, value)
int reg;
int value;
{
    return owreg(reg, value);
}

static int WREAD(reg)
int reg;
{
    if (OPWAI() != OP_OK)
        return -1;
    outp(O4_WAVA, (char)reg);
    if (OPWAI() != OP_OK)
        return -1;
    return inp(O4_WAVD) & 255;
}

int OPDET()
{
    int value;
    int a;
    int b;

    if (FM2W(O4_NEW2, O4_WAVE_EN) != OP_OK)
        return OP_ERR;
    value = WREAD(O4_MEMCTL);
    if (value < 0 || (value & O4_IDMSK) != O4_DEVID) {
        FM2W(O4_NEW2, 0);
        return OP_ERR;
    }

    /* Verify wave-register readback without touching sample memory. */
    if (WREG(O4_MADRM, 0x5A) != OP_OK)
        goto odfail;
    a = WREAD(O4_MADRM);
    if (a != 0x5A)
        goto odfail;
    if (WREG(O4_MADRM, 0xA5) != OP_OK)
        goto odfail;
    b = WREAD(O4_MADRM);
    if (WREG(O4_MADRM, 0) != OP_OK)
        goto odfail;
    if (FM2W(O4_NEW2, 0) != OP_OK)
        return OP_ERR;
    if (b != 0xA5)
        return OP_ERR;
    return OP_OK;

odfail:
    WREG(O4_MADRM, 0);
    FM2W(O4_NEW2, 0);
    return OP_ERR;
}

static int OPLOAD()
{
    int i;
    for (i = 0; i < 5000; i++)
        if ((ostat() & O4_LOAD) == 0)
            return OP_OK;
    return OP_ERR;
}

static int OPVOL(vi)
int vi;
{
    VOICE *v;
    int att;
    int d;
    int ch;

    v = &voices[vi];
    ch = v->channel;
    att = v->patch.atten;
    att = att + vtab[cvol[ch] & 127];
    att = att + vtab[cexp[ch] & 127];
    att = att + vtab[v->velocity & 127];
    /* the level factor of the instrument (volfac, 254 = full) is an amplitude: in dB it is a
       fixed offset (20 log10(254 / volfac), in TL steps of 0.375 dB), not a scale of the TL */
    d = v->patch.volfac;
    d = (d & 255) >> 3;
    att = att + vfoff[d];
    att = att - opgain;
    if (att > 127)
        att = 127;
    if (att < 0)
        att = 0;
    att = (att << 1) | 1;
    if (v->lastvol == att)
        return OP_OK;
    v->lastvol = att;
    return WREG(0x50 + vi, att);
}

static int OPPANV(vi, force)
int vi;
int force;
{
    VOICE *v;
    int pan;
    int d;
    unsigned mis;

    v = &voices[vi];
    pan = v->patch.pan;
    if (v->channel != 9)
    {
        d = (int)cpan[v->channel] - 64;
        if (d < 0)
            pan = pan - ((-d) >> 3);
        else
            pan = pan + (d >> 3);
    }
    if (pan < -7)
        pan = -7;
    if (pan > 7)
        pan = 7;
    mis = (v->regmis & 240) | (pan & 15);
    if (!force && mis == v->regmis)
        return OP_OK;
    v->regmis = mis;
    return WREG(0x68 + vi, v->regmis);
}
static int lastks = -1;
static int lastkf;

static int UPPIT(vi)
int vi;
{
    VOICE *v;
    int note;
    int d;
    int pitch;
    int bend;
    int oct;
    int semi;
    int frac;
    int fnum;
    int delta;
    int range;
    int ks;
    unsigned up;
    unsigned prod;
    char *bp;

    v = &voices[vi];
    d = uppfa(v, cbend, crng);          /* key scale 100 or 0: assembler (OPASM.MAC) */
    if (d != -1) {
        if (WREG(0x38 + vi, (int)(((unsigned)d) >> 8)) != OP_OK)
            return OP_ERR;
        return WREG(0x20 + vi, d & 255);
    }
    note = v->note;
    if (v->channel == 9)
        note = 60;
    ks = v->patch.keyscale;
    d = note - 60;
    if (ks == 100)
        pitch = d * 128;
    else if (ks == 0)
        pitch = 0;
    else {
        /* key scaling in percent: d * ks * 128 / 100 through a 1/16 factor */
        if (ks != lastks) {
            lastks = ks;
            lastkf = (ks * 2048) / 100;
        }
        if (d < 0)
            pitch = -(int)(((unsigned)(-d) * (unsigned)lastkf) >> 4);
        else
            pitch = (int)(((unsigned)d * (unsigned)lastkf) >> 4);
    }
    pitch = pitch + (60 * 128) + v->patch.pitch;
    bend = (int)cbend[v->channel] - 8192;
    if (bend == 0)
        delta = 0;
    else {
        range = crng[v->channel];
        if (bend < 0) {
            d = -bend;
            delta = -((int)(((unsigned)(d >> 6) * (unsigned)range) +
                (((unsigned)(d & 63) * (unsigned)range) >> 6)));
        } else {
            delta = (int)(((unsigned)(bend >> 6) * (unsigned)range) +
                (((unsigned)(bend & 63) * (unsigned)range) >> 6));
        }
    }
    pitch = pitch + delta;
    if (pitch < 0)
        pitch = 0;
    if (pitch > 24575)
        pitch = 24575;

    /* pitch is in 1/128 semitone; 1536 = 12 * 128. The library shift and
       divide helpers are slow, so the high byte is read directly. */
    up = (unsigned)pitch;
    bp = (char *)&up;
    semi = (int)bp[1];
    semi = semi + semi;
    if (up & 128)
        semi++;
    frac = (int)(up & 127);
    oct = 0;
    while (semi >= 12) {
        semi = semi - 12;
        oct++;
    }
    oct = oct - 8;
    prod = (unsigned)(fntab[semi + 1] - fntab[semi]) * (unsigned)frac;
    bp = (char *)&prod;
    d = (int)bp[1];
    d = d + d;
    if (prod & 128)
        d++;
    fnum = fntab[semi] + d;
    if (fnum > 1023)
        fnum = 1023;
    if (WREG(0x38 + vi, ((oct & 15) << 4) | ((fnum >> 7) & 7)) != OP_OK)
        return OP_ERR;
    return WREG(0x20 + vi,
        ((v->patch.tone >> 8) & 1) | ((fnum << 1) & 254));
}
static int OPPARM(vi)
int vi;
{
    VOICE *v;
    v = &voices[vi];
    if (WREG(0x80 + vi, (int)v->patch.lfo) != OP_OK)
        return OP_ERR;
    if (WREG(0x98 + vi, (int)v->patch.attack) != OP_OK)
        return OP_ERR;
    if (WREG(0xB0 + vi, (int)v->patch.decay) != OP_OK)
        return OP_ERR;
    if (WREG(0xC8 + vi, (int)v->patch.release) != OP_OK)
        return OP_ERR;
    return WREG(0xE0 + vi, (int)v->patch.tremolo);
}

static int OPALOC(steal)
int steal;
{
    int vi;

    vi = ofree(nextv, (int)voices);     /* OPASM.MAC: first free voice from nextv, wrapping */
    if (vi >= 0) {
        nextv = vi + 1;
        if (nextv >= O4_VOICE)
            nextv = 0;
        WREG(0x68 + vi, O4_DAMP);
        voices[vi].used = 1;
        voices[vi].armed = 0;
        return vi;
    }
    if (!steal)
        return -2;
    ustl++;
    vi = ofarm(nextv, (int)voices);     /* first voice that is not armed */
    if (vi < 0)
        vi = nextv;
    nextv = vi + 1;
    if (nextv >= O4_VOICE)
        nextv = 0;
    WREG(0x68 + vi, O4_DAMP);
    voices[vi].used = 1;
    voices[vi].armed = 0;
    return vi;
}static int OPREL(vi)
int vi;
{
    VOICE *v;
    v = &voices[vi];
    v->regmis = v->regmis & 127;
    v->used = 0;
    v->held = 0;
    return WREG(0x68 + vi, v->regmis);
}

static int OPDAMP(vi)
int vi;
{
    VOICE *v;
    v = &voices[vi];
    v->regmis = (v->regmis & 63) | O4_DAMP;
    v->used = 0;
    v->held = 0;
    return WREG(0x68 + vi, v->regmis);
}

int OPINIT()
{
    int i;
    int ch;

    if (sizeof(VOICE) != 64 || O4_VOICE != 24)
        return OP_ERR;
    if (voices == 0) {
        voices = (VOICE *)alloc(sizeof(VOICE) * O4_VOICE);
        if (voices == 0)
            return OP_ERR;
    }
    if (OPDET() != OP_OK)
        return OP_ERR;
    if (FM2W(O4_NEW2, O4_WAVE_EN) != OP_OK)
        return OP_ERR;
    waveon = 1;
    timeron = 0;
    nextv = 0;
    npend = 0;
    ustl = 0;
    if (OPTHLT() != OP_OK)
        return OP_ERR;
    for (i = 0; i < 9; i++)
        if (FM1W(O4_FMKEY + i, 0) != OP_OK ||
            FM2W(O4_FMKEY + i, 0) != OP_OK)
            return OP_ERR;
    if (WREG(O4_TEST0, 0) != OP_OK ||
        WREG(O4_TEST1, 0) != OP_OK ||
        WREG(O4_MIXFM, O4_MIXFM_MUTE) != OP_OK ||
        WREG(O4_MIXPCM, O4_MIXPCM_0DB) != OP_OK)
        return OP_ERR;
    for (ch = 0; ch < 16; ch++) {
        cprog[ch] = 0;
        cgot[ch] = 0;
        cvol[ch] = 100;
        cexp[ch] = 127;
        cpan[ch] = 64;
        csus[ch] = 0;
        crng[ch] = 2;
        crpn[ch] = 127;
        crpl[ch] = 127;
        cbend[ch] = 8192;
    }
    for (i = 0; i < O4_VOICE; i++) {
        voices[i].used = 0;
        voices[i].held = 0;
        voices[i].armed = 0;
        voices[i].lastvol = -1;
        voices[i].regmis = O4_DAMP | O4_CHBIT;
        if (WREG(0x68 + i, voices[i].regmis) != OP_OK ||
            WREG(0x50 + i, 255) != OP_OK)
            return OP_ERR;
    }
    return OPRST();
}

int OPSHUT()
{
    int i;
    if (!waveon)
        return OP_OK;
    OPTHLT();
    timeron = 0;
    npend = 0;
    for (i = 0; i < O4_VOICE; i++)
        OPDAMP(i);
    WREG(O4_MIXFM, O4_MIXFM_DEFAULT);
    FM2W(O4_NEW2, 0);
    waveon = 0;
    return OP_OK;
}

int OPPROG(ch, program)
int ch;
int program;
{
    cprog[ch] = program;
    cgot[ch] = cgot[ch] | 1;
    return OP_OK;
}

/*
 * Prepare the voices of one note (tone, pitch, pan, level, envelope) without
 * keying them on, so the key-on later costs a single register write.
 * Returns the voice count (0 when the note has no zone), -2 when steal is 0
 * and no free voice exists, OP_ERR on a register failure.
 */
int OPPREP(ch, note, velocity, vis, steal)
int ch;
int note;
int velocity;
int *vis;
int steal;
{
    PATCH p[2];
    int count;
    int i;
    int vi;
    int program;

    if (velocity > 127)
        velocity = 127;
    program = ch == 9 ? 128 : cprog[ch];
    count = PGET(program, note, p);
    if (count <= 0)
        return 0;

    for (i = 0; i < count; i++) {
        vi = OPALOC(steal);
        if (vi < 0) {
            while (i > 0) {
                i--;
                voices[vis[i]].armed = 0;
                OPDAMP(vis[i]);
            }
            return -2;
        }
        vis[i] = vi;
        voices[vi].armed = 1;
        voices[vi].channel = ch;
        voices[vi].note = note;
        voices[vi].velocity = velocity;
        PCOPY(&voices[vi].patch, &p[i]);
        voices[vi].held = 0;
        voices[vi].regmis = O4_LFORST | O4_CHBIT;
        if (WREG(0x20 + vi, (p[i].tone >> 8) & 1) != OP_OK ||
            WREG(0x08 + vi, p[i].tone & 255) != OP_OK)
            return OP_ERR;
        voices[vi].lastvol = -1;
        if (OPPANV(vi, 1) != OP_OK ||
            UPPIT(vi) != OP_OK ||
            OPVOL(vi) != OP_OK)
            return OP_ERR;
    }
    if (OPLOAD() != OP_OK)
        return OP_ERR;
    for (i = 0; i < count; i++)
        if (OPPARM(vis[i]) != OP_OK)
            return OP_ERR;
    return count;
}

/* Key on the voices prepared by OPPREP: one register write per voice. */
int OPKEY(count, v0, v1)
int count;
int v0;
int v1;
{
    int i;
    int v;

    for (i = 0; i < count; i++) {
        v = i == 0 ? v0 : v1;
        voices[v].armed = 0;
        voices[v].regmis =
            (voices[v].regmis & 15) | O4_CHBIT | O4_KEYON;
        if (WREG(0x68 + v, voices[v].regmis) != OP_OK)
            return OP_ERR;
    }
    return OP_OK;
}

int OPNOTE(ch, note, velocity)
int ch;
int note;
int velocity;
{
    int vis[2];
    int count;

    if (velocity <= 0)
        return OPNOFF(ch, note);
    count = OPPREP(ch, note, velocity, vis, 1);
    if (count < 0)
        return OP_ERR;
    if (count == 0)
        return OP_OK;
    return OPKEY(count, vis[0], vis[1]);
}

/* Pause: damp every sounding (not prepared) voice. */
int OPSIL()
{
    int i;

    OPFLUSH();
    for (i = 0; i < O4_VOICE; i++)
        if (voices[i].used && !voices[i].armed)
            OPDAMP(i);
    return OP_OK;
}

/* Apply the pending volume, pan and bend changes to the sounding voices. */
int OPFLUSH()
{
    int i;
    unsigned bit;
    unsigned m;
    VOICE *v;

    m = cdv | cdp | cdb;
    if (m == 0)
        return OP_OK;
    i = 0;
    while ((i = ofnext(i, (int)m, (int)voices)) >= 0) {     /* OPASM.MAC: next voice in use of a changed channel */
        v = &voices[i];
        bit = cbit[v->channel];
        if (cdb & bit)
            UPPIT(i);
        if (cdp & bit)
            OPPANV(i, 0);
        if (cdv & bit)
            OPVOL(i);
        i++;
    }
    cdv = 0;
    cdp = 0;
    cdb = 0;
    return OP_OK;
}
int OPNOFF(ch, note)
int ch;
int note;
{
    int i;
    int rc;
    rc = OP_OK;
    i = 0;
    while ((i = ovscan(i, (ch << 8) | note, (int)voices)) >= 0) {
        if (csus[ch])
            voices[i].held = 1;
        else if (OPREL(i) != OP_OK)
            rc = OP_ERR;
        i++;
    }
    return rc;
}
int OPBEND(ch, low, high)
int ch;
int low;
int high;
{
    cbend[ch] = (high << 7) | low;
    cdb = cdb | cbit[ch];
    return OP_OK;
}

static int OPALCH(ch, damp)
int ch;
int damp;
{
    int i;
    for (i = 0; i < O4_VOICE; i++)
        if (voices[i].used && !voices[i].armed && voices[i].channel == ch) {
            if (damp)
                OPDAMP(i);
            else if (csus[ch])
                voices[i].held = 1;
            else
                OPREL(i);
        }
    return OP_OK;
}

int OPCTRL(ch, control, value)
int ch;
int control;
int value;
{
    int i;
    int was;

    if (control == 7) {
        cvol[ch] = value;
        cgot[ch] = cgot[ch] | 2;
        cdv = cdv | cbit[ch];
    } else if (control == 10) {
        cpan[ch] = value;
        cdp = cdp | cbit[ch];
    } else if (control == 11) {
        cexp[ch] = value;
        cdv = cdv | cbit[ch];
    } else if (control == 64) {
        was = csus[ch];
        csus[ch] = value >= 64;
        if (was && !csus[ch])
            for (i = 0; i < O4_VOICE; i++)
                if (voices[i].used && voices[i].channel == ch &&
                    voices[i].held)
                    OPREL(i);
    } else if (control == 101)
        crpn[ch] = value;
    else if (control == 100)
        crpl[ch] = value;
    else if (control == 6) {
        if (crpn[ch] == 0 && crpl[ch] == 0) {
            crng[ch] = value;
            if (crng[ch] > 12)
                crng[ch] = 12;
            for (i = 0; i < O4_VOICE; i++)
                if (voices[i].used && voices[i].channel == ch)
                    UPPIT(i);
        }
    } else if (control == 120)
        OPALCH(ch, 1);
    else if (control == 123)
        OPALCH(ch, 0);
    else if (control == 121) {
        was = csus[ch];
        csus[ch] = 0;
        cvol[ch] = 100;
        cexp[ch] = 127;
        cpan[ch] = 64;
        crng[ch] = 2;
        crpn[ch] = 127;
        crpl[ch] = 127;
        cbend[ch] = 8192;
        if (was)
            for (i = 0; i < O4_VOICE; i++)
                if (voices[i].used && voices[i].channel == ch &&
                    voices[i].held)
                    OPREL(i);
        for (i = 0; i < O4_VOICE; i++)
            if (voices[i].used && voices[i].channel == ch) {
                OPPANV(i, 0);
                OPVOL(i);
                UPPIT(i);
            }
    }
    return OP_OK;
}

/* UIP6: read access for the user interface (a copy of the R05 OPL4.C with these two functions) */
int UGPRG(ch)
int ch;
{
    return cprog[ch] & 127;
}

int UGUSE(vi)
int vi;
{
    if (voices == 0)
        return 0;
    return voices[vi].used;
}

int UGGOT(ch)
int ch;
{
    return cgot[ch];
}

int UGVOL(ch)
int ch;
{
    return cvol[ch] & 127;
}

int UGPAN(ch)                        /* R30: read only, for the Pan column of the UI */
int ch;
{
    return cpan[ch] & 127;
}
