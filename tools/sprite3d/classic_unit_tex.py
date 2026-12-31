"""Build StarCraft: Remastered classic diffuse+teamcolour RGBA PNGs for SC Evo Complete units whose
raw SC2 textures diverge strongly from StarCraft: Remastered:
  - overlord: restores Remastered's vibrant crimson dorsal carapace shell + warm Zerg tan underside
  - hightemplar: restores Remastered's gleaming Protoss gold armor, vibrant crimson shoulder/tabard
                 trim, and bright glowing electric cyan-white psionic chest/core

    classic_unit_tex.py overlord    DIFF.dds MODEL_PREFIX MODEL.m3 OUT_RGBA.png
    classic_unit_tex.py hightemplar DIFF.dds MODEL_PREFIX MODEL.m3 OUT_RGBA.png
"""
import argparse
import os
import sys
import cv2
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)
from m3_pose import M3, sequences, seq_range, pose_at, skinned
import model_anim
from dragoon_classic_tex import to_protoss_gold


def rasterize_3d_coords(mdl, V0, H, W):
    """Rasterize Stand-pose 3D (x, y, z) centroids into UV space for texture 0."""
    x_map = np.full((H, W), 0.0, dtype=np.float32)
    y_map = np.full((H, W), 0.0, dtype=np.float32)
    z_map = np.full((H, W), -99.0, dtype=np.float32)
    for fi in range(len(mdl.F)):
        if mdl.ftex[fi] != 0:
            continue
        tri_v = V0[mdl.F[fi]]
        tri_uv = mdl.UV[mdl.F[fi]]
        pts = np.stack([tri_uv[:, 0] * (W - 1), tri_uv[:, 1] * (H - 1)], axis=1).astype(np.int32)
        c3 = tri_v.mean(axis=0)
        cv2.fillConvexPoly(x_map, pts, float(c3[0]))
        cv2.fillConvexPoly(y_map, pts, float(c3[1]))
        cv2.fillConvexPoly(z_map, pts, float(c3[2]))
    valid = z_map > -50.0
    k = np.ones((9, 9), np.uint8)
    for arr in (x_map, y_map, z_map):
        dil = cv2.dilate(np.where(valid, arr, 0.0), k)
        arr[:] = np.where(valid, arr, dil)
    return x_map, y_map, z_map, valid


def build_overlord(diff_path, model_prefix, m3_path):
    diff = np.array(Image.open(diff_path).convert('RGBA'), dtype=np.float64)
    H, W = diff.shape[:2]
    R, G, B, A = diff[..., 0], diff[..., 1], diff[..., 2], diff[..., 3]
    lum = 0.299 * R + 0.587 * G + 0.114 * B

    f = M3(m3_path)
    mdl = model_anim.Model(model_prefix)
    si = sequences(f).index('Stand')
    V0 = skinned(f, *pose_at(f, si, seq_range(f, si)[0]))
    x_map, y_map, z_map, valid = rasterize_3d_coords(mdl, V0, H, W)

    # Warm Remastered Zerg tan/ochre-brown lift across body & tentacles (fixes dark lum~30 mud)
    t = np.clip(lum / 255.0, 0.0, 1.0)
    g = np.power(t, 0.62)
    out_rgb = np.stack([
        np.clip((1.12 * g + 0.04) * 255.0, 0, 255),
        np.clip((0.78 * g + 0.02) * 255.0, 0, 255),
        np.clip((0.46 * g + 0.01) * 255.0, 0, 255),
    ], axis=-1)
    # Keep bright pale bony tusks/horns (high lum, low sat) warm ivory
    maxc = np.maximum(np.maximum(R, G), B)
    minc = np.minimum(np.minimum(R, G), B)
    sat = (maxc - minc) / np.maximum(maxc, 1.0)
    ivory = (lum > 75.0) & (sat < 0.22)
    ivory_rgb = np.stack([
        np.clip(g * 250.0 + 18.0, 0, 255),
        np.clip(g * 226.0 + 12.0, 0, 255),
        np.clip(g * 178.0 + 6.0, 0, 255),
    ], axis=-1)
    out_rgb = np.where(ivory[..., None], ivory_rgb, out_rgb)

    # Keep Overlord's authentic Remastered dorsal crest + pincer teamcolour mask (A < 235)
    # without painting over the dark brown armored shell ridges or ivory bone horns!
    dorsal_tc = (A < 235.0) & (~ivory)
    tc_w = np.clip((240.0 - A) / 130.0, 0.0, 1.0)
    tc_w = np.where(ivory, 0.0, tc_w)

    # Preserve organic ribbed crest shading at vibrant Remastered crimson luminance (~80..195)
    p10, p90 = np.percentile(lum[dorsal_tc], [10, 90])
    dn = np.clip((lum - p10) / max(p90 - p10, 15.0), 0.0, 1.0)
    tc_lum = 82.0 + 112.0 * np.power(dn, 0.75)
    tc_rgb = np.stack([tc_lum, tc_lum * 0.94, tc_lum * 0.92], axis=-1)

    out_rgb = out_rgb * (1.0 - tc_w[..., None]) + tc_rgb * tc_w[..., None]
    out_a = np.where(tc_w > 0.25, 255.0 * (1.0 - tc_w), 255.0)

    return np.concatenate([np.clip(out_rgb + 0.5, 0, 255), np.clip(out_a[..., None] + 0.5, 0, 255)], axis=-1).astype(np.uint8)


