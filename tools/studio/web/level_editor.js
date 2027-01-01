// Level & Terrain Editor Canvas for StarCraft FP Studio.
// Supports pan/zoom, megatile terrain painting (MTXM/TILE), walkability/heightmap overlay,
// unit/building placement & dragging, location boxes (FP Hero, FP Squad), and live FP Camera Pin preview.

const OWNER_COLORS = [
  '#ef4444', '#3b82f6', '#14b8a6', '#a855f7', '#f97316', '#92400e', '#e5e7eb', '#eab308',
  '#22c55e', '#f472b6', '#60a5fa', '#94a3b8'
];

export class LevelEditor {
  constructor(app) {
    this.app = app;
    this.canvas = document.getElementById('level-canvas');
    this.ctx = this.canvas.getContext('2d');
    this.hud = document.getElementById('canvas-hud');

    this.tool = 'select';
    this.cam = { x: 0, y: 0, zoom: 0.5 };
    this.panning = false;
    this.panStart = null;
    this.dragging = null; // { kind: 'unit'|'loc'|'new_loc'|'paint'|'fp_cam', ... }

    this.selected = null; // { kind: 'unit'|'loc', index }
    this.selectedTile = null; // tile obj from tileset
    this.selectedUnitType = 0;
    this.fpCam = null; // { x, y, heading }

    this.topdownImg = null;
    this.heightImg = null;
    this.tileset = null;
    this.atlasImg = null;
    this.tileByRaw = new Map();
    this.mtxm = null; // Uint16Array(W*H)
    this.paintedDirty = new Set(); // tile indices painted since last save
    this.undoStack = [];
    this.redoStack = [];
    this._previewTimer = null;

    this._bindUI();
    this._bindCanvas();
    this._resize();
    window.addEventListener('resize', () => this._resize());
  }

  _bindUI() {
    document.querySelectorAll('#level-tools .tool-btn').forEach(btn => {
      btn.addEventListener('click', () => this.setTool(btn.dataset.tool));
    });
    document.getElementById('btn-fit').addEventListener('click', () => this.fitView());
    document.getElementById('btn-undo').addEventListener('click', () => this.undo());
    document.getElementById('btn-redo').addEventListener('click', () => this.redo());
    ['lyr-topdown', 'lyr-painted', 'lyr-height', 'lyr-grid', 'lyr-units', 'lyr-locs'].forEach(id => {
      document.getElementById(id).addEventListener('change', () => this.draw());
    });
    document.getElementById('tile-cat').addEventListener('change', () => this._renderTilePicker());
    document.getElementById('unit-race-filter').addEventListener('change', () => this._renderUnitPicker());
    document.getElementById('unit-search').addEventListener('input', () => this._renderUnitPicker());
    document.querySelectorAll('.loc-preset').forEach(b => {
      b.addEventListener('click', () => { document.getElementById('loc-next-name').value = b.dataset.name; });
    });
    document.getElementById('btn-fp-refresh').addEventListener('click', () => this.renderFpPreview());
  }

  setTool(tool) {
    this.tool = tool;
    document.querySelectorAll('#level-tools .tool-btn').forEach(b => b.classList.toggle('active', b.dataset.tool === tool));
    document.getElementById('palette-terrain').classList.toggle('hidden', tool !== 'terrain');
    document.getElementById('palette-unit').classList.toggle('hidden', tool !== 'unit');
    document.getElementById('palette-location').classList.toggle('hidden', tool !== 'location');
    this.canvas.style.cursor = tool === 'select' ? 'default' : 'crosshair';
  }

  _resize() {
    const r = this.canvas.parentElement.getBoundingClientRect();
    this.canvas.width = Math.max(100, Math.floor(r.width));
    this.canvas.height = Math.max(100, Math.floor(r.height));
    this.draw();
  }

