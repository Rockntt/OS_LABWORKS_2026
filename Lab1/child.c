#include "common.h"
#include <limits.h>

static int composite(unsigned long long n) {
    if (n < 4) return 0;
    if (n % 2 == 0) return 1;
    for (unsigned long long d = 3; d <= n / d; d += 2)
        if (n % d == 0) return 1;
    return 0;
}
static int print_number(unsigned long long n) {
    char buf[32];
    size_t i = sizeof(buf);
    buf[--i] = '\n';
    do { buf[--i] = (char)('0' + n % 10); n /= 10; } while (n);
    return put(STDOUT_FILENO, buf+i, sizeof(buf)-i);
}
int main(void) {
    unsigned long long n = 0;
    int negative = 0, sign = 0, digits = 0, tail = 0;
    char c;
    ssize_t k;
    for (;;) {
        k = get(STDIN_FILENO, &c, 1);
        if (k < 0) return FAIL("read file failed\n");
        if (k == 0 || c == '\n') {
            if (sign && !digits) return FAIL("Invalid number\n");
            if (digits) {
                if ((negative && n != 0) || (n >= 2 && !composite(n))) return 0;
                if (n >= 4 && print_number(n) < 0) return FAIL("write pipe failed\n");
            }
            if (k == 0) return 0;
            n = 0; negative = sign = digits = tail = 0;
        } else if (c == ' ' || c == '\t' || c == '\r') {
            if (digits || sign) tail = 1;
        } else if ((c == '-' || c == '+') && !sign && !digits && !tail) {
            sign = 1; negative = c == '-';
        } else if (c >= '0' && c <= '9' && !tail) {
            unsigned d = (unsigned)(c-'0');
            unsigned long long limit = (unsigned long long)LLONG_MAX + (negative ? 1ULL : 0ULL);
            if (n > (limit-d)/10) return FAIL("Number overflow\n");
            n = n*10+d; digits = 1;
        } else return FAIL("Invalid number\n");
    }
}
