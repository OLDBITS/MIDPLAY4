/* MSX-DOS file access; offsets are unsigned 32-bit two-word values. */
#ifndef FILEIO_H
#define FILEIO_H

#include "U32.H"

#define FIO_SET 0
#define FIO_CUR 1
#define FIO_ERR -1
#define FIO_OK 0

int FIOPEN();
int FIORED();
int FIOSEK();
int FIOCLS();

#endif
