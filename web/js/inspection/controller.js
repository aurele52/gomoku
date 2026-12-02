'use strict';

const inspection = {
    data: null,
    key: null,
    pending: new Set(),
    failed: null,
    error: '',
    hover: null
};

function inspectionMode() {
    return $('inspectionMode').value;
}

function inspectionKey(s = state) {
    if (!s) return null;

    return JSON.stringify([
        s.mode, s.depth, s.history
    ]);
}

function inspectionData() {
    return inspection.key === inspectionKey()
        ? inspection.data
        : null;
}

function inspectionCell() {
    const data = inspectionData();

    if (!data || !inspection.hover)
        return null;

    const {x, y} = inspection.hover;

    return data.cells[y * SIZE + x];
}

function requestedInspectionKey() {
    const mode = inspectionMode();

    if (!state || mode === 'off' || mode === 'stats')
        return null;

    return isLastInspection(mode)
        ? lastInspectionKey()
        : inspectionKey();
}

async function refreshInspection() {
    renderInspection();

    if (!state || busy || auto)
        return;

    const key = requestedInspectionKey();

    if (!key ||
        inspection.key === key ||
        inspection.pending.has(key) ||
        inspection.failed === key)
        return;

    const lastMode = isLastInspection();

    let expected = inspectionKey();
    let route = `/api/inspect?turn=${state.turns}`;
    let last = null;

    if (lastMode) {
        last = state.history.at(-1);

        if (!last)
            return;

        expected = JSON.stringify([
            state.mode,
            state.depth,
            state.history.slice(0, -1)
        ]);

        route = `/api/inspect?turn=${state.turns - 1}` +
                `&cell=${last.y * SIZE + last.x}`;
    }

    inspection.pending.add(key);
    inspection.error = '';

    renderInspection();

    try {
        const response = await fetch(
            route,
            {method: 'POST', cache: 'no-store'}
        );

        const body = await response.text();

        let data;

        try {
            data = JSON.parse(body);
        } catch {
            throw new Error(
                `Réponse JSON invalide (${response.status}).`
            );
        }

        if (!response.ok)
            throw new Error(
                data.error || 'Inspection impossible'
            );

        // Ignore an obsolete response.
        if (key !== requestedInspectionKey())
            return;

        if (inspectionKey(data.position) !== expected)
            throw new Error(
                'Position modifiée. Relancer l’inspection.'
            );

        if (lastMode) {
            const c = data.cells?.[0];

            if (!c?.legal ||
                data.cells.length !== 1 ||
                c.x !== last.x ||
                c.y !== last.y ||
                data.position.player !== last.player)
                throw new Error(
                    'Transition du dernier coup incohérente.'
                );
        } else if (data.cells?.length !== SIZE * SIZE) {
            throw new Error('Données du plateau incomplètes.');
        }

        inspection.data = data;
        inspection.key = key;
        inspection.failed = null;
        inspection.error = '';

    } catch (error) {
        if (key === requestedInspectionKey()) {
            inspection.failed = key;
            inspection.error = error.message;
        }
    } finally {
        inspection.pending.delete(key);

        renderInspection();

        if (state)
            draw();
    }
}
