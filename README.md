# OCSH — Mini Shell en C

Projet de mini-interpréteur de commandes réalisé en langage C dans le cadre du cours de **Systèmes d’Exploitation — UIR/ESIN**.

## 1. Présentation

OCSH lit les commandes saisies par l'utilisateur, les analyse, puis exécute les commandes internes ou lance des programmes externes. Le projet met en pratique les mécanismes Unix/Linux : processus, `fork()`, `execvp()`, `waitpid()`, tubes, redirections et signaux.

## 2. Fonctionnalités implémentées

- Boucle interactive (REPL) avec invite `ocsh>`.
- Analyse des arguments, espaces, tabulations, guillemets simples et doubles.
- Commandes internes : `quit`, `exit`, `go`/`cd`, `path`/`pwd`, `say`/`echo`, `info`/`help`, `past`/`history`, `osinfo`, `clear`, `whoami`, `environ`.
- Alias de commandes externes : `list` (`ls`), `show` (`cat`), `copy` (`cp`), `move` (`mv`), `del` (`rm`), `newdir` (`mkdir`), `newfile` (`touch`).
- Exécution de programmes externes avec `fork()`, `execvp()` et `waitpid()`.
- Redirections d'entrée/sortie : `<`, `>`, `>>`.
- Tubes (pipelines) avec l'opérateur personnalisé `->`.
- Exécution en arrière-plan avec `&` et affichage du PID/PGID.
- Gestion de `SIGINT` et `SIGCHLD`, avec récupération des processus terminés.
- Expansion de variables d'environnement `$VAR` et `${VAR}`, ainsi que `$?` (statut précédent) et `$!` (dernier PID lancé en arrière-plan).
- Historique des 100 dernières commandes de la session.

## 3. Prérequis

- Linux ou environnement compatible POSIX (Ubuntu recommandé).
- GCC.
- GNU Make.

Sous Windows, Ubuntu via WSL peut être utilisé.

## 4. Compilation

Depuis le dossier du projet :

```bash
make clean
make
```

Le binaire `ocsh` est généré à la racine du projet.

Compilation manuelle équivalente :

```bash
gcc -Wall -Wextra -Werror -Iinclude \
  src/main.c src/parser.c src/executor.c src/builtins.c \
  -o ocsh
```

## 5. Exécution

```bash
./ocsh
```

Pour quitter :

```text
ocsh> exit
```

## 6. Exemples d'utilisation

```text
ocsh> list
ocsh> go ..
ocsh> path
ocsh> say hello > f.txt
ocsh> show f.txt
ocsh> show f.txt -> wc -l
ocsh> sleep 10 &
ocsh> ps
ocsh> osinfo
```

Autres exemples :

```text
ocsh> say Bonjour tout le monde
ocsh> say ligne1 > sortie.txt
ocsh> say ligne2 >> sortie.txt
ocsh> show < sortie.txt
ocsh> list -> sort -> wc -l
ocsh> not_a_real_command
ocsh> say $?
ocsh> sleep 5 &
ocsh> say $!
```

**Attention :** les pipelines utilisent `->` dans OCSH, et non `|`.

## 7. Organisation du projet

```text
OCSH-Mini-Shell/
├── include/
│   ├── builtins.h
│   ├── executor.h
│   └── parser.h
├── src/
│   ├── builtins.c
│   ├── executor.c
│   ├── main.c
│   └── parser.c
├── Makefile
├── README.md
├── report.pdf
├── demo.mp4
└── .gitignore
```

- `main.c` : boucle principale, signaux, historique, redirections et orchestration.
- `parser.c` : découpage de la ligne et expansion des variables.
- `builtins.c` : commandes internes et alias.
- `executor.c` : lancement des processus, pipelines et arrière-plan.
- `include/` : interfaces des modules.
- `Makefile` : compilation et nettoyage.

## 8. Limites connues

Cette version est un mini-shell pédagogique et non un remplacement complet de Bash. Les fonctionnalités suivantes ne sont pas implémentées dans cette version : scripts shell, structures `if/for/while`, substitution de commandes `$(...)`, fichier de configuration `.ocshrc`, autocomplétion, commandes `jobs/fg/bg` et commande interne `export`. Les redirections sont prises en charge pour une commande simple ; leur combinaison avec un pipeline n'est pas gérée comme dans Bash.

L'historique est conservé uniquement en mémoire pendant la session.

## 9. Tests de validation

Après compilation, tester au minimum :

1. `list`, `go ..`, `path`.
2. `say hello > f.txt`, puis `show f.txt`.
3. `show f.txt -> wc -l`.
4. `list -> sort -> wc -l`.
5. `sleep 5 &`, puis `say $!`.
6. Une commande invalide, puis `say $?`.
7. `osinfo`, `past`, `whoami`, `environ`.
8. Une redirection sans nom de fichier : `say hello >` (le shell doit afficher une erreur et rester utilisable).


## 10. Demonstration Video

The complete demonstration of the OCSH Mini Shell is available here:

[▶ Watch the demonstration video](demo.mp4)


## 11. Auteur et dépôt

### Membres du groupe

Projet réalisé par :

- Houssam Moussebih
- Riad Bendijour
- Abderrahmane Amine
- Rayan Tyidrini

### Dépôt GitHub

Le code source, le rapport et la vidéo de démonstration sont disponibles sur notre dépôt GitHub :

[OCSH-Mini-Shell – GitHub](https://github.com/houssammssb07-collab/OCSH-Mini-Shell)
