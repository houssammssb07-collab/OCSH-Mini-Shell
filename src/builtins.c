#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pwd.h>
#include <sys/types.h>

#include "builtins.h"

extern char **environ;


int handle_builtin(
    char **args,
    const char history[][LINE_SIZE],
    int history_count,
    int *should_exit,
    int *exit_status
) {
    if (exit_status != NULL)
        *exit_status = 0;

    if (args[0] == NULL)
        return 1;

    /* quit / exit */
    if (strcmp(args[0], "quit") == 0 ||
        strcmp(args[0], "exit") == 0) {
        *should_exit = 1;
        return 1;
    }

    /* go / cd */
    if (strcmp(args[0], "go") == 0 ||
        strcmp(args[0], "cd") == 0) {

        const char *directory = args[1];

        if (directory == NULL)
            directory = getenv("HOME");

        if (directory == NULL || chdir(directory) != 0) {
            perror("ocsh: go");
            if (exit_status != NULL)
                *exit_status = 1;
        }

        return 1;
    }

    /* path / pwd */
    if (strcmp(args[0], "path") == 0 ||
        strcmp(args[0], "pwd") == 0) {

        char cwd[4096];

        if (getcwd(cwd, sizeof(cwd)) != NULL)
            printf("%s\n", cwd);
        else {
            perror("ocsh: path");
            if (exit_status != NULL)
                *exit_status = 1;
        }

        return 1;
    }

    /* say / echo */
    if (strcmp(args[0], "say") == 0 ||
        strcmp(args[0], "echo") == 0) {

        for (int i = 1; args[i] != NULL; i++) {
            if (i > 1)
                printf(" ");
            printf("%s", args[i]);
        }

        printf("\n");
        return 1;
    }

    /* info / help */
    if (strcmp(args[0], "info") == 0 ||
        strcmp(args[0], "help") == 0) {

        printf("OCSH - Available commands:\n");
        printf("Navigation: go, path\n");
        printf("Display: say, clear, whoami, environ\n");
        printf("History: past\n");
        printf("System: osinfo\n");
        printf("File management: list, show, copy, move, del\n");
        printf("Directories: newdir, newfile\n");
        printf("Execution: &, ->, >, >>, <\n");
        printf("Exit: quit, exit\n");

        return 1;
    }

    /* past / history */
    if (strcmp(args[0], "past") == 0 ||
        strcmp(args[0], "history") == 0) {

        for (int i = 0; i < history_count; i++)
            printf("%d  %s\n", i + 1, history[i]);

        return 1;
    }

    /* osinfo */
    if (strcmp(args[0], "osinfo") == 0) {
        printf("Systèmes d’Exploitation – UIR/ESIN\n");
        return 1;
    }

    /* clear */
    if (strcmp(args[0], "clear") == 0) {
        printf("\033[H\033[J");
        fflush(stdout);
        return 1;
    }

    /* whoami */
    if (strcmp(args[0], "whoami") == 0) {

        struct passwd *pw = getpwuid(getuid());

        if (pw != NULL)
            printf("%s\n", pw->pw_name);
        else {
            perror("ocsh: whoami");
            if (exit_status != NULL)
                *exit_status = 1;
        }

        return 1;
    }

    /* environ */
    if (strcmp(args[0], "environ") == 0) {

        for (int i = 0; environ[i] != NULL; i++)
            printf("%s\n", environ[i]);

        return 1;
    }

    return 0;
}


/* External command aliases */
void translate_alias(char **args)
{
    if (args[0] == NULL)
        return;

    if (strcmp(args[0], "list") == 0)
        args[0] = "ls";

    else if (strcmp(args[0], "show") == 0)
        args[0] = "cat";

    else if (strcmp(args[0], "copy") == 0)
        args[0] = "cp";

    else if (strcmp(args[0], "move") == 0)
        args[0] = "mv";

    else if (strcmp(args[0], "del") == 0)
        args[0] = "rm";

    else if (strcmp(args[0], "newdir") == 0)
        args[0] = "mkdir";

    else if (strcmp(args[0], "newfile") == 0)
        args[0] = "touch";

    else if (strcmp(args[0], "environ") == 0)
        args[0] = "env";
}
