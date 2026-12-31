"""Repair the eye-level Siege Tank hull (main_250.anim) on all 51 frames:
1. Extend cut-off far-side tread pods on 3/4 angles (e.g. d12/d11 front-right, d5/d4 rear-left)
   cleanly down to the ground baseline by continuing each column's own dark steel tread texture with
   a rounded lower track corner and progressive ground-contact shadow.
2. Fill the enclosed hollow under-chassis gap between the front and rear treads with a shaded
   bolted Terran steel lower glacis plate, preserving realistic ~8% low ground clearance.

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


def extend_cutoff_treads(rgba, tc):
    """Continue far-side tread pods that were sliced above the ground plane on 3/4 angles cleanly
    down to the tank's ground line with a rounded outer track corner and contact shadow."""
    out_r = rgba.copy()
    out_tc = tc.copy()
    on = rgba[..., 3] >= 128
    H, W = on.shape
    ys_all, xs_all = np.nonzero(on)
    if len(ys_all) == 0:
        return out_r, out_tc
    y_top_all, y_bot = int(ys_all.min()), int(ys_all.max())
    x_min, x_max = int(xs_all.min()), int(xs_all.max())

    # Compute column-wise bottom y_b[x]
    yb = np.full(W, -1, dtype=np.int32)
    for x in range(x_min, x_max + 1):
        ys = np.nonzero(on[:, x])[0]
        if len(ys):
            yb[x] = int(ys.max())

    # Find the leftmost and rightmost columns that already reach near ground (within 4 px of y_bot)
    grounded = np.nonzero(yb >= y_bot - 4)[0]
    if len(grounded) == 0:
        return out_r, out_tc
    g_left, g_right = int(grounded.min()), int(grounded.max())

    # Extend outer far-side tread overhang regions ONLY when a substantial wing of the hull (>14 px wide)
    # sits outside [g_left, g_right] and is cut off 6..26 px above y_bot (the exact 3/4 far-tread slice!)
    for side, x_range in (('left', range(x_min, g_left)), ('right', range(g_right + 1, x_max + 1))):
        xs = [x for x in x_range if yb[x] >= 0 and (y_bot - 26) <= yb[x] <= (y_bot - 5)]
        if len(xs) < 14:
            continue
        x_lo, x_hi = min(xs), max(xs)
        span_w = max(1, x_hi - x_lo)
        # Keep the far tread grounded cleanly (only 2-3 px higher than the near tread for subtle depth,
        # tapering gently up by ~10 px over the outermost 18 px to form a realistic rounded caterpillar track!)
        for x in xs:
            cur_yb = int(yb[x])
            # Distance from the outer tip of the tank tread
            d_outer = (x - x_lo) if side == 'left' else (x_hi - x)
            # Rounded front/rear track bevel on the outermost 16 px of the tread pod
            if d_outer < 16:
                u = (16 - d_outer) / 16.0
                round_lift = int(round(13.0 * (u * u)))
            else:
                round_lift = 0
            # Subtle 3 px perspective depth offset on the far pod so it still reads in 3D, never floating!
            target_yb = min(y_bot - 2, (y_bot - 3) - round_lift)
            if target_yb <= cur_yb:
                continue
            ext = target_yb - cur_yb
            # Sample the existing tread texture directly above cur_yb (rows [cur_yb - 16 .. cur_yb])
            # avoiding bright red vents or top light-grey fenders by clamping to dark metallic tread tones
            src_h = min(14, max(4, cur_yb - y_top_all - 18))
            src_ys = np.arange(cur_yb - src_h + 1, cur_yb + 1)
            src_ok = on[src_ys, x] & (tc[src_ys, x] < 64)
            if not src_ok.any():
                continue
            strip = rgba[src_ys[src_ok], x, :3].astype(np.float64)
            # Darken any light-grey fender pixels that leaked into the bottom strip so only dark metallic tread extends
            lum = 0.3 * strip[:, 0] + 0.59 * strip[:, 1] + 0.11 * strip[:, 2]
            cap = np.minimum(1.0, 95.0 / np.maximum(lum, 1.0))
            strip = strip * cap[:, None]
            # Mirror-tile the tread strip smoothly downward with progressive ground-contact shading
            n_s = len(strip)
            for dy in range(1, ext + 1):
                y = cur_yb + dy
                # Ping-pong index into tread strip to continue horizontal grouser/track-link ribs cleanly
                idx = (n_s - 1 - ((dy - 1) % n_s)) if (((dy - 1) // n_s) % 2 == 0) else ((dy - 1) % n_s)
                t = dy / max(1.0, float(ext))
                # Slight darkening toward ground contact + grouser rib modulation every 4 px
                rib = 0.88 if (dy % 4 == 0) else (1.05 if (dy % 4 == 2) else 0.97)
                sh = (0.94 - 0.32 * t) * rib
                col = np.clip(strip[idx] * sh, 16.0, 145.0)
                out_r[y, x, :3] = col.astype(np.uint8)
                out_r[y, x, 3] = 255
                out_tc[y, x] = 0

    # Mild horizontal+vertical smoothing strictly on newly added tread pixels to blend seam smoothly
    added = (out_r[..., 3] >= 128) & (~on)
    if added.any():
        sm = cv2.GaussianBlur(out_r[..., :3], (3, 3), 0.65)
        out_r[added, :3] = sm[added]
    return out_r, out_tc


def fill_tank_hull_gaps(rgba, tc):
    out_r, out_tc = extend_cutoff_treads(rgba, tc)
    on = out_r[..., 3] >= 128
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
        src_cols = out_r[src_y0:y0, x, :3]
        src_on = on[src_y0:y0, x] & (out_tc[src_y0:y0, x] < 64)
        if src_on.any():
            base = np.median(src_cols[src_on], axis=0).astype(np.float64)
        else:
            base = np.array([112.0, 120.0, 140.0])
        lum_b = max(92.0, min(168.0, 0.3 * base[0] + 0.59 * base[1] + 0.11 * base[2]))
        steel = np.array([lum_b * 0.88, lum_b * 0.94, min(255.0, lum_b * 1.12)])
        base = base * 0.25 + steel * 0.75

        for y in col_ys:
            t = (y - y0) / max(1.0, float(span))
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
                    sh *= 0.76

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
