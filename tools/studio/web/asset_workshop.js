// Sprite & Asset Workshop for StarCraft FP Studio:
// 3-race roster, 17-dir turntable, streaming eyelevel_anim/anim_tidy pipeline, version rollback,
// in-game 4-angle fp_view renders, and lossless anim_frames.py pixel/teamcolor editor.

const STATUS_BADGE = {
  bw_eyelevel: ['BW Eye-Level', 'bw'],
  mod_adapted: ['Mod Adapted', 'mod'],
  mod_expansion: ['SC2 Mod Exp', 'exp'],
  orig_only: ['Top-Down Only', 'orig'],
};

export class AssetWorkshop {
  constructor(app) {
    this.app = app;
    this.roster = [];
    this.selected = null; // unit object from roster
    this.info = null;
    this.dir = 16;
    this.group = 0;
    this.spinning = false;
    this._spinTimer = null;
    this.lastJobId = null;

    // Lossless Pixel editor state
    this.pxCanvas = document.getElementById('pixel-canvas');
    this.pxCtx = this.pxCanvas.getContext('2d');
    this.pxImg = null;
    this.pxOrigImg = null;
    this.pxBuf = null; // offscreen canvas holding real 1:1 sprite pixels
    this.pxDrawing = false;
    this.pxExported = false;

    this._bindUI();
  }

  _bindUI() {
    ['asset-race', 'asset-kind', 'asset-status'].forEach(id => {
      document.getElementById(id).addEventListener('change', () => this._renderRoster());
    });
    document.getElementById('asset-search').addEventListener('input', () => this._renderRoster());

    document.querySelectorAll('.asset-tabs .subtab').forEach(btn => {
      btn.addEventListener('click', () => {
        document.querySelectorAll('.asset-tabs .subtab').forEach(b => b.classList.toggle('active', b === btn));
        document.querySelectorAll('.subpane').forEach(p => p.classList.toggle('active', p.id === 'sub-' + btn.dataset.subtab));
        if (btn.dataset.subtab === 'pixel' && this.selected && this.pxExported) this._loadPixelFrame();
      });
    });

    const dirEl = document.getElementById('tt-dir');
    dirEl.addEventListener('input', () => {
      this.dir = parseInt(dirEl.value, 10);
      document.getElementById('tt-dir-val').textContent = 'd' + this.dir;
      this._refreshFrames();
      if (this.pxExported) this._loadPixelFrame();
    });
    document.getElementById('tt-group').addEventListener('change', e => {
      this.group = parseInt(e.target.value, 10) || 0;
      this._refreshFrames();
      if (this.pxExported) this._loadPixelFrame();
    });
    ['tt-layer', 'tt-team'].forEach(id => document.getElementById(id).addEventListener('change', () => this._refreshFrames()));

    // Drag horizontally on turntable canvases to spin directions smoothly
    let dragX = null, dragDir = 16;
    document.querySelectorAll('.stage-canvas').forEach(sc => {
      sc.addEventListener('mousedown', e => { dragX = e.clientX; dragDir = this.dir; });
    });
    window.addEventListener('mousemove', e => {
      if (dragX === null) return;
      const nd = Math.max(0, Math.min(16, Math.round(dragDir + (e.clientX - dragX) / 14)));
      if (nd !== this.dir) {
        this.dir = nd; dirEl.value = String(nd);
        document.getElementById('tt-dir-val').textContent = 'd' + nd;
        this._refreshFrames();
      }
    });
    window.addEventListener('mouseup', () => { dragX = null; });

    document.getElementById('btn-tt-spin').addEventListener('click', () => {
      this.spinning = !this.spinning;
      document.getElementById('btn-tt-spin').textContent = this.spinning ? '■ Stop' : '▶ Spin';
      clearInterval(this._spinTimer);
      if (this.spinning) {
        this._spinTimer = setInterval(() => {
          this.dir = (this.dir + 1) % 17;
          dirEl.value = String(this.dir);
          document.getElementById('tt-dir-val').textContent = 'd' + this.dir;
          this._refreshFrames();
        }, 180);
      }
    });

    document.getElementById('btn-asset-check').addEventListener('click', () => this._runReliefCheck());
    document.getElementById('btn-asset-ingame').addEventListener('click', () => {
      document.querySelector('.asset-tabs .subtab[data-subtab="ingame"]').click();
      this._renderInGame();
    });
    document.getElementById('btn-ig-render').addEventListener('click', () => this._renderInGame());
    document.getElementById('btn-asset-inspect').addEventListener('click', () => {
      if (!this.selected) return;
      this.app.launchPlaytest({ mode: 'inspect', unit_id: this.selected.id });
    });

    document.getElementById('btn-run-convert').addEventListener('click', () => this._startPipeline('eyelevel_anim'));
    document.getElementById('btn-run-tidy').addEventListener('click', () => this._startPipeline('anim_tidy'));
    document.getElementById('btn-install-staged').addEventListener('click', () => this._installStaged());
    document.getElementById('btn-snapshot').addEventListener('click', () => this._snapshot());

    // Pixel editor bindings
    document.getElementById('btn-px-export').addEventListener('click', () => this._exportFrames());
    document.getElementById('px-kind').addEventListener('change', () => this._loadPixelFrame());
    document.getElementById('px-zoom').addEventListener('input', () => this._drawPixelCanvas());
    document.getElementById('px-onion').addEventListener('change', () => this._drawPixelCanvas());
    document.getElementById('btn-px-save').addEventListener('click', () => this._savePixelFrame());
    document.getElementById('btn-px-import').addEventListener('click', () => this._importFrames());
    this._bindPixelCanvas();
  }

