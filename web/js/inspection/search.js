'use strict';

const searchInspectionModes = new Set([
    'root', 'negamax', 'tt', 'iterations',
    'workers', 'history', 'killers',
    'pvs', 'proof', 'pv', 'cost', 'alpha', 'lmr'
]);

function isSearchInspection(mode = inspectionMode()) {
    return searchInspectionModes.has(mode);
}

function tracedSearch() {
    return liveState?.search || null;
}

function searchTrace() {
    return tracedSearch()?.trace || null;
}

function tracePositionMatches() {
    const s = tracedSearch();
    const data = inspectionData();

    return !!(
        s?.trace &&
        data &&
        state.turns === s.positionTurn &&
        state.player === s.positionPlayer &&
        data.hash === s.positionHash
    );
}

function traceMoveText(move) {
    return move && move[0] >= 0
        ? `(${move.join(', ')})`
        : '—';
}

function traceHoveredMove() {
    const hover = inspection.hover;

    if (!hover || !tracePositionMatches())
        return null;

    return searchTrace().root.find(
        r => r.x === hover.x && r.y === hover.y
    ) || null;
}

function tracePlayer() {
    return Number($('tracePlayer').value);
}

function tracePly() {
    return Number($('tracePly').value);
}

function traceValidMove(move) {
    return move &&
        move[0] >= 0 && move[0] < SIZE &&
        move[1] >= 0 && move[1] < SIZE;
}

function traceMarker(move, label, color) {
    if (!traceValidMove(move))
        return;

    inspectSquare(
        move[0], move[1], color,
        '#3b3b58', .43
    );

    inspectNumber(move[0], move[1], label);
}

function drawSearchInspection() {
    const mode = inspectionMode();
    const trace = searchTrace();

    if (!trace || !tracePositionMatches())
        return;

    ctx.save();

    const metrics = {
        cost: 'nodes',
        alpha: 'cutoffs',
        lmr: 'lmrReductions'
    };

    if (metrics[mode]) {
        const field = metrics[mode];
        const evaluated = trace.root.filter(r => r.evaluated);
        const maximum = Math.max(
            1, ...evaluated.map(r => r.branch[field])
        );

        for (const r of evaluated) {
            const value = r.branch[field];
            const ratio = Math.sqrt(value / maximum);

            const color = mode === 'lmr'
                ? `rgba(125, 70, 190, ${.12 + .7 * ratio})`
                : mode === 'alpha'
                    ? `rgba(220, 130, 25, ${.12 + .7 * ratio})`
                    : `rgba(45, 115, 190, ${.12 + .7 * ratio})`;

            inspectSquare(r.x, r.y, color);

            inspectNumber(
                r.x, r.y,
                value >= 1000
                    ? (value / 1000).toFixed(1) + 'k'
                    : value
            );
        }
    }

    if (mode === 'root') {
        for (const r of trace.root) {
            const color = r.evaluated
                ? 'rgba(36, 150, 88, .53)'
                : r.attempted && !r.legal
                    ? 'rgba(190, 45, 45, .45)'
                    : 'rgba(105, 105, 105, .22)';

            inspectSquare(r.x, r.y, color);
            inspectNumber(r.x, r.y, r.rank);
        }
    }

    if (mode === 'negamax') {
        const evaluated = trace.root.filter(r => r.evaluated);
        const scores = evaluated.map(r => r.score);

        if (scores.length) {
            const low = Math.min(...scores);
            const high = Math.max(...scores);

            for (const r of evaluated) {
                const ratio = high === low
                    ? .5
                    : (r.score - low) / (high - low);

                inspectSquare(
                    r.x, r.y,
                    `hsla(${120 * ratio}, 78%, 40%, .60)`
                );

                inspectNumber(r.x, r.y, r.rank);
            }
        }
    }

    if (mode === 'tt' && trace.ttAvailable) {
        for (const r of trace.root) {
            if (!r.evaluated || !r.legal)
                continue;

            const color = !r.tt
                ? 'rgba(110, 110, 110, .27)'
                : r.tt.bound === 'EXACT'
                    ? 'rgba(35, 155, 95, .63)'
                    : r.tt.bound === 'LOWER'
                        ? 'rgba(60, 115, 205, .62)'
                        : 'rgba(220, 150, 35, .63)';

            inspectSquare(r.x, r.y, color);

            inspectNumber(
                r.x, r.y,
                r.tt ? r.tt.depth : '×'
            );
        }
    }

    if (mode === 'pvs') {
        for (const r of trace.root) {
            if (!r.evaluated)
                continue;

            inspectSquare(
                r.x, r.y,
                r.researched
                    ? 'rgba(220, 140, 25, .65)'
                    : r.scout
                        ? 'rgba(60, 115, 205, .60)'
                        : 'rgba(35, 155, 95, .55)'
            );

            inspectNumber(
                r.x, r.y,
                r.researched ? 'R' : r.scout ? 'S' : 'F'
            );
        }
    }

    if (mode === 'history') {
        const values = trace.history[tracePlayer()];
        const maximum = Math.max(1, ...values.map(Math.abs));

        for (let i = 0; i < values.length; ++i) {
            const value = values[i];

            if (!value)
                continue;

            const intensity = .18 + .62 *
                Math.min(1, Math.abs(value) / maximum);

            inspectSquare(
                i % SIZE,
                Math.floor(i / SIZE),
                value > 0
                    ? `rgba(125, 75, 190, ${intensity})`
                    : `rgba(190, 50, 50, ${intensity})`
            );
        }
    }

    if (mode === 'killers') {
        const killers = trace.killers[tracePly()] || [];

        killers.forEach((move, i) => {
            traceMarker(
                move,
                `K${i + 1}`,
                'rgba(145, 90, 195, .62)'
            );
        });
    }

    if (mode === 'proof') {
        for (const item of trace.iterations) {
            if (!traceValidMove(item.proof))
                continue;

            traceMarker(
                item.proof,
                item.depth,
                'rgba(135, 65, 185, .67)'
            );
        }
    }

    if (mode === 'pv') {
        trace.ttLine.forEach((move, i) => {
            traceMarker(
                move,
                i + 1,
                i % 2 === 0
                    ? 'rgba(40, 100, 180, .62)'
                    : 'rgba(235, 235, 245, .85)'
            );
        });
    }

    ctx.restore();
}

