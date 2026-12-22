/*
 * syscalls.c - Minimal newlib system-call stubs.
 *
 * The firmware only uses snprintf-style formatting, which never does
 * real I/O, but newlib still references these symbols. Defining them here
 * (instead of linking libnosys) keeps the build warning-free and makes it
 * explicit that there is no file system and no heap growth beyond the
 * region reserved in the linker script.
 */
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/stat.h>

#undef errno
extern int errno;

/* Prototypes (newlib calls these; we only define them). */
void *_sbrk(ptrdiff_t increment);
int   _write(int fd, const void *buf, size_t len);
int   _read(int fd, void *buf, size_t len);
int   _close(int fd);
int   _lseek(int fd, int offset, int whence);
int   _fstat(int fd, struct stat *st);
int   _isatty(int fd);
int   _getpid(void);
int   _kill(int pid, int sig);
void  _exit(int status);

extern uint8_t end;              /* start of heap (linker script) */
extern uint8_t _estack;          /* top of RAM */
extern uint32_t _Min_Stack_Size; /* reserved for the main stack */

void *_sbrk(ptrdiff_t increment)
{
    static uint8_t *heap_end;
    const uint8_t *limit = &_estack - (uint32_t)&_Min_Stack_Size;

    if (heap_end == NULL) {
        heap_end = &end;
    }
    if ((heap_end + increment) > limit) {
        errno = ENOMEM;
        return (void *)-1;
    }
    uint8_t *prev = heap_end;
    heap_end += increment;
    return prev;
}

int _write(int fd, const void *buf, size_t len)
{
    (void)fd;
    (void)buf;
    (void)len;
    errno = ENOSYS;
    return -1;
}

int _read(int fd, void *buf, size_t len)
{
    (void)fd;
    (void)buf;
    (void)len;
    errno = ENOSYS;
    return -1;
}

int _close(int fd)
{
    (void)fd;
    return -1;
}

int _lseek(int fd, int offset, int whence)
{
    (void)fd;
    (void)offset;
    (void)whence;
    return 0;
}

int _fstat(int fd, struct stat *st)
{
    (void)fd;
    st->st_mode = S_IFCHR;
    return 0;
}

int _isatty(int fd)
{
    (void)fd;
    return 1;
}

int _getpid(void)
{
    return 1;
}

int _kill(int pid, int sig)
{
    (void)pid;
    (void)sig;
    errno = EINVAL;
    return -1;
}

void _exit(int status)
{
    (void)status;
    for (;;) {
    }
}
