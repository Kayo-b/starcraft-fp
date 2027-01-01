// StarCraft FP Studio — main application coordinator.
import { LevelEditor } from '/static/level_editor.js';
import { MissionEditor } from '/static/mission_editor.js';
import { AssetWorkshop } from '/static/asset_workshop.js';

class Studio {
  constructor() {
    this.config = null;
    this.unitMap = new Map();
    this.map = null;
    this.dirty = false;
    this.activeJobId = null;
    this.ws = null;

    this.level = new LevelEditor(this);
    this.mission = new MissionEditor(this);
    this.assets = new AssetWorkshop(this);

    this._bindGlobal();
    this._init();
  }

  async api(url, opts = {}) {
    const res = await fetch(url, {
      headers: { 'Content-Type': 'application/json', ...(opts.headers || {}) },
      ...opts,
    });
    const data = await res.json();
    if (!res.ok) throw new Error(data.error || `HTTP ${res.status}`);
    return data;
  }

  unitById(id) { return this.unitMap.get(id); }

  toast(msg) {
    const el = document.getElementById('toast');
    el.textContent = msg;
    el.classList.remove('hidden');
    clearTimeout(this._toastTimer);
    this._toastTimer = setTimeout(() => el.classList.add('hidden'), 3200);
  }

  log(line) {
    const el = document.getElementById('console-log');
    el.textContent += line + '\n';
    el.scrollTop = el.scrollHeight;
  }

  markDirty() {
    this.dirty = true;
    this._updateMapBadge();
  }

  _updateMapBadge() {
    const el = document.getElementById('map-badge');
    if (!this.map) {
      el.textContent = 'No map loaded'; el.className = 'badge muted';
      return;
    }
    const base = (this.map.path || this.map.meta.name).split('/').pop();
    el.textContent = `${base} (${this.map.meta.width_tiles}x${this.map.meta.height_tiles} ${this.map.meta.tileset_name})${this.dirty ? ' *' : ''}`;
    el.className = 'badge ' + (this.dirty ? 'warn' : 'ok');
  }

