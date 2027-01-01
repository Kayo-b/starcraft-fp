"""StarCraft FP Studio — local aiohttp server bridging the browser UI with fp_studio_cli, fp_view, fp_play,
and tools/sprite3d/. Localhost-only (127.0.0.1); all Blizzard data stays strictly local."""
import argparse
import asyncio
import base64
import io
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
import uuid
import webbrowser
from aiohttp import web
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", ".."))
WEB_DIR = os.path.join(HERE, "web")
sys.path.insert(0, HERE)

import chk_templates as tmpl  # noqa: E402
from asset_service import AssetService  # noqa: E402


def env_path(key, default):
    val = os.environ.get(key, default)
    if not os.path.isabs(val):
        val = os.path.abspath(os.path.join(REPO, val))
    return val


class StudioApp:
    def __init__(self):
        self.data_dir = env_path("DATA_DIR", "../starcraft-data/casc-scratch/extracted")
        self.maps_dir = os.path.expanduser(os.environ.get("MAPS_DIR", "~/Games/battlenet/drive_c/Program Files (x86)/StarCraft/Maps"))
        self.models_dir = env_path("MODELS_DIR", "../starcraft-data/SCEvoComplete/SC Evo Complete/SCEvo_Assets.SC2Mod/Base.SC2Assets")
        self.eye_dir = env_path("EYELEVEL_DIR", "../starcraft-data/eyelevel")
        self.versions_dir = env_path("VERSIONS_DIR", "../starcraft-data/eyelevel-versions")
        self.edit_dir = env_path("EDIT_DIR", "../starcraft-data/eyelevel-edit")
        self.weapons_dir = os.path.expanduser(os.environ.get("WEAPONS_DIR", "~/Downloads/W40K_Boltgun_Doom_a0.9.1/W40K_Boltgun_Doom_a0.9.1"))
        self.missions_dir = os.path.join(REPO, "out", "missions")
        self.cache_dir = os.path.join(REPO, "out", "studio_cache")
        self.jobs_dir = os.path.join(REPO, "out", "studio_jobs")
        os.makedirs(self.missions_dir, exist_ok=True)
        os.makedirs(self.cache_dir, exist_ok=True)
        os.makedirs(self.jobs_dir, exist_ok=True)

        self.cli_bin = os.path.join(REPO, "build", "fp_studio_cli")
        self.view_bin = os.path.join(REPO, "build", "fp_view")
        self.play_bin = os.path.join(REPO, "build", "fp_play")
        self.venv_py = env_path("SPRITE3D_PY", "../starcraft-data/sprite3d-venv/bin/python3")
        if not os.path.exists(self.venv_py):
            self.venv_py = sys.executable

        self.assets = AssetService(self.data_dir, self.eye_dir, self.versions_dir, self.edit_dir)
        self._unit_catalog = None
        self.jobs = {}  # job_id -> {id, title, cmd, status, logs[], proc, subscribers: set[WebSocketResponse], output_anim}

    def run_cli(self, *args):
        cmd = [self.cli_bin, *args]
        res = subprocess.run(cmd, capture_output=True, text=True, cwd=REPO)
        txt = (res.stdout or "").strip()
        if not txt:
            raise RuntimeError(f"fp_studio_cli failed ({res.returncode}): {res.stderr.strip()}")
        try:
            return json.loads(txt)
        except Exception as e:
            raise RuntimeError(f"Invalid CLI JSON ({e}): {txt[:200]} | stderr: {res.stderr[:200]}")

    def unit_catalog(self):
        if self._unit_catalog is None:
            self._unit_catalog = self.run_cli("unit-catalog", "--data", self.data_dir)
        return self._unit_catalog

    def _safe_map_path(self, raw_path):
        """Resolve a map path under MAPS_DIR, out/missions, or an explicit existing .scm/.scx path."""
        p = os.path.expanduser(raw_path)
        if not os.path.isabs(p):
            for base in (self.missions_dir, self.maps_dir, REPO):
                cand = os.path.join(base, p)
                if os.path.exists(cand):
                    return os.path.abspath(cand)
            return os.path.abspath(os.path.join(self.missions_dir, p))
        return os.path.abspath(p)

    # ---- Routes ----
    async def handle_index(self, request):
        return web.FileResponse(os.path.join(WEB_DIR, "index.html"))

    async def api_config(self, request):
        cat = await asyncio.to_thread(self.unit_catalog)
        return web.json_response({
            "paths": {
                "data_dir": self.data_dir,
                "maps_dir": self.maps_dir,
                "missions_dir": self.missions_dir,
                "eyelevel_dir": self.eye_dir,
                "models_dir": self.models_dir if os.path.isdir(self.models_dir) else "",
            },
            "tilesets": tmpl.TILESETS,
            "controllers": tmpl.CONTROLLERS,
            "races": tmpl.RACES,
            "conditions": tmpl.CONDITIONS,
            "actions": tmpl.ACTIONS,
            "player_groups": tmpl.PLAYER_GROUPS,
            "comparisons": tmpl.COMPARISONS,
            "modifiers": tmpl.MODIFIERS,
            "techs": tmpl.TECHS,
            "units": cat,
        })

    async def api_list_maps(self, request):
        stock, custom = [], []
        if os.path.isdir(self.maps_dir):
            for fn in sorted(os.listdir(self.maps_dir)):
                if fn.lower().endswith((".scm", ".scx")):
                    stock.append({"name": fn, "path": os.path.join(self.maps_dir, fn), "kind": "stock"})
        if os.path.isdir(self.missions_dir):
            for fn in sorted(os.listdir(self.missions_dir)):
                if fn.lower().endswith((".scm", ".scx")):
                    p = os.path.join(self.missions_dir, fn)
                    custom.append({"name": fn, "path": p, "kind": "custom", "mtime": int(os.path.getmtime(p))})
        return web.json_response({"stock": stock, "custom": custom})

    async def api_tileset(self, request):
        ts = int(request.match_info["id"]) & 7
        jpath = os.path.join(self.cache_dir, f"tileset_{ts}.json")
        png_path = os.path.join(self.cache_dir, f"tileset_{ts}.png")
        if not os.path.exists(jpath) or not os.path.exists(png_path):
            def build():
                info = self.run_cli("tileset-info", "--data", self.data_dir, "--tileset", str(ts), "--out-dir", self.cache_dir)
                Image.open(info["ppm"]).save(png_path)
            await asyncio.to_thread(build)
        with open(jpath) as f:
            data = json.load(f)
        data["atlas_url"] = f"/api/tilesets/{ts}/atlas.png"
        return web.json_response(data)

    async def api_tileset_atlas(self, request):
        ts = int(request.match_info["id"]) & 7
        png_path = os.path.join(self.cache_dir, f"tileset_{ts}.png")
        if not os.path.exists(png_path):
            await self.api_tileset(request)
        return web.FileResponse(png_path)

    def _render_map_overlays(self, path, tw, th):
        """Render full-map HD top-down and minitile heightmap PNGs cached by path+mtime."""
        key = f"map3_{abs(hash((path, os.path.getmtime(path), tw, th))) & 0xffffffff:08x}"
        td_png = os.path.join(self.cache_dir, f"{key}_td.png")
        hm_png = os.path.join(self.cache_dir, f"{key}_hm.png")
        if not os.path.exists(td_png) or not os.path.exists(hm_png):
            td_ppm = os.path.join(self.cache_dir, f"{key}_td.ppm")
            hm_ppm = os.path.join(self.cache_dir, f"{key}_hm.ppm")
            res = self.run_cli(
                "render-map", "--data", self.data_dir, "--map", path,
                "--topdown", td_ppm, "--heightmap", hm_ppm,
            )
            if not res.get("ok"):
                raise RuntimeError(res.get("error", "render-map failed"))
            Image.open(td_ppm).save(td_png)
            Image.open(hm_ppm).save(hm_png)
            for p in (td_ppm, hm_ppm):
                if os.path.exists(p):
                    os.remove(p)
        return f"/api/cache/{key}_td.png", f"/api/cache/{key}_hm.png"

    async def api_map_open(self, request):
        body = await request.json()
        path = self._safe_map_path(body["path"])
        if not os.path.exists(path):
            return web.json_response({"ok": False, "error": f"Map not found: {path}"}, status=404)
        data = await asyncio.to_thread(self.run_cli, "inspect-map", "--data", self.data_dir, "--map", path)
        data["path"] = path
        data["base_path"] = path
        tw = data.get("meta", {}).get("width_tiles", 64)
        th = data.get("meta", {}).get("height_tiles", 64)
        td_url, hm_url = await asyncio.to_thread(self._render_map_overlays, path, tw, th)
        data["topdown_url"] = td_url
        data["heightmap_url"] = hm_url
        return web.json_response(data)

    async def api_map_new(self, request):
        body = await request.json()
        ts = int(body.get("tileset", 4)) & 7
        size = body.get("size", "64x64")
        name = (body.get("name") or "New FP Scenario").strip()
        template = body.get("template", "blank")
        safe = "".join(c if c.isalnum() or c in " -_" else "_" for c in name).strip() or "new_scenario"
        out_path = os.path.join(self.missions_dir, safe + ".scm")
        res = await asyncio.to_thread(self.run_cli, "new-map", "--data", self.data_dir, "--tileset", str(ts), "--size", size, "--name", name, "--out", out_path)
        if not res.get("ok"):
            return web.json_response(res, status=400)
        if template and template != "blank":
            spec = await asyncio.to_thread(self.run_cli, "inspect-map", "--data", self.data_dir, "--map", out_path)
            spec = tmpl.apply_template(spec, template)
            with tempfile.NamedTemporaryFile("w", suffix=".json", delete=False) as tf:
                json.dump(spec, tf)
                spec_path = tf.name
            try:
                await asyncio.to_thread(self.run_cli, "save-map", "--data", self.data_dir, "--base", out_path, "--spec", spec_path, "--out", out_path)
            finally:
                os.remove(spec_path)
        # Re-open cleanly to return full payload + renders
        fake_req = type("R", (), {"json": lambda self_: asyncio.sleep(0, result={"path": out_path})})()
        return await self.api_map_open(fake_req)

    async def api_map_save(self, request):
        body = await request.json()
        base_path = self._safe_map_path(body["base_path"])
        out_name = body.get("out_path") or base_path
        out_path = self._safe_map_path(out_name)
        if not out_path.lower().endswith((".scm", ".scx")):
            out_path += ".scm"
        # Never overwrite stock StarCraft install maps directly — redirect saves into out/missions/
        if os.path.commonpath([out_path, os.path.abspath(self.maps_dir)]) == os.path.abspath(self.maps_dir):
            out_path = os.path.join(self.missions_dir, os.path.basename(out_path))
        spec = body["spec"]
        with tempfile.NamedTemporaryFile("w", suffix=".json", delete=False) as tf:
            json.dump(spec, tf)
            spec_path = tf.name
        try:
            res = await asyncio.to_thread(self.run_cli, "save-map", "--data", self.data_dir, "--base", base_path, "--spec", spec_path, "--out", out_path)
        finally:
            os.remove(spec_path)
        # Refresh full-map top-down & heightmap after save (gracefully skip if map has a placement/validation error)
        tw = spec.get("meta", {}).get("width_tiles", 64)
        th = spec.get("meta", {}).get("height_tiles", 64)
        if res.get("validation", {}).get("ok", True):
            try:
                td_url, hm_url = await asyncio.to_thread(self._render_map_overlays, out_path, tw, th)
                res["topdown_url"] = td_url
                res["heightmap_url"] = hm_url
            except Exception as e:
                res.setdefault("warnings", []).append(f"Overlay refresh skipped: {e}")
        res["base_path"] = out_path
        return web.json_response(res)

    async def api_fp_preview(self, request):
        body = await request.json()
        base_path = self._safe_map_path(body["base_path"])
        spec = body.get("spec")
        x = float(body.get("x", 512))
        y = float(body.get("y", 512))
        heading = float(body.get("heading", 270))
        pitch = float(body.get("pitch", 0))
        eye = float(body.get("eye", 14))
        w = min(960, max(160, int(body.get("w", 480))))
        h = min(600, max(100, int(body.get("h", 300))))
        model_units = bool(body.get("model_units", False))

        def render():
            tmp_scm = None
            tmp_spec = None
            tmp_ppm = os.path.join(self.cache_dir, f"fp_{uuid.uuid4().hex[:8]}.ppm")
            try:
                map_to_render = base_path
                if spec is not None:
                    with tempfile.NamedTemporaryFile("w", suffix=".json", delete=False) as tf:
                        json.dump(spec, tf)
                        tmp_spec = tf.name
                    tmp_scm = os.path.join(self.cache_dir, f"preview_{uuid.uuid4().hex[:8]}.scm")
                    self.run_cli("save-map", "--data", self.data_dir, "--base", base_path, "--spec", tmp_spec, "--out", tmp_scm)
                    map_to_render = tmp_scm
                args = ["render-map", "--data", self.data_dir, "--map", map_to_render,
                        "--cam", f"{x:.1f},{y:.1f}", "--heading", f"{heading:.1f}", "--pitch", f"{pitch:.1f}",
                        "--eye", f"{eye:.1f}", "--size", f"{w}x{h}", "--out", tmp_ppm]
                if os.path.isdir(self.models_dir):
                    args += ["--models", self.models_dir]
                    if model_units:
                        args.append("--model-units")
                if os.path.isdir(self.eye_dir):
                    args += ["--eyelevel", self.eye_dir]
                res = self.run_cli(*args)
                if not res.get("ok"):
                    raise RuntimeError(res.get("error", "fp-preview render failed"))
                buf = io.BytesIO()
                Image.open(tmp_ppm).save(buf, format="PNG")
                return buf.getvalue()
            finally:
                for p in (tmp_ppm, tmp_scm, tmp_spec):
                    if p and os.path.exists(p):
                        os.remove(p)

        png = await asyncio.to_thread(render)
        return web.Response(body=png, content_type="image/png")

    async def api_probe_place(self, request):
        body = await request.json()
        path = self._safe_map_path(body["path"])
        res = await asyncio.to_thread(
            self.run_cli, "probe-place", "--data", self.data_dir, "--map", path,
            "--type", str(int(body["type"])), "--x", str(int(body["x"])), "--y", str(int(body["y"]))
        )
        return web.json_response(res)

    async def api_validate_directive(self, request):
        body = await request.json()
        return web.json_response(tmpl.validate_fp_directive(body.get("text", ""), body.get("locations")))

    async def api_cache_file(self, request):
        name = os.path.basename(request.match_info["name"])
        p = os.path.join(self.cache_dir, name)
        if not os.path.exists(p):
            raise web.HTTPNotFound()
        return web.FileResponse(p)

    # ---- Asset & Sprite Workshop APIs ----
    async def api_assets_roster(self, request):
        cat = await asyncio.to_thread(self.unit_catalog)
        out = []
        for u in cat:
            fn = u["sprite"]
            st = self.assets.classify(fn) if fn else "none"
            out.append({**u, "eye_status": st})
        return web.json_response({"units": out})

    async def api_asset_info(self, request):
        fn = os.path.basename(request.match_info["filename"])
        img_id = int(request.query.get("image_id", "-1"))
        info = await asyncio.to_thread(self.assets.sprite_info, fn, img_id)
        info["versions"] = self.assets.list_versions(fn)
        return web.json_response(info)

    async def api_asset_frame(self, request):
        fn = os.path.basename(request.match_info["filename"])
        idx = int(request.match_info["idx"])
        source = request.query.get("source", "eyelevel")
        layer = request.query.get("layer", "composite")
        team = int(request.query.get("team", "0"))
        boxed = request.query.get("boxed", "1") != "0"
        try:
            png = await asyncio.to_thread(self.assets.render_frame_png, fn, idx, source, layer, team, boxed)
            return web.Response(body=png, content_type="image/png", headers={"Cache-Control": "no-store"})
        except FileNotFoundError:
            raise web.HTTPNotFound()

    async def api_asset_check(self, request):
        fn = os.path.basename(request.match_info["filename"])
        res = await asyncio.to_thread(self.assets.quick_relief_check, fn)
        return web.json_response(res)

    async def api_asset_ingame_preview(self, request):
        body = await request.json()
        uid = int(body["unit_id"])
        owner = int(body.get("owner", 0))
        model_units = bool(body.get("model_units", False))
        use_eye = bool(body.get("eyelevel", True))
        # Pick a clean flat map
        flat_map = os.path.join(self.maps_dir, "(2)The Small Divide.scm")
        if not os.path.exists(flat_map):
            flat_map = os.path.join(self.maps_dir, "(2)Bottleneck.scm")

        def render_4():
            W, H = 320, 220
            grid = Image.new("RGB", (W * 2, H * 2), (16, 18, 22))
            angles = [("Front", 128), ("3/4 Front", 96), ("Side", 64), ("Back", 0)]
            dist = 150 if uid >= 106 else 72
            eye = 24 if uid >= 106 else 16
            for i, (lbl, hdg) in enumerate(angles):
                ppm = os.path.join(self.cache_dir, f"ig_{uuid.uuid4().hex[:8]}.ppm")
                cmd = [self.view_bin, "--data", self.data_dir, "--map", flat_map,
                       "--cam", f"420,{350 + dist}", "--heading", "270", "--eye", str(eye),
                       "--size", f"{W}x{H}", "--out", ppm, "--spawn", f"{uid},420,350,{hdg},{owner}"]
                if os.path.isdir(self.models_dir):
                    cmd += ["--models", self.models_dir]
                    if model_units:
                        cmd.append("--model-units")
                if use_eye and os.path.isdir(self.eye_dir):
                    cmd += ["--eyelevel", self.eye_dir]
                subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, cwd=REPO)
                r, c = divmod(i, 2)
                grid.paste(Image.open(ppm), (c * W, r * H))
                os.remove(ppm)
            buf = io.BytesIO()
            grid.save(buf, format="PNG")
            return buf.getvalue()

        png = await asyncio.to_thread(render_4)
        return web.Response(body=png, content_type="image/png")

    async def api_asset_versions(self, request):
        fn = request.query.get("filename")
        return web.json_response({"versions": self.assets.list_versions(fn)})

    async def api_asset_snapshot(self, request):
        body = await request.json()
        res = await asyncio.to_thread(self.assets.snapshot_file, os.path.basename(body["filename"]), body.get("label", ""))
        return web.json_response(res)

    async def api_asset_restore(self, request):
        body = await request.json()
        res = await asyncio.to_thread(self.assets.restore_version, os.path.basename(body["filename"]), body["version"])
        return web.json_response(res)

    # ---- Lossless Frame Editing (anim_frames.py) ----
    async def api_frames_export(self, request):
        body = await request.json()
        res = await asyncio.to_thread(self.assets.export_for_edit, os.path.basename(body["filename"]))
        return web.json_response(res)

    async def api_frames_get(self, request):
        fn = os.path.basename(request.match_info["filename"])
        idx = int(request.match_info["idx"])
        kind = request.query.get("kind", "diffuse")
        try:
            png = await asyncio.to_thread(self.assets.get_edit_frame, fn, idx, kind)
            return web.Response(body=png, content_type="image/png", headers={"Cache-Control": "no-store"})
        except FileNotFoundError:
            raise web.HTTPNotFound()

    async def api_frames_put(self, request):
        fn = os.path.basename(request.match_info["filename"])
        idx = int(request.match_info["idx"])
        kind = request.query.get("kind", "diffuse")
        body = await request.json()
        b64 = body["png_b64"].split(",", 1)[-1]
        res = await asyncio.to_thread(self.assets.save_edit_frame, fn, idx, base64.b64decode(b64), kind)
        return web.json_response(res)

    async def api_frames_import(self, request):
        body = await request.json()
        res = await asyncio.to_thread(self.assets.import_from_edit, os.path.basename(body["filename"]))
        return web.json_response(res)

    # ---- Streaming Jobs (Conversion Pipeline + Playtest) ----
    async def _spawn_job(self, title, cmd, output_anim=None, target_filename=None):
        jid = uuid.uuid4().hex[:10]
        job = {
            "id": jid, "title": title, "cmd": cmd, "status": "running",
            "logs": [], "proc": None, "subscribers": set(),
            "output_anim": output_anim, "target_filename": target_filename, "started": time.time(),
        }
        self.jobs[jid] = job

        async def runner():
            try:
                proc = await asyncio.create_subprocess_exec(
                    *cmd, stdout=asyncio.subprocess.PIPE, stderr=asyncio.subprocess.STDOUT, cwd=REPO
                )
                job["proc"] = proc
                assert proc.stdout is not None
                while True:
                    line = await proc.stdout.readline()
                    if not line:
                        break
                    txt = line.decode("utf-8", errors="replace").rstrip("\r\n")
                    job["logs"].append(txt)
                    if len(job["logs"]) > 2000:
                        job["logs"] = job["logs"][-2000:]
                    await self._broadcast(job, {"type": "log", "line": txt})
                rc = await proc.wait()
                job["status"] = "done" if rc == 0 else f"failed ({rc})"
            except Exception as e:
                job["logs"].append(f"ERROR: {e}")
                job["status"] = "failed"
            await self._broadcast(job, {"type": "status", "status": job["status"], "output_anim": job["output_anim"]})

        asyncio.create_task(runner())
        return job

    async def _broadcast(self, job, msg):
        dead = []
        payload = json.dumps(msg)
        for ws in list(job["subscribers"]):
            try:
                await ws.send_str(payload)
            except Exception:
                dead.append(ws)
        for ws in dead:
            job["subscribers"].discard(ws)

    async def api_start_job(self, request):
        body = await request.json()
        kind = body["kind"]
        fn = os.path.basename(body.get("filename", ""))
        orig_p = os.path.join(self.data_dir, "anim", fn)
        eye_p = os.path.join(self.eye_dir, fn)
        stage_dir = os.path.join(self.jobs_dir, f"{os.path.splitext(fn)[0]}_{int(time.time())}")
        os.makedirs(stage_dir, exist_ok=True)

        if kind == "eyelevel_anim":
            cmd = [self.venv_py, os.path.join(REPO, "tools/sprite3d/eyelevel_anim.py"), orig_p, stage_dir,
                   "--elev", str(body.get("elev", 5)), "--gate", str(body.get("gate", 0.9)),
                   "--jobs", str(min(6, max(1, int(body.get("jobs", 4)))))]
            if body.get("calib"):
                cmd += ["--calib", str(body["calib"])]
            if body.get("relief", True):
                cmd.append("--relief")
            if body.get("relief_tidy"):
                cmd.append("--relief-tidy")
            if body.get("no_soles"):
                cmd.append("--no-soles")
            job = await self._spawn_job(f"Convert BW Eye-Level: {fn}", cmd, output_anim=os.path.join(stage_dir, fn), target_filename=fn)
        elif kind == "anim_tidy":
            masks = body.get("masks") or "none"
            cmd = [self.venv_py, os.path.join(REPO, "tools/sprite3d/anim_tidy.py"), orig_p, eye_p, masks, stage_dir, "--rim-team"]
            if body.get("visor"):
                cmd.append("--visor")
            job = await self._spawn_job(f"Tidy Eye-Level: {fn}", cmd, output_anim=os.path.join(stage_dir, fn), target_filename=fn)
        elif kind == "relief_check":
            cmd = [self.venv_py, os.path.join(REPO, "tools/sprite3d/relief_check.py"), orig_p, eye_p]
            job = await self._spawn_job(f"Relief Check: {fn}", cmd)
        else:
            return web.json_response({"ok": False, "error": f"Unknown job kind: {kind}"}, status=400)
        return web.json_response({"ok": True, "job_id": job["id"], "title": job["title"]})

    async def api_install_job(self, request):
        jid = request.match_info["id"]
        job = self.jobs.get(jid)
        if not job or not job.get("output_anim") or not os.path.exists(job["output_anim"]):
            return web.json_response({"ok": False, "error": "No staged output anim for this job"}, status=404)
        fn = job["target_filename"]
        if os.path.exists(os.path.join(self.eye_dir, fn)):
            self.assets.snapshot_file(fn, f"pre-install-{time.strftime('%Y%m%d-%H%M%S')}")
        shutil.copy2(job["output_anim"], os.path.join(self.eye_dir, fn))
        chk = await asyncio.to_thread(self.assets.quick_relief_check, fn)
        return web.json_response({"ok": True, "installed": fn, "check": chk})

    async def api_cancel_job(self, request):
        jid = request.match_info["id"]
        job = self.jobs.get(jid)
        if job and job.get("proc") and job["status"] == "running":
            job["proc"].terminate()
            job["status"] = "cancelled"
        return web.json_response({"ok": True})

    async def api_list_jobs(self, request):
        return web.json_response({"jobs": [
            {"id": j["id"], "title": j["title"], "status": j["status"], "has_output": bool(j["output_anim"] and os.path.exists(j["output_anim"]))}
            for j in list(self.jobs.values())[-20:]
        ]})

    async def ws_job(self, request):
        jid = request.match_info["id"]
        job = self.jobs.get(jid)
        ws = web.WebSocketResponse()
        await ws.prepare(request)
        if not job:
            await ws.send_str(json.dumps({"type": "error", "error": "job not found"}))
            await ws.close()
            return ws
        for line in job["logs"]:
            await ws.send_str(json.dumps({"type": "log", "line": line}))
        await ws.send_str(json.dumps({"type": "status", "status": job["status"], "output_anim": job["output_anim"]}))
        job["subscribers"].add(ws)
        try:
            async for _ in ws:
                pass
        finally:
            job["subscribers"].discard(ws)
        return ws

    async def api_playtest(self, request):
        body = await request.json()
        mode = body.get("mode", "mission")
        cmd = [self.play_bin, "--data", self.data_dir]
        if os.path.isdir(self.models_dir):
            cmd += ["--models", self.models_dir]
            if body.get("model_units"):
                cmd.append("--model-units")
        if os.path.isdir(self.eye_dir) and body.get("eyelevel", True):
            cmd += ["--eyelevel", self.eye_dir]

        if mode == "inspect":
            mpath = os.path.join(self.maps_dir, "(2)The Small Divide.scm")
            if not os.path.exists(mpath):
                mpath = os.path.join(self.maps_dir, "(2)Bottleneck.scm")
            cmd += ["--game", mpath, "--inspect", "--inspect-unit", str(int(body.get("unit_id", 0)))]
        elif mode in ("gallery", "gallery_core"):
            mpath = os.path.join(self.maps_dir, "(8)The Hunters.scm")
            if not os.path.exists(mpath):
                mpath = os.path.join(self.maps_dir, "(2)The Small Divide.scm")
            cmd += ["--game", mpath, "--gallery-core" if mode == "gallery_core" else "--gallery", "--eye", "16"]
        else:
            mpath = self._safe_map_path(body["path"])
            cmd += ["--game", mpath]
            if mode == "mission":
                cmd.append("--mission")
                if os.path.isdir(self.weapons_dir):
                    cmd += ["--weapons", self.weapons_dir]
            elif mode == "skirmish":
                cmd.append("--skirmish")
                if os.path.isdir(self.weapons_dir):
                    cmd += ["--weapons", self.weapons_dir]

        job = await self._spawn_job(f"Playtest ({mode})", cmd)
        return web.json_response({"ok": True, "job_id": job["id"], "cmd": " ".join(cmd)})

    def create_web_app(self):
        @web.middleware
        async def api_error_middleware(request, handler):
            try:
                return await handler(request)
            except web.HTTPException:
                raise
            except Exception as e:
                if request.path.startswith("/api/"):
                    return web.json_response({"ok": False, "error": str(e)}, status=500)
                raise

        app = web.Application(client_max_size=32 * 1024 * 1024, middlewares=[api_error_middleware])
        app.router.add_get("/", self.handle_index)
        app.router.add_get("/api/config", self.api_config)
        app.router.add_get("/api/maps", self.api_list_maps)
        app.router.add_post("/api/maps/open", self.api_map_open)
        app.router.add_post("/api/maps/new", self.api_map_new)
        app.router.add_post("/api/maps/save", self.api_map_save)
        app.router.add_post("/api/maps/fp-preview", self.api_fp_preview)
        app.router.add_post("/api/maps/probe-place", self.api_probe_place)
        app.router.add_post("/api/directives/validate", self.api_validate_directive)
        app.router.add_get("/api/tilesets/{id}", self.api_tileset)
        app.router.add_get("/api/tilesets/{id}/atlas.png", self.api_tileset_atlas)
        app.router.add_get("/api/cache/{name}", self.api_cache_file)

        app.router.add_get("/api/assets/roster", self.api_assets_roster)
        app.router.add_get("/api/assets/info/{filename}", self.api_asset_info)
        app.router.add_get("/api/assets/anim/{filename}/frame/{idx}", self.api_asset_frame)
        app.router.add_get("/api/assets/check/{filename}", self.api_asset_check)
        app.router.add_post("/api/assets/preview-ingame", self.api_asset_ingame_preview)
        app.router.add_get("/api/assets/versions", self.api_asset_versions)
        app.router.add_post("/api/assets/snapshot", self.api_asset_snapshot)
        app.router.add_post("/api/assets/restore", self.api_asset_restore)

        app.router.add_post("/api/assets/frames/export", self.api_frames_export)
        app.router.add_get("/api/assets/frames/{filename}/{idx}", self.api_frames_get)
        app.router.add_post("/api/assets/frames/{filename}/{idx}", self.api_frames_put)
        app.router.add_post("/api/assets/frames/import", self.api_frames_import)

        app.router.add_get("/api/jobs", self.api_list_jobs)
        app.router.add_post("/api/jobs", self.api_start_job)
        app.router.add_post("/api/jobs/{id}/install", self.api_install_job)
        app.router.add_post("/api/jobs/{id}/cancel", self.api_cancel_job)
        app.router.add_get("/ws/jobs/{id}", self.ws_job)
        app.router.add_post("/api/playtest", self.api_playtest)

        app.router.add_static("/static", WEB_DIR, show_index=False)
        return app


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=7749)
    ap.add_argument("--open", action="store_true")
    args = ap.parse_args()
    studio = StudioApp()
    app = studio.create_web_app()
    url = f"http://{args.host}:{args.port}"
    print(f"StarCraft FP Studio running at {url}", flush=True)
    if args.open:
        webbrowser.open(url)
    web.run_app(app, host=args.host, port=args.port, print=None)
