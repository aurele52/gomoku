'use strict';

function renderHoverInspection(ev) {
    const tooltip = $('inspectionHover');
    const mode = inspectionMode();
    const c = inspectionCell();

    tooltip.hidden = true;

    if (!c || mode === 'off' ||
        mode === 'stats' || isLastInspection(mode) ||
        busy || auto)
        return;

    const data = inspectionData();

    const lines = [
        `Case (${c.x}, ${c.y})`,
        c.stone
            ? c.stone === 1 ? 'Pierre noire' : 'Pierre blanche'
            : c.legal ? 'Coup légal' : 'Coup interdit'
    ];

    if (mode === 'zobrist') {
        lines.push(
            `X : ${c.blackKey}`,
            `O : ${c.whiteKey}`
        );

        if (c.legal)
            lines.push(`Après : ${c.afterHash}`);
        else
            lines.push(`XOR : ${c.contribution}`);
    }

    if (mode === 'bits') {
        lines.push(
            `X : ${inspectionRowBits(data.blackRows[c.y])}`,
            `O : ${inspectionRowBits(data.whiteRows[c.y])}`,
            `Bit : ${c.x}`
        );
    }

    if (mode === 'candidates')
        lines.push(`Rang initial : ${c.rank || '—'}`);

    if (c.legal && mode === 'captures')
        lines.push(`Pierres capturées : ${c.capturedCount}`);

    if (c.legal && ['incremental', 'transition'].includes(mode)) {
        lines.push(
            `${c.changedCells} cellules modifiées`,
            `${c.changedLines.length}/${data.lineCount} lignes`,
            `Undo : ${c.restored ? 'restauré' : 'échec'}`
        );
    }

    if (c.legal && ['heuristic', 'dynamic'].includes(mode)) {
        if (!c.winner) {
            lines.push(
                `Statique : ${c.staticScore}`,
                `Adapté : ${c.dynamicScore}`,
                `Delta : ${c.dynamicScore - c.staticScore}`
            );
        } else {
            lines.push(
                c.winner === 3
                    ? 'Match nul'
                    : c.winner === state.player
                        ? 'Victoire immédiate'
                        : 'Victoire adverse'
            );
        }
    }

    const r = isSearchInspection(mode)
        ? traceHoveredMove()
        : null;

    if (r?.evaluated) {
        lines.push(`Rang racine : ${r.rank}`);

        if (mode === 'tt') {
            lines.push(`Hash : ${r.childHash}`);

            if (r.tt) {
                lines.push(
                    `TT : HIT · ${r.tt.bound}`,
                    `Clé : ${r.tt.key}`,
                    `P${r.tt.depth} · score ${r.tt.score}`,
                    `Réponse : ${traceMoveText(r.tt.bestMove)}`
                );
            } else {
                lines.push(
                    searchTrace().ttAvailable
                        ? 'TT : MISS'
                        : 'TT indisponible'
                );
            }
        }

        if (mode === 'cost')
            lines.push(`Nœuds : ${r.branch.nodes}`);

        if (mode === 'alpha')
            lines.push(`Coupures : ${r.branch.cutoffs}`);

        if (mode === 'lmr')
            lines.push(
                `Réductions : ${r.branch.lmrReductions}`,
                `Relances : ${r.branch.lmrResearches}`
            );

        if (mode === 'negamax' || mode === 'pvs')
            lines.push(
                `Score : ${r.score}`,
                `Alpha : ${r.alpha}`,
                `Beta : ${r.beta}`,
                `Scout : ${r.scout ? 'oui' : 'non'}`,
                `Relance : ${r.researched ? 'oui' : 'non'}`
            );
    }

    if (mode === 'history' && tracePositionMatches())
        lines.push(
            `Historique : ${
                searchTrace().history[tracePlayer()][c.y * SIZE + c.x]
            }`
        );

    tooltip.textContent = lines.join('\n');
    tooltip.hidden = false;

    const width = tooltip.offsetWidth;
    const height = tooltip.offsetHeight;

    let x = ev.clientX + 16;
    let y = ev.clientY + 16;

    if (x + width > window.innerWidth - 8)
        x = ev.clientX - width - 16;

    if (y + height > window.innerHeight - 8)
        y = ev.clientY - height - 16;

    tooltip.style.left = `${Math.max(8, x)}px`;
    tooltip.style.top = `${Math.max(8, y)}px`;
}

function initHoverInspection() {
    cvs.addEventListener('pointermove', renderHoverInspection);

    cvs.addEventListener('pointerleave', () => {
        $('inspectionHover').hidden = true;
    });

    $('inspectionMode').addEventListener('change', () => {
        $('inspectionHover').hidden = true;
    });
}
