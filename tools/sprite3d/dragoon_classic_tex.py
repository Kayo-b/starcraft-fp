"""Build a StarCraft: Remastered Classic Dragoon diffuse+teamcolour RGBA PNG from SC Evo Complete's
DragoonSCBW@Diff.dds and DragoonSCBW.m3.

SC Evo Complete's DragoonSCBW@Diff.dds paints the central hull/pod nearly black (p90 luminance ~41)
with weak team-colour alpha, and dull dark khaki legs, making it read like a dark SC2 Stalker at
eye level. In original StarCraft / Remastered, the Dragoon's entire central egg pod is vibrant
team-colour red split by a gleaming golden vertical hatch, framed by bright burnished Protoss gold
arched legs.

This script rasterizes the model's Stand-pose 3D radius and height into UV space to separate the
central pod from the 4 legs cleanly, lifts the legs into Remastered Protoss gold, preserves the
golden top/front crest hatch and glowing cyan core gems, and restores shaded Remastered-luminance
team colour across the central pod.

    dragoon_classic_tex.py DRAGOON_DIFF.dds MODEL_PREFIX OUT_RGBA.png [DRAGOON.m3]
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


def to_protoss_gold(L):
    """Map luminance [0..255] to gleaming StarCraft: Remastered Protoss Gold."""
    t = np.clip(L / 255.0, 0.0, 1.0)
    g = np.power(t, 0.72)
    r = np.clip((1.05 * g + 0.03) * 255.0, 0.0, 255.0)
    gr = np.clip((0.91 * g + 0.01) * 255.0, 0.0, 255.0)
    b = np.clip((0.46 * g + 0.02 * g * g) * 255.0, 0.0, 255.0)
    hi = np.clip((g - 0.72) / 0.28, 0.0, 1.0)
    r = r * (1.0 - 0.45 * hi) + 252.0 * (0.45 * hi)
    gr = gr * (1.0 - 0.45 * hi) + 236.0 * (0.45 * hi)
    b = b * (1.0 - 0.55 * hi) + 158.0 * (0.55 * hi)
    return np.stack([r, gr, b], axis=-1)


def build_classic_dragoon_texture(diff_path, model_prefix, m3_path):
    diff = np.array(Image.open(diff_path).convert('RGBA'), dtype=np.float64)
    H, W = diff.shape[:2]
    R, G, B, A = diff[..., 0], diff[..., 1], diff[..., 2], diff[..., 3]
    lum = 0.299 * R + 0.587 * G + 0.114 * B

    f = M3(m3_path)
    mdl = model_anim.Model(model_prefix)
    names = sequences(f)
    si = names.index('Stand')
    V0 = skinned(f, *pose_at(f, si, seq_range(f, si)[0]))

    # Rasterize Stand-pose 3D radial distance & height onto UV space
    r_map = np.full((H, W), -1.0, dtype=np.float32)
    z_map = np.full((H, W), -1.0, dtype=np.float32)
    for fi in range(len(mdl.F)):
        if mdl.ftex[fi] != 0:
            continue
        tri_v = V0[mdl.F[fi]]
        tri_uv = mdl.UV[mdl.F[fi]]
        pts = np.stack([tri_uv[:, 0] * (W - 1), tri_uv[:, 1] * (H - 1)], axis=1).astype(np.int32)
        c3 = tri_v.mean(axis=0)
        cv2.fillConvexPoly(r_map, pts, float(np.hypot(c3[0], c3[1])))
        cv2.fillConvexPoly(z_map, pts, float(c3[2]))

    valid = r_map >= 0
    k = np.ones((9, 9), np.uint8)
    r_use = np.where(valid, r_map, cv2.dilate(np.where(valid, r_map, 0.0), k))
    z_use = np.where(valid, z_map, cv2.dilate(np.where(valid, z_map, 0.0), k))

    # Exclude upper thigh armor island (#4 at x>520, y<210) so zero red bleeds onto the golden thighs
    Y, X = np.mgrid[0:H, 0:W]
    sx, sy = W / 1024.0, H / 1024.0
    Xu, Yu = X / sx, Y / sy
    thigh_island = (Xu >= 520) & (Yu <= 210)

    is_pod = (r_use < 0.42) & (z_use > 0.34) & (~thigh_island)
    is_gold_crest = is_pod & (lum > 95.0) & (R > B + 22.0)
    is_blue_gem = (B > R + 15.0) & (B > 65.0)

    # 1. Lift armor plates into bright gleaming Remastered Protoss Gold while keeping deep joints rich dark bronze
    armor_L = np.where(lum > 45.0, np.clip((lum - 30.0) * 1.38 + 45.0, 0.0, 255.0), lum * 1.15)
    out_rgb = to_protoss_gold(armor_L)
    out_a = np.full((H, W), 255.0, dtype=np.float64)

    # 2. Luminous cyan-blue energy gems/details
    cyan_glow = np.stack([
        np.clip(lum * 0.45 + 35.0, 0.0, 255.0),
        np.clip(lum * 1.15 + 95.0, 0.0, 255.0),
        np.clip(lum * 1.35 + 140.0, 0.0, 255.0),
    ], axis=-1)
    out_rgb = np.where(is_blue_gem[..., None], cyan_glow, out_rgb)

    # 3. Paint the central egg pod in shaded Remastered team-colour red (keeping crisp dark panel seams)
    pod_tc = is_pod & (~is_gold_crest) & (~is_blue_gem)
    pod_tc_f = cv2.GaussianBlur(pod_tc.astype(np.float32), (5, 5), 1.0)
    p10, p90 = np.percentile(lum[pod_tc], [10, 90])
    pod_norm = np.clip((lum - p10) / max(p90 - p10, 15.0), 0.0, 1.0)
    # Deep crevices stay shaded (~66) while curved pod plates shine cleanly (~178)
    pod_tc_lum = 66.0 + 112.0 * np.power(pod_norm, 0.78)
    pod_tc_rgb = np.stack([pod_tc_lum, pod_tc_lum * 0.96, pod_tc_lum * 0.94], axis=-1)

    out_rgb = out_rgb * (1.0 - pod_tc_f[..., None]) + pod_tc_rgb * pod_tc_f[..., None]
    out_a = np.where(pod_tc_f > 0.25, 255.0 * (1.0 - pod_tc_f), out_a)

    # 4. Keep crisp team-colour accents on lower leg/tendril rings where the original texture marked team colour
    leg_tc = (~is_pod) & (A < 175.0)
    if leg_tc.sum() > 100:
        lt_lum = np.clip(lum * 1.45 + 65.0, 80.0, 185.0)
        out_rgb = np.where(leg_tc[..., None], np.stack([lt_lum, lt_lum, lt_lum], axis=-1), out_rgb)
        out_a = np.where(leg_tc, 0.0, out_a)

    return np.concatenate([np.clip(out_rgb + 0.5, 0, 255), np.clip(out_a[..., None] + 0.5, 0, 255)], axis=-1).astype(np.uint8)


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('dragoon_diff')
    ap.add_argument('model_prefix')
    ap.add_argument('m3_path')
    ap.add_argument('out_png')
    o = ap.parse_args()
    os.makedirs(os.path.dirname(os.path.abspath(o.out_png)), exist_ok=True)
    rgba = build_classic_dragoon_texture(o.dragoon_diff, o.model_prefix, o.m3_path)
    Image.fromarray(rgba).save(o.out_png)
    print('wrote', o.out_png, rgba.shape)
