'use strict';

function lastInspectionKey() {
    return state && state.turns
        ? 'last:' + inspectionKey()
        : null;
}

function lastInspectionData() {
    return inspection.key === lastInspectionKey()
        ? inspection.data
        : null;
}

function drawLastInspectionBackground() {
    const mode = inspectionMode();
    const data = lastInspectionData();
    const c = data?.cells[0];

    if (!c?.legal)
        return;

    ctx.save();

    if (mode === 'lastCache') {
        ctx.strokeStyle = 'rgba(25, 115, 70, .29)';
        ctx.lineWidth = STEP * .55;

        for (const line of c.changedLines) {
            ctx.beginPath();

            ctx.moveTo(
                M + line.x * STEP,
                M + line.y * STEP
            );

            ctx.lineTo(
                M + (line.x + line.dx *
                    (line.length - 1)) * STEP,
                M + (line.y + line.dy *
                    (line.length - 1)) * STEP
            );

            ctx.stroke();
        }
    }

    ctx.restore();
}

function drawLastInspectionForeground() {
    const data = lastInspectionData();
    const c = data?.cells[0];

    if (!c?.legal)
        return;

    ctx.save();

    // Stone actually placed.
    inspectSquare(
        c.x, c.y,
        'rgba(35, 155, 95, .12)',
        '#219664',
        .48
    );

    // Stones actually removed.
    for (const [x, y] of c.captured) {
        inspectSquare(
            x, y,
            'rgba(225, 125, 25, .30)',
            '#dc6418',
            .48
        );

        inspectNumber(x, y, '×');
    }

    ctx.restore();
}

function renderLastInspection() {
    const mode = inspectionMode();
    const panel = $('inspectionDetails');

    if (!state?.turns) {
        panel.textContent = 'Aucun coup joué.';
        return;
    }

    const data = lastInspectionData();
    const c = data?.cells[0];

    if (!c) {
        panel.textContent = auto
            ? 'Mettre la partie automatique en pause.'
            : inspection.error ||
                'Reconstruction du dernier coup…';

        return;
    }

    const last = state.history.at(-1);

    const lines = [
        `Coup n°${state.turns}`,
        `Joueur : ${last.player === 1 ? 'Noirs' : 'Blancs'}`,
        `Intersection : (${last.x}, ${last.y})`,
        '',
        'Vert : pierre posée.',
        'Orange : pierres retirées.'
    ];

    if (mode === 'lastHash') {
        const delta =
            BigInt(data.hash) ^ BigInt(c.afterHash);

        lines.push(
            '',
            'HASH AVANT',
            data.hash,
            '',
            'DELTA XOR',
            '0x' + delta.toString(16).padStart(16, '0'),
            '',
            'HASH APRÈS',
            c.afterHash,
            '',
            `Hash incrémental identique : ${
                c.incrementalHash === c.afterHash
                    ? 'OUI' : 'NON'
            }`,
            `Hash après Undo : ${c.restoredHash}`
        );
    }

    if (mode === 'lastCaptures') {
        lines.push(
            '',
            `Pierres capturées : ${c.capturedCount}`,
            `Cellules modifiées : ${c.changedCells}`,
            '',
            ...c.captured.map(
                ([x, y]) => `Pierre retirée : (${x}, ${y})`
            ),
            '',
            `Captures avant : ${data.position.captures[last.player]}/10`,
            `Captures après : ${state.captures[last.player]}/10`
        );

        if (!c.capturedCount)
            lines.push('Aucune capture lors de ce coup.');
    }

    if (mode === 'lastCache') {
        lines.push(
            '',
            `Cellules modifiées : ${c.changedCells}`,
            `Lignes sauvegardées : ${c.changedLines.length}/${data.lineCount}`,
            `Undo vérifié : ${c.restored ? 'OUI' : 'NON'}`,
            '',
            '0 = vide, 1 = noir, 2 = blanc.',
            ''
        );

        for (const line of c.changedLines) {
            const format = code =>
                code.toString(3).padStart(line.length, '0');

            lines.push(
                `Ligne ${line.id} (${line.length} cases)`,
                `Avant : ${format(line.beforeCode)}`,
                `Après : ${format(line.afterCode)}`,
                ''
            );
        }
    }

    if (mode === 'lastEval') {
        lines.push(
            '',
            'ÉVALUATION STATIQUE',
            `Avant : ${data.staticScore}`,
            `Après : ${c.staticScore ?? 'Position terminale'}`,
            '',
            'ÉVALUATION AVEC PROFIL FIGÉ',
            `Avant : ${data.dynamicScore}`,
            `Après : ${c.dynamicScore ?? 'Position terminale'}`
        );

        if (c.dynamicScore !== null)
            lines.push(
                `Variation : ${c.dynamicScore - data.dynamicScore}`
            );

        for (const player of [1, 2]) {
            const before = data.features[player];
            const after = c.features[player];

            lines.push(
                '',
                player === 1 ? 'NOIRS' : 'BLANCS',
                `Motifs : ${before.patterns} → ${after.patterns}`,
                `Trois libres : ${before.freeThrees} → ${after.freeThrees}`,
                `Quatre ouverts : ${before.openFours} → ${after.openFours}`,
                `Captures potentielles : ${before.captureMoves} → ${after.captureMoves}`
            );
        }

        lines.push(
            '',
            'Profil comportemental après le coup réel :',
            `Alignements : +${state.behavior[last.player].alignmentBoost}%`,
            `Captures : +${state.behavior[last.player].captureBoost}%`
        );
    }

    if (state.winner)
        lines.push('', 'Position terminale.');

    panel.textContent = lines.join('\n');
}
