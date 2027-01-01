// Mission, Players, Starting Techs, Triggers & fp: Directive Editor for StarCraft FP Studio.

export class MissionEditor {
  constructor(app) {
    this.app = app;
    this.selectedTrigger = -1;
    this._bindUI();
  }

  _bindUI() {
    document.getElementById('mis-name').addEventListener('input', e => {
      if (!this.app.map) return;
      this.app.map.meta.name = e.target.value;
      this.app.markDirty();
    });
    document.getElementById('mis-desc').addEventListener('input', e => {
      if (!this.app.map) return;
      this.app.map.meta.description = e.target.value;
      this.app.markDirty();
    });
    document.getElementById('btn-add-tech').addEventListener('click', () => {
      if (!this.app.map) return;
      const p = parseInt(document.getElementById('tech-player').value, 10) || 0;
      const t = parseInt(document.getElementById('tech-select').value, 10) || 0;
      if (!this.app.map.researched.some(([rp, rt]) => rp === p && rt === t)) {
        this.app.map.researched.push([p, t]);
        this.app.markDirty();
        this._renderTechs();
      }
    });
    document.getElementById('btn-add-trigger').addEventListener('click', () => {
      if (!this.app.map) return;
      this.app.map.triggers.push({
        players: [0],
        conditions: [{ type: 22, location: 0, group: 0, count: 0, unit: 0, cmp: 0, extra: 0, flags: 0 }],
        actions: [{ type: 9, text: 'New trigger message', location: 0, wav: 0, time: 0, group: 0, group2: 0, extra: 0, num: 0, flags: 0 }],
      });
      this.selectedTrigger = this.app.map.triggers.length - 1;
      this.app.markDirty();
      this.render();
    });
    document.getElementById('btn-add-fp-trigger').addEventListener('click', () => {
      if (!this.app.map) return;
      this.app.map.triggers.push({
        players: [0],
        conditions: [{ type: 22, location: 0, group: 0, count: 0, unit: 0, cmp: 0, extra: 0, flags: 0 }],
        actions: [
          { type: 9, text: 'Mission briefing: eliminate the target and extract.', location: 0, wav: 0, time: 0, group: 0, group2: 0, extra: 0, num: 0, flags: 0 },
          { type: 12, text: '1. Complete the primary objective', location: 0, wav: 0, time: 0, group: 0, group2: 0, extra: 0, num: 0, flags: 0 },
          { type: 47, text: 'fp: grant scan 2; grant drop 1; grant airstrike 1', location: 0, wav: 0, time: 0, group: 0, group2: 0, extra: 0, num: 0, flags: 0 },
        ],
      });
      this.selectedTrigger = this.app.map.triggers.length - 1;
      this.app.markDirty();
      this.render();
    });
  }

  onConfigLoaded(cfg) {
    const sel = document.getElementById('tech-select');
    sel.innerHTML = cfg.techs.map(t => `<option value="${t.id}">${t.name}</option>`).join('');
  }

  onMapLoaded() {
    this.selectedTrigger = this.app.map?.triggers?.length ? 0 : -1;
    this.render();
  }

  render() {
    const m = this.app.map;
    if (!m) return;
    document.getElementById('mis-name').value = m.meta.name || '';
    document.getElementById('mis-desc').value = m.meta.description || '';
    this._renderPlayers();
    this._renderTechs();
    this._renderTriggerList();
    this._renderTriggerDetail();
  }

  _renderPlayers() {
    const cfg = this.app.config;
    const el = document.getElementById('players-table');
    el.innerHTML = '';
    const ctrlOpts = Object.entries(cfg.controllers).map(([k, v]) => `<option value="${k}">${v}</option>`).join('');
    const raceOpts = Object.entries(cfg.races).map(([k, v]) => `<option value="${k}">${v}</option>`).join('');
    for (let i = 0; i < 8; ++i) {
      const p = this.app.map.players[i];
      const row = document.createElement('div');
      row.className = 'player-row';
      row.innerHTML = `
        <strong>P${i + 1}</strong>
        <select class="p-ctrl">${ctrlOpts}</select>
        <select class="p-race">${raceOpts}</select>
        <select class="p-force"><option value="0">F1</option><option value="1">F2</option><option value="2">F3</option><option value="3">F4</option></select>`;
      const sc = row.querySelector('.p-ctrl'), sr = row.querySelector('.p-race'), sf = row.querySelector('.p-force');
      sc.value = String(p.controller); sr.value = String(p.race); sf.value = String(p.force);
      sc.addEventListener('change', () => { p.controller = parseInt(sc.value, 10); this.app.markDirty(); });
      sr.addEventListener('change', () => { p.race = parseInt(sr.value, 10); this.app.markDirty(); });
      sf.addEventListener('change', () => { p.force = parseInt(sf.value, 10); this.app.markDirty(); });
      el.appendChild(row);
    }
  }

