<!doctype html>
<html lang="ru">
<head>
<meta charset="utf-8">
<title>Radio track names - review by ear</title>
<style>
  :root { color-scheme: dark; --bg:#16181d; --panel:#1f2229; --line:#33373f; --text:#e6e8ec; --dim:#9aa1ad; --accent:#ff8555; --ok:#5ad18a; --bad:#ff6b6b; }
  * { box-sizing:border-box; }
  body { margin:0; background:var(--bg); color:var(--text); font:15px/1.45 "Segoe UI", system-ui, sans-serif; }
  header { position:sticky; top:0; z-index:5; background:var(--panel); border-bottom:1px solid var(--line); padding:10px 16px; }
  h1 { font-size:17px; margin:0 0 4px; }
  .hint { color:var(--dim); font-size:13px; margin:0 0 8px; }
  .bar { display:flex; flex-wrap:wrap; gap:10px; align-items:center; }
  button, select { background:#2a2e37; color:var(--text); border:1px solid var(--line); border-radius:5px; padding:5px 11px; font:inherit; cursor:pointer; }
  button:hover { border-color:var(--accent); }
  button.primary { background:var(--accent); border-color:var(--accent); color:#1a1a1a; font-weight:600; }
  .progress { color:var(--dim); margin-left:auto; }
  .tabs { display:flex; flex-wrap:wrap; gap:6px; padding:10px 16px 0; }
  .tab { display:flex; gap:8px; align-items:center; }
  .tab .done { color:var(--dim); font-size:12px; }
  .tab.active { border-color:var(--accent); }
  .tab.finished .done { color:var(--ok); }
  main { display:grid; grid-template-columns: minmax(0, 1fr) 360px; gap:14px; padding:12px 16px 24px; }
  @media (max-width: 900px) { main { grid-template-columns: 1fr; } }
  .station-title { margin:4px 0 8px; font-size:16px; }
  .station-title small { color:var(--dim); font-weight:400; margin-left:8px; }
  .row { display:grid; grid-template-columns: 38px 84px 52px minmax(0,1fr) auto; gap:8px; align-items:center; padding:5px 6px; border-radius:6px; border:1px solid transparent; }
  .row:nth-child(even) { background:#1a1d23; }
  .row.active { border-color:var(--accent); }
  .row.confirmed .id { color:var(--ok); }
  .row.duplicate input { border-color:var(--bad); }
  .play { width:38px; padding:4px 0; }
  .id, .len { font-family:Consolas, monospace; font-size:13px; color:var(--dim); text-align:right; }
  input[type=text] { width:100%; background:#121418; color:var(--text); border:1px solid var(--line); border-radius:5px; padding:6px 8px; font:inherit; }
  input[type=text]:focus { outline:none; border-color:var(--accent); }
  .ok { display:flex; gap:5px; align-items:center; color:var(--dim); font-size:12px; white-space:nowrap; cursor:pointer; user-select:none; }
  aside { background:var(--panel); border:1px solid var(--line); border-radius:8px; padding:12px; align-self:start; position:sticky; top:150px; max-height:calc(100vh - 170px); overflow:auto; }
  aside h2 { font-size:14px; margin:0 0 4px; }
  aside p { color:var(--dim); font-size:12px; margin:0 0 8px; }
  .cand { display:flex; justify-content:space-between; gap:8px; padding:5px 8px; border-radius:5px; cursor:pointer; }
  .cand:hover { background:#2a2e37; }
  .cand.used { color:var(--dim); }
  .cand.dup { color:var(--bad); }
  .cand .n { font-family:Consolas, monospace; font-size:12px; }
  #out { display:none; }
  #status { color:var(--dim); font-size:13px; }
  #fallback { margin:16px; padding:14px 18px; border:1px solid var(--bad); border-radius:8px; background:#2a1c1c; }
  #fallback.hidden { display:none; }
  #fallback code { font-family:Consolas, monospace; color:var(--accent); }
</style>
</head>
<body>
<header>
  <h1>Radio track names - review by ear</h1>
  <p class="hint">30-second excerpts from the game's original audio, one per station track.
    <b>Space</b> plays, <b>Enter</b> confirms and moves to the next one. Pick a title from the list
    on the right or start typing: suggestions drop into the field. Progress is kept by the browser.</p>
  <div class="bar">
    <label><input type="checkbox" id="autoplay" checked> autoplay next</label>
    <button id="copy">Copy result</button>
    <button id="download">Save to file</button>
    <span id="status"></span>
    <span class="progress" id="progress"></span>
  </div>
</header>
<div id="fallback">
  <b>The page did not start.</b> The track list and the buttons are drawn by the page script,
  and it did not run.
  <noscript>JavaScript is disabled in this browser.</noscript>
  Open <code>track_review\review.html</code> from this folder in a regular browser
  (Chrome, Edge, Firefox).
</div>
<nav class="tabs" id="tabs"></nav>
<main>
  <section>
    <div class="station-title" id="station-title"></div>
    <div id="list"></div>
  </section>
  <aside>
    <h2>Station songs per the published tracklist</h2>
    <p>The in-game order is different, so the list is a hint only. The number: how many tracks already carry this title.</p>
    <div id="candidates"></div>
  </aside>
</main>
<audio id="player" preload="none"></audio>
<textarea id="out" readonly></textarea>

<script>
const DATA = /*__DATA__*/null;
const STORE_KEY = 'resound_track_review_v1';

let state = {};
try { state = JSON.parse(localStorage.getItem(STORE_KEY) || '{}') || {}; } catch (e) { state = {}; }

const player = document.getElementById('player');
let current = null;
let activeId = null;      // id of the row that receives a click in the candidate list
let playingId = null;

function save() { try { localStorage.setItem(STORE_KEY, JSON.stringify(state)); } catch (e) {} }
function station() { return DATA.find(s => s.pack === current); }
function entry(pack, id) {
  state[pack] = state[pack] || {};
  state[pack][id] = state[pack][id] || {};
  return state[pack][id];
}
function nameOf(st, t) {
  const e = state[st.pack] && state[st.pack][t.id];
  return e && typeof e.name === 'string' ? e.name : t.initial;
}
function isConfirmed(st, t) {
  const e = state[st.pack] && state[st.pack][t.id];
  return !!(e && e.ok);
}
function isDuplicate(st, t) {
  const name = nameOf(st, t).trim();
  return name !== '' && st.tracks.some(o => o.id !== t.id && nameOf(st, o).trim() === name);
}

function totalDone() {
  let done = 0, total = 0;
  for (const st of DATA) { total += st.tracks.length; done += st.tracks.filter(t => isConfirmed(st, t)).length; }
  return [done, total];
}

function renderTabs() {
  document.getElementById('tabs').innerHTML = DATA.map(st => {
    const done = st.tracks.filter(t => isConfirmed(st, t)).length;
    const cls = 'tab ' + (st.pack === current ? 'active ' : '') + (done === st.tracks.length ? 'finished' : '');
    return `<button class="${cls}" data-pack="${st.pack}">${st.name} <span class="done">${done}/${st.tracks.length}</span></button>`;
  }).join('');
}

function rowHtml(st, t) {
  const conf = isConfirmed(st, t);
  const name = nameOf(st, t).replace(/&/g, '&amp;').replace(/"/g, '&quot;').replace(/</g, '&lt;');
  return `<div class="row ${conf ? 'confirmed ' : ''}${isDuplicate(st, t) ? 'duplicate ' : ''}" data-id="${t.id}">
    <button class="play" title="Play (Space)">&#9654;</button>
    <span class="id">ID ${t.id}</span><span class="len">${t.seconds}</span>
    <input type="text" list="dl-${st.pack}" value="${name}" placeholder="Artist - Title" autocomplete="off">
    <label class="ok" title="Confirmed by ear (Enter)"><input type="checkbox" ${conf ? 'checked' : ''}> ear</label>
  </div>`;
}

function renderList() {
  const st = station();
  document.getElementById('station-title').innerHTML =
    `${st.name}<small>pack ${st.pack} &middot; tracks: ${st.tracks.length}</small>`;
  document.getElementById('list').innerHTML =
    `<datalist id="dl-${st.pack}">${st.candidates.map(c => `<option value="${c.replace(/&/g, '&amp;').replace(/"/g, '&quot;')}">`).join('')}</datalist>`
    + st.tracks.map(t => rowHtml(st, t)).join('');
}

function renderCandidates() {
  const st = station();
  document.getElementById('candidates').innerHTML = st.candidates.map(c => {
    const used = st.tracks.filter(t => nameOf(st, t).trim() === c).length;
    return `<div class="cand ${used ? 'used ' : ''}${used > 1 ? 'dup' : ''}" data-name="${c.replace(/&/g, '&amp;').replace(/"/g, '&quot;')}">
      <span>${c.replace(/</g, '&lt;')}</span><span class="n">${used || ''}</span></div>`;
  }).join('');
}

function renderProgress() {
  const [done, total] = totalDone();
  document.getElementById('progress').textContent = `confirmed ${done} of ${total}`;
}

function renderAll() { renderTabs(); renderList(); renderCandidates(); renderProgress(); }

function refreshRow(id) {
  const st = station();
  const t = st.tracks.find(x => x.id === id);
  document.querySelector(`.row[data-id="${id}"]`).outerHTML = rowHtml(st, t);
  renderTabs(); renderCandidates(); renderProgress();
}

function play(id) {
  const st = station();
  const t = st.tracks.find(x => x.id === id);
  if (!t) return;
  if (playingId === id && !player.paused) { player.pause(); return; }
  document.querySelectorAll('.row.active').forEach(r => r.classList.remove('active'));
  const row = document.querySelector(`.row[data-id="${id}"]`);
  if (row) row.classList.add('active');
  player.src = t.file;
  player.play();
  playingId = id;
  activeId = id;
}

function focusRow(id) {
  const row = document.querySelector(`.row[data-id="${id}"]`);
  if (row) { row.scrollIntoView({ block: 'center' }); row.querySelector('input[type=text]').focus(); }
  activeId = id;
}

function nextUnconfirmed(fromId) {
  const st = station();
  const i = st.tracks.findIndex(t => t.id === fromId);
  const rest = st.tracks.slice(i + 1).concat(st.tracks.slice(0, i));
  return (rest.find(t => !isConfirmed(st, t)) || st.tracks[i + 1] || st.tracks[0]).id;
}

function confirmRow(id) {
  const st = station();
  const t = st.tracks.find(x => x.id === id);
  const e = entry(st.pack, id);
  e.name = nameOf(st, t);
  e.ok = true;
  save();
  const next = nextUnconfirmed(id);
  refreshRow(id);
  focusRow(next);
  if (document.getElementById('autoplay').checked) play(next);
}

document.getElementById('tabs').addEventListener('click', ev => {
  const b = ev.target.closest('[data-pack]');
  if (!b) return;
  player.pause();
  current = b.dataset.pack;
  renderAll();
});

document.getElementById('list').addEventListener('click', ev => {
  const row = ev.target.closest('.row');
  if (!row) return;
  activeId = row.dataset.id;
  if (ev.target.closest('.play')) play(row.dataset.id);
});

document.getElementById('list').addEventListener('input', ev => {
  const row = ev.target.closest('.row');
  if (!row || ev.target.type !== 'text') return;
  const st = station();
  const t = st.tracks.find(x => x.id === row.dataset.id);
  const e = entry(st.pack, row.dataset.id);
  e.name = ev.target.value;
  const dup = isDuplicate(st, t);
  row.classList.toggle('duplicate', dup);
  renderCandidates(); renderProgress();
});

document.getElementById('list').addEventListener('change', ev => {
  const row = ev.target.closest('.row');
  if (!row || ev.target.type !== 'checkbox') return;
  const st = station();
  const t = st.tracks.find(x => x.id === row.dataset.id);
  const e = entry(st.pack, row.dataset.id);
  e.name = nameOf(st, t);
  e.ok = ev.target.checked;
  save();
  refreshRow(row.dataset.id);
  if (ev.target.checked) focusRow(row.dataset.id);
});

document.getElementById('list').addEventListener('keydown', ev => {
  const row = ev.target.closest('.row');
  if (!row) return;
  const st = station();
  const i = st.tracks.findIndex(t => t.id === row.dataset.id);
  if (ev.code === 'Space') { ev.preventDefault(); play(row.dataset.id); }
  else if (ev.key === 'Enter') { ev.preventDefault(); confirmRow(row.dataset.id); }
  else if (ev.key === 'ArrowDown' || ev.key === 'ArrowUp') {
    ev.preventDefault();
    const j = Math.min(st.tracks.length - 1, Math.max(0, i + (ev.key === 'ArrowDown' ? 1 : -1)));
    focusRow(st.tracks[j].id);
  }
});

document.getElementById('candidates').addEventListener('click', ev => {
  const c = ev.target.closest('.cand');
  if (!c || !activeId) return;
  const st = station();
  const e = entry(st.pack, activeId);
  e.name = c.dataset.name;
  save();
  refreshRow(activeId);
  focusRow(activeId);
});

player.addEventListener('ended', () => {
  if (document.getElementById('autoplay').checked && activeId && !isConfirmed(station(), station().tracks.find(t => t.id === activeId))) {
    play(nextUnconfirmed(activeId));
  }
});

function result() {
  const out = [];
  for (const st of DATA) {
    for (const t of st.tracks) {
      const name = nameOf(st, t).trim();
      if (name) out.push({ pack: st.pack, station: st.name, id: t.id, seconds: t.seconds, name, confirmed: isConfirmed(st, t) });
    }
  }
  return out;
}

function report() {
  const res = result();
  const lines = [`# ${res.length} tracks`, ...res.map(r => `${r.pack} ${r.id}\t${r.name}${r.confirmed ? '' : '\t(unconfirmed)'}\t${r.station}`)];
  return lines.join('\n');
}

function showStatus(text) {
  const el = document.getElementById('status');
  el.textContent = text;
  clearTimeout(showStatus.t);
  showStatus.t = setTimeout(() => { el.textContent = ''; }, 4000);
}

document.getElementById('copy').addEventListener('click', async () => {
  const text = report();
  try { await navigator.clipboard.writeText(text); showStatus('Copied'); }
  catch (e) {
    const out = document.getElementById('out');
    out.style.display = 'block'; out.value = text; out.select();
    showStatus('Select the text in the box below and copy it manually (Ctrl+C)');
    document.execCommand('copy');
  }
});

document.getElementById('download').addEventListener('click', () => {
  const blob = new Blob([report()], { type: 'text/plain;charset=utf-8' });
  const a = document.createElement('a');
  a.href = URL.createObjectURL(blob);
  a.download = 'track_names.txt';
  a.click();
  URL.revokeObjectURL(a.href);
});

current = (DATA.find(st => st.tracks.some(t => !isConfirmed(st, t))) || DATA[0]).pack;
renderAll();
document.getElementById('fallback').classList.add('hidden');
</script>
</body>
</html>
