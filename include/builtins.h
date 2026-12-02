#ifndef BUILTINS_H
#define BUILTINS_H

#define LINE_SIZE 1024

int handle_builtin(
    char **args,
    const char history[][LINE_SIZE],
    int history_count,
    int *should_exit,
    int *exit_status
);

void translate_alias(char **args);

#endif
