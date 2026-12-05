#include "common.h"
#include <fcntl.h>
#include <sys/wait.h>

int main(void) {
    char name[4096], c;
    size_t n = 0;
    ssize_t k;
    while ((k = get(STDIN_FILENO, &c, 1)) > 0 && c != '\n') {
        if (n == sizeof(name)-1 || c == '\0') return FAIL("Invalid filename\n");
        name[n++] = c;
    }
    if (k < 0) return FAIL("read filename failed\n");
    if (n && name[n-1] == '\r') --n;
    if (!n) return FAIL("Empty filename\n");
    name[n] = '\0';
    int fd = open(name, O_RDONLY);
    if (fd < 0) return FAIL("open failed\n");
    int p[2];
    if (pipe(p) < 0) { close(fd); return FAIL("pipe failed\n"); }
    pid_t pid = fork();
    if (pid < 0) {
        close(fd); close(p[0]); close(p[1]);
        return FAIL("fork failed\n");
    }
    if (pid == 0) {
        if (close(p[0]) < 0 || dup2(fd, STDIN_FILENO) < 0 ||
            dup2(p[1], STDOUT_FILENO) < 0 || close(fd) < 0 || close(p[1]) < 0)
            _exit(FAIL("child redirection failed\n"));
        char *args[] = {"./child", NULL};
        char *env[] = {NULL};
        execve(args[0], args, env);
        _exit(FAIL("execve failed\n"));
    }
    int error = 0;
    if (close(fd) < 0) error = FAIL("close file failed\n");
    if (close(p[1]) < 0) error = FAIL("close pipe write end failed\n");
    char buf[4096];
    while ((k = get(p[0], buf, sizeof(buf))) > 0) {
        if (put(STDOUT_FILENO, buf, (size_t)k) < 0) {
            error = FAIL("write stdout failed\n"); break;
        }
    }
    if (k < 0) error = FAIL("read pipe failed\n");
    if (close(p[0]) < 0) error = FAIL("close pipe read end failed\n");
    int status;
    pid_t w;
    do { w = waitpid(pid, &status, 0); } while (w < 0 && errno == EINTR);
    if (w < 0) return FAIL("waitpid failed\n");
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
        return FAIL("Child failed\n");
    return error;
}
