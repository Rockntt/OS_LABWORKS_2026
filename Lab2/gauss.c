#define _GNU_SOURCE
#include <pthread.h>
#include <sys/mman.h>
#include <unistd.h>
#include <time.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <math.h>
#include <errno.h>

static int n, p;
static double *a;
static double *original;
static pthread_barrier_t barrier;

// Вывод без stdio.h.
static void text(const char *s) {
    size_t len = 0;
    while (s[len]) ++len;
    while (len) {
        ssize_t written = write(STDOUT_FILENO, s, len);
        if (written <= 0) _exit(1);
        s += written;
        len -= written;
    }
}

static void fail(const char *s) {
    text(s);
    _exit(1);
}

static void number(unsigned long long value) {
    char buf[32];
    int i = 31;
    buf[i] = 0;
    do {
        buf[--i] = '0' + value % 10;
        value /= 10;
    } while (value);
    text(buf + i);
}

static void *allocate(size_t bytes) {
    void *ptr = mmap(0, bytes, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (ptr == MAP_FAILED) fail("mmap failed\n");
    return ptr;
}

static double *row(int i) {
    return a + (size_t)i * (n + 1);
}

// Разбор десятичных чисел без функций стандартной библиотеки.
static int space(char c) {
    return c == ' ' || c == '\n' || c == '\r' || c == '\t';
}

static int digit(char c) {
    return c >= '0' && c <= '9';
}

static double read_number(char **cursor) {
    char *s = *cursor;
    while (space(*s)) ++s;
    int sign = 1;
    if (*s == '-' || *s == '+') {
        if (*s == '-') sign = -1;
        ++s;
    }
    double value = 0;
    char *start = s;
    while (digit(*s))
        value = value * 10 + (*s++ - '0');
    if (*s == '.') {
        ++s;
        double factor = 0.1;
        while (digit(*s)) {
            value += (*s++ - '0') * factor;
            factor *= 0.1;
        }
    }
    if (s == start || (s == start + 1 && *start == '.') ||
        (*s && !space(*s)) || !isfinite(value))
        fail("Invalid decimal number\n");
    *cursor = s;
    return sign * value;
}

// Читаем файл целиком и заполняем исходную матрицу.
static void load(const char *path) {
    int fd = open(path, O_RDONLY);
    struct stat st;
    if (fd < 0 || fstat(fd, &st) || st.st_size <= 0)
        fail("Cannot open input file\n");
    size_t size = (size_t)st.st_size;
    char *buf = allocate(size + 1);
    size_t pos = 0;
    while (pos < size) {
        ssize_t got = read(fd, buf + pos, size - pos);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) fail("Cannot read input file\n");
        pos += got;
    }
    close(fd);
    char *cur = buf;
    double count = read_number(&cur);
    if (count < 1 || count > 10000 || count != (int)count)
        fail("Invalid matrix size\n");
    n = (int)count;
    size_t cells = (size_t)n * (n + 1);
    original = allocate(cells * sizeof(double));
    for (size_t i = 0; i < cells; ++i)
        original[i] = read_number(&cur);
    munmap(buf, size + 1);
}

static double absolute(double x) {
    return x < 0 ? -x : x;
}

// Выбираем максимальный по модулю элемент в текущем столбце.
static void pivot(int k) {
    int best = k;
    for (int i = k + 1; i < n; ++i)
        if (absolute(row(i)[k]) > absolute(row(best)[k])) best = i;
    if (row(best)[k] == 0 || !isfinite(row(best)[k]))
        fail("No unique solution or numerical failure\n");
    if (best != k) {
        for (int j = 0; j <= n; ++j) {
            double tmp = row(k)[j];
            row(k)[j] = row(best)[j];
            row(best)[j] = tmp;
        }
    }
}

// Исключение неизвестной k из одной строки i.
static void eliminate(int k, int i) {
    double *top = row(k);
    double *r = row(i);
    double factor = r[k] / top[k];
    r[k] = 0;
    for (int j = k + 1; j <= n; ++j)
        r[j] -= factor * top[j];
}

static void sequential(void) {
    for (int k = 0; k < n; ++k) {
        pivot(k);
        for (int i = k + 1; i < n; ++i)
            eliminate(k, i);
    }
}