  async loadRoster() {
    const res = await this.app.api('/api/assets/roster');
    this.roster = res.units || [];
    this._renderRoster();
  }

  _renderRoster() {
    const rf = document.getElementById('asset-race').value;
    const kf = document.getElementById('asset-kind').value;
    const sf = document.getElementById('asset-status').value;
    const q = (document.getElementById('asset-search').value || '').toLowerCase();
    const el = document.getElementById('asset-roster');
    el.innerHTML = '';

    const list = this.roster.filter(u => {
      if (!u.sprite || u.name.startsWith('Unused')) return false;
      if (rf !== 'all' && String(u.race) !== rf) return false;
      if (kf === 'ground' && (u.is_building || u.is_flyer)) return false;
      if (kf === 'flyer' && !u.is_flyer) return false;
      if (kf === 'building' && !u.is_building) return false;
      if (sf !== 'all' && u.eye_status !== sf) return false;
      if (q && !u.name.toLowerCase().includes(q) && !u.sprite.includes(q)) return false;
      return true;
    });

    for (const u of list) {
      const row = document.createElement('div');
      row.className = 'list-item' + (this.selected?.id === u.id ? ' active' : '');
      const [lbl, cls] = u.is_building
        ? (u.has_3d_building ? ['3D Model', 'bld3d'] : ['2D Sprite', 'orig'])
        : (STATUS_BADGE[u.eye_status] || ['?', 'orig']);
      row.innerHTML = `<span>${u.id}: ${u.name}</span><span class="pill ${cls}">${lbl}</span>`;
      row.addEventListener('click', () => this.selectUnit(u));
      el.appendChild(row);
    }
  }

  async selectUnit(u) {
    this.selected = u;
    this.pxExported = false;
    this._renderRoster();
    document.getElementById('asset-title').textContent = `${u.name} (ID ${u.id} · ${u.sprite})`;
    ['btn-asset-check', 'btn-asset-ingame', 'btn-asset-inspect', 'btn-run-convert', 'btn-run-tidy', 'btn-snapshot'].forEach(id => {
      document.getElementById(id).disabled = false;
    });
    document.getElementById('btn-install-staged').classList.add('hidden');
    document.getElementById('pipe-nosoles').checked = Boolean(u.is_flyer);

    this.info = await this.app.api(`/api/assets/info/${u.sprite}?image_id=${u.image_id}`);
    const [stLbl] = STATUS_BADGE[this.info.status] || [this.info.status];
    document.getElementById('lbl-eye-status').textContent = this.info.has_eyelevel ? `${stLbl} · tilt ${this.info.tilt}°` : 'not converted yet (showing orig)';
    document.getElementById('asset-meta').textContent =
      `Frames: ${this.info.frames} (${this.info.groups} dir groups) · Orig box: ${this.info.orig_box.join('x')} · Eye box: ${this.info.eye_box.join('x')} · Layers: ${this.info.layers.join(', ')}`;

    const grpSel = document.getElementById('tt-group');
    const ng = Math.max(1, this.info.groups);
    grpSel.innerHTML = '';
    for (let g = 0; g < ng; ++g) {
      const names = this.info.poses?.[String(g)]?.join('/') || '';
      const opt = document.createElement('option');
      opt.value = String(g);
      opt.textContent = names ? `g${g} (${names})` : `g${g}`;
      grpSel.appendChild(opt);
    }
    this.group = 0;
    this.dir = this.info.groups > 0 ? 16 : 0;
    document.getElementById('tt-dir').max = String(this.info.groups > 0 ? 16 : Math.max(0, this.info.frames - 1));
    document.getElementById('tt-dir').value = String(this.dir);
    document.getElementById('tt-dir-val').textContent = this.info.groups > 0 ? `d${this.dir}` : `f${this.dir}`;

    this._refreshFrames();
    this._renderVersions(this.info.versions || []);
    document.getElementById('asset-check-out').textContent = 'Click Relief Check to verify 0 loose pieces / 0 specks.';
  }