  _renderTechs() {
    const el = document.getElementById('tech-list');
    const cfg = this.app.config;
    el.innerHTML = '';
    this.app.map.researched.forEach(([p, t], idx) => {
      const tinfo = cfg.techs.find(x => x.id === t);
      const chip = document.createElement('span');
      chip.className = 'chip';
      chip.innerHTML = `P${p + 1}: ${tinfo ? tinfo.name : 'Tech ' + t} <button title="Remove">&times;</button>`;
      chip.querySelector('button').addEventListener('click', () => {
        this.app.map.researched.splice(idx, 1);
        this.app.markDirty();
        this._renderTechs();
      });
      el.appendChild(chip);
    });
  }

  _condSummary(c) {
    const name = this.app.config.conditions.find(x => x.id === c.type)?.name || `Cond(${c.type})`;
    if (c.type === 22 || c.type === 23) return name;
    if (c.type === 15) return `Deaths(P${c.group + 1}, ${this.app.unitById(c.unit)?.name || c.unit} >= ${c.count})`;
    if (c.type === 3) return `Bring(${this._locName(c.location)}, ${this.app.unitById(c.unit)?.name || c.unit})`;
    return `${name}`;
  }

  _actSummary(a) {
    if (a.type === 47 && (a.text || '').trim().toLowerCase().startsWith('fp:')) return a.text.trim();
    const name = this.app.config.actions.find(x => x.id === a.type)?.name || `Act(${a.type})`;
    if (a.text) return `${name}: "${a.text.slice(0, 36)}${a.text.length > 36 ? '...' : ''}"`;
    return name;
  }

  _locName(id) {
    if (id === 64) return 'Anywhere';
    const l = this.app.map?.locations?.find(x => x.id === id);
    return l ? l.name : `Loc#${id}`;
  }

  _renderTriggerList() {
    const trigs = this.app.map.triggers;
    document.getElementById('trig-count').textContent = String(trigs.length);
    const el = document.getElementById('trigger-list');
    el.innerHTML = '';
    trigs.forEach((tr, i) => {
      const row = document.createElement('div');
      row.className = 'list-item' + (i === this.selectedTrigger ? ' active' : '');
      const hasFp = tr.actions.some(a => a.type === 47 && (a.text || '').trim().toLowerCase().startsWith('fp:'));
      const pstr = tr.players.map(p => p < 8 ? `P${p + 1}` : (p === 17 ? 'All' : `G${p}`)).join(',');
      const ctxt = tr.conditions.map(c => this._condSummary(c)).join(' & ');
      const atxt = tr.actions.map(a => this._actSummary(a)).slice(0, 2).join('; ');
      row.innerHTML = `
        <div style="min-width:0;overflow:hidden">
          <div><strong>#${i + 1} [${pstr || 'none'}]</strong> ${ctxt || '(no cond)'}</div>
          <div class="hint" style="white-space:nowrap;overflow:hidden;text-overflow:ellipsis">${atxt || '(no actions)'}</div>
        </div>
        ${hasFp ? '<span class="pill bw">fp:</span>' : ''}`;
      row.addEventListener('click', () => { this.selectedTrigger = i; this._renderTriggerList(); this._renderTriggerDetail(); });
      el.appendChild(row);
    });
  }

