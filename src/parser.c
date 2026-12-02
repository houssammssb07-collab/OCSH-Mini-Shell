
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "parser.h"

#define PARSE_BUFFER_SIZE 8192

/*
 * Add an operator as a separate argument.
 */
static int add_operator(char **args, int *argc, int max_args,
                        char **write, const char *op, int len)
{
    if (*argc >= max_args - 1) {
        fprintf(stderr, "ocsh: too many arguments\n");
        return -1;
    }

    args[(*argc)++] = *write;

    for (int i = 0; i < len; i++)
        *(*write)++ = op[i];

    *(*write)++ = '\0';

    return 0;
}

/*
 * Parse a command line.
 * Supports:
 * - Spaces and tabs
 * - Single and double quotes
 * - Operators: ->, >, >>, <, &
 *
 * Returns the number of arguments or -1 on error.
 */
int parse_line(char *line, char **args, int max_args)
{
    static char storage[PARSE_BUFFER_SIZE];

    char *read = line;
    char *write = storage;

    int argc = 0;
    int started = 0;
    char quote = '\0';

    while (*read != '\0') {

        /* Ignore spaces outside quotes */
        if (quote == '\0' && (*read == ' ' || *read == '\t' ||
                              *read == '\n')) {

            if (started) {
                *write++ = '\0';
                started = 0;
            }

            read++;
            continue;
        }

        /* Handle quotes */
        if (*read == '\'' || *read == '"') {

            if (quote == '\0') {

                if (!started) {
                    if (argc >= max_args - 1) {
                        fprintf(stderr, "ocsh: too many arguments\n");
                        return -1;
                    }

                    args[argc++] = write;
                    started = 1;
                }

                quote = *read;
                read++;
                continue;
            }

            if (quote == *read) {
                quote = '\0';
                read++;
                continue;
            }
        }

        /* Handle backslash outside single quotes */
        if (*read == '\\' && quote != '\'') {

            read++;

            if (*read == '\0') {
                fprintf(stderr, "ocsh: incomplete escape sequence\n");
                return -1;
            }

            if (!started) {
                if (argc >= max_args - 1)
                    return -1;

                args[argc++] = write;
                started = 1;
            }

            *write++ = *read++;
            continue;
        }

        /* Recognize operators outside quotes */
        if (quote == '\0') {

            const char *op = NULL;
            int op_len = 0;

            if (read[0] == '-' && read[1] == '>') {
                op = "->";
                op_len = 2;
            }
            else if (read[0] == '>' && read[1] == '>') {
                op = ">>";
                op_len = 2;
            }
            else if (*read == '>') {
                op = ">";
                op_len = 1;
            }
            else if (*read == '<') {
                op = "<";
                op_len = 1;
            }
            else if (*read == '&') {
                op = "&";
                op_len = 1;
            }

            if (op != NULL) {

                if (started) {
                    *write++ = '\0';
                    started = 0;
                }

                if (add_operator(args, &argc, max_args,
                         &write, op, op_len) < 0)
                    return -1;

                read += op_len;
                continue;
            }
        }

        /* Start a new argument */
        if (!started) {

            if (argc >= max_args - 1) {
                fprintf(stderr, "ocsh: too many arguments\n");
                return -1;
            }

            args[argc++] = write;
            started = 1;
        }

        *write++ = *read++;
    }

    if (quote != '\0') {
        fprintf(stderr, "ocsh: unmatched quote\n");
        return -1;
    }

    if (started)
        *write++ = '\0';

    args[argc] = NULL;

    return argc;
}

/*
 * Expand environment and special variables:
 * $HOME, $USER, ${HOME}, $?, $!
 */
int expand_variables(char **args, int last_status,
                     pid_t last_background_pid)
{
    static char storage[PARSE_BUFFER_SIZE];
    char *write = storage;

    for (int i = 0; args[i] != NULL; i++) {

        char *read = args[i];
        char *start = write;

        while (*read != '\0') {

            if (*read == '$') {

                read++;

                /* Special variable $? */
                if (*read == '?') {

                    char number[32];

                    snprintf(number, sizeof(number), "%d",
                             last_status);

                    read++;

                    for (char *value = number; *value != '\0'; value++) {

                        if (write >= storage + PARSE_BUFFER_SIZE - 1) {
                            fprintf(stderr,
                                    "ocsh: expanded command too long\n");
                            return -1;
                        }

                        *write++ = *value;
                    }

                    continue;
                }

                /* Special variable $! */
                if (*read == '!') {

                    char number[32];

                    if (last_background_pid == 0)
                        number[0] = '\0';
                    else
                        snprintf(number, sizeof(number), "%ld",
                                 (long)last_background_pid);

                    read++;

                    for (char *value = number; *value != '\0'; value++) {

                        if (write >= storage + PARSE_BUFFER_SIZE - 1) {
                            fprintf(stderr,
                                    "ocsh: expanded command too long\n");
                            return -1;
                        }

                        *write++ = *value;
                    }

                    continue;
                }

                /* Normal environment variables */
                char name[256];
                int j = 0;

                if (*read == '{') {

                    read++;

                    while (*read != '\0' && *read != '}') {

                        if (j >= 255) {
                            fprintf(stderr,
                                    "ocsh: variable name too long\n");
                            return -1;
                        }

                        name[j++] = *read++;
                    }

                    if (*read != '}') {
                        fprintf(stderr,
                                "ocsh: invalid variable syntax\n");
                        return -1;
                    }

                    read++;
                }
                else {

                    while (isalnum((unsigned char)*read) ||
                           *read == '_') {

                        if (j >= 255) {
                            fprintf(stderr,
                                    "ocsh: variable name too long\n");
                            return -1;
                        }

                        name[j++] = *read++;
                    }
                }

                /* A dollar sign without a variable name */
                if (j == 0) {

                    if (write >= storage + PARSE_BUFFER_SIZE - 1)
                        return -1;

                    *write++ = '$';
                    continue;
                }

                name[j] = '\0';

                char *value = getenv(name);

                if (value != NULL) {

                    while (*value != '\0') {

                        if (write >= storage + PARSE_BUFFER_SIZE - 1) {
                            fprintf(stderr,
                                    "ocsh: expanded command too long\n");
                            return -1;
                        }

                        *write++ = *value++;
                    }
                }
            }
            else {

                if (write >= storage + PARSE_BUFFER_SIZE - 1) {
                    fprintf(stderr,
                            "ocsh: expanded command too long\n");
                    return -1;
                }

                *write++ = *read++;
            }
        }

        if (write >= storage + PARSE_BUFFER_SIZE) {
            fprintf(stderr, "ocsh: expanded command too long\n");
            return -1;
        }

        *write++ = '\0';
        args[i] = start;
    }

    return 0;
}