  async onMapLoaded(mapData) {
    this.selected = null;
    this.paintedDirty.clear();
    this.undoStack = [];
    this.redoStack = [];
    this._syncUndoButtons();

    // Decode MTXM base64 -> Uint16Array
    const bin = atob(mapData.mtxm_b64 || '');
    const u8 = new Uint8Array(bin.length);
    for (let i = 0; i < bin.length; ++i) u8[i] = bin.charCodeAt(i);
    this.mtxm = new Uint16Array(u8.buffer);

    // Load top-down & heightmap images
    this.topdownImg = await this._loadImage(mapData.topdown_url + '?t=' + Date.now());
    this.heightImg = await this._loadImage(mapData.heightmap_url + '?t=' + Date.now());

    // Load tileset megatile palette
    const ts = mapData.meta.tileset;
    this.tileset = await this.app.api(`/api/tilesets/${ts}`);
    this.atlasImg = await this._loadImage(this.tileset.atlas_url);
    this.tileByRaw.clear();
    for (const t of this.tileset.tiles) this.tileByRaw.set(t.raw, t);
    this.selectedTile = this.tileByRaw.get(this.tileset.default_ground) || this.tileset.tiles[0] || null;
    this._renderTilePicker();
    this._renderUnitPicker();

    // Default FP camera pin at hero or map center
    const h = mapData.validation?.hero;
    const mw = mapData.meta.width_tiles * 32, mh = mapData.meta.height_tiles * 32;
    this.fpCam = (h && h.x >= 0) ? { x: h.x, y: Math.min(mh - 32, h.y + 96), heading: 270 } : { x: mw / 2, y: mh / 2, heading: 270 };

    this.fitView();
    this._renderInspector();
    this.renderValidation(mapData.validation);
    this.renderFpPreview();
  }

  async refreshRenders(topdownUrl, heightmapUrl, validation) {
    if (topdownUrl) {
      this.paintedDirty.clear();
      this.topdownImg = await this._loadImage(topdownUrl + '?t=' + Date.now());
    }
    if (heightmapUrl) this.heightImg = await this._loadImage(heightmapUrl + '?t=' + Date.now());
    if (validation) this.renderValidation(validation);
    this.draw();
  }

  syncMtxmToSpec() {
    if (!this.mtxm || !this.app.map) return;
    const u8 = new Uint8Array(this.mtxm.buffer);
    let s = '';
    const CHUNK = 8192;
    for (let i = 0; i < u8.length; i += CHUNK) s += String.fromCharCode(...u8.subarray(i, i + CHUNK));
    this.app.map.mtxm_b64 = btoa(s);
  }

  _loadImage(url) {
    return new Promise((resolve) => {
      const img = new Image();
      img.onload = () => resolve(img);
      img.onerror = () => resolve(null);
      img.src = url;
    });
  }

  fitView() {
    if (!this.app.map) return;
    const mw = this.app.map.meta.width_tiles * 32;
    const mh = this.app.map.meta.height_tiles * 32;
    const z = Math.min((this.canvas.width - 40) / mw, (this.canvas.height - 40) / mh, 1.5);
    this.cam.zoom = Math.max(0.12, z);
    this.cam.x = mw / 2;
    this.cam.y = mh / 2;
    this.draw();
  }

  screenToWorld(sx, sy) {
    return {
      x: (sx - this.canvas.width / 2) / this.cam.zoom + this.cam.x,
      y: (sy - this.canvas.height / 2) / this.cam.zoom + this.cam.y,
    };
  }
  worldToScreen(wx, wy) {
    return {
      x: (wx - this.cam.x) * this.cam.zoom + this.canvas.width / 2,
      y: (wy - this.cam.y) * this.cam.zoom + this.canvas.height / 2,
    };
  }

  _pushUndo() {
    if (!this.app.map) return;
    this.undoStack.push({
      units: JSON.parse(JSON.stringify(this.app.map.units)),
      locations: JSON.parse(JSON.stringify(this.app.map.locations)),
      mtxm: this.mtxm ? new Uint16Array(this.mtxm) : null,
      painted: new Set(this.paintedDirty),
    });
    if (this.undoStack.length > 40) this.undoStack.shift();
    this.redoStack = [];
    this._syncUndoButtons();
    this.app.markDirty();
  }

  undo() {
    if (!this.undoStack.length || !this.app.map) return;
    this.redoStack.push({
      units: JSON.parse(JSON.stringify(this.app.map.units)),
      locations: JSON.parse(JSON.stringify(this.app.map.locations)),
      mtxm: this.mtxm ? new Uint16Array(this.mtxm) : null,
      painted: new Set(this.paintedDirty),
    });
    const st = this.undoStack.pop();
    this.app.map.units = st.units;
    this.app.map.locations = st.locations;
    if (st.mtxm) this.mtxm = st.mtxm;
    this.paintedDirty = st.painted;
    this.selected = null;
    this._syncUndoButtons();
    this._renderInspector();
    this.draw();
  }

