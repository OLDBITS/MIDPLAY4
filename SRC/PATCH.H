/* YRW801 instrument-zone records. */
#ifndef PATCH_H
#define PATCH_H

typedef struct {
    char keymin;
    char keymax;
    unsigned tone;
    int pitch;
    char keyscale;
    int pan;
    char vibrato;
    char atten;
    char volfac;
    char lfo;
    char attack;
    char decay;
    char release;
    char tremolo;
} PATCH;

int PGET();
int PFIND();
int PCOPY();
int PGET0();
int PGET1();
int PGET2();
int PGET3();
int PGETD();

#endif
