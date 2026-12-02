const cvs = document.getElementById('board');
  const ctx = cvs.getContext('2d');
  const $ = id => document.getElementById(id);
  const SIZE = 19, M = 38, STEP = (760 - 2 * M) / 18;
  let state = null, busy = false, auto = false, epoch = 0;
  let liveState = null, replaying = false;
  const MAX_MOVES = SIZE * SIZE + 16;

  function candidateZones() {
    const candidates = new Set();
    let hasStones = false;

    if (!state || state.winner)
      return candidates;

    for (let y = 0; y < SIZE; ++y) {
      for (let x = 0; x < SIZE; ++x) {
        if (state.board[y][x] === '0')
          continue;

        hasStones = true;

        for (let dy = -1; dy <= 1; ++dy) {
          for (let dx = -1; dx <= 1; ++dx) {
            const nx = x + dx;
            const ny = y + dy;

            if (nx < 0 || nx >= SIZE ||
                ny < 0 || ny >= SIZE)
              continue;

            if (state.board[ny][nx] === '0')
              candidates.add(ny * SIZE + nx);
          }
        }
      }
    }

    if (!hasStones) {
      const center = Math.floor(SIZE / 2);
      candidates.add(center * SIZE + center);
    }

    return candidates;
  }

  function drawCandidateZones() {
    $('zoneCount').textContent = '';

    if (!$('showZones').checked || state.winner)
      return;

    const candidates = candidateZones();

    ctx.save();

    ctx.fillStyle = 'rgba(25, 115, 70, 0.26)';
    ctx.strokeStyle = 'rgba(25, 100, 60, 0.65)';
    ctx.lineWidth = 1;

    const half = STEP * 0.33;

    for (const index of candidates) {
      const x = M + (index % SIZE) * STEP;
      const y = M + Math.floor(index / SIZE) * STEP;

      ctx.fillRect(x - half, y - half, half * 2, half * 2);
      ctx.strokeRect(x - half, y - half, half * 2, half * 2);
    }

    ctx.restore();

    $('zoneCount').textContent =
      `(${candidates.size} cases)`;
  }

  function draw() {
    ctx.clearRect(0, 0, 760, 760);
    ctx.fillStyle = '#e7c28c'; ctx.fillRect(0, 0, 760, 760);
    for (let i = 0; i < SIZE; i++) {
      const p = M + i * STEP;
      ctx.beginPath(); ctx.strokeStyle = '#856747'; ctx.lineWidth = 1.15;
      ctx.moveTo(M, p); ctx.lineTo(760 - M, p);
      ctx.moveTo(p, M); ctx.lineTo(p, 760 - M); ctx.stroke();
    }
    for (const x of [3, 9, 15]) for (const y of [3, 9, 15]) {
      ctx.beginPath(); ctx.arc(M + x*STEP, M + y*STEP, 4, 0, 2*Math.PI);
      ctx.fillStyle = '#785736'; ctx.fill();
    }
    if (!state) return;

    if (inspectionMode() === 'off') {
      drawCandidateZones();
    } else {
      $('zoneCount').textContent = '';
      drawInspectionBackground();
    }
    for (let y=0; y<SIZE; y++) for(let x=0; x<SIZE; x++) {
      const stone = Number(state.board[y][x]);
      if (!stone) continue;
      const px = M+x*STEP, py = M+y*STEP;
      const grad = ctx.createRadialGradient(px-5, py-6, 2, px, py, 18);
      if (stone===1) { grad.addColorStop(0,'#575757'); grad.addColorStop(1,'#070707'); }
      else { grad.addColorStop(0,'#fff'); grad.addColorStop(1,'#bcb8b0'); }
      ctx.beginPath(); ctx.arc(px,py,STEP*.44,0,2*Math.PI);
      ctx.fillStyle=grad; ctx.fill(); ctx.lineWidth=1; ctx.strokeStyle=stone===1?'#141414':'#8b8985'; ctx.stroke();
    }
    const last = state.history.at(-1);
    if (last) {
      ctx.beginPath(); ctx.arc(M+last.x*STEP,M+last.y*STEP,STEP*.18,0,2*Math.PI);
      ctx.lineWidth=3; ctx.strokeStyle='#e47946'; ctx.stroke();
    }
    if (state.hint) {
      const [x,y] = state.hint;
      ctx.beginPath(); ctx.arc(M+x*STEP,M+y*STEP,STEP*.35,0,2*Math.PI);
      ctx.lineWidth=4; ctx.strokeStyle='#138f61'; ctx.stroke();
    }

    drawInspectionForeground();
  }

  function updateBehavior() {
    for (const [player, id] of [
      [1, 'behaviorBlack'],
      [2, 'behaviorWhite']
    ]) {
      const p = state.behavior[player];

      let label = 'Neutre';

      if (p.moves < 4 || p.alignments + p.captures < 2)
        label = 'Observation';
      else if (p.alignmentBoost)
        label = `Alignements +${p.alignmentBoost}%`;
      else if (p.captureBoost)
        label = `Captures +${p.captureBoost}%`;
      else
        label = 'Equilibre';

      $(id).textContent = label;
      $(id + 'Stats').textContent =
        `${p.alignments} align. / ${p.captures} capt.`;
    }
  }

  function update(data) {
    $('inspectionHover').hidden = true;
    state = data;
    updateBehavior();
    const winner = state.winner;

    if (winner)
      auto = false;

    const locked =
      replaying ||
      !!winner ||
      busy ||
      auto ||
      state.mode === 'ai-ai' ||
      (state.mode === 'human-ai' && state.player !== 1);

    cvs.classList.toggle('locked', locked);
    cvs.setAttribute('aria-disabled', String(locked));
    $('turn').textContent = winner === 0 ? `Au tour des ${state.player===1?'noirs (X)':'blancs (O)'} · coup ${state.turns+1}` : `Partie terminée en ${state.turns} coups`;
    $('status').textContent = winner===0?'En cours':winner===3?'Match nul':`Victoire ${winner===1?'des noirs':'des blancs'}`;
    $('black').innerHTML = `${state.captures[1]} <small class="muted">/ 10</small>`;
    $('white').innerHTML = `${state.captures[2]} <small class="muted">/ 10</small>`;
    $('mode').value = state.mode; $('depth').value = String(state.depth);
    $('new').disabled = replaying || busy;
    $('mode').disabled = replaying || busy;
    $('depth').disabled = replaying || busy;

    $('undo').disabled = replaying || !state.history.length || busy;
    $('hint').disabled = replaying || !!winner || busy;
    $('step').disabled = replaying || !!winner || busy || state.mode==='human-human' || (state.mode==='human-ai' && state.player!==2);
    $('auto').disabled = replaying || state.mode!=='ai-ai' || !!winner;

    $('boardInstruction').textContent = replaying
      ? 'Relecture : plateau verrouille.'
      : winner
        ? 'Partie terminee.'
        : 'Clique sur une intersection pour poser une pierre.';

    if (replaying)
      $('status').textContent = 'Relecture';
    $('auto').textContent = auto ? 'Pause IA vs IA' : 'Lancer IA vs IA';
    $('history').innerHTML = state.history.length ? state.history.map((m,i)=>`<div>${i+1}. ${m.player===1?'X':'O'} (${m.x}, ${m.y})</div>`).join('') : '<span class="muted">Aucun coup</span>';
    if (state.search) {
      $('ms').textContent = state.search.ms.toFixed(1)+' ms';
      $('score').textContent = String(state.search.score);
      $('nodes').textContent = state.search.nodes.toLocaleString('fr-FR');
      $('cutoffs').textContent = state.search.cutoffs.toLocaleString('fr-FR');
      $('reachedDepth').textContent = String(state.search.reachedDepth);
      $('maxPly').textContent = String(state.search.maxPly);
    } else { for (const id of ['ms','score','nodes','cutoffs','reachedDepth','maxPly']) $(id).textContent='—'; }
    updateReplayControls();
    draw();
    refreshInspection();
  }

  async function request(path, method='POST') {
    const traceRequested =
      isSearchInspection() &&
      (path === '/api/step' || path === '/api/hint');

    const target = traceRequested
      ? path + '?trace=1'
      : path;

    const response = await fetch(
      target, {method, cache:'no-store'}
    );
    const data = await response.json();
    if (!response.ok) throw new Error(data.error || 'Erreur du serveur');
    if (path.startsWith('/api/replay?')) {
      replaying = true;
    } else {
      liveState = data;
      replaying = false;
    }

    update(data);
    return data;
  }

  async function action(path, method='POST') {
    if (busy) return false;

    if (replaying &&
        path !== '/api/state' &&
        !path.startsWith('/api/replay?'))
      return false;

    // Chronometre pendant la recherche.
    const aiSearch = path === '/api/step' || path === '/api/hint';
    const startedAt = performance.now();
    let timerId = null;

    busy = true;
    updateReplayControls();
    cvs.classList.add('locked');
    cvs.setAttribute('aria-disabled', 'true');
    $('loading').style.display = 'inline-flex';
    $('error').style.display = 'none';

    if (aiSearch) {
      const renderLive = () => {
        const elapsed = performance.now() - startedAt;
        $('ms').textContent = elapsed.toFixed(1) + ' ms';
      };
      renderLive();
      timerId = setInterval(renderLive, 50);
    }

    try {
      await request(path, method);
      return true;
    } catch (err) {
      $('error').textContent = err.message;
      $('error').style.display = 'block';
      return false;
    } finally {
      if (timerId !== null) clearInterval(timerId);
      busy = false;
      $('loading').style.display = 'none';
      if (state) update(state);
    }
  }

  cvs.addEventListener('click', async ev => {
    if (!state || busy || auto || replaying || state.winner || state.mode==='ai-ai' || (state.mode==='human-ai' && state.player!==1)) return;
    const rect=cvs.getBoundingClientRect();
    const x=Math.round((ev.clientX-rect.left)*760/rect.width/STEP-M/STEP);
    const y=Math.round((ev.clientY-rect.top)*760/rect.height/STEP-M/STEP);
    if (x<0 || x>=19 || y<0 || y>=19) return;
    const ok=await action(`/api/move?x=${x}&y=${y}`);
    if (ok && state.mode==='human-ai' && state.winner===0) await action('/api/step');
  });

  $('new').onclick = async () => {
    if (busy) return;
    auto=false; ++epoch;
    const mode=$('mode').value, depth=$('depth').value;
    await action(`/api/new?mode=${mode}&depth=${depth}`);
  };
  $('undo').onclick=async()=>{
    if (busy) return;
    auto=false;
    ++epoch;
    await action('/api/undo');
  };
  $('hint').onclick=async()=>action('/api/hint');
  $('step').onclick=async()=>action('/api/step');
  $('auto').onclick=async()=>{
    if (auto) { auto=false; ++epoch; if(state) update(state); return; }
    if (busy || replaying || !state || state.winner ||
        state.mode !== 'ai-ai') return;

    auto=true; const localEpoch=++epoch; if(state) update(state);
    while (auto && epoch===localEpoch && state && !state.winner && state.mode==='ai-ai') {
      if (!(await action('/api/step'))) break;
      await new Promise(resolve=>setTimeout(resolve,80));
    }
    if (epoch===localEpoch) auto=false;
    if(state) update(state);
  };

  function updateReplayControls() {
    const total = liveState ? liveState.turns : 0;
    const current = state ? state.turns : 0;
    const blocked = busy || auto || !liveState;

    $('replayCount').textContent = `${current} / ${total}`;

    $('replayStatus').textContent = replaying
      ? 'Consultation uniquement'
      : 'Partie actuelle';

    $('replayFirst').disabled = blocked || current === 0;
    $('replayPrev').disabled = blocked || current === 0;
    $('replayNext').disabled = blocked || current >= total;
    $('replayLive').disabled = blocked || !replaying;

    $('saveGame').disabled = blocked;
    $('loadGame').disabled = blocked || replaying;
  }

  function replayTo(turn) {
    if (busy || auto || !liveState ||
        turn < 0 || turn > liveState.turns)
      return;

    if (turn === liveState.turns)
      return action('/api/state', 'GET');

    return action(`/api/replay?turn=${turn}`);
  }

  function saveGame() {
    if (!liveState || busy || auto)
      return;

    const save = {
      version: 1,
      mode: liveState.mode,
      depth: liveState.depth,
      moves: liveState.history.map(m => [m.x, m.y])
    };

    const blob = new Blob(
      [JSON.stringify(save, null, 2)],
      {type: 'application/json'}
    );

    const url = URL.createObjectURL(blob);
    const link = document.createElement('a');

    link.href = url;
    link.download = 'gomoku-partie.json';
    document.body.appendChild(link);
    link.click();
    link.remove();

    setTimeout(() => URL.revokeObjectURL(url), 1000);
  }

  function encodeSave(save) {
    if (!save || save.version !== 1 ||
        !['human-ai', 'human-human', 'ai-ai'].includes(save.mode) ||
        !Number.isInteger(save.depth) ||
        save.depth < 1 || save.depth > 10 ||
        !Array.isArray(save.moves) ||
        save.moves.length > MAX_MOVES)
      throw new Error('Format de sauvegarde invalide.');

    let encoded = '';

    for (const move of save.moves) {
      if (!Array.isArray(move) || move.length !== 2 ||
          !move.every(n => Number.isInteger(n) &&
                           n >= 0 && n < SIZE))
        throw new Error('Coordonnees invalides.');

      encoded += String(move[0]).padStart(2, '0');
      encoded += String(move[1]).padStart(2, '0');
    }

    return `/api/load?mode=${save.mode}&depth=${save.depth}` +
           `&count=${save.moves.length}&moves=${encoded}`;
  }

  $('saveGame').onclick = saveGame;

  $('loadGame').onclick = () => {
    if (busy || auto || replaying)
      return;

    $('gameFile').value = '';
    $('gameFile').click();
  };

  $('gameFile').onchange = async () => {
    const file = $('gameFile').files[0];

    if (!file || busy || auto || replaying)
      return;

    try {
      if (file.size > 16384)
        throw new Error('Fichier trop volumineux.');

      const save = JSON.parse(await file.text());
      const route = encodeSave(save);

      if (busy || auto || replaying)
        return;

      if (liveState && liveState.turns &&
          !window.confirm('Remplacer la partie actuelle ?'))
        return;

      await action(route);
    } catch (error) {
      $('error').textContent = error.message;
      $('error').style.display = 'block';
    }
  };

  $('replayFirst').onclick = () => replayTo(0);
  $('replayPrev').onclick = () => replayTo(state.turns - 1);
  $('replayNext').onclick = () => replayTo(state.turns + 1);
  $('replayLive').onclick = () => replayTo(liveState.turns);

  $('showZones').addEventListener('change', draw);

  initInspection();
  initSearchInspection();
  initHoverInspection();
  initInspectionMenu();
  action('/api/state','GET');
