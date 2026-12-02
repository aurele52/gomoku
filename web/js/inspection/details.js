'use strict';

function inspectionRowBits(value) {
    // x=0 is the least significant bit.
    return Array.from(
        {length: SIZE},
        (_, x) => (value >>> x) & 1
    ).join('');
}

function inspectStats() {
    const s = state?.search;
    const w = s?.work;

    if (!w)
        return 'Aucune recherche disponible pour cette position.';

    const ratio = (a, b) => b
        ? (100 * a / b).toFixed(1) + ' %'
        : '—';

    return [
        'DERNIÈRE RECHERCHE — TRAVAIL TOTAL',
        `Position avant le coup : ${s.positionTurn}`,
        `Joueur : ${s.positionPlayer === 1 ? 'Noirs' : 'Blancs'}`,
        `Hash : ${s.positionHash}`,
        `Profondeur retenue : ${s.reachedDepth}`,
        `Profondeur visitée : ${s.maxPly}`,
        '',
        'ALPHA-BETA',
        `Nœuds : ${w.nodes}`,
        `Évaluations : ${w.evaluations}`,
        `Candidats générés : ${w.generated}`,
        `Nœuds développés : ${w.expanded}`,
        `Coupures : ${w.cutoffs}`,
        '',
        'TABLE DE TRANSPOSITION',
        `Consultations : ${w.ttProbes}`,
        `Correspondances : ${w.ttHits}`,
        `Taux de succès : ${ratio(w.ttHits, w.ttProbes)}`,
        `Coupures TT : ${w.ttCutoffs}`,
        `Écritures : ${w.ttStores}`,
        '',
        'LATE MOVE REDUCTIONS',
        `Réductions : ${w.lmrReductions}`,
        `Demi-coups économisés : ${w.lmrReducedPlies}`,
        `Nouvelles recherches : ${w.lmrResearches}`,
        `Coups protégés : ${w.lmrProtected}`,
        '',
        'PRINCIPAL VARIATION SEARCH',
        `Fenêtres réduites : ${w.pvsScouts}`,
        `Nouvelles recherches : ${w.pvsResearches}`,
        `Promotions PV : ${w.rootPvPromotions}`,
        '',
        'RECHERCHE TACTIQUE',
        `Sondes à la racine : ${w.rootThreatProbes}`,
        `Victoires forcées : ${w.rootForcedWins}`,
        `Sondes tactiques : ${w.tacticalProbes}`,
        '',
        'Compteurs cumulés des recherches instrumentées.'
    ].join('\n');
}

