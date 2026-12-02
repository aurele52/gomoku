# Configuration et utilisation

Le moteur officiel ne nécessite aucune variable d'environnement.

## Commandes principales

    make -j2
    ./Gomoku --web --port 8080
    ./Gomoku --engine --depth 10 --time-ms 500
    ./Gomoku --referee
    ./Gomoku --bench --depth 7 --runs 3
    make test
    ./Gomoku --help

Le protocole moteur reçoit une position sur l'entrée standard.

Un budget temporel nul sélectionne une recherche à profondeur fixe.
Le mode web utilise par défaut un budget de 470 ms.

## Paramètres opérationnels

| Option | Rôle |
|---|---|
| --threads N | Nombre de workers Lazy SMP, quatre par défaut |
| --affinity LIST | Liste facultative des CPU autorisés |

Exemples :

    ./Gomoku --threads 8
    ./Gomoku --threads 4 --affinity 0,1,2,3

La table de transposition partagée utilise automatiquement
Atomic128 lorsque cette implémentation est disponible,
sinon un mutex.

Les deux mécanismes restent testés séparément.

## Algorithmes du moteur

Le moteur utilise systématiquement LMR, PVS et
l'évaluation incrémentale dans leur configuration validée.

Les preuves tactiques VCF et Lazy SMP restent soumis
à leurs conditions normales d'utilisation.

Les anciens interrupteurs expérimentaux ont été retirés.
Il n'existe plus de sélection entre ces variantes du moteur.

## Diagnostics

| Variable | Rôle |
|---|---|
| `--tree` en mode moteur | Rapport de profondeur et de travail |
| `--lmr-stats` | Statistiques LMR et PVS |

Les rapports DEPTH_REPORT et WORK_REPORT sont écrits sur stderr.

Exemples :

    ./Gomoku --engine --depth 10 --time-ms 470 --tree
    ./Gomoku --bench --depth 7 --runs 3 --lmr-stats

L'option --lmr-stats ne déclenche pas le profilage temporel.
Les rapports LMR sont émis pour chaque recherche racine.
Le protocole MOVE sur stdout reste inchangé.

## Compilation

Le seul binaire de production est Gomoku.
Le Makefile utilise Clang, C++17, O3, Full LTO et les
instructions natives du processeur.

Les configurations de tests et de sanitizers servent exclusivement
à la validation du code.


## Vérification différentielle

    make check-differential

Cette commande compile temporairement le moteur avec les
cinq vérifications différentielles activées :

- Évaluation incrémentale.
- Hash Zobrist.
- Alignements gagnants.
- Classification LMR.
- Captures défensives.

Ces contrôles sont désactivés à la compilation dans le
moteur officiel.

La compilation de validation utilise GOMOKU_TEST_VERIFY.
Il s'agit d'une macro de compilation, pas d'une variable
d'environnement.

La copie temporaire est automatiquement supprimée.
Le binaire officiel reste inchangé.
