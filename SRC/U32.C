/* Two-word unsigned arithmetic. No long integer type is required. */
#pragma nonrec
#include "U32.H"

/* UZERO, USET, UCMP, UADD, USUB and UAD16 are in OPASM.MAC (assembly). */
static int USHL(value)
U32 *value;
{
    unsigned carry;
    carry = value->lo >> 15;
    value->lo = value->lo << 1;
    value->hi = (value->hi << 1) | carry;
    return 0;
}







int USU16(value, number)
U32 *value;
unsigned number;
{
    if (value->lo < number) {
        if (value->hi == 0)
            return -1;
        value->hi--;
    }
    value->lo = value->lo - number;
    return 0;
}

int UMUL16(result, left, right)
U32 *result;
unsigned left;
unsigned right;
{
    U32 addend;
    int i;

    UZERO(result);
    addend.lo = left;
    addend.hi = 0;
    for (i = 0; i < 16; i++) {
        if (right & 1)
            UADD(result, &addend);
        USHL(&addend);
        right = right >> 1;
    }
    return 0;
}

int UMULS(value, factor)
U32 *value;
unsigned factor;
{
    U32 result;
    U32 addend;

    UZERO(&result);
    addend.lo = value->lo;
    addend.hi = value->hi;
    while (factor != 0) {
        if (factor & 1)
            if (UADD(&result, &addend) != 0)
                return -1;
        factor = factor >> 1;
        if (factor != 0)
            USHL(&addend);
    }
    value->lo = result.lo;
    value->hi = result.hi;
    return 0;
}

int UDIVS(numerator, divisor, quotient, remainder)
U32 *numerator;
unsigned divisor;
U32 *quotient;
unsigned *remainder;
{
    unsigned rem;
    unsigned bit;
    unsigned mask;
    int i;

    if (divisor == 0 || quotient == 0 || remainder == 0)
        return -1;
    UZERO(quotient);
    rem = 0;
    for (i = 31; i >= 0; i--) {
        if (i >= 16)
            bit = (numerator->hi >> (i - 16)) & 1;
        else
            bit = (numerator->lo >> i) & 1;
        rem = (rem << 1) | bit;
        if (rem >= divisor) {
            rem = rem - divisor;
            mask = 1;
            if (i >= 16) {
                mask = mask << (i - 16);
                quotient->hi = quotient->hi | mask;
            } else {
                mask = mask << i;
                quotient->lo = quotient->lo | mask;
            }
        }
    }
    *remainder = rem;
    return 0;
}

int UDIV(numerator, divisor, quotient, remainder)
U32 *numerator;
U32 *divisor;
U32 *quotient;
U32 *remainder;
{
    U32 rem;
    unsigned bit;
    unsigned mask;
    int i;

    if ((divisor->hi == 0 && divisor->lo == 0) || quotient == 0 ||
        remainder == 0)
        return -1;
    UZERO(quotient);
    UZERO(&rem);
    for (i = 31; i >= 0; i--) {
        if (i >= 16)
            bit = (numerator->hi >> (i - 16)) & 1;
        else
            bit = (numerator->lo >> i) & 1;
        USHL(&rem);
        rem.lo = rem.lo | bit;
        if (UCMP(&rem, divisor) >= 0) {
            USUB(&rem, divisor);
            mask = 1;
            if (i >= 16) {
                mask = mask << (i - 16);
                quotient->hi = quotient->hi | mask;
            } else {
                mask = mask << i;
                quotient->lo = quotient->lo | mask;
            }
        }
    }
    remainder->lo = rem.lo;
    remainder->hi = rem.hi;
    return 0;
}

int URATIO(tempo, frames, ppqn, ratio)
U32 *tempo;
int frames;
int ppqn;
U32 *ratio;
{
    U32 n;
    U32 q;
    U32 divisor;
    U32 rem;
    U32 whole;
    U32 fraction;
    unsigned r;
    int i;

    if (tempo == 0 || ratio == 0 || frames < 1 || ppqn < 1)
        return -1;
    n.lo = tempo->lo;
    n.hi = tempo->hi;
    if (UMULS(&n, (unsigned)frames) != 0)
        return -1;
    if (UDIVS(&n, (unsigned)ppqn, &q, &r) != 0)
        return -1;
    divisor.lo = 16960;
    divisor.hi = 15;
    if (UDIV(&q, &divisor, &whole, &rem) != 0)
        return -1;
    if (whole.hi != 0)
        return -1;

    UZERO(&fraction);
    for (i = 0; i < 16; i++) {
        USHL(&rem);
        if (UCMP(&rem, &divisor) >= 0) {
            USUB(&rem, &divisor);
            fraction.lo = (fraction.lo << 1) | 1;
        } else
            fraction.lo = fraction.lo << 1;
    }
    ratio->hi = whole.lo;
    ratio->lo = fraction.lo;
    return 0;
}

int UFRM(ticks, ratio, phase, frames)
U32 *ticks;
U32 *ratio;
unsigned *phase;
U32 *frames;
{
    U32 a;
    U32 b;
    U32 base;
    U32 frac;
    unsigned mid;
    unsigned high;
    unsigned carry;
    unsigned phasecarry;
    unsigned old;

    if (ticks == 0 || ratio == 0 || phase == 0 || frames == 0)
        return -1;

    UMUL16(&a, ticks->lo, ratio->lo);
    UMUL16(&b, ticks->hi, ratio->lo);
    old = a.lo;
    a.lo = a.lo + *phase;
    phasecarry = a.lo < old;
    mid = a.hi + b.lo;
    carry = mid < a.hi;
    if (phasecarry) {
        old = mid;
        mid++;
        if (mid < old)
            carry++;
    }
    high = b.hi + carry;
    frac.lo = mid;
    frac.hi = high;
    *phase = a.lo;

    UMUL16(&a, ticks->lo, ratio->hi);
    UMUL16(&b, ticks->hi, ratio->hi);
    mid = a.hi + b.lo;
    carry = mid < a.hi;
    high = b.hi + carry;
    if (high != 0)
        return -1;
    base.lo = a.lo;
    base.hi = mid;
    if (UADD(&base, &frac) != 0)
        return -1;
    frames->lo = base.lo;
    frames->hi = base.hi;
    return 0;
}
