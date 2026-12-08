/* GM program-to-YRW801 zone lookup. */
#pragma nonrec
#include "PATCH.H"

int PCOPY(dst, src)
PATCH *dst;
PATCH *src;
{
    dst->keymin = src->keymin;
    dst->keymax = src->keymax;
    dst->tone = src->tone;
    dst->pitch = src->pitch;
    dst->keyscale = src->keyscale;
    dst->pan = src->pan;
    dst->vibrato = src->vibrato;
    dst->atten = src->atten;
    dst->volfac = src->volfac;
    dst->lfo = src->lfo;
    dst->attack = src->attack;
    dst->decay = src->decay;
    dst->release = src->release;
    dst->tremolo = src->tremolo;
    return 0;
}

int PFIND(data, start, count, note, out, drums)
PATCH *data;
unsigned start;
unsigned count;
int note;
PATCH *out;
int drums;
{
    PATCH *p;
    PATCH *best;
    unsigned i;
    int dist;
    int bestdist;
    int found;

    if (data == 0 || out == 0 || count == 0)
        return 0;

    found = 0;
    p = data + start;
    for (i = 0; i < count; i++, p++) {
        if (note >= p->keymin && note <= p->keymax) {
            PCOPY(&out[found], p);
            found++;
            if (found == 2)
                return found;
        }
    }
    if (found != 0 || drums)
        return found;

    best = data + start;
    bestdist = 32767;
    p = best;
    for (i = 0; i < count; i++, p++) {
        if (note < p->keymin)
            dist = p->keymin - note;
        else
            dist = note - p->keymax;
        if (dist < bestdist) {
            best = p;
            bestdist = dist;
        }
    }
    PCOPY(&out[0], best);
    return 1;
}
int PGET(program, note, out)
int program;
int note;
PATCH *out;
{
    if (program == 128)
        return PGETD(note, out);
    if (program < 0 || program > 127)
        program = 0;
    if (program < 32)
        return PGET0(program, note, out);
    if (program < 64)
        return PGET1(program - 32, note, out);
    if (program < 96)
        return PGET2(program - 64, note, out);
    return PGET3(program - 96, note, out);
}
