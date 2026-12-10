#include "common.h"
#include <limits.h>

static int composite(unsigned long long number) {
    if (number < 4)
        return 0;
    if (number % 2 == 0)
        return 1;
    for (unsigned long long divisor = 3; divisor <= number / divisor; divisor += 2)
        if (number % divisor == 0)
            return 1;
    return 0;
}

static int publish(struct ipc *ipc, unsigned long long number) {
    *ipc->number = number;
    if (sem_post(ipc->ready) < 0)
        return fail("sem_post ready failed\n");
    if (wait_sem(ipc->ack) < 0)
        return fail("sem_wait ack failed\n");
    return 0;
}

static int process_file(struct ipc *ipc) {
    unsigned long long number = 0;
    int negative = 0, sign = 0, digits = 0, tail = 0;

    for (;;) {
        char c;
        ssize_t count = read_retry(STDIN_FILENO, &c, 1);
        if (count < 0)
            return fail("read file failed\n");
        if (count == 0 || c == '\n') {
            if (sign && !digits)
                return fail("Invalid number\n");
            if (digits) {
                if ((negative && number != 0) || (number >= 2 && !composite(number)))
                    return 0;
                if (number >= 4 && publish(ipc, number))
                    return 1;
            }
            if (count == 0)
                return 0;
            number = 0;
            negative = sign = digits = tail = 0;
        } else if (c == ' ' || c == '\t' || c == '\r') {
            if (digits || sign)
                tail = 1;
        } else if ((c == '-' || c == '+') && !sign && !digits && !tail) {
            sign = 1;
            negative = c == '-';
        } else if (c >= '0' && c <= '9' && !tail) {
            unsigned digit = (unsigned)(c - '0');
            unsigned long long limit = (unsigned long long)LLONG_MAX + negative;
            if (number > (limit - digit) / 10)
                return fail("Number overflow\n");
            number = number * 10 + digit;
            digits = 1;
        } else {
            return fail("Invalid number\n");
        }
    }
}

int main(int argc, char **argv) {
    if (argc != 2)
        return fail("Run ./server to start the client\n");
    struct ipc ipc;
    if (open_ipc(&ipc, argv[1], 0))
        return 1;

    int error = process_file(&ipc);
    return close_ipc(&ipc) || error;
}
