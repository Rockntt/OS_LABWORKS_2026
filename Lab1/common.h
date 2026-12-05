#ifndef COMMON_H
#define COMMON_H
#include <unistd.h>
#include <errno.h>
#include <stddef.h>
static int put(int fd, const char *s, size_t n) {
    while (n) {
        ssize_t k = write(fd, s, n);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) return -1;
        s += k; n -= (size_t)k;
    }
    return 0;
}
static ssize_t get(int fd, void *s, size_t n) {
    ssize_t k;
    do { k = read(fd, s, n); } while (k < 0 && errno == EINTR);
    return k;
}
#define MSG(fd,s) put(fd,s,sizeof(s)-1)
static int fail(const char *s, size_t n) {
    put(STDERR_FILENO,s,n); return 1;
}
#define FAIL(s) fail(s,sizeof(s)-1)
#endif
