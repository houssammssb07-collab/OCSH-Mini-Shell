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
    const TokenType *types,
    int argc,
    char ***commands,
    int *command_count
) {
    int count = 0;
    int start = 0;

    for (int i = 0; i < argc; i++) {
        if (types[i] == PIPE) {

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

/* Valider les opérateurs avant toute ouverture ou création de fichier. */
static int check_operators(const TokenType *types, int argc, int *has_pipe)
{
    int has_redirection = 0;
    *has_pipe = 0;
    for (int i = 0; i < argc; i++) {
        if (types[i] == PIPE) {
            *has_pipe = 1;
        } else if (types[i] == BACKGROUND) {
            fprintf(stderr, "ocsh: '&' must be at the end of the command\n");
            return -1;
        } else if (types[i] != WORD) {
            if (++i >= argc || types[i] != WORD) {
                fprintf(stderr, "ocsh: missing filename after redirection\n");
                return -1;
            }
            has_redirection = 1;
        }
    }
    if (*has_pipe && has_redirection) {
        fprintf(stderr, "ocsh: redirections in pipelines are not supported\n");
        return -1;
    }
    return 0;
}

/* Apply input and output redirections */
int apply_redirections(
    char **args,
    TokenType *types,
    int argc,
    int *saved_in,
    int *saved_out,
    int *changed_in,
    int *changed_out
) {
    *saved_in = -1;
    *saved_out = -1;
    *changed_in = 0;
    *changed_out = 0;

    for (int i = 0; i < argc; ) {

        int fd = -1;
        int target = -1;

        if (types[i] != WORD) {
            if (types[i] == OUTPUT) {
                target = STDOUT_FILENO;
                fd = open(args[i + 1],
                          O_WRONLY | O_CREAT | O_TRUNC,
                          0644);
            }
            else if (types[i] == APPEND) {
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

            /* Retirer l'opérateur et son nom de fichier, sans perdre les types. */
            memmove(&args[i], &args[i + 2], (argc - i - 1) * sizeof *args);
            memmove(&types[i], &types[i + 2], (argc - i - 2) * sizeof *types);
            argc -= 2;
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

        /* Refuser la ligne entière plutôt que lancer un fragment tronqué. */
        size_t end = strcspn(line, "\n");
        if (end == sizeof line - 1) {
            int too_long = 0;
            for (;;) {
                errno = 0;
                int c = fgetc(stdin);
                if (c == EOF && errno == EINTR) {
                    clearerr(stdin);
                    continue;
                }
                if (c == EOF || c == '\n')
                    break;
                too_long = 1;
            }
            if (too_long) {
                fprintf(stderr, "ocsh: line too long\n");
                last_status = 2;
                continue;
            }
        }
        line[end] = '\0';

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

        char *args[MAX_ARGS];
        TokenType types[MAX_ARGS];
        int argc = parse_line(line, args, types, MAX_ARGS);
        if (argc < 0) {
            last_status = 2;
            continue;
        }
        if (argc == 0)
            continue;

        if (expand_variables(args, last_status, last_background_pid) < 0) {
            last_status = 2;
            continue;
        }

        int background = types[argc - 1] == BACKGROUND;
        if (background)
            args[--argc] = NULL;
        if (argc == 0) {
            fprintf(stderr, "ocsh: missing command before '&'\n");
            last_status = 2;
            continue;
        }

        int has_pipe;
        if (check_operators(types, argc, &has_pipe) < 0) {
            last_status = 2;
            continue;
        }

        /* Execute pipeline */
        if (has_pipe) {

            char **commands[MAX_COMMANDS];
            int command_count = 0;

            if (split_pipeline(
                    args,
                    types,
                    argc,
                    commands,
                    &command_count
                ) < 0) {
                last_status = 2;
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
                types,
                argc,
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

            last_status = 1;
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

        /* Les commandes internes ne modifient le parent qu'au premier plan. */
        int should_exit = 0;
        int builtin_status = 0;
        if (background) {
            last_status = execute_background(args, history, history_count,
                                             &last_background_pid);
        } else if (handle_builtin(args, history, history_count,
                                  &should_exit, &builtin_status)) {
            last_status = builtin_status;
        } else {
            translate_alias(args);
            last_status = execute_command(args);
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
