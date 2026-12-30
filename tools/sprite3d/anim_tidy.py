"""Clean a finished eye-level anim against its original and the render's unsure mask (main_NNN.masks.npz, written by
eyelevel_anim.py beside the render: the pixels no original view saw). Every other pixel is kept as it is, so a
repainted file keeps its repaint, its placement and its art tilt.

Per directional frame that has a mask (the user, 2026-11-04: the Zergling's "broken up shapes" between its legs and
under its tail, the Firebat's visor with "red pixel fragments"):
- slivers thinner than 3 px are dropped where the render was unsure (an opening by a 3x3 square there): the strands
  the carving leaves under a body. Sure slivers (the claws and spikes the originals show) stay;
- a frame keeps as many pieces (30 px or more) as its original has, its largest, and no specks; directional frames
  without a mask (groups redrawn by their own depth before masks were kept) get only this rule;
- gaps narrower than 3 px and holes up to --hole px are closed where the render was unsure, in the nearest colour;
- --visor (the Firebat): red pixels inside the green visor take the mean of the visor's pixels around them;
- --treads REACH (the Siege Tank hull, with --no-slivers): in the directions --tread-dirs (the tread fronts toward or
  away from the viewer), tread columns ending within REACH px of the game's ground line are stretched down to it. A
  back view (0-8) takes the columns of its front counterpart (16 - d): for a left-right symmetric unit the treads cover
  the same columns, and at the back the engine block is as dark as they are.
Deaths (frames after the directional groups) are copied.

    anim_tidy.py ORIGINAL.anim EYE.anim MASKS.npz OUT_DIR [--visor] [--hole N] [--no-slivers] [--treads REACH]
Writes OUT_DIR/main_NNN.anim (the eye-level file's name) and OUT_DIR/log.txt. Run with the venv python."""
import argparse
import os
import numpy as np
from scipy import ndimage
from scipy.spatial import Delaunay, QhullError
from anim import Anim

SQ = np.ones((3, 3), bool)


def hull_mask(m):
    """The pixels inside the convex hull of mask m (pixel squares, not centres)."""
    ys, xs = np.nonzero(m)
    out = np.zeros_like(m)
    pts = np.stack([ys, xs], 1).astype(float)
    try:
        tri = Delaunay(np.concatenate([pts + d for d in ((-.5, -.5), (-.5, .5), (.5, -.5), (.5, .5))]))
    except QhullError:
        out[m] = True
        return out
    y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    gy, gx = np.mgrid[y0:y1, x0:x1]
    out[y0:y1, x0:x1] = (tri.find_simplex(np.stack([gy.ravel(), gx.ravel()], 1).astype(float)) >= 0).reshape(gy.shape)
    return out


def visor(rgba, over=20, inner=False, hull=None):
    """The Firebat's visor in a frame: its pixels (green the strongest channel, over red by 25, red under 150; the
    blue-grey tanks and a pale olive light fail it), the largest group of them (pieces within 4 px joined: the repaint
    splits a visor into specks), the group's convex hull (or the `hull` given), and the red pixels inside it (red over
    green by `over`). inner: not on the hull's outermost ring, where DXT's error can move the hull by a pixel onto the
    rim around the visor (the check counts these). Empty when there is no visor (6 px or more)."""
    r, g, b = (rgba[..., k].astype(int) for k in range(3))
    drawn = rgba[..., 3] >= 128
    gm = (g > r + 25) & (g >= b) & (g > 30) & (r < 150) & drawn
    none = np.zeros_like(gm)
    if gm.sum() < 6:
        return none, none, none
    lab, n = ndimage.label(ndimage.binary_dilation(gm, iterations=4))
    main = (lab == 1 + int(np.argmax(ndimage.sum_labels(gm, lab, range(1, n + 1))))) & gm
    if main.sum() < 6:
        return none, none, none
    if hull is None:
        hull = hull_mask(main) & drawn
    area = ndimage.binary_erosion(hull, SQ) if inner else hull
    return main, hull, area & ~gm & (r > g + over) & (r > b)


