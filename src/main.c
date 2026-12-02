#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/types.h>

#include "executor.h"
#include "builtins.h"
#include "parser.h"

#define MAX_COMMANDS 16
#define HISTORY_SIZE 100

volatile sig_atomic_t child_exited = 0;

/* SIGCHLD handler */
void handle_sigchld(int sig)
{
    (void)sig;
    child_exited = 1;
}

/* Clean terminated child processes */
void reap_children(void)
{
    if (child_exited) {
        int status;
        pid_t pid;

        child_exited = 0;

        while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
            printf("\n[Background] Process %d terminated\n", pid);
        }
    }
}

/* Split a command line into commands separated by -> */
int split_pipeline(
    char **args,
    int argc,
    char ***commands,
    int *command_count
) {
    int count = 0;
    int start = 0;

    for (int i = 0; i < argc; i++) {
        if (strcmp(args[i], "->") == 0) {

            if (i == start || i == argc - 1) {
                fprintf(stderr, "ocsh: invalid pipe syntax\n");
                return -1;
            }

            args[i] = NULL;

            if (count >= MAX_COMMANDS) {
                fprintf(stderr, "ocsh: too many commands\n");
                return -1;
            }

            commands[count++] = &args[start];
            start = i + 1;
        }
    }

    if (start >= argc) {
        fprintf(stderr, "ocsh: invalid pipe syntax\n");
        return -1;
    }

    if (count >= MAX_COMMANDS) {
        fprintf(stderr, "ocsh: too many commands\n");
        return -1;
    }

    commands[count++] = &args[start];
    *command_count = count;

    return 0;
}

/* Apply input and output redirections */
int apply_redirections(
    char **args,
    int *saved_in,
    int *saved_out,
    int *changed_in,
    int *changed_out
) {
    *saved_in = -1;
    *saved_out = -1;
    *changed_in = 0;
    *changed_out = 0;

    for (int i = 0; args[i] != NULL; ) {

        int fd = -1;
        int target = -1;

        if (strcmp(args[i], ">") == 0 ||
            strcmp(args[i], ">>") == 0 ||
            strcmp(args[i], "<") == 0) {

            if (args[i + 1] == NULL) {
                fprintf(stderr,
                        "ocsh: missing filename after redirection\n");
                return -1;
            }

            if (strcmp(args[i], ">") == 0) {
                target = STDOUT_FILENO;
                fd = open(args[i + 1],
                          O_WRONLY | O_CREAT | O_TRUNC,
                          0644);
            }
            else if (strcmp(args[i], ">>") == 0) {
                target = STDOUT_FILENO;
                fd = open(args[i + 1],
                          O_WRONLY | O_CREAT | O_APPEND,
                          0644);
            }
            else {
                target = STDIN_FILENO;
                fd = open(args[i + 1], O_RDONLY);
            }
        }

        if (target != -1) {

            if (fd < 0) {
                perror("ocsh: open");
                return -1;
            }

            if (target == STDOUT_FILENO && !*changed_out) {
                *saved_out = dup(STDOUT_FILENO);
                if (*saved_out < 0) {
                    perror("ocsh: dup");
                    close(fd);
                    return -1;
                }
                *changed_out = 1;
            }

            if (target == STDIN_FILENO && !*changed_in) {
                *saved_in = dup(STDIN_FILENO);
                if (*saved_in < 0) {
                    perror("ocsh: dup");
                    close(fd);
                    return -1;
                }
                *changed_in = 1;
            }

            if (dup2(fd, target) < 0) {
                perror("ocsh: dup2");
                close(fd);
                return -1;
            }

            close(fd);

            /* Remove redirection operator and filename */
            int j = i;
            while (args[j + 2] != NULL) {
                args[j] = args[j + 2];
                j++;
            }

            args[j] = NULL;
            args[j + 1] = NULL;
        }
        else {
            i++;
        }
    }

    return 0;
}

/* Restore original standard input and output */
void restore_redirections(
    int saved_in,
    int saved_out,
    int changed_in,
    int changed_out
) {
    fflush(NULL);

    if (changed_in) {
        dup2(saved_in, STDIN_FILENO);
        close(saved_in);
    }

    if (changed_out) {
        dup2(saved_out, STDOUT_FILENO);
        close(saved_out);
    }
}

