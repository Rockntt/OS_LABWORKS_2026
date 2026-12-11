#include <math.h>
#include "lab.h"

float cos_derivative(float a, float dx) {
    return (cosf(a + dx) - cosf(a - dx)) / (2 * dx);
}

int gcd(int a, int b) {
    int d = a < b ? a : b;

    while (a % d != 0 || b % d != 0)
        --d;

    return d;
}