  redo() {
    if (!this.redoStack.length || !this.app.map) return;
    this.undoStack.push({
      units: JSON.parse(JSON.stringify(this.app.map.units)),
      locations: JSON.parse(JSON.stringify(this.app.map.locations)),
      mtxm: this.mtxm ? new Uint16Array(this.mtxm) : null,
      painted: new Set(this.paintedDirty),
    });
    const st = this.redoStack.pop();
    this.app.map.units = st.units;
    this.app.map.locations = st.locations;
    if (st.mtxm) this.mtxm = st.mtxm;
    this.paintedDirty = st.painted;
    this.selected = null;
    this._syncUndoButtons();
    this._renderInspector();
    this.draw();
  }

  _syncUndoButtons() {
    document.getElementById('btn-undo').disabled = this.undoStack.length === 0;
    document.getElementById('btn-redo').disabled = this.redoStack.length === 0;
  }

  _bindCanvas() {
    const cv = this.canvas;
    cv.addEventListener('contextmenu', e => e.preventDefault());
    cv.addEventListener('wheel', e => {
      e.preventDefault();
      if (!this.app.map) return;
      const r = cv.getBoundingClientRect();
      const sx = e.clientX - r.left, sy = e.clientY - r.top;
      const before = this.screenToWorld(sx, sy);
      const f = e.deltaY < 0 ? 1.18 : 1 / 1.18;
      this.cam.zoom = Math.max(0.1, Math.min(4.0, this.cam.zoom * f));
      const after = this.screenToWorld(sx, sy);
      this.cam.x += before.x - after.x;
      this.cam.y += before.y - after.y;
      this.draw();
    }, { passive: false });

    cv.addEventListener('mousedown', async e => {
      if (!this.app.map) return;
      const r = cv.getBoundingClientRect();
      const sx = e.clientX - r.left, sy = e.clientY - r.top;
      const w = this.screenToWorld(sx, sy);
      if (e.button === 1 || e.button === 2 || e.shiftKey) {
        this.panning = true;
        this.panStart = { sx, sy, cx: this.cam.x, cy: this.cam.y };
        return;
      }
      if (this.tool === 'select') {
        const hit = this._hitTest(w.x, w.y);
        this.selected = hit;
        this._renderInspector();
        if (hit && hit.kind === 'unit') {
          this._pushUndo();
          const u = this.app.map.units[hit.index];
          this.dragging = { kind: 'unit', index: hit.index, dx: u.x - w.x, dy: u.y - w.y };
        } else if (hit && hit.kind === 'loc') {
          this._pushUndo();
          const l = this.app.map.locations[hit.index];
          this.dragging = { kind: 'loc', index: hit.index, sx: w.x, sy: w.y, orig: { ...l } };
        }
        this.draw();
      } else if (this.tool === 'terrain') {
        this._pushUndo();
        this.dragging = { kind: 'paint' };
        this._paintAt(w.x, w.y);
      } else if (this.tool === 'unit') {
        await this._placeUnit(w.x, w.y);
      } else if (this.tool === 'location') {
        this._pushUndo();
        const x = Math.round(w.x), y = Math.round(w.y);
        const name = document.getElementById('loc-next-name').value.trim() || `Zone ${this.app.map.locations.length + 1}`;
        const loc = { id: this.app.map.locations.length + 1, name, x0: x, y0: y, x1: x + 32, y1: y + 32, elevation: 0 };
        this.app.map.locations.push(loc);
        this.selected = { kind: 'loc', index: this.app.map.locations.length - 1 };
        this.dragging = { kind: 'new_loc', index: this.selected.index, ax: x, ay: y };
        this.draw();
      } else if (this.tool === 'camera') {
        this.fpCam = { x: Math.round(w.x), y: Math.round(w.y), heading: this.fpCam ? this.fpCam.heading : 270 };
        this.dragging = { kind: 'fp_cam' };
        this.draw();
      }
    });

    window.addEventListener('mousemove', e => {
      if (!this.app.map) return;
      const r = cv.getBoundingClientRect();
      const sx = e.clientX - r.left, sy = e.clientY - r.top;
      const w = this.screenToWorld(sx, sy);
      const tx = Math.floor(w.x / 32), ty = Math.floor(w.y / 32);
      if (sx >= 0 && sy >= 0 && sx <= cv.width && sy <= cv.height) {
        this.hud.textContent = `px (${Math.round(w.x)}, ${Math.round(w.y)}) | tile (${tx}, ${ty}) | zoom ${(this.cam.zoom * 100).toFixed(0)}% | tool: ${this.tool}`;
      }
      if (this.panning && this.panStart) {
        this.cam.x = this.panStart.cx - (sx - this.panStart.sx) / this.cam.zoom;
        this.cam.y = this.panStart.cy - (sy - this.panStart.sy) / this.cam.zoom;
        this.draw();
        return;
      }
      if (!this.dragging) return;
      if (this.dragging.kind === 'unit') {
        const u = this.app.map.units[this.dragging.index];
        u.x = Math.max(0, Math.min(this.app.map.meta.width_tiles * 32 - 1, Math.round(w.x + this.dragging.dx)));
        u.y = Math.max(0, Math.min(this.app.map.meta.height_tiles * 32 - 1, Math.round(w.y + this.dragging.dy)));
        this._renderInspector();
        this.draw();
      } else if (this.dragging.kind === 'loc') {
        const l = this.app.map.locations[this.dragging.index];
        const dx = Math.round(w.x - this.dragging.sx), dy = Math.round(w.y - this.dragging.sy);
        l.x0 = this.dragging.orig.x0 + dx; l.x1 = this.dragging.orig.x1 + dx;
        l.y0 = this.dragging.orig.y0 + dy; l.y1 = this.dragging.orig.y1 + dy;
        this._renderInspector();
        this.draw();
      } else if (this.dragging.kind === 'new_loc') {
        const l = this.app.map.locations[this.dragging.index];
        l.x0 = Math.min(this.dragging.ax, Math.round(w.x));
        l.x1 = Math.max(this.dragging.ax + 16, Math.round(w.x));
        l.y0 = Math.min(this.dragging.ay, Math.round(w.y));
        l.y1 = Math.max(this.dragging.ay + 16, Math.round(w.y));
        this._renderInspector();
        this.draw();
      } else if (this.dragging.kind === 'paint') {
        this._paintAt(w.x, w.y);
      } else if (this.dragging.kind === 'fp_cam' && this.fpCam) {
        const dx = w.x - this.fpCam.x, dy = w.y - this.fpCam.y;
        if (Math.hypot(dx, dy) > 8) this.fpCam.heading = Math.atan2(dy, dx) * 180 / Math.PI;
        this.draw();
      }
    });

    window.addEventListener('mouseup', () => {
      this.panning = false;
      if (this.dragging) {
        const kind = this.dragging.kind;
        this.dragging = null;
        if (kind === 'fp_cam' || kind === 'paint' || kind === 'unit') this._scheduleFpPreview();
      }
    });

    window.addEventListener('keydown', e => {
      if (e.target.tagName === 'INPUT' || e.target.tagName === 'TEXTAREA' || e.target.tagName === 'SELECT') return;
      if (e.key === 'Delete' && this.selected && this.app.map) {
        this._pushUndo();
        if (this.selected.kind === 'unit') this.app.map.units.splice(this.selected.index, 1);
        else if (this.selected.kind === 'loc') {
          this.app.map.locations.splice(this.selected.index, 1);
          this.app.map.locations.forEach((l, i) => { l.id = i + 1; });
        }
        this.selected = null;
        this._renderInspector();
        this.draw();
        this._scheduleFpPreview();
      }
    });
  }