  _frameIndex() {
    if (!this.info) return 0;
    return this.info.groups > 0 ? (this.group * 17 + this.dir) : this.dir;
  }

  _refreshFrames() {
    if (!this.selected || !this.info) return;
    const idx = Math.min(this._frameIndex(), Math.max(0, this.info.frames - 1));
    const layer = document.getElementById('tt-layer').value;
    const team = document.getElementById('tt-team').value;
    const ts = Date.now();
    document.getElementById('img-orig').src = `/api/assets/anim/${this.selected.sprite}/frame/${idx}?source=orig&layer=${layer}&team=${team}&t=${ts}`;
    document.getElementById('img-eye').src = `/api/assets/anim/${this.selected.sprite}/frame/${idx}?source=eyelevel&layer=${layer}&team=${team}&t=${ts}`;
  }

  async _runReliefCheck() {
    if (!this.selected) return;
    const out = document.getElementById('asset-check-out');
    out.textContent = 'Running relief_check...';
    const res = await this.app.api(`/api/assets/check/${this.selected.sprite}`);
    if (res.error) out.innerHTML = `<span class="val-warn">${res.error}</span>`;
    else if (res.ok) out.innerHTML = `<span class="val-ok">&#10003; PASS (0 bad / ${res.frames_checked}f) · loose ${res.eye.loose}, specks ${res.eye.specks}, rim ${res.eye.rim}</span>`;
    else out.innerHTML = `<span class="val-err">&#10007; ${res.bad_count} bad frames (first: ${res.bad_first.join(', ')}) · loose ${res.eye.loose}, specks ${res.eye.specks}</span>`;
  }

