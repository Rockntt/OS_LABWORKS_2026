#include "common.h"
#include <signal.h>
#include <sys/wait.h>

static sem_t *ready;
static volatile sig_atomic_t client_exited;

static void on_client_exit(int signal_number) {
    (void)signal_number;
    int saved_errno = errno;
    client_exited = 1;
    /* Wake the server even if the client exits before publishing anything. */
    sem_post(ready);
    errno = saved_errno;
}

static int read_filename(char *filename, size_t capacity) {
    char c;
    size_t size = 0;
    ssize_t count;
    while ((count = read_retry(STDIN_FILENO, &c, 1)) > 0 && c != '\n') {
        if (size == capacity - 1 || c == '\0')
            return fail("Invalid filename\n");
        filename[size++] = c;
    }
    if (count < 0)
        return fail("read filename failed\n");
    if (size > 0 && filename[size - 1] == '\r')
        --size;
    if (size == 0)
        return fail("Empty filename\n");
    filename[size] = '\0';
    return 0;
}

static int print_results(struct ipc *ipc) {
    for (;;) {
        if (wait_sem(ipc->ready) < 0)
            return fail("sem_wait ready failed\n");
        if (client_exited)
            return 0;

        char buffer[32];
        char *end = buffer + sizeof(buffer) - 1;
        *end = '\n';
        char *start = decimal(end, *ipc->number);
        if (write_all(STDOUT_FILENO, start, (size_t)(end - start + 1)) < 0)
            return fail("write stdout failed\n");
        if (sem_post(ipc->ack) < 0)
            return fail("sem_post ack failed\n");
    }
}

static int run_client(int fd, char *id, struct ipc *ipc) {
    ready = ipc->ready;
    struct sigaction action = {.sa_handler = on_client_exit, .sa_flags = SA_NOCLDSTOP};
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGCHLD, &action, NULL) < 0 || signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        close(fd);
        return fail("signal setup failed\n");
    }
    sigset_t signals;
    sigemptyset(&signals);
    sigaddset(&signals, SIGCHLD);
    if (sigprocmask(SIG_UNBLOCK, &signals, NULL) < 0) {
        close(fd);
        return fail("sigprocmask failed\n");
    }

    pid_t pid = fork();
    if (pid < 0) {
        close(fd);
        return fail("fork failed\n");
    }
    if (pid == 0) {
        if (fd != STDIN_FILENO && (dup2(fd, STDIN_FILENO) < 0 || close(fd) < 0))
            _exit(fail("child redirection failed\n"));
        char *args[] = {"./client", id, NULL};
        execv(args[0], args);
        _exit(fail("execv failed\n"));
    }

    int error = close(fd) < 0 ? fail("close input file failed\n") : print_results(ipc);
    if (error && kill(pid, SIGKILL) < 0 && errno != ESRCH)
        fail("kill failed\n");

    int status;
    pid_t waited;
    do {
        waited = waitpid(pid, &status, 0);
    } while (waited < 0 && errno == EINTR);
    if (sigaction(SIGCHLD, &(struct sigaction){.sa_handler = SIG_DFL}, NULL) < 0)
        error = fail("sigaction failed\n");
    if (waited < 0)
        return fail("waitpid failed\n");
    if (!error && (!WIFEXITED(status) || WEXITSTATUS(status) != 0))
        return fail("Client failed\n");
    return error;
}

int main(void) {
    char filename[4096];
    if (read_filename(filename, sizeof(filename)))
        return 1;
    int fd = open(filename, O_RDONLY);
    if (fd < 0)
        return fail("open input file failed\n");

    char pid_text[32];
    char *end = pid_text + sizeof(pid_text) - 1;
    *end = '\0';
    char *id = decimal(end, (unsigned long long)getpid());
    struct ipc ipc;
    if (open_ipc(&ipc, id, 1)) {
        close(fd);
        return 1;
    }

    int error = run_client(fd, id, &ipc);
    return close_ipc(&ipc) || error;
}