  _renderTriggerDetail() {
    const el = document.getElementById('trigger-editor');
    const tr = this.app.map.triggers[this.selectedTrigger];
    if (!tr) {
      el.innerHTML = '<p class="hint">Select or create a trigger to edit its conditions, actions, and <code>fp:</code> directives.</p>';
      return;
    }
    const cfg = this.app.config;
    el.innerHTML = '';

    // Header: players + delete
    const hdr = document.createElement('div');
    hdr.className = 'card';
    hdr.innerHTML = `
      <div class="row" style="justify-content:space-between">
        <h4>Trigger #${this.selectedTrigger + 1} — Runs For Players</h4>
        <div class="row">
          <button id="tr-dup" class="btn sm">Duplicate</button>
          <button id="tr-del" class="btn danger sm">Delete Trigger</button>
        </div>
      </div>
      <div class="row wrap mt-6" id="tr-players"></div>`;
    const tp = hdr.querySelector('#tr-players');
    [0, 1, 2, 3, 4, 5, 6, 7, 17, 18, 19, 20, 21].forEach(pid => {
      const lbl = pid < 8 ? `P${pid + 1}` : (pid === 17 ? 'All' : `Force ${pid - 17}`);
      const c = document.createElement('label');
      c.className = 'chk';
      c.innerHTML = `<input type="checkbox" ${tr.players.includes(pid) ? 'checked' : ''} /> ${lbl}`;
      c.querySelector('input').addEventListener('change', e => {
        if (e.target.checked && !tr.players.includes(pid)) tr.players.push(pid);
        else tr.players = tr.players.filter(x => x !== pid);
        this.app.markDirty(); this._renderTriggerList();
      });
      tp.appendChild(c);
    });
    hdr.querySelector('#tr-dup').addEventListener('click', () => {
      this.app.map.triggers.splice(this.selectedTrigger + 1, 0, JSON.parse(JSON.stringify(tr)));
      this.selectedTrigger += 1; this.app.markDirty(); this.render();
    });
    hdr.querySelector('#tr-del').addEventListener('click', () => {
      this.app.map.triggers.splice(this.selectedTrigger, 1);
      this.selectedTrigger = Math.min(this.selectedTrigger, this.app.map.triggers.length - 1);
      this.app.markDirty(); this.render();
    });
    el.appendChild(hdr);

    // Conditions card
    const cCard = document.createElement('div');
    cCard.className = 'card';
    cCard.innerHTML = `
      <div class="row" style="justify-content:space-between;margin-bottom:8px">
        <h4>Conditions (${tr.conditions.length}/16)</h4>
        <button id="tr-add-cond" class="btn sm">+ Condition</button>
      </div>
      <div id="tr-conds"></div>`;
    cCard.querySelector('#tr-add-cond').addEventListener('click', () => {
      if (tr.conditions.length >= 16) return;
      tr.conditions.push({ type: 22, location: 0, group: 0, count: 1, unit: 0, cmp: 0, extra: 0, flags: 0 });
      this.app.markDirty(); this.render();
    });
    const cBox = cCard.querySelector('#tr-conds');
    tr.conditions.forEach((c, ci) => cBox.appendChild(this._buildCondRow(tr, c, ci)));
    el.appendChild(cCard);

    // Actions card
    const aCard = document.createElement('div');
    aCard.className = 'card';
    aCard.innerHTML = `
      <div class="row" style="justify-content:space-between;margin-bottom:8px">
        <h4>Actions (${tr.actions.length}/64)</h4>
        <div class="row">
          <button id="tr-add-fp" class="btn sm accent">+ fp: Directive</button>
          <button id="tr-add-act" class="btn sm">+ Action</button>
        </div>
      </div>
      <div id="tr-acts"></div>`;
    aCard.querySelector('#tr-add-act').addEventListener('click', () => {
      if (tr.actions.length >= 64) return;
      tr.actions.push({ type: 9, text: '', location: 0, wav: 0, time: 0, group: 0, group2: 0, extra: 0, num: 0, flags: 0 });
      this.app.markDirty(); this.render();
    });
    aCard.querySelector('#tr-add-fp').addEventListener('click', () => {
      if (tr.actions.length >= 64) return;
      tr.actions.push({ type: 47, text: 'fp: grant scan 1', location: 0, wav: 0, time: 0, group: 0, group2: 0, extra: 0, num: 0, flags: 0 });
      this.app.markDirty(); this.render();
    });
    const aBox = aCard.querySelector('#tr-acts');
    tr.actions.forEach((a, ai) => aBox.appendChild(this._buildActRow(tr, a, ai)));
    el.appendChild(aCard);
  }