  _bindGlobal() {
    // Workspace tabs
    document.querySelectorAll('.topbar .tab').forEach(btn => {
      btn.addEventListener('click', () => {
        document.querySelectorAll('.topbar .tab').forEach(b => b.classList.toggle('active', b === btn));
        document.querySelectorAll('.pane').forEach(p => p.classList.toggle('active', p.id === 'pane-' + btn.dataset.tab));
        if (btn.dataset.tab === 'level') this.level._resize();
        if (btn.dataset.tab === 'mission') this.mission.render();
        if (btn.dataset.tab === 'diag') this._refreshJobs();
      });
    });

    // Modals
    document.querySelectorAll('[data-close]').forEach(b => {
      b.addEventListener('click', () => document.getElementById(b.dataset.close).classList.add('hidden'));
    });
    document.getElementById('btn-new-map').addEventListener('click', () => {
      document.getElementById('modal-new').classList.remove('hidden');
    });
    document.getElementById('btn-confirm-new').addEventListener('click', () => this._createNewMap());
    document.getElementById('btn-open-map').addEventListener('click', () => this._openMapModal());
    document.getElementById('open-filter').addEventListener('input', () => this._renderMapLists());
    document.getElementById('btn-save-map').addEventListener('click', () => this.saveMap());
    document.getElementById('btn-playtest').addEventListener('click', () => this.playtestActive('mission'));

    // Diagnostics launchers
    document.getElementById('btn-launch-mission').addEventListener('click', () => this.playtestActive('mission'));
    document.getElementById('btn-launch-sandbox').addEventListener('click', () => this.playtestActive('sandbox'));
    document.getElementById('btn-launch-skirmish').addEventListener('click', () => this.playtestActive('skirmish'));
    document.getElementById('btn-launch-gallery-core').addEventListener('click', () => this.launchPlaytest({ mode: 'gallery_core' }));
    document.getElementById('btn-launch-gallery').addEventListener('click', () => this.launchPlaytest({ mode: 'gallery' }));

    document.getElementById('btn-clear-log').addEventListener('click', () => { document.getElementById('console-log').textContent = ''; });
    document.getElementById('btn-cancel-job').addEventListener('click', async () => {
      if (this.activeJobId) await this.api(`/api/jobs/${this.activeJobId}/cancel`, { method: 'POST' });
    });

    // Global keyboard shortcuts
    window.addEventListener('keydown', e => {
      if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 's') { e.preventDefault(); if (this.map) this.saveMap(); }
      else if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'z') { e.preventDefault(); this.level.undo(); }
      else if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'y') { e.preventDefault(); this.level.redo(); }
      else if (e.key === 'F5') { e.preventDefault(); if (this.map) this.playtestActive('mission'); }
    });
  }

  async _init() {
    try {
      this.config = await this.api('/api/config');
      for (const u of this.config.units) this.unitMap.set(u.id, u);
      document.getElementById('new-tileset').innerHTML = this.config.tilesets.map(t => `<option value="${t.id}" ${t.id === 4 ? 'selected' : ''}>${t.id}: ${t.name}</option>`).join('');
      document.getElementById('diag-paths').textContent = JSON.stringify(this.config.paths, null, 2);
      this.mission.onConfigLoaded(this.config);
      await this.assets.loadRoster();
      this.log('StarCraft FP Studio initialized. Open a map, create a new blank map, or explore Assets & Sprites.');
    } catch (e) {
      this.log('Init error: ' + e.message);
    }
  }

  async _openMapModal() {
    this._mapsCache = await this.api('/api/maps');
    document.getElementById('open-filter').value = '';
    this._renderMapLists();
    document.getElementById('modal-open').classList.remove('hidden');
  }

  _renderMapLists() {
    const q = (document.getElementById('open-filter').value || '').toLowerCase();
    const fill = (elId, items) => {
      const el = document.getElementById(elId);
      el.innerHTML = '';
      for (const m of items.filter(x => !q || x.name.toLowerCase().includes(q))) {
        const row = document.createElement('div');
        row.className = 'list-item';
        row.textContent = m.name;
        row.addEventListener('click', () => {
          document.getElementById('modal-open').classList.add('hidden');
          this.openMap(m.path);
        });
        el.appendChild(row);
      }
      if (!el.children.length) el.innerHTML = '<div class="hint" style="padding:8px">No matching maps.</div>';
    };
    fill('open-custom', this._mapsCache?.custom || []);
    fill('open-stock', this._mapsCache?.stock || []);
  }

  async openMap(path) {
    try {
      this.log(`Opening ${path}...`);
      const data = await this.api('/api/maps/open', { method: 'POST', body: JSON.stringify({ path }) });
      await this._setActiveMap(data);
      this.toast(`Loaded ${data.meta.name}`);
    } catch (e) {
      this.log('Open error: ' + e.message);
      this.toast('Failed to open map: ' + e.message);
    }
  }

  async _createNewMap() {
    const name = document.getElementById('new-name').value.trim() || 'New FP Scenario';
    const tileset = parseInt(document.getElementById('new-tileset').value, 10);
    const size = document.getElementById('new-size').value;
    const template = document.getElementById('new-template').value;
    document.getElementById('modal-new').classList.add('hidden');
    try {
      this.log(`Creating new ${size} tileset ${tileset} map "${name}" (${template})...`);
      const data = await this.api('/api/maps/new', { method: 'POST', body: JSON.stringify({ name, tileset, size, template }) });
      await this._setActiveMap(data);
      this.toast(`Created ${data.path.split('/').pop()}`);
    } catch (e) {
      this.log('Create error: ' + e.message);
      this.toast('Failed to create map: ' + e.message);
    }
  }

  async _setActiveMap(data) {
    this.map = data;
    this.dirty = false;
    this._updateMapBadge();
    ['btn-save-map', 'btn-playtest', 'btn-launch-mission', 'btn-launch-sandbox', 'btn-launch-skirmish'].forEach(id => {
      document.getElementById(id).disabled = false;
    });
    await this.level.onMapLoaded(data);
    this.mission.onMapLoaded();
  }

  async saveMap() {
    if (!this.map) return;
    this.level.syncMtxmToSpec();
    try {
      const res = await this.api('/api/maps/save', {
        method: 'POST',
        body: JSON.stringify({ base_path: this.map.base_path, out_path: this.map.path, spec: this.map }),
      });
      this.map.path = res.path;
      this.map.base_path = res.base_path;
      this.map.validation = res.validation;
      this.dirty = false;
      this._updateMapBadge();
      await this.level.refreshRenders(res.topdown_url, res.heightmap_url, res.validation);
      this.log(`Saved ${res.path} (OpenBW valid: ${res.validation?.ok})`);
      if (res.validation && !res.validation.ok) {
        this.toast(`Saved with OpenBW warning: ${res.validation.error}`);
      } else {
        this.toast(`Saved ${res.path.split('/').pop()}`);
      }
      return true;
    } catch (e) {
      this.log('Save error: ' + e.message);
      this.toast('Save failed: ' + e.message);
      return false;
    }
  }

  async playtestActive(mode) {
    if (!this.map) return;
    if (this.dirty) {
      const ok = await this.saveMap();
      if (!ok) return;
    }
    await this.launchPlaytest({ mode, path: this.map.path });
  }

  async launchPlaytest(opts) {
    try {
      const res = await this.api('/api/playtest', { method: 'POST', body: JSON.stringify(opts) });
      this.log(`Launched: ${res.cmd}`);
      this.attachJob(res.job_id);
    } catch (e) {
      this.toast('Launch failed: ' + e.message);
    }
  }

  attachJob(jobId, onStatus = null) {
    if (this.ws) { try { this.ws.close(); } catch (_) {} }
    this.activeJobId = jobId;
    const proto = location.protocol === 'https:' ? 'wss' : 'ws';
    const ws = new WebSocket(`${proto}://${location.host}/ws/jobs/${jobId}`);
    this.ws = ws;
    document.getElementById('job-status').textContent = `Running job ${jobId}...`;
    document.getElementById('btn-cancel-job').classList.remove('hidden');
    ws.onmessage = ev => {
      const m = JSON.parse(ev.data);
      if (m.type === 'log') this.log(m.line);
      else if (m.type === 'status') {
        document.getElementById('job-status').textContent = `Job ${jobId}: ${m.status}`;
        if (m.status !== 'running') document.getElementById('btn-cancel-job').classList.add('hidden');
        if (onStatus) onStatus(m.status);
        this._refreshJobs();
      }
    };
  }

  async _refreshJobs() {
    try {
      const res = await this.api('/api/jobs');
      const el = document.getElementById('diag-jobs');
      el.innerHTML = '';
      for (const j of (res.jobs || []).slice().reverse()) {
        const row = document.createElement('div');
        row.className = 'list-item';
        row.innerHTML = `<span>${j.title}</span><span class="pill ${j.status === 'done' ? 'bw' : 'mod'}">${j.status}</span>`;
        row.addEventListener('click', () => this.attachJob(j.id));
        el.appendChild(row);
      }
    } catch (_) {}
  }
}

new Studio();
