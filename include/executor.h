#ifndef EXECUTOR_H
#define EXECUTOR_H

#include <sys/types.h>
#include "builtins.h"

int execute_command(char **args);
int execute_pipeline(char ***commands, int count);
int execute_background(char **args, const char history[][LINE_SIZE],
                       int history_count, pid_t *background_pid);
int execute_pipeline_background(char ***commands, int count, pid_t *background_pid);

#endif
