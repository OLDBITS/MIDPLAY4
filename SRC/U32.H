/* Small unsigned 32-bit helpers for the 16-bit MSX-C 1.20 compiler. */
#ifndef U32_H
#define U32_H

typedef struct {
    unsigned lo;
    unsigned hi;
} U32;

int UZERO();
int USET();
int UCMP();
int UADD();
int USUB();
int UAD16();
int USU16();
int UMUL16();
int UMULS();
int UDIVS();
int UDIV();
int URATIO();
int UFRM();

#endif
