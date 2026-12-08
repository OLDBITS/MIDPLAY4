/* YMF278B wave engine interface. */
#ifndef OPL4_H
#define OPL4_H

#define OP_OK 0
#define OP_ERR -1

int OPDET();
int OPINIT();
int OPSHUT();
int OPRST();
int OPTICK();
int OPNOTE();
int OPPREP();
int OPKEY();
int OPFLUSH();
int OPSIL();
int OPNOFF();
int OPPROG();
int OPCTRL();
int OPBEND();

#endif
