# Démonstration vidéo — OCSH

Le professeur demande une démonstration vidéo avec la caméra activée. La vidéo doit être enregistrée par les membres du groupe ; ce fichier est un guide de tournage.

## Avant l'enregistrement

1. Ouvrir un terminal Ubuntu/WSL dans le dossier du projet.
2. Exécuter `make clean && make`.
3. Lancer `./ocsh`.
4. Activer la caméra et vérifier que le terminal reste lisible.
5. Préparer une courte présentation : objectif, architecture des fichiers, puis démonstration.

## Déroulement conseillé

Présenter les commandes dans cet ordre :

```text
list
go ..
path
say hello > f.txt
show f.txt
show f.txt -> wc -l
sleep 10 &
ps
osinfo
```

Ajouter ensuite, si le temps le permet :

```text
say Bonjour tout le monde
list -> sort -> wc -l
say $?
sleep 5 &
say $!
past
```

## Explications à donner pendant la vidéo

- `fork()` crée le processus fils.
- `execvp()` lance le programme externe dans le fils.
- `waitpid()` permet au parent d'attendre un processus au premier plan.
- `pipe()` et `dup2()` relient les commandes d'un pipeline.
- `open()` et `dup2()` réalisent les redirections.
- `SIGCHLD` et `waitpid(..., WNOHANG)` permettent de récupérer les processus terminés en arrière-plan.

## Conseils

- Faire parler chaque membre du groupe.
- Montrer les fichiers `main.c`, `parser.c`, `executor.c` et `builtins.c`.
- Ne pas lire le code ligne par ligne : expliquer le rôle des fonctions importantes.
- Enregistrer une vidéo claire, courte et avec la caméra visible.
- Enregistrer le fichier final sous le nom `demo.mp4` à la racine du dépôt.
