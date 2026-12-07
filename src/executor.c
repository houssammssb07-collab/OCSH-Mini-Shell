#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <errno.h>
#include <signal.h>

#include "executor.h"
#include "builtins.h"

#define MAX_COMMANDS 16

int execute_command(char **args)
{
    pid_t pid = fork();

    if (pid < 0) {
        perror("ocsh: fork");
        return 1;
    }

    if (pid == 0) {

        /* Restore default SIGINT behavior */
        signal(SIGINT, SIG_DFL);

        execvp(args[0], args);
        perror("ocsh: execvp");
        _exit(127);
    }

    int status;

    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) {
            perror("ocsh: waitpid");
            return 1;
        }
    }

    if (WIFEXITED(status))
        return WEXITSTATUS(status);

    if (WIFSIGNALED(status))
        return 128 + WTERMSIG(status);

    return 1;
}

int execute_pipeline(char ***commands, int count)
{

    if (count < 2 || count > MAX_COMMANDS) {
        fprintf(stderr, "ocsh: invalid pipeline\n");
        return 1;
    }

    int pipes[MAX_COMMANDS - 1][2];
    pid_t pids[MAX_COMMANDS];

    /* Create all pipes */
    for (int i = 0; i < count - 1; i++) {
        if (pipe(pipes[i]) < 0) {
            perror("ocsh: pipe");

            for (int j = 0; j < i; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }

            return 1;
        }
    }

    int started = 0;

    /* Create one process for each command */
    for (int i = 0; i < count; i++) {

        pids[i] = fork();

        if (pids[i] < 0) {
            perror("ocsh: fork");
            break;
        }

        if (pids[i] == 0) {

            /* Restore default SIGINT behavior */
            signal(SIGINT, SIG_DFL);

            /* Connect previous pipe to stdin */
            if (i > 0) {
                if (dup2(pipes[i - 1][0], STDIN_FILENO) < 0) {
                    perror("ocsh: dup2 input");
                    _exit(1);
                }
            }

            /* Connect next pipe to stdout */
            if (i < count - 1) {
                if (dup2(pipes[i][1], STDOUT_FILENO) < 0) {
                    perror("ocsh: dup2 output");
                    _exit(1);
                }
            }

            /* Close all original pipe descriptors */
            for (int j = 0; j < count - 1; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }

            /* Check if command is a builtin */
            char empty_history[1][LINE_SIZE] = {{0}};
            int should_exit = 0;
            int builtin_status = 0;

            if (handle_builtin(
                    commands[i],
                    empty_history,
                    0,
                    &should_exit,
                    &builtin_status
                )) {
                fflush(NULL);
                _exit(builtin_status);
            }

            /* Execute external command */
            execvp(commands[i][0], commands[i]);

            perror("ocsh: execvp");
            _exit(127);
        }

        started++;
    }

    /* Parent closes all pipe descriptors */
    for (int i = 0; i < count - 1; i++) {
        close(pipes[i][0]);
        close(pipes[i][1]);
    }

    /* Si un fork a échoué, arrêter les fils démarrés avant de les attendre. */
    int failed = started != count;
    if (failed) {
        for (int i = 0; i < started; i++)
            kill(pids[i], SIGKILL);
    }

    int result = 0;
    for (int i = 0; i < started; i++) {
        int status;
        pid_t waited;
        do {
            waited = waitpid(pids[i], &status, 0);
        } while (waited < 0 && errno == EINTR);
        if (waited < 0) {
            perror("ocsh: waitpid");
            failed = 1;
            continue;
        }
        if (i == count - 1 && WIFEXITED(status))
            result = WEXITSTATUS(status);
        else if (i == count - 1 && WIFSIGNALED(status))
            result = 128 + WTERMSIG(status);
    }

    return failed ? 1 : result;
}


