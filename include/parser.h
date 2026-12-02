
#ifndef PARSER_H
#define PARSER_H

#include <sys/types.h>

#define MAX_ARGS 128

/*
 * Decoupe une ligne de commande en arguments.
 * Reconnaît les guillemets et les opérateurs :
 * ->, >, >>, < et &.
 *
 * Retourne le nombre d'arguments.
 * Retourne -1 en cas d'erreur.
 */
int parse_line(char *line, char **args, int max_args);
int expand_variables(char **args, int last_status, pid_t last_background_pid);

#endif
