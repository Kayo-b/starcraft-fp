"""Fill the hollow under-chassis gap between the front/rear treads of the eye-level Siege Tank hull
(main_250.anim) with a shaded bolted Terran steel lower glacis & recessed axle block.

Because main_250.anim was voxel-carved from a 36° top-down sprite that cannot see underneath the
protruding front/rear nose plates between the left and right tread pods, the eye-level hull had a
see-through transparent arch right between the treads. This script deterministically fills enclosed
lower-chassis cavities across all 51 frames down to realistic tank ground clearance (~8% of hull
height) using steel tones sampled directly from the tank's own hull above each column.

    tank_glacis_fix.py ORIG_250.anim EYELEVEL_IN_250.anim OUT_250.anim
"""
import argparse
import os
import sys
import cv2
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)
from anim import Anim
from eyelevel_anim import write_placed


def fill_tank_hull_gaps(rgba, tc):
    out_r = rgba.copy()
    out_tc = tc.copy()
    on = rgba[..., 3] >= 128
    H, W = on.shape
    ys_all, _ = np.nonzero(on)
    if len(ys_all) == 0:
        return out_r, out_tc
    y_top_all, y_bot = int(ys_all.min()), int(ys_all.max())
    h_hull = y_bot - y_top_all
    clearance = max(4, int(round(h_hull * 0.08)))
    y_belly_bot = y_bot - clearance
    y_mid = y_top_all + int(h_hull * 0.38)

    has_left = np.maximum.accumulate(on, axis=1)
    has_right = np.maximum.accumulate(on[:, ::-1], axis=1)[:, ::-1]
    has_top = np.maximum.accumulate(on, axis=0)
    enclosed = (~on) & has_left & has_right & has_top
    enclosed[y_belly_bot + 1:, :] = False
    enclosed[:y_mid, :] = False
    if not enclosed.any():
        return out_r, out_tc

    yy, xx = np.nonzero(enclosed)
    for x in np.unique(xx):
        col_ys = yy[xx == x]
        y0, y1 = int(col_ys.min()), int(col_ys.max())
        span = max(1, y1 - y0 + 1)
        src_y0 = max(0, y0 - 8)
        src_cols = rgba[src_y0:y0, x, :3]
        src_on = on[src_y0:y0, x] & (tc[src_y0:y0, x] < 64)
        if src_on.any():
            base = np.median(src_cols[src_on], axis=0).astype(np.float64)
        else:
            base = np.array([112.0, 120.0, 140.0])
        lum_b = max(92.0, min(168.0, 0.3 * base[0] + 0.59 * base[1] + 0.11 * base[2]))
        steel = np.array([lum_b * 0.88, lum_b * 0.94, min(255.0, lum_b * 1.12)])
        base = base * 0.25 + steel * 0.75

        for y in col_ys:
            t = (y - y0) / max(1.0, float(span))
            # Bolted angled Terran lower glacis lighting profile:
            # - Top overhang shadow right under the nose lip (0.58 -> 0.88)
            # - Sloped armored lower glacis plate (0.88 -> 0.72) with crisp horizontal weld seam at t=0.48
            # - Dark recessed lower skid/belly bevel near ground clearance (0.72 -> 0.44)
            if t < 0.18:
                sh = 0.54 + 0.36 * (t / 0.18)
            elif t < 0.78:
                sh = 0.90 - 0.18 * ((t - 0.18) / 0.60)
            else:
                sh = 0.72 - 0.28 * ((t - 0.78) / 0.22)
            if abs(t - 0.48) < 0.042:
                sh *= 0.68
            elif abs(t - 0.42) < 0.04:
                sh *= 1.10

            d_left = 0
            while x - d_left > 0 and enclosed[y, x - d_left]:
                d_left += 1
            d_right = 0
            while x + d_right < W - 1 and enclosed[y, x + d_right]:
                d_right += 1
            d_edge = min(d_left, d_right)
            ao_side = 0.66 + 0.34 * min(1.0, d_edge / 6.0)

            w_row = d_left + d_right
            if w_row > 14:
                rel_x = abs((d_left - d_right) / max(1.0, float(w_row)))
                if abs(rel_x - 0.30) < 0.04:
                    sh *= 0.78
                elif rel_x < 0.20 and 0.20 < t < 0.74:
                    sh *= 1.09
                elif abs(rel_x - 0.16) < 0.03 and (abs(t - 0.30) < 0.05 or abs(t - 0.64) < 0.05):
                    sh *= 0.76  # recessed armor bolts

            col = np.clip(base * sh * ao_side, 22.0, 225.0)
            out_r[y, x, :3] = col.astype(np.uint8)
            out_r[y, x, 3] = 255
            out_tc[y, x] = 0

    sm = cv2.GaussianBlur(out_r[..., :3], (3, 3), 0.6)
    out_r[enclosed, :3] = sm[enclosed]
    return out_r, out_tc


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('orig_anim')
    ap.add_argument('eye_in_anim')
    ap.add_argument('out_anim')
    o = ap.parse_args()
    os.makedirs(os.path.dirname(os.path.abspath(o.out_anim)), exist_ok=True)
    orig = Anim(o.orig_anim)
    eye = Anim(o.eye_in_anim)
    placed = []
    for i in range(len(eye.frames)):
        rgba = eye.frame(i)
        tc = eye.frame(i, 'teamcolor')[..., 0]
        r2, tc2 = fill_tank_hull_gaps(rgba, tc)
        ys, xs = np.nonzero(r2[..., 3] >= 128)
        y0, y1, x0, x1 = int(ys.min()), int(ys.max()) + 1, int(xs.min()), int(xs.max()) + 1
        placed.append((x0 - eye.box_w / 2.0, y0 - eye.box_h / 2.0, r2[y0:y1, x0:x1], tc2[y0:y1, x0:x1]))
    check = write_placed(orig, placed, o.out_anim, 36.0)
    print(f'wrote {o.out_anim}: {len(check.frames)} frames, box {check.box_w}x{check.box_h}')