function renderSearchInspection() {
    const mode = inspectionMode();
    const s = tracedSearch();
    const trace = searchTrace();
    const panel = $('inspectionDetails');

    const currentMatches = tracePositionMatches();

    $('traceSearch').disabled =
        busy || auto || replaying ||
        !state || !!state.winner;

    $('tracePosition').disabled =
        busy || auto ||
        !trace || currentMatches;

    if (!trace) {
        panel.textContent = [
            'Aucune trace enregistrée.',
            '',
            'Lance une suggestion avec le bouton Analyser.',
            'Les prochains coups IA enregistreront aussi une trace.',
            '',
            'La recherche normale reste inchangée lorsque',
            'les modes avancés sont désactivés.'
        ].join('\n');

        return;
    }

    const lines = [
        `POSITION ANALYSÉE : ${s.positionTurn} coups`,
        `Joueur : ${s.positionPlayer === 1 ? 'Noirs' : 'Blancs'}`,
        `Hash : ${s.positionHash}`,
        `Profondeur retenue : ${s.reachedDepth}`,
        `Worker retenu : ${
            trace.selectedWorker < 0
                ? 'Recherche séquentielle'
                : trace.selectedWorker
        }`,
        '',
        currentMatches
            ? 'Position affichée correspondante.'
            : 'Utilise Voir position analysée pour afficher les cases.'
    ];

    if (mode === 'iterations') {
        lines.push('', 'ITÉRATIONS TERMINÉES');

        for (const item of trace.iterations) {
            lines.push(
                `P${item.depth} · ${traceMoveText(item.move)}`,
                `Score ${item.score} · ${item.nodes} nœuds`,
                `${item.ms.toFixed(2)} ms`,
                ''
            );
        }

        if (!trace.iterations.length)
            lines.push('Aucune itération terminée : coup de secours.');

        lines.push('Seules les itérations du worker retenu sont affichées.');
    }

    if (mode === 'workers') {
        lines.push('', 'RÉSULTATS DES WORKERS');

        if (!trace.workers.length)
            lines.push('Recherche séquentielle.');

        const maximum = Math.max(
            1, ...trace.workers.map(w => w.nodes)
        );

        for (const worker of trace.workers) {
            const width = Math.round(
                20 * worker.nodes / maximum
            );

            const bar = '█'.repeat(width) +
                        '░'.repeat(20 - width);

            lines.push(
                `Worker ${worker.id}${
                    worker.id === trace.selectedWorker
                        ? ' — RETENU'
                        : ''
                }`,
                `${bar} ${worker.nodes} nœuds`,
                `P${worker.depth} · ${traceMoveText(worker.move)}`,
                `Score ${worker.score} · ${worker.ms.toFixed(2)} ms`,
                worker.cancelled
                    ? 'Annulé'
                    : worker.cooperativeStop
                        ? 'Arrêt coopératif'
                        : worker.timedOut
                            ? 'Budget atteint'
                            : 'Terminé',
                ''
            );
        }
    }

    if (mode === 'root') {
        lines.push(
            '',
            `Coups classés : ${trace.root.length}`,
            `Coups autorisés par le filtrage : ${
                trace.root.filter(r => r.eligible).length
            }`,
            `Coups évalués : ${
                trace.root.filter(r => r.evaluated).length
            }`,
            'Vert : évalué. Gris : non évalué.',
            'Rouge : tenté mais illégal.',
            'Numéro : ordre final à la racine.'
        );
    }

    if (mode === 'tt') {
        const queried = trace.root.filter(
            r => r.legal && r.evaluated
        );

        const found = queried.filter(r => r.tt).length;

        lines.push(
            '',
            'TABLE DE TRANSPOSITION',
            trace.ttAvailable
                ? `Correspondances finales : ${found}/${queried.length}`
                : 'Table indisponible.',
            'Vert : EXACT. Bleu : LOWER. Orange : UPPER.',
            'Gris : aucune entrée correspondante.',
            'Nombre : profondeur stockée.',
            '',
            'Instantané final après arrêt des workers.',
            'Une entrée peut provenir d’une autre itération.'
        );
    }

    if (mode === 'pvs') {
        lines.push(
            '',
            'PRINCIPAL VARIATION SEARCH',
            'F — fenêtre normale (vert).',
            'S — fenêtre réduite (bleu).',
            'R — nouvelle recherche (orange).',
            '',
            `Scouts : ${
                trace.root.filter(r => r.scout).length
            }`,
            `Relances : ${
                trace.root.filter(r => r.researched).length
            }`
        );
    }

    if (mode === 'negamax') {
        lines.push(
            '',
            'SCORES RETOURNÉS PAR NEGAMAX',
            'Vert : score relativement élevé.',
            'Rouge : score relativement faible.',
            'Certaines valeurs sont des bornes, pas des scores exacts.'
        );
    }

    if (mode === 'history') {
        lines.push(
            '',
            'HISTORY HEURISTIC',
            `Joueur : ${tracePlayer() === 1 ? 'Noirs' : 'Blancs'}`,
            'Intensité : importance de la valeur mémorisée.',
            'Instantané en fin de recherche du worker retenu.',
            'Peut inclure une itération interrompue.'
        );

        if (currentMatches && inspection.hover) {
            const {x, y} = inspection.hover;

            lines.push(
                '',
                `Case (${x}, ${y})`,
                `Valeur : ${trace.history[tracePlayer()][y * SIZE + x]}`
            );
        }
    }

    if (mode === 'killers') {
        lines.push(
            '',
            `KILLER MOVES — PLY ${tracePly()}`,
            ...trace.killers[tracePly()].map(
                (move, i) => `K${i + 1} : ${traceMoveText(move)}`
            ),
            '',
            'Ces coups ont été mémorisés à cette profondeur.',
            'Ils ne sont pas forcément légaux sur le plateau racine.'
        );
    }

    if (mode === 'proof') {
        const proofs = trace.iterations.filter(
            item => traceValidMove(item.proof)
        );

        lines.push('', 'PREUVES TACTIQUES');

        if (!proofs.length)
            lines.push('Aucune preuve positive enregistrée.');

        for (const item of proofs) {
            lines.push(
                `P${item.depth} : ${traceMoveText(item.proof)}`,
                item.forkProof
                    ? 'Victoire en trois demi-coups prouvée.'
                    : 'VCF positive utilisée pour le classement.'
            );
        }

        lines.push(
            '',
            'Le moteur retourne un coup prouvé.',
            'La séquence complète de preuve n’est pas enregistrée.'
        );
    }

    if (mode === 'pv') {
        lines.push('', 'SUITE RECONSTRUITE DEPUIS LA TT');

        trace.ttLine.forEach((move, i) => {
            const player = i % 2 === 0
                ? s.positionPlayer
                : 3 - s.positionPlayer;

            lines.push(
                `${i + 1}. ${player === 1 ? 'X' : 'O'} ${
                    traceMoveText(move)
                }`
            );
        });

        lines.push(
            '',
            'Chaque coup a été vérifié par le moteur.',
            'Arrêt si une entrée exacte manque.',
            'Ce n’est pas une PV historique enregistrée.'
        );
    }

    const branchModes = {
        cost: 'Nœuds explorés dans chaque branche',
        alpha: 'Coupures Alpha-Beta dans chaque branche',
        lmr: 'Réductions de profondeur dans chaque branche'
    };

    if (branchModes[mode]) {
        lines.push(
            '',
            branchModes[mode].toUpperCase(),
            'Intensité relative à la branche la plus chargée.',
            'Travail de la dernière itération terminée.',
            'Les relances éventuelles sont incluses.',
            'Une réduction LMR ne signifie pas un coup illégal.'
        );
    }

    const r = traceHoveredMove();

    if (r && [
        'root', 'tt', 'negamax', 'pvs',
        'cost', 'alpha', 'lmr'
    ].includes(mode)) {
        lines.push(
            '',
            `CASE (${r.x}, ${r.y})`,
            `Ordre : ${r.rank}`,
            `Évalué : ${r.evaluated ? 'Oui' : 'Non'}`
        );

        if (r.evaluated) {
            const bound = r.score <= r.alpha
                ? 'Borne supérieure (fail-low)'
                : r.score >= r.beta
                    ? 'Borne inférieure (fail-high)'
                    : 'Score dans la fenêtre';

            lines.push(
                `Score retourné : ${r.score}`,
                `Alpha avant le coup : ${r.alpha}`,
                `Beta : ${r.beta}`,
                bound,
                `Scout PVS : ${r.scout ? 'Oui' : 'Non'}`,
                `Relance : ${r.researched ? 'Oui' : 'Non'}`,
                `Hash enfant : ${r.childHash}`
            );
        }

        if (r.evaluated && r.branch) {
            const b = r.branch;

            lines.push(
                '',
                'TRAVAIL DE CETTE BRANCHE',
                `Nœuds : ${b.nodes}`,
                `Évaluations : ${b.evaluations}`,
                `Coupures Alpha-Beta : ${b.cutoffs}`,
                `Correspondances TT : ${b.ttHits}/${b.ttProbes}`,
                `Coupures TT : ${b.ttCutoffs}`,
                `Réductions LMR : ${b.lmrReductions}`,
                `Demi-coups réduits : ${b.lmrReducedPlies}`,
                `Relances LMR : ${b.lmrResearches}`,
                `Coups protégés : ${b.lmrProtected}`,
                `Scouts PVS : ${b.pvsScouts}`,
                `Relances PVS : ${b.pvsResearches}`
            );
        }

        if (mode === 'tt' && r.evaluated && trace.ttAvailable) {
            lines.push(
                '',
                `Correspondance TT : ${r.tt ? 'HIT' : 'MISS'}`
            );

            if (r.tt) {
                lines.push(
                    `Clé TT : ${r.tt.key}`,
                    `Clés identiques : ${
                        r.tt.key === r.childHash ? 'Oui' : 'Non'
                    }`,
                    `Borne : ${r.tt.bound}`,
                    `Profondeur : ${r.tt.depth}`,
                    `Score mémorisé : ${r.tt.score}`,
                    `Meilleur coup : ${
                        traceMoveText(r.tt.bestMove)
                    }`,
                    'Score du point de vue du joueur au trait enfant.'
                );
            }
        }
    }

    panel.textContent = lines.join('\n');
}

function updateSearchInspectionControls() {
    const mode = inspectionMode();

    $('traceActions').hidden = !isSearchInspection(mode);
    $('traceHistoryOptions').hidden = mode !== 'history';
    $('traceKillerOptions').hidden = mode !== 'killers';
}

function initSearchInspection() {
    for (let ply = 0; ply < 64; ++ply) {
        const option = document.createElement('option');

        option.value = String(ply);
        option.textContent = `Ply ${ply}`;

        $('tracePly').appendChild(option);
    }

    $('tracePly').value = '1';

    $('traceSearch').onclick = () => action('/api/hint');

    $('tracePosition').onclick = () => {
        const search = tracedSearch();

        if (search?.trace && !busy && !auto)
            replayTo(search.positionTurn);
    };

    for (const id of ['tracePlayer', 'tracePly']) {
        $(id).onchange = () => {
            renderInspection();
            draw();
        };
    }

    updateSearchInspectionControls();
}
