/* MoonSound YMF278B port and register map. */
/*
 * CH bit 4 follows the MoonBlaster-style value used by OPL4PLAY (0).
 * Available sources disagree; verify on real hardware if PCM is silent.
 */
#ifndef OPL4PT_H
#define OPL4PT_H

#define O4_FM1A 196
#define O4_FM1D 197
#define O4_FM2A 198
#define O4_FM2D 199
#define O4_STAT 196
#define O4_WAVA 126
#define O4_WAVD 127

#define O4_BUSY 1
#define O4_LOAD 2
#define O4_NEW2 5
#define O4_TIMER1 2
#define O4_TIMCTL 4
#define O4_TIMFLAG 64
#define O4_TIMRST 128
#define O4_TIMMASK 96        /* stop and mask both OPL4 timers */
#define O4_TIMRUN1 97         /* mask timer 2 and IRQ, start timer 1 */
#define O4_TIMACK1 225        /* reset flags, keep timer 1 running masked */
#define O4_TIMER1_PRESET 231  /* 25 timer-1 counts per interval */
#define O4_WAVE_EN 3
#define O4_MEMCTL 2
#define O4_MADRM 4
#define O4_TEST0 0
#define O4_TEST1 1
#define O4_MIXFM 248
#define O4_MIXPCM 249
#define O4_MIXFM_MUTE 63
#define O4_MIXFM_DEFAULT 27
#define O4_MIXPCM_0DB 0
#define O4_FMKEY 176
#define O4_DEVID 32
#define O4_IDMSK 224
#define O4_VOICE 24
#define O4_DAMP 64
#define O4_LFORST 32
#define O4_CHBIT 0           /* chosen per OPL4PLAY/MoonBlaster behavior */
#define O4_KEYON 128

#endif
