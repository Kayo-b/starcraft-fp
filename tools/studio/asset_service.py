"""Sprite & asset service for StarCraft FP Studio.
Decodes Remastered & eye-level .anim files via tools/sprite3d/anim.py, wraps anim_frames.py for lossless
4x4-DXT-block frame editing, tracks version snapshots, and classifies unit provenance."""
import io
import json
import os
import shutil
import sys
import time
from collections import OrderedDict
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, os.path.join(REPO, "tools", "sprite3d"))

from anim import Anim  # noqa: E402
import anim_frames  # noqa: E402
import relief_check  # noqa: E402

# Provenance sets matching tools/sprite3d/README.md
BW_EYELEVEL = {
    "main_239.anim", "main_226.anim", "main_944.anim", "main_250.anim", "main_251.anim",
    "main_234.anim", "main_235.anim",
    "main_137.anim", "main_151.anim", "main_129.anim",
    "main_017.anim", "main_054.anim", "main_029.anim", "main_920.anim", "main_036.anim", "main_021.anim",
}
MOD_INTENTIONAL = {"main_247.anim", "main_256.anim", "main_122.anim", "main_042.anim"}

TEAM_PALETTE = {
    0: (220, 35, 35),   # Red
    1: (35, 110, 235),  # Blue
    2: (35, 195, 175),  # Teal
    3: (155, 65, 220),  # Purple
    4: (240, 145, 30),  # Orange
    5: (145, 90, 50),   # Brown
    6: (230, 230, 235), # White
    7: (235, 220, 45),  # Yellow
}


