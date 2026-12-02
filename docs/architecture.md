# Architecture du moteur

## Organisation des responsabilités

| Module | Responsabilité |
|---|---|
| src/app/ | Point d'entrée, arguments et modes d'exécution |
| src/game/ | Plateau, bitboards, captures, légalité et transitions |
| src/evaluation/ | Heuristique statique, dynamique et incrémentale |
| src/search/ | Negamax, classement des coups et contrôle de recherche |
| src/tactics/ | Recherche de preuves de victoire forcée |
| src/memory/ | Hachage Zobrist et tables de transposition |
| src/parallel/ | Lazy SMP, workers et affinité CPU |
| src/protocol/ | Protocoles moteur et arbitre |
| src/web/ | Serveur HTTP et gestion de la partie interactive |
| src/inspection/ | Inspection non destructive et traces de recherche |
| src/utils/ | Mesures et utilitaires |

## Dépendances principales

    Application / Web / Protocole
                 |
                 v
               Search
                 |
        +--------+--------+
        |        |        |
      Game   Evaluation  Tactics
        |        |
        +--------+
                 |
       Zobrist et tables TT

La recherche chronométrée peut utiliser Lazy SMP.
Chaque worker dispose de son état de recherche et partage
une table de transposition concurrente avec les autres workers.

Le moteur de jeu ne dépend pas de l'interface web.

## État réel et état simulé

Game représente le plateau et applique les règles.

Les recherches récursives utilisent des transitions réversibles.
Les coups simulés et les captures associées sont annulés
lors du retour vers la position parente.

Seuls les coups réels acceptés modifient la partie interactive
et alimentent le profil comportemental.

## Cycle d'une recherche

1. Récupération de la position et du profil comportemental.
2. Initialisation de la recherche et de son budget.
3. Démarrage des workers si la recherche parallèle est activée.
4. Génération et classement des candidats.
5. Analyse tactique et recherche récursive.
6. Sélection du meilleur résultat disponible.
7. Arrêt des workers et récupération des statistiques.
8. Application du coup réel ou affichage d'une suggestion.

## Inspection

L'inspecteur analyse une copie de la position à la demande.

SearchTrace enregistre des données facultatives pendant la recherche.
Les traces identifient la position d'origine, et la TT partagée
est consultée avant sa destruction.

Les lignes du cache sont obtenues par une véritable simulation
incrémentale, et non une approximation géométrique.

## Sauvegarde et relecture

Une sauvegarde JSON contient la version du format, le mode de jeu,
la profondeur et les coordonnées successives des coups.

Le serveur reconstruit une partie temporaire en validant les coups.
Il ne remplace la partie courante que si la reconstruction réussit.

La relecture ne modifie pas la partie réelle.
Les captures et le profil comportemental sont reconstruits.

## Documentation graphique

La page /architecture présente les modules, le cycle d'un coup,
les mécanismes de Negamax et les invariants de restauration.

Elle constitue un schéma pédagogique statique, tandis que
l'inspecteur affiche des données calculées par le moteur.


## Organisation du serveur HTTP

| Fichier | Responsabilité |
|---|---|
| Web.hpp | Interface publique du serveur |
| HttpServer.cpp | Sockets et communication HTTP |
| Routes.hpp / Routes.cpp | Routage et paramètres des requêtes |
| WebGame.hpp / WebGame.cpp | État et opérations de la partie |
| GameJson.cpp | Sérialisation JSON |

## Organisation de l'interface graphique

Les pages HTML contiennent la structure de l'interface.
Les styles sont regroupés dans web/css/.
Les scripts sont regroupés dans web/js/.

Le fichier app.js coordonne actuellement la partie et son affichage.
Les visualisations sont séparées dans web/js/inspection/ :

- controller.js : récupération et état des données.
- overlays.js : dessin des superpositions.
- details.js : informations détaillées.
- tooltip.js : informations au survol.
- descriptions.js : explications des algorithmes.
- menu.js : sélection des visualisations.
- last-move.js : inspection du dernier coup.
- search.js : inspection des recherches.

Les scripts sont chargés dans un ordre explicite, sans framework
ni compilation JavaScript supplémentaire.


### Organisation interne des regles et de l'evaluation

Le module game separe les responsabilites suivantes :

| Fichier | Responsabilite |
|---|---|
| Game.hpp | Etat du plateau et interface publique |
| Game.cpp | Pose, captures et victoire |
| GameInternal.hpp | Chronometrage interne et directions |
| FreeThree.cpp | Detection des trois libres |
| Transitions.cpp | Application et annulation des coups |
| ScopedMove.hpp | Restauration automatique par RAII |

Le module evaluation separe les calculs suivants :

| Fichier | Responsabilite |
|---|---|
| Evaluation.hpp | Interface et structures publiques |
| Evaluation.cpp | Score global et adaptation comportementale |
| EvaluationInternal.hpp | Poids et declarations internes |
| Patterns.cpp | Motifs, tables precalculees et memoisation |
| LineLayout.cpp | Geometrie et indexation des lignes |
| Incremental.cpp | Actualisation et restauration du cache |
| Behavior.hpp | Profil comportemental |

Les regles, les poids et les algorithmes restent independants
de cette organisation en fichiers.


### Organisation de l'application

Le point d'entree main.cpp configure le moteur et
selectionne le mode d'execution.

| Fichier | Responsabilite |
|---|---|
| Options.hpp | Configuration de l'application |
| Options.cpp | Analyse et validation des arguments |
| diagnostics/Benchmark.hpp | Interface du benchmark |
| diagnostics/Benchmark.cpp | Execution des benchmarks |

Les protocoles, le serveur web et le moteur de recherche
restent independants de cette organisation.


### Organisation de l'inspection

Les interfaces publiques Inspector.hpp et InspectorTrace.hpp
déclarent les fonctions utilisées par le serveur web.

Inspector.cpp réalise l'inspection du plateau, du hash Zobrist
et des transitions du cache d'évaluation.

InspectorTrace.cpp sérialise les traces de recherche en JSON.

SearchTrace.hpp contient les structures produites par le moteur.
Le format JSON et les algorithmes de recherche restent inchangés.


### Diagnostics et inspection web

Les diagnostics facultatifs sont regroupes dans src/diagnostics.

- DiagnosticOptions.hpp : options des mesures.
- Profiling.hpp et Timer.hpp : instrumentation temporelle.
- SearchStats.hpp : statistiques de recherche.
- SearchTrace.hpp : traces collectees par le moteur.
- Benchmark.hpp et Benchmark.cpp : benchmarks.
- Reports.hpp et Reports.cpp : rapports de benchmark.

SearchResult.hpp reste dans search et contient le resultat
d'une recherche ainsi que ses donnees de diagnostic.

Les fichiers de presentation de l'inspecteur sont situes
dans src/web/inspection.

Le moteur de recherche ne depend pas du serveur web pour
collecter ses traces.

La profondeur maximale, le budget temporel et les deadlines
restent des mecanismes fonctionnels du moteur.