  _paintAt(wx, wy) {
    if (!this.selectedTile || !this.mtxm || !this.app.map) return;
    const tw = this.app.map.meta.width_tiles, th = this.app.map.meta.height_tiles;
    const cx = Math.floor(wx / 32), cy = Math.floor(wy / 32);
    const sz = parseInt(document.getElementById('brush-size').value, 10) || 1;
    const half = Math.floor(sz / 2);
    for (let dy = -half; dy < sz - half; ++dy) {
      for (let dx = -half; dx < sz - half; ++dx) {
        const tx = cx + dx, ty = cy + dy;
        if (tx < 0 || ty < 0 || tx >= tw || ty >= th) continue;
        const idx = ty * tw + tx;
        this.mtxm[idx] = this.selectedTile.raw;
        this.paintedDirty.add(idx);
      }
    }
    this.draw();
  }

  async _placeUnit(wx, wy) {
    let x = Math.round(wx), y = Math.round(wy);
    const type = this.selectedUnitType;
    const owner = parseInt(document.getElementById('unit-owner').value, 10) || 0;
    if (document.getElementById('unit-snap-probe').checked && this.app.map.base_path) {
      try {
        const pr = await this.app.api('/api/maps/probe-place', {
          method: 'POST', body: JSON.stringify({ path: this.app.map.base_path, type, x, y })
        });
        if (pr.ok) { x = pr.x; y = pr.y; }
      } catch (_) {}
    }
    this._pushUndo();
    this.app.map.units.push({ type, x, y, owner, hp: 100, shields: 100, energy: 100, resources: type >= 176 && type <= 188 ? 1500 : 0, flags: 0 });
    this.selected = { kind: 'unit', index: this.app.map.units.length - 1 };
    this._renderInspector();
    this.draw();
    this._scheduleFpPreview();
  }

