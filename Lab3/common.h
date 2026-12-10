#ifndef COMMON_H
#define COMMON_H

#include <errno.h>
#include <fcntl.h>
#include <semaphore.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

struct ipc {
    char shm_name[64];
    char ready_name[64];
    char ack_name[64];
    unsigned long long *number;
    sem_t *ready;
    sem_t *ack;
    int owner;
};

static inline ssize_t read_retry(int fd, void *buffer, size_t size) {
    ssize_t count;
    do {
        count = read(fd, buffer, size);
    } while (count < 0 && errno == EINTR);
    return count;
}

static inline int write_all(int fd, const char *buffer, size_t size) {
    while (size > 0) {
        ssize_t count = write(fd, buffer, size);
        if (count < 0 && errno == EINTR)
            continue;
        if (count <= 0)
            return -1;
        buffer += count;
        size -= (size_t)count;
    }
    return 0;
}

static inline int fail(const char *message) {
    write_all(STDERR_FILENO, message, strlen(message));
    return 1;
}

static inline char *decimal(char *end, unsigned long long number) {
    do {
        *--end = (char)('0' + number % 10);
        number /= 10;
    } while (number);
    return end;
}

static inline int wait_sem(sem_t *sem) {
    int result;
    do {
        result = sem_wait(sem);
    } while (result < 0 && errno == EINTR);
    return result;
}

static inline int close_ipc(struct ipc *ipc) {
    int error = 0;
    if (ipc->ack != SEM_FAILED) {
        if (ipc->owner && sem_unlink(ipc->ack_name) < 0)
            error = fail("sem_unlink ack failed\n");
        if (sem_close(ipc->ack) < 0)
            error = fail("sem_close ack failed\n");
    }
    if (ipc->ready != SEM_FAILED) {
        if (ipc->owner && sem_unlink(ipc->ready_name) < 0)
            error = fail("sem_unlink ready failed\n");
        if (sem_close(ipc->ready) < 0)
            error = fail("sem_close ready failed\n");
    }
    if (ipc->owner && shm_unlink(ipc->shm_name) < 0)
        error = fail("shm_unlink failed\n");
    if (ipc->number != MAP_FAILED && munmap(ipc->number, sizeof(*ipc->number)) < 0)
        error = fail("munmap failed\n");
    return error;
}

static inline int open_ipc(struct ipc *ipc, const char *id, int owner) {
    *ipc = (struct ipc){
        .shm_name = "/lab3-shm-",
        .ready_name = "/lab3-ready-",
        .ack_name = "/lab3-ack-",
        .number = MAP_FAILED,
        .ready = SEM_FAILED,
        .ack = SEM_FAILED,
        .owner = owner
    };
    if (strlen(id) >= 32)
        return fail("Invalid IPC identifier\n");
    strcat(ipc->shm_name, id);
    strcat(ipc->ready_name, id);
    strcat(ipc->ack_name, id);

    int create = owner ? O_CREAT | O_EXCL : 0;
    int fd = shm_open(ipc->shm_name, O_RDWR | create, 0600);
    if (fd < 0)
        return fail("shm_open failed\n");

    const char *error = NULL;
    if (owner && ftruncate(fd, sizeof(*ipc->number)) < 0) {
        error = "ftruncate failed\n";
    } else {
        ipc->number = mmap(NULL, sizeof(*ipc->number), PROT_READ | PROT_WRITE,
                           MAP_SHARED, fd, 0);
        if (ipc->number == MAP_FAILED)
            error = "mmap failed\n";
    }
    if (close(fd) < 0 && !error)
        error = "close shared memory descriptor failed\n";
    if (!error) {
        ipc->ready = sem_open(ipc->ready_name, create, 0600, 0);
        if (ipc->ready == SEM_FAILED)
            error = "sem_open ready failed\n";
    }
    if (!error) {
        ipc->ack = sem_open(ipc->ack_name, create, 0600, 0);
        if (ipc->ack == SEM_FAILED)
            error = "sem_open ack failed\n";
    }
    if (error) {
        close_ipc(ipc);
        return fail(error);
    }
    return 0;
}

#endif