int execute_pipeline_background(char ***commands, int count, pid_t *background_pid)
{

    if (count < 2 || count > MAX_COMMANDS) {
        fprintf(stderr, "ocsh: invalid background pipeline\n");
        return 1;
    }

    int pipes[MAX_COMMANDS - 1][2];
    pid_t pids[MAX_COMMANDS];
    pid_t pgid = 0;

    /* Create all pipes */
    for (int i = 0; i < count - 1; i++) {
        if (pipe(pipes[i]) < 0) {
            perror("ocsh: pipe");

            for (int j = 0; j < i; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }

            return 1;
        }
    }

    int started = 0;

    /* Create processes */
    for (int i = 0; i < count; i++) {

        pids[i] = fork();

        if (pids[i] < 0) {
            perror("ocsh: fork");

            for (int j = 0; j < count - 1; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }

            /* Stop already-created children */
            for (int j = 0; j < started; j++)
                kill(pids[j], SIGTERM);

            for (int j = 0; j < started; j++)
                waitpid(pids[j], NULL, 0);

            return 1;
        }

        if (pids[i] == 0) {

            /* Join the background process group */
            if (setpgid(0, pgid == 0 ? 0 : pgid) < 0) {
                perror("ocsh: setpgid");
                _exit(1);
            }

            /* Restore default signal behavior */
            signal(SIGINT, SIG_DFL);
            signal(SIGQUIT, SIG_DFL);

            /* Connect input */
            if (i > 0) {
                if (dup2(pipes[i - 1][0], STDIN_FILENO) < 0) {
                    perror("ocsh: dup2 input");
                    _exit(1);
                }
            }

            /* Connect output */
            if (i < count - 1) {
                if (dup2(pipes[i][1], STDOUT_FILENO) < 0) {
                    perror("ocsh: dup2 output");
                    _exit(1);
                }
            }

            /* Close original pipe descriptors */
            for (int j = 0; j < count - 1; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }

            /* Execute builtin if available */
            char empty_history[1][LINE_SIZE] = {{0}};
            int should_exit = 0;
            int builtin_status = 0;

            if (handle_builtin(
                    commands[i],
                    empty_history,
                    0,
                    &should_exit,
                    &builtin_status
                )) {
                fflush(NULL);
                _exit(builtin_status);
            }

            /* Execute external command */
            execvp(commands[i][0], commands[i]);

            perror("ocsh: execvp");
            _exit(127);
        }

        /* First child becomes group leader */
        if (i == 0)
            pgid = pids[i];

        /* Set process group from parent too */
        if (setpgid(pids[i], pgid) < 0) {
            if (errno != EACCES && errno != ESRCH)
                perror("ocsh: setpgid");
        }

        started++;
    }

    /* Parent closes all pipes */
    for (int i = 0; i < count - 1; i++) {
        close(pipes[i][0]);
        close(pipes[i][1]);
    }

    printf("[Background Pipeline] PID: %d\n", pids[0]);
    printf("[Background Pipeline] PGID: %d\n", pgid);

    if (background_pid != NULL)
        *background_pid = pids[0];

    return 0;
}


int execute_background(char **args, const char history[][LINE_SIZE],
                       int history_count, pid_t *background_pid)
{
    fflush(NULL);
    pid_t pid = fork();

    if (pid < 0) {
        perror("ocsh: fork");
        return 1;
    }

    if (pid == 0) {

        /* Create a new process group */
        if (setpgid(0, 0) < 0) {
            perror("ocsh: setpgid");
            _exit(1);
        }

        /* Restore default SIGINT behavior */
        signal(SIGINT, SIG_DFL);

        int should_exit = 0;
        int status = 0;
        if (handle_builtin(args, history, history_count, &should_exit, &status)) {
            fflush(stdout);
            _exit(status);
        }

        translate_alias(args);
        execvp(args[0], args);

        perror("ocsh: execvp");
        _exit(127);
    }

    /* Set child process group from parent too */
    if (setpgid(pid, pid) < 0) {
        if (errno != EACCES && errno != ESRCH) {
            perror("ocsh: setpgid");
        }
    }

    printf("[Background] PID: %d\n", pid);
    printf("[Background] PGID: %d\n", pid);

    if (background_pid != NULL)
        *background_pid = pid;

    return 0;
}