def refill_visor(rgba, hull=None):
    """Red pixels inside the visor (red over green by 10, half the check's margin, so DXT's mixing of a block does not
    bring one back over it) in the mean colour of the visor pixels within 2 px, the nearest one when none is. Once,
    inside the frame's own hull or the `hull` given: refilled pixels count as visor, so a second pass on a hull of its
    own could grow the visor by its own fill. Returns the frame, the pixels refilled and the hull."""
    main, hull, red = visor(rgba, 10, hull=hull)
    if not red.any():
        return rgba, 0, hull
    w = main.astype(float)
    k = np.ones((5, 5))
    num = np.stack([ndimage.convolve(rgba[..., c] * w, k, mode='constant') for c in range(3)], -1)
    den = ndimage.convolve(w, k, mode='constant')
    _, (iy, ix) = ndimage.distance_transform_edt(~main, return_indices=True)
    fill = np.where(den[..., None] > 0, num / np.maximum(den, 1e-9)[..., None], rgba[iy, ix, :3])
    out = rgba.copy()
    out[red, :3] = np.clip(np.round(fill[red]), 0, 255).astype(np.uint8)
    return out, int(red.sum()), hull


def pieces(mask, speck=30):
    """How many parts of `speck` px or more a frame has (8-connected)."""
    lab, n = ndimage.label(mask, SQ)
    return int((ndimage.sum_labels(mask, lab, range(1, n + 1)) >= speck).sum()) if n else 0


def tread_body(m):
    """The drawn mask without drips (runs under 5 px wide), and each column's lowest row of it (-1: none)."""
    body = ndimage.binary_opening(m, np.ones((1, 5), bool))
    return body, np.array([np.flatnonzero(body[:, x]).max() if body[:, x].any() else -1 for x in range(m.shape[1])])


def tread_columns(rgba, gy, reach):
    """In a front view's tile, with the ground at row gy: the tread columns. Their body ends within `reach` px above
    the ground, and their lowest 30 body px are not the hull's blue-white (blue over red by 6 in a fifth of them or
    more: the belly between the treads). Gaps of 4 columns or less inside a run are joined, runs under 6 dropped."""
    m = rgba[..., 3] >= 128
    body, bot = tread_body(m)
    rgb = rgba[..., :3].astype(int)
    out = np.zeros(m.shape[1], bool)
    for x in np.flatnonzero((bot >= 0) & (gy - 1 - bot <= reach)):
        ys = np.flatnonzero(body[:, x])
        ys = ys[ys > ys.max() - 30]
        out[x] = np.mean(rgb[ys, x, 2] > rgb[ys, x, 0] + 6) < 0.2
    out = ndimage.binary_closing(out, np.ones(5, bool)) & (bot >= 0)
    lab, n = ndimage.label(out)
    for k in range(1, n + 1):
        if (lab == k).sum() < 6:
            out[lab == k] = False
    return out


def treads(rgba, tc, gy, cols, band=40):
    """The Siege Tank's tread fronts down to the ground (the user, 2026-11-04: "the tank still has a missing bottom
    treadmill part"; the carving loses where they wrap down to the floor). In each run of tread columns `cols`, a
    column's rows from 40 px above the run's median body bottom to its own body bottom are stretched down to row gy - 1
    (nearest row), so the plates continue a little taller and the drips are covered. The tile grows downward when it
    ends above the ground (its top-left, so its block grid, kept). Returns rgba, team mask and the pixels added."""
    m = rgba[..., 3] >= 128
    if gy > m.shape[0]:
        p = gy - m.shape[0]
        rgba, tc, m = np.pad(rgba, ((0, p), (0, 0), (0, 0))), np.pad(tc, ((0, p), (0, 0))), np.pad(m, ((0, p), (0, 0)))
    body, bot = tread_body(m)
    out, otc = rgba.copy(), tc.copy()
    add = np.zeros_like(m)
    lab, n = ndimage.label(cols & (bot >= 0))
    for k in range(1, n + 1):
        xs = np.flatnonzero(lab == k)
        top = int(np.median(bot[xs])) - band
        for x in xs:
            b = bot[x]
            if b >= gy - 1 or b <= top:
                continue
            dst = np.arange(max(top, 0), gy)
            src = top + np.round((dst - top) * (b - top) / (gy - 1 - top)).astype(int)
            ok = body[src, x]
            out[dst[ok], x] = rgba[src[ok], x]
            out[dst[ok], x, 3] = 255
            otc[dst[ok], x] = tc[src[ok], x]
            add[dst[ok & ~m[dst, x]], x] = True
    return out, otc, add


def dir_set(spec):
    """'0-3,13-16' -> {0, 1, 2, 3, 13, 14, 15, 16}"""
    out = set()
    for part in filter(None, spec.split(',')):
        lo, _, hi = part.partition('-')
        out.update(range(int(lo), int(hi or lo) + 1))
    return out