  _locOptions(selected) {
    const locs = [{ id: 0, name: '(none)' }, ...(this.app.map?.locations || []), { id: 64, name: 'Anywhere' }];
    return locs.map(l => `<option value="${l.id}" ${l.id === selected ? 'selected' : ''}>#${l.id} ${l.name}</option>`).join('');
  }
  _unitOptions(selected) {
    const extras = [
      { id: 229, name: 'Any Unit' }, { id: 230, name: 'Men' }, { id: 231, name: 'Buildings' }, { id: 232, name: 'Factories' }
    ];
    const all = [...extras, ...(this.app.config?.units || []).filter(u => !u.name.startsWith('Unused'))];
    return all.map(u => `<option value="${u.id}" ${u.id === selected ? 'selected' : ''}>${u.id}: ${u.name}</option>`).join('');
  }
  _groupOptions(selected) {
    return (this.app.config?.player_groups || []).map(g => `<option value="${g.id}" ${g.id === selected ? 'selected' : ''}>${g.name}</option>`).join('');
  }

  _buildCondRow(tr, c, ci) {
    const cfg = this.app.config;
    const spec = cfg.conditions.find(x => x.id === c.type) || { fields: ['group', 'unit', 'cmp', 'count', 'location', 'extra'] };
    const div = document.createElement('div');
    div.className = 'rule-row';
    const typeOpts = cfg.conditions.map(x => `<option value="${x.id}" ${x.id === c.type ? 'selected' : ''}>${x.name}</option>`).join('');
    div.innerHTML = `
      <div class="row wrap">
        <select class="c-type" style="max-width:190px">${typeOpts}</select>
        <div class="row wrap c-fields" style="flex:1"></div>
        <button class="btn danger sm c-del">&times;</button>
      </div>`;
    div.querySelector('.c-type').addEventListener('change', e => {
      c.type = parseInt(e.target.value, 10); this.app.markDirty(); this.render();
    });
    div.querySelector('.c-del').addEventListener('click', () => {
      tr.conditions.splice(ci, 1); this.app.markDirty(); this.render();
    });
    const fb = div.querySelector('.c-fields');
    for (const f of spec.fields) {
      if (f === 'group') fb.appendChild(this._mkSelect('Player', this._groupOptions(c.group), v => { c.group = v; }));
      else if (f === 'unit') fb.appendChild(this._mkSelect('Unit', this._unitOptions(c.unit), v => { c.unit = v; }));
      else if (f === 'location') fb.appendChild(this._mkSelect('Loc', this._locOptions(c.location), v => { c.location = v; }));
      else if (f === 'cmp') fb.appendChild(this._mkSelect('Cmp', cfg.comparisons.map(x => `<option value="${x.id}" ${x.id === c.cmp ? 'selected' : ''}>${x.name}</option>`).join(''), v => { c.cmp = v; }));
      else if (f === 'count') fb.appendChild(this._mkNum('Count', c.count, v => { c.count = v; }));
      else if (f === 'extra') fb.appendChild(this._mkNum('Extra/Switch', c.extra, v => { c.extra = v; }));
    }
    return div;
  }

