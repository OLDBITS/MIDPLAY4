/* MSX-DOS 2 file access using ASCII MSX-C 1.20 library calls. */
#pragma nonrec
#include <io.h>
#include "FILEIO.H"

extern STATUS _seek();

int FIOPEN(name)
char *name;
{
    int fd;
    if (name == 0)
        return FIO_ERR;
    fd = open(name, O_RDONLY);
    if (fd < 0)
        return FIO_ERR;
    return fd;
}

int FIORED(fd, buffer, count)
int fd;
char *buffer;
unsigned count;
{
    int got;
    if (fd < 0 || buffer == 0 || count > 32767)
        return FIO_ERR;
    got = read(fd, buffer, count);
    if (got < 0)
        return FIO_ERR;
    return got;
}

int FIOSEK(fd, offset, mode)
int fd;
U32 *offset;
int mode;
{
    U32 rem;
    int rc;

    if (fd < 0 || offset == 0 ||
        (mode != FIO_SET && mode != FIO_CUR))
        return FIO_ERR;
    if (mode == FIO_SET) {
        rc = _seek(fd, (int)0, (char)FIO_SET);
        if (rc != 0)
            return FIO_ERR;
    }
    rem.lo = offset->lo;
    rem.hi = offset->hi;
    while (rem.hi != 0 || rem.lo > 32767) {
        rc = _seek(fd, (int)32767, (char)FIO_CUR);
        if (rc != 0)
            return FIO_ERR;
        USU16(&rem, 32767);
    }
    if (rem.lo != 0) {
        rc = _seek(fd, (int)rem.lo, (char)FIO_CUR);
        if (rc != 0)
            return FIO_ERR;
    }
    return FIO_OK;
}

int FIOCLS(fd)
int fd;
{
    if (fd < 0)
        return FIO_ERR;
    if (close(fd) != 0)
        return FIO_ERR;
    return FIO_OK;
}
