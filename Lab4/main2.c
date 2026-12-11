#include <dlfcn.h>
#include "lab.h"

int main(void) {
    void *lib = dlopen("./libimpl2.so", RTLD_NOW);

    if (!lib)
        return 1;

    float (*derivative)(float, float) =
        dlsym(lib, "cos_derivative");

    int (*divisor)(int, int) =
        dlsym(lib, "gcd");

    if (!derivative || !divisor) {
        dlclose(lib);
        return 1;
    }

    run(derivative, divisor);

    dlclose(lib);
    return 0;
}