  async _renderInGame() {
    if (!this.selected) return;
    const img = document.getElementById('img-ingame');
    img.alt = 'Rendering 4 angles via fp_view...';
    const res = await fetch('/api/assets/preview-ingame', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        unit_id: this.selected.id,
        owner: parseInt(document.getElementById('tt-team').value, 10) || 0,
        eyelevel: document.getElementById('ig-eye').checked,
        model_units: document.getElementById('ig-3d').checked,
      }),
    });
    if (!res.ok) { this.app.toast('In-game render failed'); return; }
    const blob = await res.blob();
    if (img._url) URL.revokeObjectURL(img._url);
    img._url = URL.createObjectURL(blob);
    img.src = img._url;
  }

  async _startPipeline(kind) {
    if (!this.selected) return;
    const body = {
      kind,
      filename: this.selected.sprite,
      elev: parseFloat(document.getElementById('pipe-elev').value) || 5,
      gate: parseFloat(document.getElementById('pipe-gate').value) || 0.9,
      calib: document.getElementById('pipe-calib').value.trim(),
      relief: document.getElementById('pipe-relief').checked,
      relief_tidy: document.getElementById('pipe-tidy').checked,
      no_soles: document.getElementById('pipe-nosoles').checked,
    };
    const res = await this.app.api('/api/jobs', { method: 'POST', body: JSON.stringify(body) });
    this.lastJobId = res.job_id;
    document.getElementById('btn-install-staged').classList.add('hidden');
    this.app.attachJob(res.job_id, status => {
      if (status === 'done') document.getElementById('btn-install-staged').classList.remove('hidden');
    });
  }

  async _installStaged() {
    if (!this.lastJobId) return;
    const res = await this.app.api(`/api/jobs/${this.lastJobId}/install`, { method: 'POST' });
    this.app.toast(`Installed ${res.installed} (backup snapshot created)`);
    document.getElementById('btn-install-staged').classList.add('hidden');
    await this.loadRoster();
    await this.selectUnit(this.selected);
  }

  async _snapshot() {
    if (!this.selected) return;
    const label = document.getElementById('snap-label').value.trim();
    const res = await this.app.api('/api/assets/snapshot', {
      method: 'POST', body: JSON.stringify({ filename: this.selected.sprite, label })
    });
    this.app.toast(`Saved snapshot: ${res.version}`);
    document.getElementById('snap-label').value = '';
    await this.selectUnit(this.selected);
  }

  _renderVersions(versions) {
    const el = document.getElementById('version-list');
    el.innerHTML = '';
    if (!versions.length) { el.innerHTML = '<div class="hint" style="padding:6px">No archived snapshots for this sprite.</div>'; return; }
    for (const v of versions) {
      const row = document.createElement('div');
      row.className = 'list-item';
      row.innerHTML = `<span>${v.version}</span><button class="btn sm">Restore</button>`;
      row.querySelector('button').addEventListener('click', async () => {
        await this.app.api('/api/assets/restore', { method: 'POST', body: JSON.stringify({ filename: this.selected.sprite, version: v.version }) });
        this.app.toast(`Restored ${this.selected.sprite} from ${v.version}`);
        await this.selectUnit(this.selected);
      });
      el.appendChild(row);
    }
  }

  // ---- Lossless Pixel / Frame Editor (anim_frames.py) ----
  async _exportFrames() {
    if (!this.selected) return;
    const res = await this.app.api('/api/assets/frames/export', {
      method: 'POST', body: JSON.stringify({ filename: this.selected.sprite })
    });
    this.pxExported = true;
    document.getElementById('px-workspace-hint').textContent = `Exported ${res.frames} frames to ${res.workspace} (also editable in Aseprite!).`;
    await this._loadPixelFrame();
  }

  async _loadPixelFrame() {
    if (!this.selected) return;
    const idx = this._frameIndex();
    const kind = document.getElementById('px-kind').value;
    const loadImg = url => new Promise(res => { const im = new Image(); im.onload = () => res(im); im.onerror = () => res(null); im.src = url; });
    const im = await loadImg(`/api/assets/frames/${this.selected.sprite}/${idx}?kind=${kind}&t=${Date.now()}`);
    if (!im) { this.app.toast('Click "Export Editable Frames" first'); return; }
    this.pxImg = im;
    this.pxOrigImg = await loadImg(`/api/assets/frames/${this.selected.sprite}/${idx}?kind=original&t=${Date.now()}`);
    this.pxBuf = document.createElement('canvas');
    this.pxBuf.width = im.width; this.pxBuf.height = im.height;
    this.pxBuf.getContext('2d').drawImage(im, 0, 0);
    this._drawPixelCanvas();
  }

  _drawPixelCanvas() {
    if (!this.pxBuf) return;
    const z = parseInt(document.getElementById('px-zoom').value, 10) || 3;
    const cv = this.pxCanvas, ctx = this.pxCtx;
    cv.width = this.pxBuf.width * z;
    cv.height = this.pxBuf.height * z;
    ctx.imageSmoothingEnabled = false;
    ctx.clearRect(0, 0, cv.width, cv.height);
    if (document.getElementById('px-onion').checked && this.pxOrigImg) {
      ctx.globalAlpha = 0.35;
      ctx.drawImage(this.pxOrigImg, 0, 0, cv.width, cv.height);
      ctx.globalAlpha = 1.0;
    }
    ctx.drawImage(this.pxBuf, 0, 0, cv.width, cv.height);
  }

  _bindPixelCanvas() {
    const apply = e => {
      if (!this.pxBuf) return;
      const z = parseInt(document.getElementById('px-zoom').value, 10) || 3;
      const r = this.pxCanvas.getBoundingClientRect();
      const x = Math.floor((e.clientX - r.left) / z), y = Math.floor((e.clientY - r.top) / z);
      const bctx = this.pxBuf.getContext('2d');
      const tool = document.getElementById('px-tool').value;
      const sz = parseInt(document.getElementById('px-size').value, 10) || 1;
      const half = Math.floor(sz / 2);
      if (tool === 'pick') {
        const d = bctx.getImageData(x, y, 1, 1).data;
        const hex = '#' + [d[0], d[1], d[2]].map(v => v.toString(16).padStart(2, '0')).join('');
        document.getElementById('px-color').value = hex;
        document.getElementById('px-tool').value = 'draw';
        return;
      }
      if (tool === 'erase') bctx.clearRect(x - half, y - half, sz, sz);
      else {
        bctx.fillStyle = document.getElementById('px-color').value;
        bctx.fillRect(x - half, y - half, sz, sz);
      }
      this._drawPixelCanvas();
    };
    this.pxCanvas.addEventListener('mousedown', e => { this.pxDrawing = true; apply(e); });
    window.addEventListener('mousemove', e => { if (this.pxDrawing) apply(e); });
    window.addEventListener('mouseup', () => { this.pxDrawing = false; });
  }

  async _savePixelFrame() {
    if (!this.selected || !this.pxBuf) return;
    const idx = this._frameIndex();
    const kind = document.getElementById('px-kind').value;
    await this.app.api(`/api/assets/frames/${this.selected.sprite}/${idx}?kind=${kind}`, {
      method: 'POST', body: JSON.stringify({ png_b64: this.pxBuf.toDataURL('image/png') })
    });
    this.app.toast(`Saved frame ${idx} (${kind}) to edit workspace`);
  }

  async _importFrames() {
    if (!this.selected) return;
    const res = await this.app.api('/api/assets/frames/import', {
      method: 'POST', body: JSON.stringify({ filename: this.selected.sprite })
    });
    const bad = res.check?.bad_count ?? '?';
    this.app.toast(`Imported lossless .anim (relief_check bad frames: ${bad})`);
    await this.selectUnit(this.selected);
  }
}