  _hitTest(wx, wy) {
    if (!this.app.map) return null;
    // Units first (nearest within 18px)
    let best = null, bd = 22 / Math.max(0.4, this.cam.zoom);
    this.app.map.units.forEach((u, i) => {
      const d = Math.hypot(u.x - wx, u.y - wy);
      if (d < bd) { bd = d; best = { kind: 'unit', index: i }; }
    });
    if (best) return best;
    // Locations
    for (let i = this.app.map.locations.length - 1; i >= 0; --i) {
      const l = this.app.map.locations[i];
      if (wx >= l.x0 && wx <= l.x1 && wy >= l.y0 && wy <= l.y1) return { kind: 'loc', index: i };
    }
    return null;
  }

  _renderTilePicker() {
    const el = document.getElementById('tile-picker');
    if (!this.tileset) { el.innerHTML = ''; return; }
    const cat = document.getElementById('tile-cat').value;
    const filtered = this.tileset.tiles.filter(t => cat === 'all' || t.cat === cat).slice(0, 240);
    el.innerHTML = '';
    for (const t of filtered) {
      const div = document.createElement('div');
      div.className = 'tile-swatch' + (this.selectedTile && this.selectedTile.raw === t.raw ? ' active' : '');
      const col = t.idx % this.tileset.cols, row = Math.floor(t.idx / this.tileset.cols);
      div.style.backgroundImage = `url(${this.tileset.atlas_url})`;
      div.style.backgroundPosition = `-${col * 32}px -${row * 32}px`;
      div.title = `${t.cat} | grp ${t.group}:${t.sub} | walk ${t.walk}/16 | lvl ${t.level}`;
      div.addEventListener('click', () => {
        this.selectedTile = t;
        el.querySelectorAll('.tile-swatch').forEach(s => s.classList.remove('active'));
        div.classList.add('active');
      });
      el.appendChild(div);
    }
  }

  _renderUnitPicker() {
    const el = document.getElementById('unit-picker');
    const cfg = this.app.config;
    if (!cfg) return;
    const rf = document.getElementById('unit-race-filter').value;
    const q = (document.getElementById('unit-search').value || '').toLowerCase();
    const list = cfg.units.filter(u => {
      if (u.name.startsWith('Unused')) return false;
      if (rf !== 'all' && String(u.race) !== rf) return false;
      if (q && !u.name.toLowerCase().includes(q) && !String(u.id).includes(q)) return false;
      return true;
    });
    el.innerHTML = '';
    for (const u of list.slice(0, 140)) {
      const row = document.createElement('div');
      row.className = 'list-item' + (this.selectedUnitType === u.id ? ' active' : '');
      row.innerHTML = `<span>${u.id}: ${u.name}</span><span class="pill ${u.is_building ? 'bld3d' : 'orig'}">${u.is_building ? 'Bld' : (u.is_flyer ? 'Air' : 'Gnd')}</span>`;
      row.addEventListener('click', () => {
        this.selectedUnitType = u.id;
        el.querySelectorAll('.list-item').forEach(x => x.classList.remove('active'));
        row.classList.add('active');
      });
      el.appendChild(row);
    }
  }

