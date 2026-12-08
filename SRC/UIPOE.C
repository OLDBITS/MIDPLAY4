/* UIPOE - V2 R02 overlay 9: the message of a failed song in lerr (moved out of UIP6.C: the bytes of the
   resident program are the heap = the track slots). errfn(0, name) = the song ended at once. */
extern char *strcpy();
extern char *strcat();
extern int catn();
extern char lerr[76];
extern int utrk, umtmx;
/* why a file could not be played: "NAME.MID: reason" in lerr */
static int errmsg(code, name)
int code;
char *name;
{
    char *why;

    why = "unknown error";
    if (code == 1)
        why = "cannot open";
    else if (code == 2)
        why = "invalid MIDI file";
    else if (code == 3)
        why = "timing not supported";
    else if (code == 4)
        why = "malformed track";
    else if (code == 5)
        why = "OPL4 timer failed";
    else if (code == 6)
        why = "invalid event order";
    else if (code == 7)
        why = "OPL4 playback failure";
    else if (code == 8)
        why = "not enough memory";
    else if (code == 9)
        why = "clock error";
    else if (code == 10)
        why = "event read error";
    else if (code == 11)
        why = "OPL4 timer read error";
    strcpy(lerr, name);
    strcat(lerr, ": ");
    strcat(lerr, why);
    if (code == 8) {                    /* too many tracks for the memory of this machine */
        strcat(lerr, " (");
        catn(lerr, utrk);
        strcat(lerr, " tracks, room for ");
        catn(lerr, umtmx);
        strcat(lerr, ")");
    }
    return 0;
}

/* the song ended at once: "NAME.MID: no notes to play" in lerr */
static int ended(name)
char *name;
{
    strcpy(lerr, name);
    strcat(lerr, ": no notes to play");
    return 0;
}

int errfn(code, name)
int code;
char *name;
{
    if (code == 0)
        return ended(name);
    return errmsg(code, name);
}