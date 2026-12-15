#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static pid_t owner;
static pid_t collector = -1;

__attribute__((constructor))
static void start_capture(void)
{
    int saved_errno = errno;
    const char *target = getenv("MEMINSIGHT_TARGET");
    if (!target)
        return;
    char executable[PATH_MAX];
    ssize_t length = readlink("/proc/self/exe", executable, sizeof(executable) - 1);
    if (length < 0)
        goto failed;
    executable[length] = '\0';
    if (strcmp(executable, target) != 0) {
        errno = saved_errno;
        return;
    }

    const char *binary = getenv("MEMINSIGHT_BIN");
    const char *output = getenv("MEMINSIGHT_OUTPUT");
    if (!output)
        output = "/tmp/meminsight-preload";
    if (!binary || binary[0] != '/' || output[0] != '/') {
        errno = EINVAL;
        goto failed;
    }
    struct stat status;
    if (access(binary, X_OK) != 0 ||
        (mkdir(output, 0700) != 0 && errno != EEXIST) ||
        stat(output, &status) != 0)
        goto failed;
    if (!S_ISDIR(status.st_mode)) {
        errno = ENOTDIR;
        goto failed;
    }
    owner = getpid();
    char directory[PATH_MAX], config[PATH_MAX], log_path[PATH_MAX];
    int size = snprintf(directory, sizeof(directory), "%s/%ld-meminsight-XXXXXX",
                        output, (long)owner);
    if (size < 0 || (size_t)size >= sizeof(directory)) {
        errno = ENAMETOOLONG;
        goto failed;
    }
    if (!mkdtemp(directory))
        goto failed;
    size = snprintf(config, sizeof(config), "%s/capture.conf", directory);
    if (size < 0 || (size_t)size >= sizeof(config)) {
        errno = ENAMETOOLONG;
        goto failed;
    }
    size = snprintf(log_path, sizeof(log_path), "%s/collector.log", directory);
    if (size < 0 || (size_t)size >= sizeof(log_path)) {
        errno = ENAMETOOLONG;
        goto failed;
    }
    FILE *configuration = fopen(config, "w");
    if (!configuration)
        goto failed;
    int written = fprintf(configuration,
                          "process_whitelist=%ld\niterations=100000\ninterval=2\n",
                          (long)owner);
    int closed = fclose(configuration);
    if (written < 0 || closed != 0)
        goto failed;

    size_t count = 0;
    while (environ[count])
        count++;
    char **environment = calloc(count + 1, sizeof(*environment));
    if (!environment)
        goto failed;
    size_t kept = 0;
    for (size_t index = 0; index < count; index++) {
        if (strncmp(environ[index], "LD_PRELOAD=", 11) != 0 &&
            strncmp(environ[index], "MEMINSIGHT_", 11) != 0)
            environment[kept++] = environ[index];
    }
    int log_fd = open(log_path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    int input_fd = open("/dev/null", O_RDONLY | O_CLOEXEC);
    int failure = 0;
    if (log_fd < 0 || input_fd < 0) {
        failure = errno;
    } else {
        char *arguments[] = {(char *)binary, "--config", config,
                             "--iterations", "100000", "--interval", "2",
                             "--output", directory, "--fmt", "csv", NULL};
        collector = fork();
        if (collector < 0) {
            failure = errno;
        } else if (collector == 0) {
            /* Stop the collector even if the target crashes or bypasses its destructor. */
            if (prctl(PR_SET_PDEATHSIG, SIGKILL) != 0 || getppid() != owner)
                _exit(126);
            if (dup2(input_fd, STDIN_FILENO) < 0 ||
                dup2(log_fd, STDOUT_FILENO) < 0 ||
                dup2(log_fd, STDERR_FILENO) < 0)
                _exit(126);
            execve(binary, arguments, environment);
            static const char message[] = "meminsight: exec failed\n";
            (void)write(STDERR_FILENO, message, sizeof(message) - 1);
            _exit(127);
        }
    }
    if (log_fd >= 0)
        close(log_fd);
    if (input_fd >= 0)
        close(input_fd);
    free(environment);
    if (failure) {
        errno = failure;
        goto failed;
    }
    dprintf(STDERR_FILENO, "meminsight: collector PID %ld for target PID %ld; "
            "interval=2 seconds, output=%s\n",
            (long)collector, (long)owner, directory);
    errno = saved_errno;
    return;
failed:
    dprintf(STDERR_FILENO, "meminsight: cannot start background capture: %s\n",
            strerror(errno));
    errno = saved_errno;
}

__attribute__((destructor))
static void finish_capture(void)
{
    if (getpid() != owner || collector <= 0)
        return;
    int saved_errno = errno;
    int status;
    pid_t waited;
    do {
        waited = waitpid(collector, &status, WNOHANG);
    } while (waited < 0 && errno == EINTR);
    if (waited == 0) {
        if (kill(collector, SIGKILL) != 0 && errno != ESRCH)
            dprintf(STDERR_FILENO, "meminsight: cannot stop collector: %s\n",
                    strerror(errno));
        while (waitpid(collector, &status, 0) < 0 && errno == EINTR) {}
    } else if (waited == collector &&
               (!WIFEXITED(status) || WEXITSTATUS(status) != 0)) {
        dprintf(STDERR_FILENO, "meminsight: background collector failed; "
                "check collector.log\n");
    }
    errno = saved_errno;
}
