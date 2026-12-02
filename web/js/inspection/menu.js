'use strict';

const lastInspectionModes = new Set([
    'lastHash',
    'lastCaptures',
    'lastCache',
    'lastEval'
]);

function isLastInspection(mode = inspectionMode()) {
    return lastInspectionModes.has(mode);
}

function updateInspectionMenu() {
    const mode = inspectionMode();

    for (const button of document.querySelectorAll(
        '.inspection-button[data-mode]'
    )) {
        const selected = button.dataset.mode === mode;

        button.setAttribute(
            'aria-pressed',
            String(selected)
        );
    }

    $('inspectionExplanation').textContent =
        inspectionDescriptions[mode] || '';

    $('inspectionDataPanel').hidden = mode === 'off';

    let context = 'Position actuellement affichée';

    if (isLastInspection(mode))
        context = 'Dernier coup de la position affichée';
    else if (isSearchInspection(mode) || mode === 'stats')
        context = 'Dernière recherche enregistrée';
    else if (
        ['zobrist', 'bits', 'incremental', 'transition']
            .includes(mode)
    )
        context = 'Dernière intersection survolée';

    $('inspectionContext').textContent = context;
}

function initInspectionMenu() {
    const selector = $('inspectionMode');

    for (const button of document.querySelectorAll(
        '.inspection-button[data-mode]'
    )) {
        button.onclick = () => {
            selector.value = button.dataset.mode;

            selector.dispatchEvent(
                new Event('change')
            );
        };
    }

    updateInspectionMenu();
}
