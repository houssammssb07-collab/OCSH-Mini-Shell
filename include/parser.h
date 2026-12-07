
#ifndef PARSER_H
#define PARSER_H

#include <sys/types.h>

#define MAX_ARGS 128

/* Type conservé même si le texte d’un mot ressemble à un opérateur. */
typedef enum { WORD, PIPE, OUTPUT, APPEND, INPUT, BACKGROUND } TokenType;

/*
 * Decoupe une ligne de commande en arguments.
 * Reconnaît les guillemets et les opérateurs :
 * ->, >, >>, < et &.
 *
 * Retourne le nombre d'arguments.
 * Retourne -1 en cas d'erreur.
 */
int parse_line(char *line, char **args, TokenType *types, int max_args);
int expand_variables(char **args, int last_status, pid_t last_background_pid);

#endif
