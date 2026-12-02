'use strict';

const inspectionDescriptions = {
    off:
        'Sélectionne un algorithme pour comprendre les décisions du moteur. ' +
        'Les calculs supplémentaires sont désactivés.',

    candidates:
        'Le moteur réduit son espace de recherche en sélectionnant les intersections ' +
        'proches des pierres. Le classement initial donne une priorité tactique ' +
        'aux candidats avant les promotions effectuées pendant la recherche.',

    legal:
        'Chaque coup est vérifié par les règles C++ : occupation, double-trois, ' +
        'captures et conditions de victoire. Une capture peut autoriser un coup ' +
        'qui serait autrement interdit.',

    captures:
        'Une paire adverse encadrée par deux pierres du joueur est retirée. ' +
        'Une seule pose peut provoquer plusieurs captures.',

    heuristic:
        'Le moteur attribue une valeur aux alignements, aux menaces et aux captures. ' +
        'La carte compare les scores des positions résultantes, sans recherche récursive.',

    dynamic:
        'Les actions réellement jouées déterminent un profil comportemental. ' +
        'Celui-ci peut renforcer certaines contributions de l’évaluation de 10 % au maximum.',

    zobrist:
        'Chaque combinaison case-couleur possède une clé de 64 bits. ' +
        'Le XOR des clés et des métadonnées identifie la position. ' +
        'La clé sert notamment à retrouver les résultats mémorisés dans la TT.',

    bits:
        'Les pierres sont représentées par des masques binaires. ' +
        'Chaque ligne contient un bit par intersection et par couleur. ' +
        'Les opérations binaires accélèrent les recherches locales.',

    incremental:
        'Le moteur conserve les contributions des lignes dans un cache. ' +
        'Une simulation ne met à jour que les lignes concernées par la pose et les captures.',

    transition:
        'Apply modifie temporairement le plateau, le hash et le cache. ' +
        'Undo restaure les données sauvegardées. La démonstration vérifie ' +
        'que le plateau et le cache retrouvent leur état initial.',

    lastHash:
        'Le dernier coup modifie le hash Zobrist par XOR. ' +
        'Les pierres posées et retirées, le joueur au trait et les compteurs ' +
        'participent à la transition.',

    lastCaptures:
        'Ce mode montre les pierres réellement retirées par le dernier coup ' +
        'de la position affichée, et non les captures hypothétiques.',

    lastCache:
        'La transition du dernier coup est rejouée avec le véritable cache incrémental. ' +
        'Les lignes sauvegardées sont surlignées et leurs codes ternaires comparés.',

    lastEval:
        'L’évaluation est comparée avant et après le dernier coup, ' +
        'du point de vue du joueur qui vient de jouer. Le profil antérieur ' +
        'reste fixe pour isoler l’effet du coup.',

    root:
        'Le classement tactique, les informations mémorisées et le meilleur coup ' +
        'des itérations précédentes modifient l’ordre d’exploration à la racine.',

    negamax:
        'Negamax exploite la symétrie des deux joueurs. ' +
        'Le score d’une position est obtenu en maximisant l’opposé des scores adverses. ' +
        'Certaines valeurs retournées sont des bornes.',

    cost:
        'Le nombre de nœuds explorés dans chaque branche indique le travail de recherche, ' +
        'relances comprises. Une branche coûteuse n’est pas nécessairement meilleure.',

    alpha:
        'Alpha-Beta évite d’explorer les branches qui ne peuvent plus améliorer ' +
        'le résultat dans la fenêtre courante. Les compteurs affichés incluent les descendants.',

    lmr:
        'Late Move Reductions réduit la profondeur de certains coups tardifs. ' +
        'Les menaces importantes sont protégées et les résultats prometteurs peuvent être relancés.',

    tt:
        'La table de transposition mémorise les résultats de positions déjà explorées. ' +
        'Une entrée contient une clé, une profondeur, un score, une borne et un meilleur coup. ' +
        'Les correspondances affichées sont celles de l’instantané final.',

    iterations:
        'Iterative Deepening augmente progressivement la profondeur. ' +
        'Le moteur conserve le résultat de la dernière itération terminée ' +
        'si le budget de calcul expire.',

    workers:
        'Lazy SMP lance plusieurs recherches avec des ordres éventuellement différents. ' +
        'Les workers partagent une table de transposition et le moteur sélectionne un résultat.',

    history:
        'History Heuristic mémorise les coups efficaces dans les recherches précédentes. ' +
        'Cette information améliore leur priorité dans le classement des candidats.',

    killers:
        'Les Killer Moves mémorisent des coups ayant provoqué des coupures à une profondeur donnée. ' +
        'Ils sont réessayés en priorité dans d’autres positions de même profondeur.',

    pvs:
        'Principal Variation Search utilise une fenêtre réduite pour tester les coups ' +
        'suivant le premier candidat. Une nouvelle recherche est effectuée si nécessaire.',

    proof:
        'Une recherche tactique bornée cherche des victoires forcées. ' +
        'Le moteur peut utiliser un coup prouvé pour améliorer le classement, ' +
        'ou conclure dans certains cas tactiques.',

    pv:
        'Cette suite est reconstruite depuis des entrées exactes de la TT. ' +
        'La reconstruction s’arrête si une entrée manque ou est insuffisamment profonde. ' +
        'Il ne s’agit pas d’une variation principale enregistrée intégralement.',

    stats:
        'Ces compteurs décrivent le travail total instrumenté : itérations, ' +
        'workers, coupures, consultations TT, réductions et recherches tactiques.'
};
