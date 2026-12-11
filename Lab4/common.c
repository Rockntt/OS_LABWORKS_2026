#define __STDC_WANT_IEC_60559_BFP_EXT__ 1

#include <unistd.h>
#include <stdlib.h>
#include "lab.h"

static int read_line(char *buf) {
    int i = 0;
    char c;
    ssize_t r;

    while ((r = read(0, &c, 1)) == 1 && c != '\n') {
        if (i < 127)
            buf[i++] = c;
    }

    buf[i] = '\0';
    return r == 1 || i > 0;
}

void run(float (*derivative)(float, float),
         int (*divisor)(int, int)) {
    char buf[128], out[64], *p;
    int n;

    while (read_line(buf)) {
        int cmd = strtol(buf, &p, 10);

        if (cmd == 1) {
            float a = strtof(p, &p);
            float dx = strtof(p, NULL);

            n = strfromd(out, sizeof(out), "%.6g",
                         derivative(a, dx));
        } else if (cmd == 2) {
            int a = strtol(p, &p, 10);
            int b = strtol(p, NULL, 10);

            n = strfromd(out, sizeof(out), "%.0f",
                         divisor(a, b));
        } else {
            continue;
        }

        out[n++] = '\n';
        write(1, out, n);
    }
}
