# Scripts de validation et de diagnostic

Les commandes sont donnees depuis la racine du projet.

## Validation principale

| Commande | Fonction |
|---|---|
| `make test` | Suite principale |
| `bash scripts/validate.sh smoke` | Autotests rapides |
| `bash scripts/validate.sh quick` | Tests principaux |
| `bash scripts/validate.sh parallel` | Tests paralleles |
| `bash scripts/validate.sh full` | Validation complete, web inclus |
| `bash scripts/validate.sh sanitizers` | ASan et UBSan |

Le script validate.sh ignore les variables GOMOKU_*
heritees du shell et utilise la configuration officielle.

## Tests fonctionnels

- `python3 scripts/tests/test_tactics.py --depth 3`

  Verifie quatre decisions tactiques du moteur :
  victoire par cinq, blocage, victoire par capture
  et capture defensive. Utilise le protocole --engine.

- `python3 scripts/tests/test_web.py`

  Verifie le serveur HTTP, les parties, les suggestions,
  le replay, les sauvegardes et l'inspecteur.

## Couverture

- `python3 scripts/coverage/validate_candidate_coverage.py`

  Analyse la couverture des candidats tactiques.

- `python3 scripts/coverage/check_coverage.py`

  Interdit les regressions au-dela du seuil connu.
  Deux lacunes sont actuellement tolerees.

- `coverage_fixtures.py`

  Contient les positions utilisees par les tests de couverture.

## Diagnostics

- `bash scripts/diagnostics/measure_rss.sh 7 3`

  Mesure rapide de la memoire avec GNU time.
  Arguments : profondeur et nombre de recherches.

- `bash scripts/diagnostics/diagnose_runtime.sh memory`

  Diagnostics de memoire.

- `bash scripts/diagnostics/diagnose_runtime.sh threads`

  Diagnostics de concurrence.

- `bash scripts/diagnostics/diagnose_runtime.sh performance`

  Profilage des performances.

- `bash scripts/diagnostics/diagnose_runtime.sh all`

  Ensemble des diagnostics.

Les diagnostics avances necessitent les outils systeme
correspondants. Ils ne sont pas requis pour jouer.
Aucun ancien binaire du moteur n'est necessaire.


### Signalements de concurrence connus

Le mode threads conserve les rapports Helgrind, DRD,
Memcheck et ThreadSanitizer.

Le controle review_thread_reports.py distingue les
signalements deja examines concernant le signal
atomique d'annulation et l'initialisation synchronisee
de dwarf_reg_size_table dans libgcc.

Les rapports originaux et leurs compteurs sont conserves.
Toute erreur inconnue, tout rapport manquant ou tout
echec supplementaire bloque la validation.

KNOWN_REPORTS_REVIEWED ne signifie pas que Valgrind
a emis zero signalement.


## Vérification différentielle

    make check-differential

Compile temporairement le moteur avec toutes les
vérifications algorithmiques activées.

Le fichier diagnostics/run_tt.py est un utilitaire interne
des diagnostics de concurrence. Il transmet explicitement
le mécanisme de verrouillage aux exécutables de test.
Il ne sert pas au lancement du jeu.
