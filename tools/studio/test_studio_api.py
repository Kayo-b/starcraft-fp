"""End-to-end integration tests for StarCraft FP Studio HTTP API & asset workflows."""
import asyncio
import base64
import io
import os
import shutil
import sys
import tempfile
import unittest
from aiohttp.test_utils import TestClient, TestServer
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE)

import server  # noqa: E402
import chk_templates as tmpl  # noqa: E402


class StudioApiTests(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        self.tmp = tempfile.mkdtemp(prefix="fp_studio_test_")
        self.studio = server.StudioApp()
        # Redirect outputs & editable copies to temp dir so live user assets are untouched
        self.studio.missions_dir = os.path.join(self.tmp, "missions")
        self.studio.cache_dir = os.path.join(self.tmp, "cache")
        self.studio.jobs_dir = os.path.join(self.tmp, "jobs")
        self.studio.assets.edit_dir = os.path.join(self.tmp, "edit")
        self.studio.assets.versions_dir = os.path.join(self.tmp, "versions")
        os.makedirs(self.studio.missions_dir, exist_ok=True)
        os.makedirs(self.studio.cache_dir, exist_ok=True)
        os.makedirs(self.studio.jobs_dir, exist_ok=True)
        self.app = self.studio.create_web_app()
        self.server = TestServer(self.app)
        self.client = TestClient(self.server)
        await self.client.start_server()

    async def asyncTearDown(self):
        await self.client.close()
        shutil.rmtree(self.tmp, ignore_errors=True)

    async def test_01_config_and_maps(self):
        r = await self.client.get("/api/config")
        self.assertEqual(r.status, 200)
        cfg = await r.json()
        self.assertEqual(len(cfg["units"]), 228)
        self.assertEqual(len(cfg["tilesets"]), 8)

        r2 = await self.client.get("/api/maps")
        self.assertEqual(r2.status, 200)
        maps = await r2.json()
        self.assertIn("stock", maps)
        self.assertIn("custom", maps)

    async def test_02_tileset_palette_and_atlas(self):
        r = await self.client.get("/api/tilesets/4")
        self.assertEqual(r.status, 200)
        ts = await r.json()
        self.assertEqual(ts["name"], "Jungle")
        self.assertGreater(len(ts["tiles"]), 100)
        r2 = await self.client.get(ts["atlas_url"])
        self.assertEqual(r2.status, 200)
        im = Image.open(io.BytesIO(await r2.read()))
        self.assertEqual(im.width, ts["atlas_w"])

    async def test_03_new_map_edit_save_and_fp_preview(self):
        r = await self.client.post("/api/maps/new", json={
            "name": "API SpecOps Test", "tileset": 4, "size": "64x64", "template": "spec_ops"
        })
        self.assertEqual(r.status, 200)
        m = await r.json()
        self.assertTrue(m["validation"]["ok"])
        self.assertEqual(m["validation"]["hero"]["type"], 1)  # Ghost
        self.assertGreaterEqual(len(m["triggers"]), 3)
        self.assertGreaterEqual(len(m["locations"]), 3)

        # Add a Medic unit & save back
        m["units"].append({"type": 34, "x": 1000, "y": 1000, "owner": 0, "hp": 100, "shields": 100, "energy": 100, "resources": 0, "flags": 0})
        rs = await self.client.post("/api/maps/save", json={
            "base_path": m["base_path"], "out_path": m["path"], "spec": m
        })
        self.assertEqual(rs.status, 200)
        sv = await rs.json()
        self.assertTrue(sv["validation"]["ok"])

        # Render live FP camera preview PNG
        rfp = await self.client.post("/api/maps/fp-preview", json={
            "base_path": sv["base_path"], "spec": m,
            "x": m["validation"]["hero"]["x"], "y": m["validation"]["hero"]["y"] + 80,
            "heading": 270, "eye": 16, "w": 240, "h": 150,
        })
        self.assertEqual(rfp.status, 200)
        im = Image.open(io.BytesIO(await rfp.read()))
        self.assertEqual(im.size, (240, 150))

    async def test_04_fp_directive_validator(self):
        v1 = tmpl.validate_fp_directive("fp: grant scan 2; heal; hunt Outpost", ["FP Hero", "Outpost"])
        self.assertTrue(v1["valid"])
        self.assertEqual(len(v1["directives"]), 3)
        v2 = tmpl.validate_fp_directive("fp: hunt MissingZone", ["FP Hero", "Outpost"])
        self.assertFalse(v2["valid"])
        v3 = tmpl.validate_fp_directive("plain comment")
        self.assertFalse(v3["is_fp"])
        self.assertTrue(v3["valid"])

    async def test_05_assets_roster_frame_and_check(self):
        r = await self.client.get("/api/assets/roster")
        self.assertEqual(r.status, 200)
        roster = (await r.json())["units"]
        goliath = next(u for u in roster if u["id"] == 3)
        self.assertEqual(goliath["eye_status"], "bw_eyelevel")

        # Decode a Marine frame PNG
        rf = await self.client.get("/api/assets/anim/main_239.anim/frame/16?source=eyelevel&layer=composite&team=0")
        self.assertEqual(rf.status, 200)
        im = Image.open(io.BytesIO(await rf.read()))
        self.assertEqual(im.mode, "RGBA")

        # Relief check on Goliath legs
        rc = await self.client.get("/api/assets/check/main_234.anim")
        self.assertEqual(rc.status, 200)
        chk = await rc.json()
        self.assertTrue(chk["ok"])
        self.assertEqual(chk["bad_count"], 0)

    async def test_06_lossless_frame_export_edit_import(self):
        # Copy Larva (small 85f anim) into isolated eye_dir so live file is untouched
        iso_eye = os.path.join(self.tmp, "eye")
        os.makedirs(iso_eye, exist_ok=True)
        shutil.copy2(os.path.join(self.studio.eye_dir, "main_036.anim"), os.path.join(iso_eye, "main_036.anim"))
        self.studio.assets.eye_dir = iso_eye

        rexp = await self.client.post("/api/assets/frames/export", json={"filename": "main_036.anim"})
        self.assertEqual(rexp.status, 200)
        exp = await rexp.json()
        self.assertEqual(exp["frames"], 85)

        rf = await self.client.get("/api/assets/frames/main_036.anim/16?kind=diffuse")
        self.assertEqual(rf.status, 200)
        im = Image.open(io.BytesIO(await rf.read())).convert("RGBA")
        # Paint a tiny 2x2 pixel edit on frame 16
        px = im.load()
        cx, cy = im.width // 2, im.height // 2
        px[cx, cy] = (200, 100, 80, 255)
        buf = io.BytesIO()
        im.save(buf, format="PNG")
        b64 = "data:image/png;base64," + base64.b64encode(buf.getvalue()).decode()

        rput = await self.client.post("/api/assets/frames/main_036.anim/16?kind=diffuse", json={"png_b64": b64})
        self.assertEqual(rput.status, 200)

        rimp = await self.client.post("/api/assets/frames/import", json={"filename": "main_036.anim"})
        self.assertEqual(rimp.status, 200)
        imp = await rimp.json()
        self.assertTrue(imp["ok"])
        self.assertTrue(imp["check"]["ok"])


if __name__ == "__main__":
    unittest.main()