def build_hightemplar(diff_path, model_prefix, m3_path):
    diff = np.array(Image.open(diff_path).convert('RGBA'), dtype=np.float64)
    H, W = diff.shape[:2]
    R, G, B, A = diff[..., 0], diff[..., 1], diff[..., 2], diff[..., 3]
    lum = 0.299 * R + 0.587 * G + 0.114 * B

    f = M3(m3_path)
    mdl = model_anim.Model(model_prefix)
    si = sequences(f).index('Stand')
    V0 = skinned(f, *pose_at(f, si, seq_range(f, si)[0]))
    x_map, y_map, z_map, valid = rasterize_3d_coords(mdl, V0, H, W)

    # Identify armor (warm yellow/gold in SC2 diff) vs Protoss skin/cloth (cool grey/blue) vs teamcolour (A < 190)
    is_gold = (R > B + 12.0) & (G > B + 6.0)
    is_tc = A < 190.0
    is_cyan_orig = (B > R + 15.0) & (B > 80.0)

    # 1. Gleaming Remastered Protoss Gold on all armor plates
    gold_rgb = to_protoss_gold(np.clip(lum * 1.25 + 18.0, 0, 255))
    # 2. Clean cool-blue-grey Protoss skin / robes lifted slightly for readability
    skin_rgb = np.stack([
        np.clip(lum * 0.92 + 12.0, 0, 255),
        np.clip(lum * 1.15 + 22.0, 0, 255),
        np.clip(lum * 1.38 + 38.0, 0, 255),
    ], axis=-1)
    gold_w = np.clip((R - B - 6.0) / 22.0, 0.0, 1.0)
    out_rgb = skin_rgb * (1.0 - gold_w[..., None]) + gold_rgb * gold_w[..., None]

    # 3. Iconic Remastered High Templar glowing cyan-white psionic chest core & front energy!
    # In HighTemplarSCBW Stand pose, torso chest is centered (|x| < 0.22, z in 0.72..1.18, front y < 0.02)
    zmin, zmax = float(V0[:, 2].min()), float(V0[:, 2].max())
    zn = (z_map - zmin) / max(zmax - zmin, 1e-6)
    core_mask = (np.abs(x_map) < 0.20) & (zn > 0.48) & (zn < 0.80) & (y_map < 0.04) & (~is_gold) & (~is_tc)
    core_f = cv2.GaussianBlur((core_mask | is_cyan_orig).astype(np.float32), (7, 7), 1.5)
    # Bright luminous electric cyan-white psionic glow (like Remastered main_126 front chest!)
    psi_rgb = np.stack([
        np.clip(lum * 0.55 + 115.0, 0, 255),
        np.clip(lum * 0.75 + 195.0, 0, 255),
        np.clip(lum * 0.45 + 235.0, 0, 255),
    ], axis=-1)
    out_rgb = out_rgb * (1.0 - core_f[..., None]) + psi_rgb * core_f[..., None]

    # 4. Crisp vibrant Remastered team-colour shoulder wings & sash
    out_a = np.full((H, W), 255.0, dtype=np.float64)
    tc_w = np.clip((220.0 - A) / 140.0, 0.0, 1.0)
    tc_lum = np.clip(lum * 1.15 + 65.0, 85.0, 195.0)
    tc_rgb = np.stack([tc_lum, tc_lum, tc_lum], axis=-1)
    out_rgb = out_rgb * (1.0 - tc_w[..., None]) + tc_rgb * tc_w[..., None]
    out_a = np.where(tc_w > 0.25, 255.0 * (1.0 - tc_w), 255.0)

    return np.concatenate([np.clip(out_rgb + 0.5, 0, 255), np.clip(out_a[..., None] + 0.5, 0, 255)], axis=-1).astype(np.uint8)


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('unit', choices=['overlord', 'hightemplar'])
    ap.add_argument('diff')
    ap.add_argument('model_prefix')
    ap.add_argument('m3_path')
    ap.add_argument('out_png')
    o = ap.parse_args()
    os.makedirs(os.path.dirname(os.path.abspath(o.out_png)), exist_ok=True)
    fn = build_overlord if o.unit == 'overlord' else build_hightemplar
    rgba = fn(o.diff, o.model_prefix, o.m3_path)
    Image.fromarray(rgba).save(o.out_png)
    print('wrote', o.out_png, rgba.shape)
