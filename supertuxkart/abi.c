// SPDX-License-Identifier: GPL-2.0-only
// Compiled with krnl headers. Only references from GNU objects are renamed.
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

struct linux_stat {
    uint64_t dev, ino, nlink;
    uint32_t mode, uid, gid, pad;
    uint64_t rdev, size, blksize, blocks;
    struct timespec atim, mtim, ctim;
    uint64_t reserved[3];
};

static int convert_stat(int rc, const struct stat *s, struct linux_stat *out)
{
    if (!rc)
        *out = (struct linux_stat){
            .ino = s->st_ino, .nlink = 1, .mode = s->st_mode, .size = s->st_size,
            .blksize = 4096, .blocks = s->st_blocks, .atim = s->st_atim,
            .mtim = s->st_mtim, .ctim = s->st_ctim
        };
    return rc;
}

int stk_stat(const char *path, struct linux_stat *out)
{
    struct stat s;
    return convert_stat(stat(path, &s), &s, out);
}

int stk_lstat(const char *path, struct linux_stat *out)
{
    struct stat s;
    return convert_stat(lstat(path, &s), &s, out);
}

int stk_fstat(int fd, struct linux_stat *out)
{
    struct stat s;
    return convert_stat(fstat(fd, &s), &s, out);
}

struct linux_dirent {
    uint64_t ino, off;
    uint16_t reclen;
    uint8_t type;
    char name[256];
};

struct linux_dirent *stk_readdir(DIR *dir)
{
    static __thread struct linux_dirent entry;
    struct dirent *d = readdir(dir);
    if (!d) return NULL;
    entry.type = d->d_type;
    entry.reclen = sizeof(entry);
    memcpy(entry.name, d->d_name, sizeof(entry.name));
    return &entry;
}

int stk_open(const char *path, int flags, ...)
{
    int mode = 0;
    int f = (flags & 3) + 1;
    if (flags & 0100) {
        va_list ap;
        va_start(ap, flags);
        mode = va_arg(ap, int);
        va_end(ap);
        f |= O_CREAT;
    }
    if (flags & 0200) f |= O_EXCL;
    if (flags & 01000) f |= O_TRUNC;
    if (flags & 02000) f |= O_APPEND;
    if (flags & 04000) f |= O_NONBLOCK;
    if (flags & 0200000) f |= O_DIRECTORY;
    if (flags & 02000000) f |= O_CLOEXEC;
    return open(path, f, mode);
}

int getentropy(void *buf, size_t len)
{
    if (len > 256) { errno = EIO; return -1; }
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0) return -1;
    ssize_t n = read(fd, buf, len);
    close(fd);
    if (n != (ssize_t)len) { errno = EIO; return -1; }
    return 0;
}

uint32_t arc4random(void)
{
    uint32_t result;
    if (getentropy(&result, sizeof(result))) abort();
    return result;
}

// libstdc++ static initializer guards retry after a spurious futex wake.
// Poll briefly instead of issuing a Linux system call on krnl.
long syscall(long number, ...)
{
    if (number == 202) {
        va_list ap;
        va_start(ap, number);
        (void)va_arg(ap, void *);
        int op = va_arg(ap, int) & 127;
        va_end(ap);
        if (op == 1) return 0;
        if (op == 0) {
            nanosleep(&(struct timespec){0, 1000000}, NULL);
            return 0;
        }
    }
    errno = ENOSYS;
    return -1;
}

int get_nprocs(void) { return 1; }
int getppid(void) { return 0; }
int pthread_setname_np(pthread_t t, const char *name) { return ENOSYS; }
ssize_t readlink(const char *path, char *buf, size_t len) { errno = EINVAL; return -1; }

int uname(char info[6][65])
{
    memset(info, 0, 6 * 65);
    strcpy(info[0], "krnl");
    strcpy(info[4], "x86_64");
    return 0;
}

char *ctime(const time_t *t)
{
    static __thread char buf[32];
    struct tm tm;
    if (!localtime_r(t, &tm)) return NULL;
    return strftime(buf, sizeof(buf), "%a %b %d %H:%M:%S %Y\n", &tm) ? buf : NULL;
}