function renderInspection() {
    const mode = inspectionMode();
    const panel = $('inspectionDetails');

    panel.hidden = mode === 'off';

    updateSearchInspectionControls();
    updateInspectionMenu();

    if (isLastInspection(mode)) {
        renderLastInspection();
        return;
    }

    if (isSearchInspection(mode)) {
        renderSearchInspection();
        return;
    }

    if (mode === 'off')
        return;

    if (mode === 'stats') {
        panel.textContent = inspectStats();
        return;
    }

    const data = inspectionData();
    const c = inspectionCell();

    if (!data) {
        panel.textContent = inspection.error ||
            (auto
                ? 'Mettre la partie automatique en pause.'
                : 'Calcul des données d’inspection…');

        return;
    }

    const lines = [
        `Position : ${state.turns} coups`,
        `Joueur au trait : ${state.player === 1 ? 'Noirs' : 'Blancs'}`
    ];

    if (mode === 'zobrist') {
        lines.push(
            '',
            `Hash global : ${data.hash}`,
            `XOR des pierres : ${data.stonesHash}`,
            `Autres composantes : ${data.metadataHash}`,
            '',
            'Le hash global combine les deux derniers XOR.'
        );
    }

    if (mode === 'candidates') {
        const candidates = data.cells.filter(c => c.rank > 0);

        lines.push(
            `Candidats du générateur : ${candidates.length}`,
            `Candidats légaux : ${candidates.filter(c => c.legal).length}`,
            'Rang initial avant les promotions de recherche.'
        );
    }

    if (mode === 'legal') {
        lines.push(
            `Coups légaux : ${data.cells.filter(c => c.legal).length}`,
            'Vert : légal. Rouge : interdit. Violet : victoire.'
        );
    }

    if (mode === 'heuristic' || mode === 'dynamic') {
        lines.push(
            `Score statique actuel : ${data.staticScore}`,
            `Score adapté actuel : ${data.dynamicScore}`,
            '',
            mode === 'dynamic'
                ? 'Couleur selon la différence dynamique - statique.'
                : 'Couleur selon le score adapté après le coup.',
            'Échelle relative : rouge faible, vert élevé.',
            'Violet : victoire immédiate.',
            'Évaluation simple, sans Negamax.'
        );
    }

    if (mode === 'heuristic' || mode === 'dynamic') {
        lines.push('', 'CARACTÉRISTIQUES ACTUELLES');

        for (const player of [1, 2]) {
            const f = data.features[player];

            lines.push(
                player === 1 ? 'Noirs' : 'Blancs',
                `Valeur des motifs : ${f.patterns}`,
                `Trois libres : ${f.freeThrees}`,
                `Quatre ouverts : ${f.openFours}`,
                `Motifs de capture : ${f.captureMoves}`,
                ''
            );
        }

        lines.push(
            'Les motifs de capture ne sont pas un comptage',
            'exhaustif des coups légaux distincts.'
        );
    }

    if (mode === 'captures')
        lines.push(
            'Orange : coup réalisant une capture.',
            'Les nombres indiquent les pierres retirées.'
        );

    if (!c) {
        lines.push('', 'Survole une intersection.');
        panel.textContent = lines.join('\n');
        return;
    }

    lines.push(
        '',
        `CASE (${c.x}, ${c.y})`,
        c.stone === 0
            ? 'Intersection vide'
            : c.stone === 1 ? 'Pierre noire' : 'Pierre blanche',
        `Indice logique : ${c.y * SIZE + c.x}`
    );

    if (!c.stone)
        lines.push(`Coup légal : ${c.legal ? 'Oui' : 'Non'}`);

    if (mode === 'zobrist') {
        lines.push(
            `Clé noire : ${c.blackKey}`,
            `Clé blanche : ${c.whiteKey}`,
            `Contribution : ${c.contribution}`
        );

        if (c.legal) {
            const delta =
                BigInt(data.hash) ^ BigInt(c.afterHash);

            lines.push(
                `Hash après le coup : ${c.afterHash}`,
                `Delta XOR : 0x${delta.toString(16).padStart(16, '0')}`,
                `Captures : ${c.capturedCount}`,
                '',
                'XOR SUR 64 BITS',
                'Avant            XOR              Après'
            );

            const beforeBits =
                BigInt(data.hash).toString(2).padStart(64, '0');

            const deltaBits =
                delta.toString(2).padStart(64, '0');

            const afterBits =
                BigInt(c.afterHash).toString(2).padStart(64, '0');

            for (let i = 0; i < 64; i += 16) {
                lines.push(
                    beforeBits.slice(i, i + 16) + ' ' +
                    deltaBits.slice(i, i + 16) + ' ' +
                    afterBits.slice(i, i + 16)
                );
            }
        }
    }

    if (mode === 'bits') {
        lines.push(
            `Ligne ${c.y} — x=0 à gauche`,
            `Noirs  : ${inspectionRowBits(data.blackRows[c.y])}`,
            `Blancs : ${inspectionRowBits(data.whiteRows[c.y])}`,
            `Bit noir : ${(data.blackRows[c.y] >>> c.x) & 1}`,
            `Bit blanc : ${(data.whiteRows[c.y] >>> c.x) & 1}`
        );
    }

    if (mode === 'candidates')
        lines.push(`Rang initial : ${c.rank || 'Non sélectionné'}`);

    if (c.legal && ['legal', 'heuristic', 'dynamic'].includes(mode)) {
        if (c.winner) {
            lines.push(
                c.winner === state.player
                    ? 'Victoire immédiate'
                    : c.winner === 3
                        ? 'Match nul'
                        : 'Victoire adverse'
            );
        } else {
            lines.push(
                `Score statique : ${c.staticScore}`,
                `Score adapté : ${c.dynamicScore}`,
                `Influence dynamique : ${c.dynamicScore - c.staticScore}`
            );
        }
    }

    if (c.legal && ['captures', 'incremental', 'zobrist', 'transition'].includes(mode)) {
        lines.push(
            `Pierres capturées : ${c.capturedCount}`,
            `Coordonnées : ${
                c.captured.map(p => `(${p.join(', ')})`).join(' ')
                || 'Aucune'
            }`
        );
    }

    if (['incremental', 'transition'].includes(mode) && c.legal) {
        lines.push(
            '',
            'TRANSITION RÉVERSIBLE',
            `Cellules modifiées : ${c.changedCells}`,
            `Lignes sauvegardées : ${c.changedLines.length}/${data.lineCount}`,
            `Hash incrémental : ${c.incrementalHash}`,
            `Hash restauré : ${c.restoredHash}`,
            `Restauration complète : ${c.restored ? 'OUI' : 'NON'}`,
            '',
            'CODES TERNAIRES DES LIGNES'
        );

        for (const line of c.changedLines) {
            const format = code =>
                code.toString(3).padStart(line.length, '0');

            lines.push(
                `Ligne ${line.id} — ${line.length} cases`,
                `Avant : ${format(line.beforeCode)}`,
                `Après : ${format(line.afterCode)}`,
                ''
            );
        }

        lines.push(
            '0 = vide, 1 = noir, 2 = blanc.',
            'Lignes réellement sauvegardées par le cache.',
            'Démonstration avec matérialisation explicite.'
        );
    }

    panel.textContent = lines.join('\n');
}

function initInspection() {
    $('inspectionMode').addEventListener('change', () => {
        inspection.failed = null;
        inspection.error = '';

        renderInspection();
        draw();
        refreshInspection();
    });

    cvs.addEventListener('pointermove', ev => {
        if (inspectionMode() === 'off' ||
            inspectionMode() === 'stats' ||
            isLastInspection())
            return;

        const rect = cvs.getBoundingClientRect();

        const x = Math.round(
            ((ev.clientX - rect.left) * 760 / rect.width - M) / STEP
        );

        const y = Math.round(
            ((ev.clientY - rect.top) * 760 / rect.height - M) / STEP
        );

        const previous = inspection.hover;

        inspection.hover =
            x >= 0 && x < SIZE && y >= 0 && y < SIZE
                ? {x, y}
                : null;

        if (previous?.x === inspection.hover?.x &&
            previous?.y === inspection.hover?.y)
            return;

        renderInspection();
        draw();
    });

    cvs.addEventListener('pointerleave', () => {
        renderInspection();

        if (inspectionMode() !== 'off')
            draw();
    });
}
