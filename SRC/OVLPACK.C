/* OVLPACK - V2 R04: builds UI.OVL from UIPOV2.OVL ... UIPOV9.OVL (run at the end of MKB.BAT).
   UI.OVL = a table of 8 entries (2 words: offset in the file, bytes) and then the overlays, each one
   without its first 40 bytes (the filler 0100h-0127h that DRLINK [P0128] writes). The ovld of
   MIDPLAY4 reads the table once, seeks to the overlay and copies at most OVSZ bytes.
   R13: between the table and the overlays goes the header of the 3 screen backgrounds (name 8 bytes,
   position, size: read by BGL.MAC); BG0.RLE, BG1.RLE and BG3.RLE are appended after the overlays. */
#include <stdio.h>
#include <io.h>

#define NOV 8
#define SKIP 40
#define NBG 3
#define ENT 12

char buf[128];
unsigned tab[NOV * 2];
char name[16] = "UIPOV2.OVL";
char bgname[16] = "BG0.RLE";
char bgdig[NBG] = { '0', '1', '3' };
char hdr[NBG * ENT];

int main()
{
    int i, fd, out, n, k;
    unsigned off, len;

    off = NOV * 4 + NBG * ENT;
    for (i = 0; i < NOV; i++) {         /* pass 1: the sizes */
        name[5] = '2' + i;
        fd = open(name, 0);
        if (fd < 0) {
            printf("OVLPACK: %s not found\n", name);
            return 1;
        }
        len = 0;
        k = 0;
        while ((n = read(fd, buf, 128)) > 0) {
            len += n;
            k++;
        }
        close(fd);
        if (len <= SKIP) {
            printf("OVLPACK: %s is too small\n", name);
            return 1;
        }
        tab[i * 2] = off;
        tab[i * 2 + 1] = len - SKIP;
        off += len - SKIP;
    }
    for (i = 0; i < NBG; i++) {         /* the backgrounds: header entry = name, position, size */
        bgname[2] = bgdig[i];
        fd = open(bgname, 0);
        if (fd < 0) {
            printf("OVLPACK: %s not found\n", bgname);
            return 1;
        }
        len = 0;
        while ((n = read(fd, buf, 128)) > 0)
            len += n;
        close(fd);
        for (k = 0; k < 8; k++)
            hdr[i * ENT + k] = bgname[k];
        hdr[i * ENT + 8] = off;
        hdr[i * ENT + 9] = off >> 8;
        hdr[i * ENT + 10] = len;
        hdr[i * ENT + 11] = len >> 8;
        off += len;
        printf("%s %u bytes at %u\n", bgname, len, off - len);
    }
    out = creat("UI.OVL");
    if (out < 0) {
        printf("OVLPACK: cannot write UI.OVL\n");
        return 1;
    }
    write(out, (char *)tab, NOV * 4);
    write(out, hdr, NBG * ENT);
    for (i = 0; i < NOV; i++) {         /* pass 2: the overlays */
        name[5] = '2' + i;
        fd = open(name, 0);
        read(fd, buf, SKIP);
        while ((n = read(fd, buf, 128)) > 0)
            write(out, buf, n);
        close(fd);
        printf("%s %u bytes at %u\n", name, tab[i * 2 + 1], tab[i * 2]);
    }
    for (i = 0; i < NBG; i++) {
        bgname[2] = bgdig[i];
        fd = open(bgname, 0);
        while ((n = read(fd, buf, 128)) > 0)
            write(out, buf, n);
        close(fd);
    }
    close(out);
    printf("UI.OVL %u bytes\n", off);
    return 0;
}
