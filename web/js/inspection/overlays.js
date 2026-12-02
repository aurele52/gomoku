'use strict';

function inspectSquare(
    x, y, fill, stroke = fill, scale = 0.39
) {
    const half = STEP * scale;
    const px = M + x * STEP;
    const py = M + y * STEP;

    ctx.fillStyle = fill;
    ctx.fillRect(
        px - half, py - half,
        half * 2, half * 2
    );

    ctx.strokeStyle = stroke;
    ctx.lineWidth = 1.5;

    ctx.strokeRect(
        px - half, py - half,
        half * 2, half * 2
    );
}

function inspectNumber(x, y, value) {
    ctx.fillStyle = '#172b21';
    ctx.font = 'bold 12px system-ui';
    ctx.textAlign = 'center';
    ctx.textBaseline = 'middle';

    ctx.fillText(
        String(value),
        M + x * STEP,
        M + y * STEP
    );
}

function drawInspectionBackground() {
    const mode = inspectionMode();

    if (isLastInspection(mode)) {
        drawLastInspectionBackground();
        return;
    }

    if (isSearchInspection(mode)) {
        drawSearchInspection();
        return;
    }
    const data = inspectionData();
    const hovered = inspectionCell();

    if (mode === 'off' || !data)
        return;

    ctx.save();

    if (mode === 'bits' && hovered) {
        ctx.fillStyle = 'rgba(45, 115, 185, .22)';

        ctx.fillRect(
            M - STEP * .45,
            M + hovered.y * STEP - STEP * .45,
            STEP * (SIZE - .1),
            STEP * .9
        );
    }

    if (['incremental', 'transition'].includes(mode) &&
        hovered?.legal) {
        ctx.strokeStyle = 'rgba(25, 115, 70, .29)';
        ctx.lineWidth = STEP * .55;

        for (const line of hovered.changedLines) {
            ctx.beginPath();

            ctx.moveTo(
                M + line.x * STEP,
                M + line.y * STEP
            );

            ctx.lineTo(
                M + (line.x + line.dx * (line.length - 1)) * STEP,
                M + (line.y + line.dy * (line.length - 1)) * STEP
            );

            ctx.stroke();
        }
    }

    let minimum = 0;
    let maximum = 0;

    if (mode === 'heuristic' || mode === 'dynamic') {
        const values = data.cells
            .filter(c => c.legal && !c.winner)
            .map(c => mode === 'dynamic'
                ? c.dynamicScore - c.staticScore
                : c.dynamicScore);

        if (values.length) {
            minimum = Math.min(...values);
            maximum = Math.max(...values);
        }
    }

    for (const c of data.cells) {
        if (c.stone)
            continue;

        if (mode === 'candidates' && c.rank) {
            inspectSquare(
                c.x, c.y,
                c.legal
                    ? 'rgba(35, 155, 95, .38)'
                    : 'rgba(195, 50, 50, .40)'
            );

            inspectNumber(c.x, c.y, c.rank);
        }

        if (mode === 'legal' && !state.winner) {
            const color = !c.legal
                ? 'rgba(190, 45, 45, .35)'
                : c.winner === state.player
                    ? 'rgba(115, 65, 185, .65)'
                    : 'rgba(35, 155, 95, .22)';

            inspectSquare(c.x, c.y, color);
        }

        if (mode === 'captures' && c.capturedCount > 0) {
            inspectSquare(
                c.x, c.y,
                'rgba(225, 140, 25, .65)'
            );

            inspectNumber(c.x, c.y, c.capturedCount);
        }

        if ((mode === 'heuristic' || mode === 'dynamic') &&
            c.legal) {
            if (c.winner) {
                const color = c.winner === state.player
                    ? 'rgba(115, 65, 185, .7)'
                    : c.winner === 3
                        ? 'rgba(110, 110, 110, .4)'
                        : 'rgba(190, 35, 35, .7)';

                inspectSquare(c.x, c.y, color);
                continue;
            }

            const value = mode === 'dynamic'
                ? c.dynamicScore - c.staticScore
                : c.dynamicScore;

            const ratio = maximum === minimum
                ? 0.5
                : (value - minimum) / (maximum - minimum);

            const hue = 120 * ratio;

            inspectSquare(
                c.x, c.y,
                `hsla(${hue}, 75%, 40%, .48)`
            );
        }
    }

    ctx.restore();
}

function drawInspectionForeground() {
    const mode = inspectionMode();

    if (isLastInspection(mode)) {
        drawLastInspectionForeground();
        return;
    }

    if (['off', 'stats', 'iterations', 'workers'].includes(mode))
        return;
    const c = inspectionCell();

    if (mode === 'off' || !c)
        return;

    ctx.save();

    inspectSquare(
        c.x, c.y,
        'rgba(45, 115, 185, .10)',
        '#2676bc',
        .48
    );

    if (c.legal &&
        ['captures', 'zobrist', 'incremental', 'transition'].includes(mode)) {
        for (const [x, y] of c.captured) {
            inspectSquare(
                x, y,
                'rgba(232, 120, 25, .30)',
                '#dc6418',
                .48
            );
        }
    }

    if (mode === 'tt') {
        const root = traceHoveredMove();
        const reply = root?.tt?.bestMove;

        if (traceValidMove(reply)) {
            inspectSquare(
                reply[0], reply[1],
                'rgba(120, 70, 190, .12)',
                '#8545bd',
                .48
            );

            ctx.strokeStyle = '#8545bd';
            ctx.lineWidth = 2;
            ctx.setLineDash([5, 5]);

            ctx.beginPath();
            ctx.moveTo(M + c.x * STEP, M + c.y * STEP);
            ctx.lineTo(M + reply[0] * STEP, M + reply[1] * STEP);
            ctx.stroke();
        }
    }

    ctx.restore();
}
