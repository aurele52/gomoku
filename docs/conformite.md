# Conformité au sujet Gomoku

## Règles

Le moteur implémente le plateau 19 × 19, les captures de paires,
les captures multiples, l'interdiction du double-trois avec
exception par capture et les conditions de victoire.

Les cas limites comprennent les alignements de cinq cassables,
les captures défensives, les alignements de plus de cinq pierres,
les victoires par capture et les coups interdits après la fin.

## Interface

L'interface web propose les modes humain contre humain et
humain contre IA, les suggestions, un chronomètre de recherche
et l'affichage des captures.

Le mode IA contre IA est également disponible.

## Recherche et heuristique

Negamax avec Alpha-Beta constitue la recherche principale.
La génération par fenêtres locales réduit l'espace de recherche.

L'heuristique prend en compte les alignements, leur liberté,
leurs possibilités d'évolution, les captures réalisées ou
potentielles et les configurations avantageuses des deux joueurs.

Le profil dynamique est construit à partir des coups réellement
joués et reste constant pendant les simulations.

## Fonctionnalités supplémentaires

- Partie IA contre IA.
- Annulation avec restauration des captures et du profil.
- Inspection des algorithmes et statistiques internes.
- Sauvegarde, chargement et relecture.
- Documentation graphique de l'architecture.

L'acceptation de ces fonctionnalités comme bonus distincts
relève du correcteur.

## Vérifications finales

- Compilation depuis un clone neuf.
- Absence de relink inutile.
- Fonctionnement sur une machine de correction.
- Respect du budget moyen pendant une partie.
- Profondeur effectivement explorée.
- Partie réelle contre le correcteur.
- Démonstration des règles et des fonctionnalités graphiques.

Les résultats automatisés ne garantissent pas la note finale.


## Interprétation des situations simultanées

Une victoire par dix pierres capturées est prioritaire.

Lorsqu'un alignement adverse de cinq pierres reste présent
après la réponse du joueur, cet alignement peut provoquer
la victoire adverse avant la validation d'un nouvel
alignement gagnant du joueur courant.

Une capture permettant d'atteindre dix pierres peut
constituer une défense pertinente contre un alignement,
même si elle ne retire aucune pierre de cet alignement.

Ces situations sont couvertes par les tests de règles.