int main(void)
{
    char line[LINE_SIZE];

    char history[HISTORY_SIZE][LINE_SIZE];
    int history_count = 0;

    printf("Welcome to OCSH - UIR/ESIN\n");
    printf("Type 'info' for help.\n");

    /* Ignore SIGINT in the shell */
    struct sigaction sa_int;

    memset(&sa_int, 0, sizeof(sa_int));
    sa_int.sa_handler = SIG_IGN;
    sigemptyset(&sa_int.sa_mask);

    if (sigaction(SIGINT, &sa_int, NULL) < 0) {
        perror("ocsh: sigaction SIGINT");
        return 1;
    }

    /* Configure SIGCHLD */
    struct sigaction sa;

    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_sigchld;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_NOCLDSTOP;

    if (sigaction(SIGCHLD, &sa, NULL) < 0) {
        perror("ocsh: sigaction");
        return 1;
    }

    int last_status = 0;
    pid_t last_background_pid = 0;

    while (1) {

        reap_children();
        printf("ocsh> ");
        fflush(stdout);

        errno = 0;

        if (fgets(line, sizeof(line), stdin) == NULL) {

            if (errno == EINTR) {
                clearerr(stdin);
                reap_children();
                continue;
            }

            printf("\n");
            break;
        }

        /* Remove newline */
        line[strcspn(line, "\n")] = '\0';

        if (strlen(line) == 0) {
            continue;
        }

        /* Save command in history */
        if (history_count < HISTORY_SIZE) {
            snprintf(history[history_count],
                     LINE_SIZE,
                     "%s",
                     line);
            history_count++;
        }
        else {
            for (int j = 1; j < HISTORY_SIZE; j++) {
                strcpy(history[j - 1], history[j]);
            }

            snprintf(history[HISTORY_SIZE - 1],
                     LINE_SIZE,
                     "%s",
                     line);
        }

        /* Tokenize command */
        /* Parse command */
        char *args[MAX_ARGS];

        int argc = parse_line(line, args, MAX_ARGS);

        if (argc <= 0) {
            continue;
        }

        /* Expand environment variables */
        if (expand_variables(
                args,
                last_status,
                last_background_pid
            ) < 0) {
            continue;
        }

        if (argc == 0) {
            continue;
        }

        /* Detect background execution */
        int background = 0;

        int last = 0;

        while (args[last] != NULL)
            last++;

        if (last > 0 && strcmp(args[last - 1], "&") == 0) {
            background = 1;
            args[last - 1] = NULL;
            argc--;
        }

        /* Check whether the command contains a pipe */
        int has_pipe = 0;

        for (int j = 0; j < argc; j++) {
            if (strcmp(args[j], "->") == 0) {
                has_pipe = 1;
                break;
            }
        }

        /* Execute pipeline */
        if (has_pipe) {

            char **commands[MAX_COMMANDS];
            int command_count = 0;

            if (split_pipeline(
                    args,
                    argc,
                    commands,
                    &command_count
                ) < 0) {
                continue;
            }

            for (int j = 0; j < command_count; j++) {
                translate_alias(commands[j]);
            }

            if (background) {
                last_status = execute_pipeline_background(
                    commands,
                    command_count,
                    &last_background_pid
                );
            }
            else {
                last_status = execute_pipeline(commands, command_count);
            }
            continue;
        }

        /* Apply redirections */
        int saved_in;
        int saved_out;
        int changed_in;
        int changed_out;

        if (apply_redirections(
                args,
                &saved_in,
                &saved_out,
                &changed_in,
                &changed_out
            ) < 0) {

            restore_redirections(
                saved_in,
                saved_out,
                changed_in,
                changed_out
            );

            continue;
        }

        /* Ignore empty command after redirection parsing */
        if (args[0] == NULL) {
            restore_redirections(
                saved_in,
                saved_out,
                changed_in,
                changed_out
            );
            continue;
        }

        /* Execute builtin or external command */
        int should_exit = 0;
        int builtin_status = 0;

        int builtin_result = handle_builtin(
            args,
            history,
            history_count,
            &should_exit,
            &builtin_status
        );

        if (builtin_result == 1) {
            last_status = builtin_status;
        }
        else if (args[0] != NULL) {
            translate_alias(args);

            if (background) {
                last_status = execute_background(
                    args,
                    &last_background_pid
                );
            }
            else {
                last_status = execute_command(args);
            }
        }

        /* Restore standard input/output */
        restore_redirections(
            saved_in,
            saved_out,
            changed_in,
            changed_out
        );

        if (should_exit) {
            break;
        }
    }

    printf("OCSH terminated.\n");

    return 0;
}