class AssetService:
    def __init__(self, data_dir, eye_dir, versions_dir, edit_dir):
        self.data_dir = data_dir
        self.orig_anim_dir = os.path.join(data_dir, "anim")
        self.eye_dir = eye_dir
        self.versions_dir = versions_dir
        self.edit_dir = edit_dir
        self._anim_cache = OrderedDict()
        self._pose_cache = {}

    def _get_anim(self, path):
        mtime = os.path.getmtime(path)
        key = (path, mtime)
        if key in self._anim_cache:
            self._anim_cache.move_to_end(key)
            return self._anim_cache[key]
        an = Anim(path)
        self._anim_cache[key] = an
        while len(self._anim_cache) > 24:
            self._anim_cache.popitem(last=False)
        return an

    def sprite_path(self, filename, source="eyelevel"):
        base = self.eye_dir if source == "eyelevel" else self.orig_anim_dir
        p = os.path.join(base, filename)
        if not os.path.exists(p) and source == "eyelevel":
            p = os.path.join(self.orig_anim_dir, filename)
        return p if os.path.exists(p) else None

    def classify(self, filename):
        eye_p = os.path.join(self.eye_dir, filename)
        if not os.path.exists(eye_p):
            return "orig_only"
        if filename in BW_EYELEVEL:
            return "bw_eyelevel"
        if filename in MOD_INTENTIONAL:
            return "mod_adapted"
        return "mod_expansion"

    def sprite_info(self, filename, image_id=-1):
        orig_p = os.path.join(self.orig_anim_dir, filename)
        eye_p = os.path.join(self.eye_dir, filename)
        has_orig = os.path.exists(orig_p)
        has_eye = os.path.exists(eye_p)
        info = {
            "filename": filename,
            "has_orig": has_orig,
            "has_eyelevel": has_eye,
            "status": self.classify(filename),
            "frames": 0,
            "groups": 0,
            "orig_box": [0, 0],
            "eye_box": [0, 0],
            "tilt": 0.0,
            "layers": [],
            "poses": {},
        }
        if has_orig:
            oa = self._get_anim(orig_p)
            info["frames"] = len(oa.frames)
            info["groups"] = len(oa.frames) // 17
            info["orig_box"] = [oa.box_w, oa.box_h]
            info["layers"] = list(oa.layers.keys())
        if has_eye:
            ea = self._get_anim(eye_p)
            info["eye_box"] = [ea.box_w, ea.box_h]
            info["tilt"] = ea.tilt10 / 10.0
        if image_id >= 0:
            if image_id not in self._pose_cache:
                try:
                    self._pose_cache[image_id] = anim_frames.pose_names(self.data_dir, image_id)
                except Exception:
                    self._pose_cache[image_id] = {}
            info["poses"] = {str(k): v for k, v in self._pose_cache[image_id].items()}
        return info

    def render_frame_png(self, filename, frame_idx, source="eyelevel", layer="composite", team=0, boxed=True):
        p = self.sprite_path(filename, source)
        if not p:
            raise FileNotFoundError(filename)
        an = self._get_anim(p)
        idx = max(0, min(frame_idx, len(an.frames) - 1))
        if layer == "composite":
            diff = an.frame(idx, "diffuse", boxed=boxed).astype(np.float32)
            if "teamcolor" in an.layers and team >= 0:
                tc = an.frame(idx, "teamcolor", boxed=boxed)[..., :1].astype(np.float32) / 255.0
                col = np.array(TEAM_PALETTE.get(team, TEAM_PALETTE[0]), dtype=np.float32)
                lum = (diff[..., 0:1] * 0.299 + diff[..., 1:2] * 0.587 + diff[..., 2:3] * 0.114) / 255.0
                tcol = np.clip(col * (0.35 + 1.15 * lum), 0, 255)
                rgb = np.clip(diff[..., :3] * (1.0 - tc) + tcol * tc, 0, 255)
            else:
                rgb = diff[..., :3]
            arr = np.concatenate([rgb, diff[..., 3:4]], axis=-1).astype(np.uint8)
        elif layer == "teamcolor":
            if "teamcolor" in an.layers:
                tc = an.frame(idx, "teamcolor", boxed=boxed)[..., 0]
                a = an.frame(idx, "diffuse", boxed=boxed)[..., 3]
                arr = np.stack([tc, tc, tc, np.where(a >= 128, 255, 0)], axis=-1).astype(np.uint8)
            else:
                diff = an.frame(idx, "diffuse", boxed=boxed)
                arr = np.zeros_like(diff)
        elif layer == "ao_depth" and "ao_depth" in an.layers:
            d = an.frame(idx, "ao_depth", boxed=boxed)[..., 3]
            a = an.frame(idx, "diffuse", boxed=boxed)[..., 3]
            arr = np.stack([d, d, d, np.where(a >= 128, 255, 0)], axis=-1).astype(np.uint8)
        elif layer in an.layers:
            arr = an.frame(idx, layer, boxed=boxed)
        else:
            arr = an.frame(idx, "diffuse", boxed=boxed)

        buf = io.BytesIO()
        Image.fromarray(arr, "RGBA").save(buf, format="PNG")
        return buf.getvalue()

    def quick_relief_check(self, filename):
        orig_p = os.path.join(self.orig_anim_dir, filename)
        eye_p = os.path.join(self.eye_dir, filename)
        if not os.path.exists(orig_p) or not os.path.exists(eye_p):
            return {"ok": False, "error": "missing orig or eyelevel anim"}
        o, e = self._get_anim(orig_p), self._get_anim(eye_p)
        n = (len(o.frames) // 17) * 17 or len(o.frames)
        so = np.array([relief_check.stats(o, i) for i in range(n)])
        se = np.array([relief_check.stats(e, i) for i in range(n)])
        bad = [int(i) for i, a, b in zip(range(n), so, se) if b[0] > a[0] or b[1] > a[1]]
        return {
            "ok": len(bad) == 0,
            "frames_checked": n,
            "bad_count": len(bad),
            "bad_first": bad[:12],
            "orig": {"loose": round(float(so[:, 0].mean()), 2), "specks": round(float(so[:, 1].mean()), 2), "rim": round(float(so[:, 2].mean()), 1)},
            "eye": {"loose": round(float(se[:, 0].mean()), 2), "specks": round(float(se[:, 1].mean()), 2), "rim": round(float(se[:, 2].mean()), 1)},
        }

    def list_versions(self, filename=None):
        if not os.path.isdir(self.versions_dir):
            return []
        out = []
        for entry in sorted(os.listdir(self.versions_dir), reverse=True):
            p = os.path.join(self.versions_dir, entry)
            if not os.path.isdir(p):
                continue
            files = sorted(f for f in os.listdir(p) if f.endswith(".anim"))
            if filename and filename not in files:
                continue
            out.append({"version": entry, "files": files, "mtime": int(os.path.getmtime(p))})
        return out

    def snapshot_file(self, filename, label):
        src = os.path.join(self.eye_dir, filename)
        if not os.path.exists(src):
            raise FileNotFoundError(src)
        safe = "".join(c if c.isalnum() or c in "-_" else "_" for c in label).strip("_") or time.strftime("snap-%Y%m%d-%H%M%S")
        dst_dir = os.path.join(self.versions_dir, safe)
        os.makedirs(dst_dir, exist_ok=True)
        shutil.copy2(src, os.path.join(dst_dir, filename))
        return {"ok": True, "version": safe, "path": os.path.join(dst_dir, filename)}

    def restore_version(self, filename, version):
        src = os.path.join(self.versions_dir, version, filename)
        if not os.path.exists(src):
            raise FileNotFoundError(src)
        # Backup current before restoring
        if os.path.exists(os.path.join(self.eye_dir, filename)):
            self.snapshot_file(filename, f"pre-restore-{time.strftime('%Y%m%d-%H%M%S')}")
        shutil.copy2(src, os.path.join(self.eye_dir, filename))
        return {"ok": True, "restored": version, "filename": filename}

    # ---- Lossless frame editing via anim_frames.py ----
    def edit_workspace(self, filename):
        stem = os.path.splitext(filename)[0]
        return os.path.join(self.edit_dir, f"studio_{stem}")

    def export_for_edit(self, filename):
        eye_p = os.path.join(self.eye_dir, filename)
        orig_p = os.path.join(self.orig_anim_dir, filename)
        if not os.path.exists(eye_p):
            raise FileNotFoundError(f"No eye-level anim for {filename}; convert it first.")
        ws = self.edit_workspace(filename)
        if os.path.exists(ws):
            shutil.rmtree(ws)
        anim_frames.export(eye_p, ws, orig_p if os.path.exists(orig_p) else None, ex=self.data_dir)
        with open(os.path.join(ws, "manifest.json")) as f:
            man = json.load(f)
        return {"ok": True, "workspace": ws, "frames": len(man["frames"]), "canvas": man["canvas"]}

    def _edit_frame_rel(self, man, frame_idx, kind):
        rec = man["frames"][str(frame_idx)]
        rel = rec["file"]
        if kind == "team":
            return os.path.join(os.path.dirname(rel), "team", os.path.basename(rel))
        if kind == "original":
            return os.path.join(os.path.dirname(rel), "original", os.path.basename(rel))
        return rel

    def get_edit_frame(self, filename, frame_idx, kind="diffuse"):
        ws = self.edit_workspace(filename)
        man_p = os.path.join(ws, "manifest.json")
        if not os.path.exists(man_p):
            self.export_for_edit(filename)
        with open(man_p) as f:
            man = json.load(f)
        full = os.path.join(ws, self._edit_frame_rel(man, frame_idx, kind))
        if not os.path.exists(full):
            raise FileNotFoundError(full)
        with open(full, "rb") as f:
            return f.read()

    def save_edit_frame(self, filename, frame_idx, png_bytes, kind="diffuse"):
        ws = self.edit_workspace(filename)
        man_p = os.path.join(ws, "manifest.json")
        if not os.path.exists(man_p):
            self.export_for_edit(filename)
        with open(man_p) as f:
            man = json.load(f)
        full = os.path.join(ws, self._edit_frame_rel(man, frame_idx, kind))
        im = Image.open(io.BytesIO(png_bytes))
        if kind == "team":
            im = im.convert("L")
        else:
            im = im.convert("RGBA")
        im.save(full)
        return {"ok": True, "saved": full}

    def import_from_edit(self, filename):
        ws = self.edit_workspace(filename)
        if not os.path.exists(os.path.join(ws, "manifest.json")):
            raise FileNotFoundError("No exported edit workspace for " + filename)
        self.snapshot_file(filename, f"pre-edit-{time.strftime('%Y%m%d-%H%M%S')}")
        tmp_out = os.path.join(ws, "_rebuilt_" + filename)
        anim_frames.import_(ws, tmp_out, force=True, log=lambda *a: None)
        shutil.copy2(tmp_out, os.path.join(self.eye_dir, filename))
        chk = self.quick_relief_check(filename)
        return {"ok": True, "installed": os.path.join(self.eye_dir, filename), "check": chk}
