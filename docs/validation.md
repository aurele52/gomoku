# Validation du moteur

## Commandes

    make check
    make check-all
    make check-web
    bash scripts/validate.sh full
    bash scripts/validate.sh sanitizers

La validation complète comprend les tests des règles,
de l'évaluation, de la recherche, des menaces tactiques,
des structures concurrentes et de l'interface HTTP.

## Couverture des candidats

    make check-coverage

Le corpus conserve les positions utilisées pour la régression.

Deux lacunes de génération sont connues et documentées par
les tests. La génération n'est donc pas exhaustive.

## Benchmark de référence

Position fixe de dix coups, recherche à profondeur 7 :

    ./Gomoku --bench --depth 7 --runs 5

| Indicateur | Valeur |
|---|---:|
| Meilleur coup | (10,11) |
| Score | 17209 |
| Nœuds | 188744 |
| Évaluations | 107368 |
| Coupures | 26120 |
| Temps moyen sur cinq mesures | 64,570 ms |

Ces valeurs constituent une référence de non-régression
sur une position fixe, pas une mesure exhaustive de la
puissance du moteur.

Une validation HTTP a mesuré un temps moyen de 458,462 ms
et un maximum de 470,474 ms.

Les tests du moteur, les vérifications concurrentes,
ASan et UBSan ont également été exécutés avec succès.

## Limites

- Les mesures dépendent de la machine et des positions.
- Le benchmark fixe ne mesure pas toute la puissance de jeu.
- Les sanitizers existants ciblent principalement le moteur.
- Les interactions graphiques nécessitent un contrôle manuel.
- Les séquences VCF et la génération des candidats ne sont
  pas exhaustives pour toutes les profondeurs.


## Limites de la recherche

La génération des candidats est sélective.
Le corpus de couverture identifie deux positions dans
lesquelles certaines défenses légales ne figurent pas
parmi les candidats locaux.

Le moteur conserve un coup légal de secours si aucune
itération complète n'est disponible. Ce coup n'offre
pas de garantie d'optimalité tactique.

L'inspecteur peut reconstruire une suite de coups depuis
la table de transposition. Le moteur ne conserve pas
systématiquement une variation principale intégrale
enregistrée pendant la recherche.

Les recherches de preuves tactiques sont bornées.
Elles ne démontrent pas l'absence de victoire forcée
lorsqu'aucune preuve n'est trouvée.

## Organisation des tests

Les tests sont répartis par responsabilité :

- game : règles, bitboards et transitions réversibles.
- evaluation : heuristique et évaluation incrémentale.
- search : recherche, profondeur et couverture.
- memory : hachage et tables de transposition.
- tactics : scénarios tactiques et comparaisons.
- reference : modèles réservés à la validation.
- fixtures : corpus de positions reproductibles.
- common : assertions et utilitaires partagés.

Les modèles de référence ne sont pas utilisés par
l'exécutable de production.

Les exécutables des tests sont générés dans
build/tests/bin/. Le répertoire tests/ contient
uniquement les sources et les données de validation.

## Qualité et formatage du code

Le projet utilise ClangFormat avec une configuration commune
aux sources C++ et aux tests.

La norme repose sur le style LLVM adapté à une indentation
de quatre espaces et une longueur souhaitée de 100 caractères.

Formatage automatique :

    make format

Vérification sans modification :

    make check-format

Analyse statique des sources de production :

    make lint

Clang-Tidy complète les avertissements du compilateur et les
sanitizers. Les diagnostics doivent être examinés avant correction.

Ces outils sont facultatifs pour la compilation du moteur.
Ils ne modifient pas les paramètres de recherche ni les
options d'optimisation du binaire officiel.

## Diagnostics mémoire et concurrence

Memcheck ne remonte aucune erreur sur les scénarios exécutés,
y compris la recherche et la table de transposition Atomic128.

ThreadSanitizer a validé les recherches avec deux, quatre et huit
workers, avec la table partagée utilisant les mutex ou Atomic128.

Helgrind et DRD signalent des accès aux variables statiques
locales de configuration et au drapeau atomique d'interruption.
L'examen du code indique de probables faux positifs liés à
la prise en charge de ces mécanismes C++.

Ces résultats ne constituent pas une preuve exhaustive
d'absence de défaut concurrent.

Le profilage utilise Callgrind, Cachegrind, Massif et perf stat.
L'enregistrement perf record est restreint sur le poste de test
par les permissions du système.