// Каждый поток обрабатывает свой непрерывный диапазон строк.
static void *worker(void *arg) {
    int id = *(int *)arg;
    for (int k = 0; k < n; ++k) {
        if (id == 0) pivot(k);
        // Все потоки ждут завершения перестановки строк.
        pthread_barrier_wait(&barrier);
        int count = n - k - 1;
        int first = k + 1 + count * id / p;
        int last = k + 1 + count * (id + 1) / p;
        for (int i = first; i < last; ++i)
            eliminate(k, i);
        // Следующая ведущая строка готова только после барьера.
        pthread_barrier_wait(&barrier);
    }
    return 0;
}

static void parallel(void) {
    pthread_t *threads = allocate(p * sizeof(*threads));
    int *ids = allocate(p * sizeof(*ids));
    if (pthread_barrier_init(&barrier, 0, p))
        fail("Barrier initialization failed\n");
    for (int i = 0; i < p; ++i) {
        ids[i] = i;
        if (pthread_create(&threads[i], 0, worker, &ids[i]))
            fail("pthread_create failed: resource limit\n");
    }
    for (int i = 0; i < p; ++i)
        if (pthread_join(threads[i], 0)) fail("pthread_join failed\n");
    pthread_barrier_destroy(&barrier);
    munmap(ids, p * sizeof(*ids));
    munmap(threads, p * sizeof(*threads));
}

// Обратный ход одинаков для обеих версий.
static void back(double *x) {
    for (int i = n - 1; i >= 0; --i) {
        double sum = row(i)[n];
        for (int j = i + 1; j < n; ++j)
            sum -= row(i)[j] * x[j];
        x[i] = sum / row(i)[i];
    }
}

static unsigned long long now(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) fail("Clock failed\n");
    return (unsigned long long)t.tv_sec * 1000000000 + t.tv_nsec;
}

static unsigned long long measure(int use_threads, double *x) {
    for (size_t i = 0; i < (size_t)n * (n + 1); ++i)
        a[i] = original[i];
    unsigned long long start = now();
    if (use_threads) parallel();
    else sequential();
    back(x);
    unsigned long long elapsed = now() - start;
    for (int i = 0; i < n; ++i)
        if (!isfinite(x[i])) fail("Numerical failure\n");
    return elapsed;
}

// Время в миллисекундах, три знака после точки.
static void millis(unsigned long long ns) {
    unsigned long long us = ns / 1000;
    number(us / 1000);
    text(".");
    number(us / 100 % 10);
    number(us / 10 % 10);
    number(us % 10);
}

// Обычная десятичная запись с шестью знаками после точки.
static void real(double v) {
    if (v < 0) {
        text("-");
        v = -v;
    }
    // Для больших чисел выводим целую часть по цифрам,
    // не преобразуя всё число в целочисленный тип.
    if (v >= 1e15) {
        double scale = 1;
        while (v / scale >= 10) scale *= 10;
        while (scale >= 1) {
            int d = (int)(v / scale);
            if (d > 9) d = 9;
            if (d < 0) d = 0;
            number(d);
            v -= d * scale;
            scale /= 10;
        }
        text(".000000");
        return;
    }
    unsigned long long whole = (unsigned long long)v;
    unsigned long long fraction =
        (unsigned long long)((v - whole) * 1000000 + 0.5);
    number(whole + fraction / 1000000);
    text(".");
    for (unsigned long long d = 100000; d; d /= 10)
        number(fraction / d % 10);
}

int main(int argc, char **argv) {
    if (argc != 3) fail("Usage: gauss INPUT_FILE THREADS\n");
    char *arg = argv[2];
    double count = read_number(&arg);
    if (count < 1 || count > 10000 || count != (int)count)
        fail("Invalid thread count\n");
    p = (int)count;
    load(argv[1]);
    size_t bytes = (size_t)n * (n + 1) * sizeof(double);
    a = allocate(bytes);
    double *x = allocate(n * sizeof(*x));
    double *y = allocate(n * sizeof(*y));
    unsigned long long seq = measure(0, x);
    unsigned long long par = measure(1, y);
    text("Solution (sequential / parallel):\n");
    for (int i = 0; i < n; ++i) {
        text("x"); number(i + 1); text(" = ");
        real(x[i]); text(" / "); real(y[i]); text("\n");
    }
    // Последняя строка сохраняет прежний CSV-формат для скрипта.
    number(p); text(","); millis(seq); text(","); millis(par); text("\n");
    munmap(y, n * sizeof(*y));
    munmap(x, n * sizeof(*x));
    munmap(a, bytes);
    munmap(original, bytes);
    return 0;
}
