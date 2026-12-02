# Algorithmes du moteur

## Représentation du jeu

### Bitboards

Les masques binaires accélèrent les opérations locales sur le plateau,
notamment la recherche de pierres et de motifs.

### Apply / Undo

Une simulation modifie temporairement la position.
Les informations nécessaires à sa restauration sont enregistrées.
Les objets RAII facilitent la restauration automatique des états.

### Zobrist

Une clé de 64 bits représente la position par combinaison XOR
des contributions des pierres et des métadonnées.

Une transition incrémentale évite de recalculer systématiquement
la clé complète. Les collisions restent théoriquement possibles.

## Recherche

### Génération des candidats

Les fenêtres locales réduisent le nombre de coups considérés.
Des priorités tactiques et des mécanismes d'extension complètent
la sélection. Cette génération n'est pas exhaustive.

### Negamax et Alpha-Beta

Negamax exploite la symétrie des évaluations des deux joueurs.
Alpha-Beta interrompt les branches qui ne peuvent plus améliorer
le résultat dans la fenêtre considérée.

### Iterative Deepening

La profondeur augmente progressivement.
La dernière itération terminée est conservée lorsque la recherche
est interrompue, avec un coup légal de secours si nécessaire.

### Principal Variation Search (PVS)

Une fenêtre réduite teste certains candidats après le premier coup.
Une recherche supplémentaire est effectuée lorsque nécessaire.

### Late Move Reductions (LMR)

Certains coups tardifs sont recherchés à une profondeur réduite.
Les protections tactiques limitent ces réductions.
Les coups prometteurs peuvent être recherchés à nouveau.

### Killer Moves et History Heuristic

Les coups efficaces lors des recherches précédentes sont mémorisés
afin d'améliorer le classement des candidats ultérieurs.

## Mémoire

### Tables de transposition

Les entrées mémorisent une clé, une profondeur, un score,
un meilleur coup et le type de borne :

- EXACT : valeur exacte relativement à la recherche effectuée.
- LOWER : borne inférieure.
- UPPER : borne supérieure.

Une entrée suffisamment profonde peut éviter une nouvelle exploration.

### Lazy SMP

Plusieurs workers effectuent des recherches distinctes avec une
échéance commune et une table de transposition partagée.

Le moteur utilise quatre workers par défaut.
La TT peut utiliser Atomic128 ou un mécanisme de verrouillage portable.

Les résultats disponibles sont comparés selon la stratégie
de sélection du moteur.

## Évaluation

### Heuristique statique

L'évaluation compare les contributions des deux joueurs :
alignements, ouvertures, menaces continues ou discontinues,
captures potentielles, captures réalisées et motifs combinés.

### Heuristique dynamique

Les coups réels alimentent un profil comportemental.
Après au moins quatre coups observés et deux signaux,
certaines contributions peuvent être renforcées jusqu'à 10 %.

Le profil est figé pendant une recherche.
Les positions importées par le protocole sans historique
utilisent un profil neutre.

### Cache incrémental

Les contributions des 112 lignes du plateau sont mémorisées.
Les lignes concernées par une transition sont actualisées
et leurs anciennes contributions permettent une restauration.

La matérialisation du cache peut être différée tant que
l'évaluation n'est pas nécessaire.

## Recherche tactique

VCF (Victory by Continuous Fours) recherche des victoires forcées
dans des limites de profondeur, de temps et de nombre de sondes.

Une preuve positive peut influencer le classement des candidats.
L'absence de preuve ne démontre pas l'absence de victoire forcée.

La recherche tactique ne remplace pas Negamax.

## Interprétation des visualisations

Les scores retournés par Alpha-Beta ne sont pas tous exacts.
La profondeur retenue ne représente pas la profondeur visitée
dans chacune des branches.

Une suite reconstruite depuis la TT n'est pas nécessairement
la variation principale historique de la recherche.

Les compteurs par branche agrègent le travail des descendants.