  _buildActRow(tr, a, ai) {
    const cfg = this.app.config;
    const spec = cfg.actions.find(x => x.id === a.type) || { fields: ['text', 'location', 'group', 'group2', 'extra', 'num', 'time'] };
    const div = document.createElement('div');
    div.className = 'rule-row';
    const typeOpts = cfg.actions.map(x => `<option value="${x.id}" ${x.id === a.type ? 'selected' : ''}>${x.name}</option>`).join('');
    div.innerHTML = `
      <div class="row wrap">
        <select class="a-type" style="max-width:210px">${typeOpts}</select>
        <div class="row wrap a-fields" style="flex:1"></div>
        <button class="btn danger sm a-del">&times;</button>
      </div>`;
    div.querySelector('.a-type').addEventListener('change', e => {
      a.type = parseInt(e.target.value, 10); this.app.markDirty(); this.render();
    });
    div.querySelector('.a-del').addEventListener('click', () => {
      tr.actions.splice(ai, 1); this.app.markDirty(); this.render();
    });
    const fb = div.querySelector('.a-fields');
    for (const f of spec.fields) {
      if (f === 'text') {
        const inp = document.createElement('input');
        inp.className = 'input'; inp.style.minWidth = '240px'; inp.style.flex = '1';
        inp.value = a.text || '';
        inp.placeholder = a.type === 47 ? 'fp: grant scan 2; heal; hunt Outpost' : 'Message text...';
        inp.addEventListener('input', () => { a.text = inp.value; this.app.markDirty(); if (a.type === 47) this._checkFp(div, a.text); });
        fb.appendChild(inp);
      } else if (f === 'location') fb.appendChild(this._mkSelect('Loc', this._locOptions(a.location), v => { a.location = v; }));
      else if (f === 'group') fb.appendChild(this._mkSelect('Player', this._groupOptions(a.group), v => { a.group = v; }));
      else if (f === 'extra') fb.appendChild(this._mkSelect('Unit/Val', this._unitOptions(a.extra), v => { a.extra = v; }));
      else if (f === 'num') fb.appendChild(this._mkNum('Num/Mod', a.num, v => { a.num = v; }));
      else if (f === 'group2') fb.appendChild(this._mkNum('Val2/Loc2', a.group2, v => { a.group2 = v; }));
      else if (f === 'time') fb.appendChild(this._mkNum('Time', a.time, v => { a.time = v; }));
    }
    if (a.type === 47) {
      const helper = document.createElement('div');
      helper.className = 'fp-dir-box';
      helper.innerHTML = `
        <div class="row wrap">
          <span class="hint">Quick insert fp:</span>
          <button class="btn sm" data-add="grant scan 1">+Scan</button>
          <button class="btn sm" data-add="grant drop 1">+Drop</button>
          <button class="btn sm" data-add="grant airstrike 1">+Airstrike</button>
          <button class="btn sm" data-add="heal">+Heal</button>
          <button class="btn sm" data-add="fire_rate 250">+FireRate</button>
          <button class="btn sm" data-add="hunt Outpost">+Hunt</button>
          <button class="btn sm" data-add="hold Outpost">+Hold</button>
        </div>
        <div class="fp-val-msg hint mt-6"></div>`;
      helper.querySelectorAll('button').forEach(b => b.addEventListener('click', () => {
        const cur = (a.text || '').trim();
        a.text = cur.toLowerCase().startsWith('fp:') ? `${cur}; ${b.dataset.add}` : `fp: ${b.dataset.add}`;
        const inp = div.querySelector('input'); if (inp) inp.value = a.text;
        this.app.markDirty(); this._checkFp(div, a.text); this._renderTriggerList();
      }));
      div.appendChild(helper);
      this._checkFp(div, a.text || '');
    }
    return div;
  }

  async _checkFp(container, text) {
    const out = container.querySelector('.fp-val-msg');
    if (!out) return;
    const locs = (this.app.map?.locations || []).map(l => l.name);
    const res = await this.app.api('/api/directives/validate', { method: 'POST', body: JSON.stringify({ text, locations: locs }) });
    if (!res.is_fp) out.innerHTML = 'Plain comment (prefix with <code>fp:</code> for engine directives).';
    else if (res.valid) out.innerHTML = `<span class="val-ok">&#10003; Valid fp: directive (${res.directives.length} command${res.directives.length === 1 ? '' : 's'})</span>`;
    else out.innerHTML = `<span class="val-err">&#10007; ${res.errors.join(' | ')}</span>`;
  }

  _mkSelect(label, optionsHtml, onChange) {
    const w = document.createElement('label'); w.className = 'inline';
    w.innerHTML = `${label} <select>${optionsHtml}</select>`;
    w.querySelector('select').addEventListener('change', e => { onChange(parseInt(e.target.value, 10) || 0); this.app.markDirty(); this._renderTriggerList(); });
    return w;
  }
  _mkNum(label, val, onChange) {
    const w = document.createElement('label'); w.className = 'inline';
    w.innerHTML = `${label} <input type="number" class="input num" value="${val}" />`;
    w.querySelector('input').addEventListener('change', e => { onChange(parseInt(e.target.value, 10) || 0); this.app.markDirty(); this._renderTriggerList(); });
    return w;
  }
}
