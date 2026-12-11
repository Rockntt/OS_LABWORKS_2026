#define _POSIX_C_SOURCE 200809L
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>

#define N 64
#define CONFIG_SIZE 16384

static char *cmd[N];
static int edge[N][N];

static int error(const char *msg)
{
    write(STDERR_FILENO, msg, strlen(msg));
    write(STDERR_FILENO, "\n", 1);
    return -1;
}

static char *trim(char *s)
{
    while (isspace((unsigned char)*s)) s++;
    char *end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1])) end--;
    *end = '\0';
    return s;
}

static int job_id(char *s)
{
    char *end;
    long id = strtol(s, &end, 10);
    if (*end || id < 1 || id > N) return -1;
    return (int)id - 1;
}

static int read_config(const char *path, char *buf)
{
    int fd = open(path, O_RDONLY);
    if (fd < 0) return error("Cannot open config");
    size_t size = 0;
    ssize_t n;
    while ((n = read(fd, buf + size, CONFIG_SIZE + 1 - size)) > 0) {
        size += n;
        if (size > CONFIG_SIZE) break;
    }
    close(fd);
    if (n < 0 || size > CONFIG_SIZE) return error("Cannot read config or config too large");
    buf[size] = '\0';
    return 0;
}

static int parse(char *buf)
{
    int section = 0;
    char *save;
    for (char *line = strtok_r(buf, "\n", &save); line;
         line = strtok_r(NULL, "\n", &save)) {
        line = trim(line);
        if (!*line || *line == ';' || *line == '#') continue;
        if (!strcmp(line, "[jobs]")) { section = 1; continue; }
        if (!strcmp(line, "[deps]")) { section = 2; continue; }

        char *eq = strchr(line, '=');
        if (!section || !eq) return error("Invalid config line");
        *eq = '\0';
        int id = job_id(trim(line));
        char *value = trim(eq + 1);
        if (id < 0 || !*value) return error("Invalid job or value");

        if (section == 1) {
            if (cmd[id]) return error("Duplicate job");
            cmd[id] = value;
        } else {
            char *dep_save;
            for (char *p = strtok_r(value, " \t", &dep_save); p;
                 p = strtok_r(NULL, " \t", &dep_save)) {
                int from = job_id(p);
                if (from < 0) return error("Invalid dependency");
                edge[from][id] = 1;
            }
        }
    }
    return 0;
}

static void dfs(int v, int *seen)
{
    seen[v] = 1;
    for (int u = 0; u < N; u++)
        if (!seen[u] && (edge[v][u] || edge[u][v])) dfs(u, seen);
}

static int validate(int *order)
{
    int in[N] = {0}, out[N] = {0}, seen[N] = {0};
    int count = 0, tail = 0, ends = 0;

    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++)
            if (edge[i][j]) {
                if (!cmd[i] || !cmd[j]) return error("Unknown job in dependency");
                in[j]++;
                out[i]++;
            }

    for (int i = 0; i < N; i++) {
        if (!cmd[i]) continue;
        count++;
        if (!in[i]) order[tail++] = i;
        if (!out[i]) ends++;
    }
    if (!count || !tail || !ends) return error("No start or end jobs");

    for (int head = 0; head < tail; head++) {
        int v = order[head];
        for (int u = 0; u < N; u++)
            if (edge[v][u] && --in[u] == 0) order[tail++] = u;
    }
    if (tail != count) return error("Cycle detected");

    dfs(order[0], seen);
    for (int i = 0; i < N; i++)
        if (cmd[i] && !seen[i]) return error("Graph is disconnected");

    return count;
}

static int run_job(const char *command)
{
    pid_t pid = fork();
    if (pid < 0) return error("fork failed");
    if (pid == 0) {
        execl("/bin/sh", "sh", "-c", command, (char *)NULL);
        _exit(127);
    }

    int status;
    pid_t result;
    do {
        result = waitpid(pid, &status, 0);
    } while (result < 0 && errno == EINTR);
    if (result < 0) return error("waitpid failed");
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
        return error("Job failed; DAG stopped");
    return 0;
}

int main(int argc, char **argv)
{
    char buf[CONFIG_SIZE + 1];
    int order[N];
    if (argc != 2) { error("Usage: ./scheduler config.ini"); return 1; }
    if (read_config(argv[1], buf) < 0 || parse(buf) < 0) return 1;
    int count = validate(order);
    if (count < 0) return 1;
    for (int i = 0; i < count; i++)
        if (run_job(cmd[order[i]]) < 0) return 1;
    return 0;
}
