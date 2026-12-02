# Gomoku — École 42

Moteur de Gomoku en C++17 intégrant les règles de capture,
une intelligence artificielle parallèle et une interface web
interactive permettant de visualiser les algorithmes utilisés.

## Prérequis

- Linux.
- GNU Make.
- Clang avec prise en charge de LTO.
- Python 3 et un compilateur C++ pour les tests.
- Un navigateur web pour l'interface graphique.

## Compilation

    make -j2

Un seul exécutable est produit : `Gomoku`.

La compilation utilise C++17, O3, les instructions natives du
processeur, Full LTO et le multithreading.

Le binaire doit être recompilé sur une autre machine.

## Utilisation

Interface graphique :

    ./Gomoku --web --port 8080

Ouvrir http://localhost:8080 dans un navigateur.

Documentation graphique :

    http://localhost:8080/architecture

Autres modes :

    ./Gomoku --engine --depth 10 --time-ms 500
    ./Gomoku --referee
    ./Gomoku --bench --depth 7 --runs 3
    make test
    ./Gomoku --help

Le mode web utilise par défaut une profondeur maximale de 10
et un budget de recherche de 470 millisecondes.

## Règles

- Plateau de 19 × 19 intersections.
- Alternance des joueurs.
- Capture des paires adverses dans huit directions.
- Captures multiples autorisées, aucune capture passive.
- Interdiction du double-trois, sauf exception par capture.
- Victoire par dix pierres capturées.
- Victoire par alignement de cinq pierres ou plus si aucune
  capture légale ne permet de neutraliser la victoire.

## Intelligence artificielle

Le moteur combine Negamax, Alpha-Beta, Iterative Deepening,
PVS, LMR, classement tactique des candidats, tables de
transposition, hachage Zobrist et recherche parallèle Lazy SMP.

L'évaluation utilise les alignements, les menaces, les captures
et un profil comportemental construit à partir des coups réels.

Les bitboards, les transitions réversibles Apply/Undo et
l'évaluation incrémentale réduisent le coût des simulations.

## Interface graphique

- Humain contre humain, humain contre IA et IA contre IA.
- Suggestions de coups et statistiques de recherche.
- Annulation, sauvegarde JSON, chargement et relecture.
- Visualisation des candidats, scores et coups légaux.
- Inspection Zobrist, bitboards, captures et cache incrémental.
- Inspection TT, PVS, LMR, Alpha-Beta, Lazy SMP et autres
  informations enregistrées pendant la recherche.
- Documentation graphique de l'architecture.

Les visualisations avancées sont facultatives.
Les simulations d'inspection ne modifient pas la partie réelle.

## Organisation

    src/
        app/          Point d'entrée
        game/         Règles et état du jeu
        evaluation/   Heuristique et cache incrémental
        search/       Recherche principale
        tactics/      Preuves tactiques
        memory/       Zobrist et tables de transposition
        parallel/     Exécution parallèle
        protocol/     Protocoles externes
        web/          Serveur HTTP
        inspection/   Inspection et traces
        utils/        Utilitaires
    web/              Ressources de l'interface graphique
    tests/            Tests automatisés
    scripts/          Validation et diagnostics
    docs/             Documentation technique

## Validation

Tests rapides :

    make check

Validation complète :

    bash scripts/validate.sh full

AddressSanitizer et UndefinedBehaviorSanitizer :

    bash scripts/validate.sh sanitizers

Tests HTTP :

    make check-web

Mesure mémoire :

    bash scripts/diagnostics/measure_rss.sh 7 3

## Nettoyage

    make clean
    make fclean
    make re

## Documentation

- [Architecture](docs/architecture.md)
- [Algorithmes](docs/algorithmes.md)
- [Configuration](docs/configuration.md)
- [Validation](docs/validation.md)
- [Conformité au sujet](docs/conformite.md)


### Lancement et tests

- `./Gomoku` lance directement l'interface web.
- `./Gomoku --web` reste disponible.
- `make test` execute la suite principale des tests.
- `make check-smoke` execute les autotests rapides.

Les trois modes graphiques, les benchmarks et les
protocoles moteur et arbitre sont conserves.

Documentation des outils de validation : [scripts/README.md](scripts/README.md).
