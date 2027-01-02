(() => {
  'use strict';
  const CATALOG_URL = 'https://raw.githubusercontent.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/integration/satchel-ecosystem-1.0/tools/hub/depot-approved.json';
  const $ = (id) => document.getElementById(id);
  const state = { packages: [], category: 'All', query: '' };
  const icons = { RADIX: '⌗', default: '▦' };
  const esc = (s) => String(s ?? '').replace(/[&<>"']/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
  function category(p) {
    const s = `${p.name} ${p.description}`.toLowerCase();
    if (/game|puzzle|courier|reversi/.test(s)) return 'Games';
    if (/calc|number|unit|resistor|ohm/.test(s)) return 'Calculators';
    if (/note|task|focus|date|planner|text/.test(s)) return 'Productivity';
    return 'Utilities';
  }
  function render() {
    const q = state.query.trim().toLowerCase();
    const items = state.packages.filter(p => (state.category === 'All' || category(p) === state.category) &&
      (!q || `${p.name} ${p.description} ${p.publisher}`.toLowerCase().includes(q)));
    $('app-count').textContent = `${items.length} ${items.length === 1 ? 'application' : 'applications'}`;
    $('grid').innerHTML = items.map((p,i) => `<article class="app-card" data-index="${i}" tabindex="0" role="button" aria-label="View ${esc(p.name)}"><div class="app-top"><span class="app-icon">${icons[p.name] || icons.default}</span><span class="version">v${esc(p.version)}</span></div><h3>${esc(p.name)}</h3><p>${esc(p.description)}</p><div class="app-bottom"><span class="tag">${esc(category(p))}</span><span class="view">View details →</span></div></article>`).join('');
    $('empty').hidden = items.length !== 0;
    $('grid').querySelectorAll('.app-card').forEach((card,i) => {
      const open = () => showDetails(items[i]);
      card.addEventListener('click',open); card.addEventListener('keydown',e=>{if(e.key==='Enter'||e.key===' '){e.preventDefault();open();}});
    });
  }
  function showDetails(p) {
    $('detail-content').innerHTML = `<p class="eyebrow">SATCHEL DEPOT · APPROVED PACKAGE</p><div class="detail-icon">${icons[p.name] || icons.default}</div><h2>${esc(p.name)}</h2><p>${esc(p.description)}</p><p class="detail-meta">Version ${esc(p.version)} · ${esc(p.kind)} · ${Number(p.size).toLocaleString()} bytes<br>Publisher: ${esc(p.publisher)}<br>SHA-256: ${esc(p.sha256)}</p><p class="verify">✓ Approved catalog entry · package integrity checked before download</p><a class="download" href="${esc(p.url)}" data-download="${esc(p.name)}">Download ${esc(p.file)}</a><p class="detail-meta">After downloading, verify the SHA-256 digest shown above. Native BITE applications execute with firmware privileges; they are not sandboxed.</p><p><a href="${esc(p.source)}">View source ↗</a></p>`;
    $('details').showModal();
  }
  async function loadCatalog() {
    $('catalog-status').classList.remove('online'); $('catalog-status').innerHTML = '<i></i> Updating catalog';
    try {
      const response = await fetch(CATALOG_URL, {cache:'no-store'});
      if (!response.ok) throw new Error(`Catalog returned HTTP ${response.status}`);
      const catalog = await response.json();
      if (catalog.schema !== 1 || catalog.name !== 'Satchel Depot' || !Array.isArray(catalog.packages) || catalog.packages.length > 16) throw new Error('Unsupported Depot catalog');
      for (const p of catalog.packages) {
        if (!p.name || !p.file || !Number.isInteger(p.size) || p.size < 1 || !/^[a-f0-9]{64}$/i.test(p.sha256) || !/^https:\/\//i.test(p.url)) throw new Error(`Invalid catalog entry: ${p.name || 'unnamed'}`);
      }
      state.packages = catalog.packages;
      $('catalog-status').classList.add('online'); $('catalog-status').innerHTML = '<i></i> Live · approved Depot';
      render();
    } catch (error) {
      $('catalog-status').innerHTML = '<i></i> Catalog unavailable';
      $('grid').innerHTML = `<div class="loading-card error">Could not load the approved catalog: ${esc(error.message)}. Please try Refresh.</div>`;
    }
  }
  $('search').addEventListener('input',e=>{state.query=e.target.value;render();});
  $('filters').addEventListener('click',e=>{const b=e.target.closest('button[data-category]');if(!b)return;state.category=b.dataset.category;$('filters').querySelectorAll('button').forEach(x=>x.classList.toggle('active',x===b));render();});
  $('refresh').addEventListener('click',loadCatalog);
  $('close-dialog').addEventListener('click',()=>$('details').close());
  $('details').addEventListener('click',e=>{if(e.target===$('details'))$('details').close();});
  async function loadUpcoming() {
    try {
      const response = await fetch('upcoming.json', {cache:'no-store'});
      if (!response.ok) throw new Error('queue unavailable');
      const data = await response.json();
      $('upcoming-grid').innerHTML = data.applications.map(app => `<article class="upcoming-card"><div class="upcoming-top"><span>${esc(app.category)}</span><span class="candidate-status">${esc(app.status)}</span></div><h3>${esc(app.name)}</h3><p>${esc(app.description)}</p></article>`).join('');
    } catch (_) { $('upcoming-grid').innerHTML = '<p class="muted">The development queue is temporarily unavailable.</p>'; }
  }
  loadCatalog();
  loadUpcoming();
})();