def tidy(rgba, tc, unsure, parts, hole=40, speck=30):
    """One frame's tile: rgba, team mask, the pixels dropped and the pixels added. parts: how many pieces of `speck` px
    or more the original frame has; the frame keeps that many of its largest (at least one) and no specks."""
    m = rgba[..., 3] >= 128
    u = ndimage.binary_dilation(unsure, SQ)  # the unsure part and its edge
    o = ndimage.binary_opening(np.pad(m, 2), SQ)[2:-2, 2:-2]
    keep = m & ~(~o & u)
    lab, n = ndimage.label(keep, SQ)
    if n > 1:
        sz = ndimage.sum_labels(keep, lab, range(1, n + 1))
        big = [k for k in np.argsort(sz)[::-1][:max(1, parts)] if sz[k] >= speck] or [int(np.argmax(sz))]
        keep = np.isin(lab, 1 + np.array(big))
    c = ndimage.binary_closing(np.pad(keep, 2), SQ)[2:-2, 2:-2]
    holes, nh = ndimage.label(ndimage.binary_fill_holes(c) & ~c)
    if nh:
        hs = ndimage.sum_labels(np.ones_like(holes), holes, range(1, nh + 1))
        c |= np.isin(holes, 1 + np.flatnonzero(hs <= hole))
    add = c & ~keep & u
    dropped = m & ~keep
    rgba, tc = rgba.copy(), tc.copy()
    if add.any():
        _, (iy, ix) = ndimage.distance_transform_edt(~keep, return_indices=True)
        rgba[add] = rgba[iy[add], ix[add]]
        rgba[add, 3] = 255
        tc[add] = tc[iy[add], ix[add]]
    rgba[dropped] = 0
    tc[dropped] = 0
    # what the game draws is alpha >= 128: stored as 0 or 255, so the re-encoding cannot lift a faint rim pixel into a speck
    drawn = keep | add
    rgba[..., 3] = np.where(drawn, 255, 0)
    rgba[~drawn, :3] = 0
    tc[~drawn] = 0
    return rgba, tc, dropped, add


def psnr(a, b, m):
    if not m.any():
        return float('inf')
    e = np.mean((a[m].astype(float) - b[m].astype(float)) ** 2)
    return float('inf') if e == 0 else 10 * np.log10(255.0 ** 2 / e)


