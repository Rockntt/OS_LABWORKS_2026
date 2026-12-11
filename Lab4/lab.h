#ifndef LAB_H
#define LAB_H

float cos_derivative(float a, float dx);
int gcd(int a, int b);

void run(float (*derivative)(float, float),
         int (*divisor)(int, int));

#endif