  _renderInspector() {
    const el = document.getElementById('level-inspector');
    if (!this.selected || !this.app.map) {
      el.innerHTML = '<p class="hint">Select a unit or location on the map to inspect or edit it.</p>';
      return;
    }
    if (this.selected.kind === 'unit') {
      const u = this.app.map.units[this.selected.index];
      const info = this.app.unitById(u.type);
      el.innerHTML = `
        <div class="field">Unit Type<strong>${u.type} — ${info?.name || 'Unit'}</strong></div>
        <div class="row">
          <label class="field">X<input id="ins-ux" type="number" class="input" value="${u.x}" /></label>
          <label class="field">Y<input id="ins-uy" type="number" class="input" value="${u.y}" /></label>
        </div>
        <div class="row">
          <label class="field">Owner (0-11)<input id="ins-uo" type="number" min="0" max="11" class="input" value="${u.owner}" /></label>
          <label class="field">HP %<input id="ins-uhp" type="number" min="1" max="100" class="input" value="${u.hp}" /></label>
        </div>
        <div class="row">
          <label class="field">Resources<input id="ins-ures" type="number" min="0" max="50000" class="input" value="${u.resources || 0}" /></label>
        </div>
        <div class="row mt-6">
          <button id="ins-del" class="btn danger sm">Delete Unit</button>
          <button id="ins-focus-fp" class="btn sm">Point FP Cam Here</button>
        </div>`;
      const bind = (id, key) => document.getElementById(id).addEventListener('change', e => {
        u[key] = parseInt(e.target.value, 10) || 0; this.app.markDirty(); this.draw();
      });
      bind('ins-ux', 'x'); bind('ins-uy', 'y'); bind('ins-uo', 'owner'); bind('ins-uhp', 'hp'); bind('ins-ures', 'resources');
      document.getElementById('ins-del').addEventListener('click', () => {
        this._pushUndo(); this.app.map.units.splice(this.selected.index, 1); this.selected = null; this._renderInspector(); this.draw();
      });
      document.getElementById('ins-focus-fp').addEventListener('click', () => {
        this.fpCam = { x: u.x, y: Math.min(this.app.map.meta.height_tiles * 32 - 32, u.y + 84), heading: 270 };
        this.draw(); this.renderFpPreview();
      });
    } else if (this.selected.kind === 'loc') {
      const l = this.app.map.locations[this.selected.index];
      el.innerHTML = `
        <label class="field">Location #${l.id} Name<input id="ins-ln" class="input" value="${l.name}" /></label>
        <div class="row">
          <label class="field">X0<input id="ins-lx0" type="number" class="input" value="${l.x0}" /></label>
          <label class="field">Y0<input id="ins-ly0" type="number" class="input" value="${l.y0}" /></label>
        </div>
        <div class="row">
          <label class="field">X1<input id="ins-lx1" type="number" class="input" value="${l.x1}" /></label>
          <label class="field">Y1<input id="ins-ly1" type="number" class="input" value="${l.y1}" /></label>
        </div>
        <button id="ins-del" class="btn danger sm mt-6">Delete Location</button>`;
      document.getElementById('ins-ln').addEventListener('input', e => { l.name = e.target.value; this.app.markDirty(); this.draw(); });
      ['x0', 'y0', 'x1', 'y1'].forEach(k => document.getElementById('ins-l' + k).addEventListener('change', e => {
        l[k] = parseInt(e.target.value, 10) || 0; this.app.markDirty(); this.draw();
      }));
      document.getElementById('ins-del').addEventListener('click', () => {
        this._pushUndo(); this.app.map.locations.splice(this.selected.index, 1);
        this.app.map.locations.forEach((x, i) => { x.id = i + 1; });
        this.selected = null; this._renderInspector(); this.draw();
      });
    }
  }