if __name__ == '__main__':
    from eyelevel_anim import write_placed
    ap = argparse.ArgumentParser()
    ap.add_argument('original')
    ap.add_argument('eye')
    ap.add_argument('masks', help='unsure masks .npz, or "none" for piece/speck cleanup only')
    ap.add_argument('out')
    ap.add_argument('--visor', action='store_true', help="refill red pixels inside the green visor (the Firebat)")
    ap.add_argument('--rim-team', action='store_true', help='cap player-colour mask on the outermost outline ring (relief_eye.rim_team)')
    ap.add_argument('--hole', type=int, default=40, help='unsure holes up to this many px are closed')
    ap.add_argument('--no-slivers', action='store_true', help='the piece rule only: no unsure slivers dropped or gaps closed')
    ap.add_argument('--treads', type=int, default=0, help="tread columns ending within this many px of the ground stretched down to it (the Siege Tank: 26)")
    ap.add_argument('--tread-dirs', default='0-3,13-16', help='directions --treads applies to (the tread fronts face the viewer)')
    o = ap.parse_args()
    orig, e = Anim(o.original), Anim(o.eye)
    M = None if o.masks == 'none' else np.load(o.masks)
    os.makedirs(o.out, exist_ok=True)
    logf = open(os.path.join(o.out, 'log.txt'), 'w')
    def log(*x):
        line = ' '.join(str(v) for v in x)
        print(line, flush=True); logf.write(line + '\n'); logf.flush()
    ndir = len(e.frames) // 17 * 17
    tcl = 'teamcolor' in e.layers
    placed, touched, changed, hulls = [], set(), {}, {}
    drop_n = add_n = visor_n = cleaned = nomask = tread_n = 0
    tdirs = dir_set(o.tread_dirs)
    bottoms = sorted(f[3] + f[5] for f in e.frames)
    ground = bottoms[len(bottoms) // 2]  # the game's ground line (fp_assets.h: the median frame bottom, box rows)
    for i in range(len(e.frames)):
        x, y, xo, yo, w, h = e.frames[i]
        rgba = e.frame(i, 'diffuse', boxed=False)
        tc = e.frame(i, 'teamcolor', boxed=False)[..., 0] if tcl else np.zeros((h, w), np.uint8)
        key = 'f%d' % i
        if i < ndir:  # directional: unsure slivers and gaps where there is a mask, the piece rule everywhere
            unsure = M[key] if M is not None and key in M.files and M[key].shape == (h, w) and not o.no_slivers else np.zeros((h, w), bool)
            tread_add = np.zeros((h, w), bool)
            d = i % 17
            if o.treads and d in tdirs:  # before the piece rule
                f = i - d + (d if d >= 9 else 16 - d)  # the front view the tread columns are found in
                fcols = tread_columns(e.frame(f, 'diffuse', boxed=False), ground - e.frames[f][3], o.treads)
                cols = np.zeros(w, bool)
                for c in np.flatnonzero(fcols):  # the same box columns in this tile
                    if 0 <= e.frames[f][2] + c - xo < w:
                        cols[e.frames[f][2] + c - xo] = True
                rgba, tc, tread_add = treads(rgba, tc, ground - yo, cols)
                tread_n += int(tread_add.sum())
                if rgba.shape[0] > h:  # the tile grew down to the ground
                    unsure = np.pad(unsure, ((0, rgba.shape[0] - h), (0, 0)))
            nomask += not unsure.any()
            rgba, tc, dropped, add = tidy(rgba, tc, unsure, pieces(orig.frame(i, 'diffuse')[..., 3] >= 128), o.hole)
            if o.rim_team:
                from relief_eye import rim_team
                tc = rim_team(tc, rgba[..., 3] >= 128)
            add |= tread_add & ~dropped
            nv = 0
            if o.visor:
                rgba, nv, hulls[i] = refill_visor(rgba)
            cleaned += 1; drop_n += int(dropped.sum()); add_n += int(add.sum()); visor_n += nv
            if dropped.any() or add.any() or nv:
                touched.add(i)
            changed[i] = ndimage.binary_dilation(dropped | add | np.pad(np.any(rgba[:h, :, :3] != e.frame(i, 'diffuse', boxed=False)[..., :3], -1),
                                                                       ((0, rgba.shape[0] - h), (0, 0))), SQ)[:h]
        # every frame keeps its tile as it was (not cropped again): the same 4x4 DXT blocks, so the pixels this tool left
        # alone re-encode as they were
        placed.append((xo - e.box_w / 2.0, yo - e.box_h / 2.0, rgba, tc))
    path = os.path.join(o.out, os.path.basename(o.eye))
    back = write_placed(e, placed, path, e.tilt10 / 10.0)
    # DXT mixes a block's colours: the frames whose decoded visor has red again inside the hull found before encoding are
    # refilled there from what the file holds and written again (up to 4 rounds)
    for rnd in range(4 if o.visor else 0):
        again = [i for i in range(ndir) if hulls.get(i) is not None and hulls[i].any()
                 and visor(back.frame(i, 'diffuse', boxed=False), 10, hull=hulls[i])[2].any()]
        if not again:
            break
        for i in again:
            x, y, xo, yo, w, h = back.frames[i]
            held = back.frame(i, 'diffuse', boxed=False)
            rgba, nv, _ = refill_visor(held, hulls[i])
            visor_n += nv
            changed[i] = changed.get(i, np.zeros((h, w), bool)) | ndimage.binary_dilation(np.any(rgba[..., :3] != held[..., :3], -1), SQ)
            placed[i] = (xo - back.box_w / 2.0, yo - back.box_h / 2.0, rgba, placed[i][3])
        log('visor round %d: %d frames refilled again' % (rnd + 1, len(again)))
        back = write_placed(e, placed, path, e.tilt10 / 10.0)
    # what the re-encoding did to the pixels this tool left alone (drawn, not changed or next to a change; boxed, so
    # placement counts), over 40 frames spread through the file
    def kept(i):
        a, b = e.frame(i, 'diffuse'), back.frame(i, 'diffuse')
        m = a[..., 3] >= 128
        if i in changed:
            x, y, xo, yo, w, h = e.frames[i]
            m[yo:yo + h, xo:xo + w] &= ~changed[i]
        return psnr(a[..., :3], b[..., :3], m)
    ps = [kept(i) for i in range(0, len(e.frames), max(1, len(e.frames) // 40))]
    log('%s: %d frames, %d cleaned (%d without a mask: pieces only; %d changed): %d px dropped, %d px added%s; box %dx%d (was %dx%d)'
        % (os.path.basename(o.eye), len(e.frames), cleaned, nomask, len(touched), drop_n, add_n,
           (', %d visor px refilled' % visor_n if o.visor else '') + (', %d tread px filled' % tread_n if o.treads else ''),
           back.box_w, back.box_h, e.box_w, e.box_h))
    log('pixels left alone, re-encoded: PSNR %.1f dB median, %.1f dB lowest (%d frames sampled)'
        % (float(np.median(ps)), float(min(ps)), len(ps)))