  renderValidation(val) {
    const el = document.getElementById('validation-box');
    if (!val) { el.textContent = 'Not validated yet.'; return; }
    const lines = [];
    if (val.ok) lines.push(`<div class="val-ok">&#10003; OpenBW mission load OK</div>`);
    else lines.push(`<div class="val-err">&#10007; OpenBW error: ${val.error}</div>`);
    if (val.hero && val.hero.type >= 0) {
      const u = this.app.unitById(val.hero.type);
      lines.push(`<div class="val-ok">Hero: ${u?.name || val.hero.type} at (${val.hero.x}, ${val.hero.y})</div>`);
    }
    for (const w of val.warnings || []) lines.push(`<div class="val-warn">&#9888; ${w}</div>`);
    for (const u of (val.unsupported || []).slice(0, 6)) lines.push(`<div class="val-warn">Skipped trigger: ${u}</div>`);
    el.innerHTML = lines.join('');
  }

  _scheduleFpPreview() {
    clearTimeout(this._previewTimer);
    this._previewTimer = setTimeout(() => this.renderFpPreview(), 250);
  }

  async renderFpPreview() {
    if (!this.app.map || !this.fpCam) return;
    this.syncMtxmToSpec();
    const img = document.getElementById('fp-preview-img');
    const ph = document.getElementById('fp-preview-placeholder');
    try {
      const res = await fetch('/api/maps/fp-preview', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({
          base_path: this.app.map.base_path,
          spec: this.app.map,
          x: this.fpCam.x,
          y: this.fpCam.y,
          heading: this.fpCam.heading,
          eye: parseFloat(document.getElementById('fp-eye').value) || 16,
          model_units: document.getElementById('fp-3d-units').checked,
          w: 440, h: 260,
        }),
      });
      if (!res.ok) return;
      const blob = await res.blob();
      if (img._objUrl) URL.revokeObjectURL(img._objUrl);
      img._objUrl = URL.createObjectURL(blob);
      img.src = img._objUrl;
      img.classList.add('loaded');
      ph.classList.add('hidden');
    } catch (_) {}
  }

  draw() {
    const ctx = this.ctx;
    ctx.clearRect(0, 0, this.canvas.width, this.canvas.height);
    if (!this.app.map) return;

    const tw = this.app.map.meta.width_tiles, th = this.app.map.meta.height_tiles;
    const mw = tw * 32, mh = th * 32;

    ctx.save();
    ctx.translate(this.canvas.width / 2, this.canvas.height / 2);
    ctx.scale(this.cam.zoom, this.cam.zoom);
    ctx.translate(-this.cam.x, -this.cam.y);

    // Map background border
    ctx.fillStyle = '#0e1420';
    ctx.fillRect(0, 0, mw, mh);

    // 1. HD Top-down image
    if (document.getElementById('lyr-topdown').checked && this.topdownImg) {
      ctx.drawImage(this.topdownImg, 0, 0, mw, mh);
    }

    // 2. Live painted tiles (MTXM modifications since last save)
    if (document.getElementById('lyr-painted').checked && this.atlasImg && this.tileset && this.paintedDirty.size > 0) {
      for (const idx of this.paintedDirty) {
        const raw = this.mtxm[idx];
        const ti = this.tileByRaw.get(raw);
        if (!ti) continue;
        const tx = idx % tw, ty = Math.floor(idx / tw);
        const sc = (ti.idx % this.tileset.cols) * 32, sr = Math.floor(ti.idx / this.tileset.cols) * 32;
        ctx.drawImage(this.atlasImg, sc, sr, 32, 32, tx * 32, ty * 32, 32, 32);
      }
    }

    // 3. Heightmap / walkability overlay
    if (document.getElementById('lyr-height').checked && this.heightImg) {
      ctx.globalAlpha = 0.55;
      ctx.imageSmoothingEnabled = false;
      ctx.drawImage(this.heightImg, 0, 0, mw, mh);
      ctx.globalAlpha = 1.0;
    }

    // 4. Tile grid
    if (document.getElementById('lyr-grid').checked && this.cam.zoom >= 0.35) {
      ctx.strokeStyle = 'rgba(180,210,255,0.16)';
      ctx.lineWidth = 1 / this.cam.zoom;
      ctx.beginPath();
      for (let x = 0; x <= mw; x += 32) { ctx.moveTo(x, 0); ctx.lineTo(x, mh); }
      for (let y = 0; y <= mh; y += 32) { ctx.moveTo(0, y); ctx.lineTo(mw, y); }
      ctx.stroke();
    }

    // 5. Locations (MRGN)
    if (document.getElementById('lyr-locs').checked) {
      this.app.map.locations.forEach((l, i) => {
        const isSel = this.selected?.kind === 'loc' && this.selected.index === i;
        const isHero = l.name === 'FP Hero', isSq = l.name === 'FP Squad';
        const col = isHero ? '#facc15' : (isSq ? '#22d3ee' : '#60a5fa');
        ctx.fillStyle = isHero ? 'rgba(250,204,21,0.16)' : (isSq ? 'rgba(34,211,238,0.14)' : 'rgba(96,165,250,0.12)');
        ctx.strokeStyle = isSel ? '#ffffff' : col;
        ctx.lineWidth = (isSel ? 2.5 : 1.5) / this.cam.zoom;
        ctx.fillRect(l.x0, l.y0, l.x1 - l.x0, l.y1 - l.y0);
        ctx.strokeRect(l.x0, l.y0, l.x1 - l.x0, l.y1 - l.y0);
        ctx.fillStyle = col;
        ctx.font = `bold ${Math.max(10, 12 / this.cam.zoom)}px system-ui`;
        ctx.fillText(`#${l.id} ${l.name}`, l.x0 + 4 / this.cam.zoom, l.y0 + 13 / this.cam.zoom);
      });
    }

    // 6. Units & Buildings
    if (document.getElementById('lyr-units').checked) {
      this.app.map.units.forEach((u, i) => {
        const info = this.app.unitById(u.type);
        const isSel = this.selected?.kind === 'unit' && this.selected.index === i;
        const col = OWNER_COLORS[u.owner % OWNER_COLORS.length];
        if (info?.is_building) {
          const bw = (info.placement_w || 2) * 32, bh = (info.placement_h || 2) * 32;
          ctx.fillStyle = col + '55';
          ctx.strokeStyle = isSel ? '#fff' : col;
          ctx.lineWidth = (isSel ? 2.5 : 1.5) / this.cam.zoom;
          ctx.fillRect(u.x - bw / 2, u.y - bh / 2, bw, bh);
          ctx.strokeRect(u.x - bw / 2, u.y - bh / 2, bw, bh);
        } else {
          const r = u.type === 214 ? 14 : (info?.is_hero ? 11 : 8);
          ctx.beginPath();
          ctx.arc(u.x, u.y, r, 0, Math.PI * 2);
          ctx.fillStyle = col;
          ctx.fill();
          ctx.strokeStyle = isSel ? '#fff' : '#000';
          ctx.lineWidth = (isSel ? 2.5 : 1.2) / this.cam.zoom;
          ctx.stroke();
        }
        if (this.cam.zoom >= 0.45 || isSel) {
          ctx.fillStyle = '#fff';
          ctx.font = `${Math.max(9, 10 / this.cam.zoom)}px system-ui`;
          ctx.fillText(info?.name || `U${u.type}`, u.x + 10 / this.cam.zoom, u.y + 3 / this.cam.zoom);
        }
      });
    }

    // 7. FP Camera Pin + view cone
    if (this.fpCam) {
      const { x, y, heading } = this.fpCam;
      const rad = heading * Math.PI / 180;
      const fov = 33 * Math.PI / 180, len = 140;
      ctx.beginPath();
      ctx.moveTo(x, y);
      ctx.lineTo(x + Math.cos(rad - fov) * len, y + Math.sin(rad - fov) * len);
      ctx.lineTo(x + Math.cos(rad + fov) * len, y + Math.sin(rad + fov) * len);
      ctx.closePath();
      ctx.fillStyle = 'rgba(16, 185, 129, 0.22)';
      ctx.fill();
      ctx.strokeStyle = '#10b981';
      ctx.lineWidth = 1.5 / this.cam.zoom;
      ctx.stroke();
      ctx.beginPath();
      ctx.arc(x, y, 7 / Math.max(0.5, this.cam.zoom), 0, Math.PI * 2);
      ctx.fillStyle = '#10b981';
      ctx.fill();
      ctx.strokeStyle = '#fff';
      ctx.stroke();
    }

    ctx.strokeStyle = '#475569';
    ctx.lineWidth = 2 / this.cam.zoom;
    ctx.strokeRect(0, 0, mw, mh);
    ctx.restore();
  }
}
