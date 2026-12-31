"""An eye-level version of a unit's HD sprite drawn from its SC Evo mod model, for units whose art does not turn (the
Dragoon: StarCraft draws its body facing the camera in every direction, so in first person it sidesteps).

The model is fitted once to the original's front view (stand pose, direction 16, the sprite camera TILT degrees down):
its turn, size and height by outline IoU, its origin kept on the unit's point (fit_front). Every directional pose group
then takes the model posed by its own animation at the matching phase of the unit's animation script (iscript.bin):
Init's groups the model's Stand, Walking's its Walk, GndAttkInit's its Attack (up to --attack-ms), the k-th of n groups
at k/n of the sequence. Each is drawn at ELEV degrees (default 0: level) in the 17 directions, turned to each heading,
orthographic, SS x SS supersampled:
- colours: the mod's textures recoloured to the sprite's palette (trellis_compose.colour_map, learnt where the sprite
  camera sees the fitted model against the original's front frame; --gold as for the Protoss buildings, off by
  default: lit, the Dragoon reads closest without), lit as the game lights its models (0.55 + 0.6 max(0, n.L), L the
  game's light read in the camera's axes: --light), glow textures added after lighting;
- team colour: the textures' alpha (255 - alpha, as fp_render.h reads SC2 models), its areas given the lightness of the
  original's team areas and their strength scaled to full at the median (the mod's are dark and half strength; the
  game tints by lightness), the rim cleared (relief_eye.rim_team);
- the attack's charge glow: the original's (the largest blob of its emissive layer over GLOW_MIN, with 2 px of halo),
  carried by the front-most model point under it in the front view, drawn over the body (a light, as the original
  draws it) in the directions within GLOW_DIRS of facing the viewer.
Frames that are not directional (deaths) stay the original's.

    model_anim.py ANIM MODEL.m3 OUT_DIR [--tilt 36] [--axis 0] [--elev 0] [--light 0.55,0.6] [--gold 1.6,6]
                  [--attack-ms MS] [--groups G,G,...] [--jobs J]
ANIM: the original (extracted .../anim/main_NNN.anim, its image id NNN; iscript.bin and arr/ beside anim/). MODEL: the
.m3 under the mod's asset root (Base.SC2Assets). Writes OUT_DIR/main_NNN.anim, OUT_DIR/sheet.png (every group's 17
directions), OUT_DIR/log.txt; with --groups only a preview sheet of those groups (OUT_DIR/preview.png). Needs
build/m3_obj (make build/m3_obj). Run with the venv python (numpy, scipy, trimesh, cv2, Pillow)."""
import argparse
import os
import struct
import subprocess
from multiprocessing import Pool
import numpy as np
from PIL import Image
from scipy import ndimage
from anim import Anim
from views import camera
from m3_pose import M3, sequences, skinned, seq_range, pose_at
from mod_unit import solid_points, place, outline_iou
from relief_eye import rim_team
from eyelevel_anim import write_placed, contact_sheet, crop

HERE = os.path.dirname(os.path.abspath(__file__))
M3_OBJ = os.path.join(HERE, '..', '..', 'build', 'm3_obj')
SS = 2          # supersampling per axis
PAD = 96        # canvas margin around the original's box (HD px)
GLOW_MIN = 120  # emissive level marking the attack's charge glow (a dim rim light reaches 40-100 all round)
GLOW_DIRS = 4    # the glow (on the core's front) is drawn in the directions within this many steps of facing the viewer
L_GAME = (-0.35, 0.55, 0.76)  # fp_render.h's model light (x east, y south, up): read as (left, toward the camera, up)
SEQ_OF = {'Init': 'Stand', 'Walking': 'Walk', 'GndAttkInit': 'Attack'}


# ---- the unit's animation script ----

# iscript.bin operand layouts per opcode (OpenBW's load_iscript_bin): 2 = u16, 1 = u8, b = u16 branch, j = jump,
# e = end, v = u8 count + u16s. Also read by anim_frames.py.
ISCRIPT_OPS = {0: '2', 1: '2', 2: '1', 3: '1', 4: '11', 5: '1', 6: '11', 7: 'j', 8: '211', 9: '211', 10: '2', 11: '2',
               12: '', 13: '211', 14: '211', 15: '211', 16: '211', 17: '211', 18: '2', 19: '211', 20: '211', 21: '21',
               22: 'e', 23: '1', 24: '2', 25: 'v', 26: '22', 27: '', 28: 'v', 29: '', 30: '1b', 31: '1', 32: '1',
               33: '', 34: '1', 35: '1', 36: '1', 37: '1', 38: '', 39: '', 40: '1', 41: '1', 42: '', 43: '1', 44: '1',
               45: '', 46: '', 47: '', 48: '', 49: '1', 50: '', 51: '', 52: '1', 53: 'b', 54: '', 55: '2', 56: '1',
               57: 'b', 58: '2b', 59: '22b', 60: '22b', 61: '11', 62: '', 63: 'b', 64: '2', 65: '1', 66: '211', 67: '',
               68: ''}


def script_groups(ex, image):
    """Init / Walking / GndAttkInit -> the directional groups their code plays, in order (each frame // 17 once;
    GndAttkInit up to where it turns back), the ticks it waits per pass and the px its `move`s take the unit per pass
    (Walking: one cycle; the Dragoon's walk is moved by its script, its flingy's top speed is unused)."""
    im = open(os.path.join(ex, 'arr/images.dat'), 'rb').read()
    want = struct.unpack_from('<999I', im, 999 * 10)[image]
    raw = open(os.path.join(ex, 'scripts/iscript.bin'), 'rb').read()
    ops = ISCRIPT_OPS
    p = struct.unpack_from('<I', raw, 0)[0]
    while True:
        sid, addr = struct.unpack_from('<hH', raw, p)
        p += 4
        if sid == -1:
            raise ValueError('image %d has no iscript' % image)
        if sid == want:
            break
    highest = struct.unpack_from('<I', raw, addr + 4)[0]
    starts = struct.unpack_from('<%dH' % ((highest + 2) & ~1), raw, addr + 8)
    out = {}
    for name, a in (('Init', 0), ('GndAttkInit', 2), ('AirAttkInit', 3), ('Walking', 11)):
        pc, seen, groups, ticks, moved = starts[a] if a < len(starts) else 0, set(), [], 0, 0
        while pc and pc not in seen:
            seen.add(pc)
            op = raw[pc]
            pc += 1
            if op == 0:  # playfram
                g = struct.unpack_from('<H', raw, pc)[0] // 17
                if name == 'GndAttkInit' and groups and g < groups[-1]:
                    break  # the attack turning back
                if g not in groups:
                    groups.append(g)
            elif op == 5:  # wait
                ticks += raw[pc]
            elif op == 6:  # waitrand: the shorter wait
                ticks += raw[pc]
            elif op == 41:  # move
                moved += raw[pc]
            if ops[op] == 'e':
                break
            for c in ops[op]:
                if c == 'j':
                    pc = struct.unpack_from('<H', raw, pc)[0]
                elif c in '2b':
                    pc += 2
                elif c == '1':
                    pc += 1
                elif c == 'v':
                    pc += 1 + 2 * raw[pc]
        out[name] = (groups, ticks, moved)
    return out


# ---- the model ----

class Model:
    """The OBJ m3_obj writes (rest pose, vertex order as the .m3) with its batches' flags and textures."""
    def __init__(self, prefix):
        V, UV, F, ftex, fglow, fmult, fat, f2s = [], [], [], [], [], [], [], []
        cur, glow, mult, at, two = 0, -1, 0.0, False, False
        for line in open(prefix + '.obj'):
            w = line.split()
            if not w:
                continue
            if w[0] == 'v':
                V.append([float(x) for x in w[1:4]])
            elif w[0] == 'vt':
                UV.append([float(x) for x in w[1:3]])
            elif w[0] == 'usemtl':
                cur, glow, mult, at, two = int(w[1][1:]), -1, 0.0, False, False
            elif w[:2] == ['#', 'glow']:
                glow, mult = int(w[2][1:]), float(w[3])
            elif w[:2] == ['#', 'alphatest']:
                at = True
            elif w[:2] == ['#', 'twosided']:
                two = True
            elif w[0] == 'f':
                F.append([int(t.split('/')[0]) - 1 for t in w[1:4]])
                ftex.append(cur); fglow.append(glow); fmult.append(mult); fat.append(at); f2s.append(two)
        self.V, self.UV, self.F = np.array(V), np.array(UV), np.array(F)
        self.ftex, self.fglow, self.fmult = np.array(ftex), np.array(fglow), np.array(fmult)
        self.fat, self.f2s = np.array(fat), np.array(f2s)
        self.tex, self.alpha = {}, {}
        for t in sorted(set(ftex) | (set(fglow) - {-1})):
            if t < 0:
                self.tex[t] = np.full((2, 2, 3), 120, np.uint8)
                continue
            self.tex[t] = np.asarray(Image.open('%s_t%d.ppm' % (prefix, t)).convert('RGB'))
            a = '%s_t%d_alpha.pgm' % (prefix, t)
            if os.path.exists(a):
                self.alpha[t] = np.asarray(Image.open(a).convert('L'))
        # vertices at one place share a normal (UV seams split them)
        _, self.weld = np.unique(np.round(self.V, 5), axis=0, return_inverse=True)
        self.weld = self.weld.ravel()


def normals(P, F, weld):
    """Per-vertex normals of the posed mesh: area-weighted face normals, summed over welded vertices."""
    n = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]])
    acc = np.zeros((weld.max() + 1, 3))
    for k in range(3):
        np.add.at(acc, weld[F[:, k]], n)
    N = acc[weld]
    return N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)


def render(mdl, Pw, elev, heading, W, H, ox, oy, tex, light=(0.55, 0.6), lit=True):
    """The placed model (Pw: HD px, model frame) drawn orthographically from `elev` with the unit turned to `heading`
    on a W x H canvas whose box-centre point is (ox, oy). tex: texture index -> RGB (recoloured or own). Returns the
    canvas at SS x SS: rgb (float), drawn mask, team strength 0..1, depth (inf where empty)."""
    R = camera(elev, heading)
    p = Pw @ R.T
    X, Y, Z = (p[:, 0] + ox) * SS, (p[:, 1] + oy) * SS, p[:, 2]
    shade = np.ones(len(Pw))
    if lit:
        # the game's light in the camera's axes (rows of R: right, down, into the screen)
        Lc = np.array([L_GAME[0], -L_GAME[2], -L_GAME[1]])
        Lc /= np.linalg.norm(Lc)
        Nc = normals(Pw, mdl.F, mdl.weld) @ R.T
        shade = light[0] + light[1] * np.maximum(0.0, Nc @ Lc)
    w, h = W * SS, H * SS
    rgb = np.zeros((h, w, 3)); team = np.zeros((h, w)); zb = np.full((h, w), np.inf)
    F, UV = mdl.F, mdl.UV
    x0, y0, x1, y1 = X[F[:, 0]], Y[F[:, 0]], X[F[:, 1]], Y[F[:, 1]]
    x2, y2 = X[F[:, 2]], Y[F[:, 2]]
    area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
    keep = (np.abs(area) > 1e-9) & (mdl.f2s | (area < 0))  # front faces wind this way on screen (y down)
    for i in np.flatnonzero(keep):
        a, b, c = F[i]
        bx0, bx1 = max(int(np.floor(min(X[a], X[b], X[c]))), 0), min(int(np.ceil(max(X[a], X[b], X[c]))), w - 1)
        by0, by1 = max(int(np.floor(min(Y[a], Y[b], Y[c]))), 0), min(int(np.ceil(max(Y[a], Y[b], Y[c]))), h - 1)
        if bx1 < bx0 or by1 < by0:
            continue
        gx, gy = np.meshgrid(np.arange(bx0, bx1 + 1) + 0.5, np.arange(by0, by1 + 1) + 0.5)
        A = area[i]
        wa = ((X[b] - gx) * (Y[c] - gy) - (X[c] - gx) * (Y[b] - gy)) / A
        wb = ((X[c] - gx) * (Y[a] - gy) - (X[a] - gx) * (Y[c] - gy)) / A
        wc = 1 - wa - wb
        ins = (wa >= -1e-9) & (wb >= -1e-9) & (wc >= -1e-9)
        if not ins.any():
            continue
        z = wa * Z[a] + wb * Z[b] + wc * Z[c]
        sub = zb[by0:by1 + 1, bx0:bx1 + 1]
        ins &= z < sub
        if not ins.any():
            continue
        u = (wa * UV[a, 0] + wb * UV[b, 0] + wc * UV[c, 0])[ins]
        v = (wa * UV[a, 1] + wb * UV[b, 1] + wc * UV[c, 1])[ins]
        t = mdl.ftex[i]
        T = tex[t]
        tx = np.floor(u * T.shape[1]).astype(int) % T.shape[1]  # nearest texel, wrapping, as M3Texture::sample
        ty = np.floor(v * T.shape[0]).astype(int) % T.shape[0]
        col = T[ty, tx].astype(np.float64)
        k = np.zeros(len(u))
        if t in mdl.alpha:
            al = mdl.alpha[t][ty, tx].astype(np.float64)
            if mdl.fat[i]:
                ok = al >= 128
                yy, xx = np.nonzero(ins)
                ins[yy[~ok], xx[~ok]] = False
                col, u, v, al = col[ok], u[ok], v[ok], al[ok]
                tx, ty = tx[ok], ty[ok]
                k = np.zeros(len(u))
            else:
                k = 1.0 - al / 255.0
        if not ins.any():
            continue
        s = (wa * shade[a] + wb * shade[b] + wc * shade[c])[ins]
        col = col * s[:, None]
        g = mdl.fglow[i]
        if g >= 0:  # glow: added after lighting
            G = mdl.tex[g]
            col = col + G[ty % G.shape[0], tx % G.shape[1]].astype(np.float64) * min(2.0, max(0.0, mdl.fmult[i]))
        sub[ins] = z[ins]
        rgb[by0:by1 + 1, bx0:bx1 + 1][ins] = col
        team[by0:by1 + 1, bx0:bx1 + 1][ins] = k
    return rgb, np.isfinite(zb), team, zb


def reduce(rgb, drawn, team):
    """SS x SS -> one pixel: drawn where at least half is covered, colour and team strength averaged over the covered."""
    h, w = drawn.shape[0] // SS, drawn.shape[1] // SS
    blk = lambda a: a.reshape(h, SS, w, SS, *a.shape[2:]).swapaxes(1, 2).reshape(h, w, SS * SS, *a.shape[2:])
    m, c, t = blk(drawn), blk(rgb), blk(team)
    n = m.sum(2)
    col = (c * m[..., None]).sum(2) / np.maximum(n, 1)[..., None]
    tk = (t * m).sum(2) / np.maximum(n, 1)
    on = n * 2 >= SS * SS
    rgba = np.zeros((h, w, 4), np.uint8)
    rgba[..., :3] = np.clip(col + 0.5, 0, 255).astype(np.uint8)
    rgba[..., 3] = np.where(on, 255, 0)
    rgba[~on, :3] = 0
    tc = np.where(on, np.clip(tk * 255 + 0.5, 0, 255), 0).astype(np.uint8)
    # specks: pieces under 30 px apart from the main one (a thin part the reduction splits), as relief_eye.clean
    lab, n = ndimage.label(on, np.ones((3, 3)))
    if n > 1:
        sizes = ndimage.sum_labels(np.ones_like(lab), lab, range(1, n + 1))
        small = np.isin(lab, 1 + np.flatnonzero(sizes < 30))
        on &= ~small; rgba[small] = 0; tc[small] = 0
    return rgba, rim_team(tc, on)


def tinted(rgba, tc, pc=(244, 4, 4)):
    """As the game draws a sprite for a red player (fp_render.h): toward the player colour by the team mask, keeping the
    lightness; on black where not drawn. For the pictures this tool writes to look at."""
    c = rgba[..., :3].astype(np.float64); k = tc[..., None] / 255.0
    lum = (c @ np.array([0.3, 0.59, 0.11]))[..., None] / 255.0 * 1.6
    out = c * (1 - k) + np.array(pc, np.float64) * lum * k
    out[rgba[..., 3] < 128] = 0
    return np.clip(out + 0.5, 0, 255).astype(np.uint8)


# ---- per group ----

class Setup:
    """Everything a group's job needs, picklable (built once in the main process)."""
    pass


def find_under_verts(V0, F, zmax, rmax):
    """Identify welded mesh components in rest Stand pose lying below zmax and inside radius rmax."""
    from scipy.sparse import csr_matrix
    from scipy.sparse.csgraph import connected_components
    keys = np.round(V0 * 1000.0).astype(np.int64)
    _, inv = np.unique(keys, axis=0, return_inverse=True)
    n_u = int(inv.max()) + 1
    F_u = inv[F]
    rows = np.concatenate([F_u[:, 0], F_u[:, 1], F_u[:, 2], F_u[:, 1], F_u[:, 2], F_u[:, 0]])
    cols = np.concatenate([F_u[:, 1], F_u[:, 2], F_u[:, 0], F_u[:, 0], F_u[:, 1], F_u[:, 2]])
    n_cc, labels = connected_components(csr_matrix((np.ones(len(rows)), (rows, cols)), shape=(n_u, n_u)), directed=False)
    v_cc = labels[inv]
    mask = np.zeros(len(V0), dtype=bool)
    for cid in range(n_cc):
        m = v_cc == cid
        pts = V0[m]
        if pts[:, 2].max() < zmax and np.hypot(pts[:, 0], pts[:, 1]).max() < rmax:
            mask |= m
    return mask


def apply_mesh_adjust(V, S):
    """Apply optional underside-component shrink/lift and per-axis scaling to posed vertices."""
    if S.under_mask is not None and S.under_mask.any():
        V = V.copy()
        pz, sc, lift = S.under_params
        piv = np.array([0.0, 0.0, pz])
        V[S.under_mask] = piv + (V[S.under_mask] - piv) * sc + np.array([0.0, 0.0, lift])
    return V * S.axis_scale[None, :]


def group_job(job):
    S, g = job
    f = M3(S.m3)
    mdl = Model(S.prefix)
    mdl.alpha = S.alpha
    seq, tm = S.pose_of[g]
    A, I = pose_at(f, seq, tm)
    Pw = place(apply_mesh_adjust(skinned(f, A, I), S), S.yaw, S.scale, S.t)
    a = Anim(S.anim)
    glow = S.glow.get(g)
    frames = []
    for d in range(17):
        rgb, drawn, team, zb = render(mdl, Pw, S.elev, d * 360.0 / 32, S.W, S.H, S.ox, S.oy, S.tex, S.light)
        rgba, tc = reduce(rgb, drawn, team)
        if glow is not None and d >= 16 - GLOW_DIRS:  # the original's charge glow, on the front: facing the viewer
            p = Pw[S.glow_vertex] @ camera(S.elev, d * 360.0 / 32).T  # the vertex under the glow, posed
            cx, cy = p[0] + S.ox, p[1] + S.oy
            gr = glow[0]  # a light: drawn over the body, as the original draws it
            x0, y0 = int(round(cx - gr.shape[1] / 2.0)), int(round(cy - gr.shape[0] / 2.0))
            ys, xs = np.nonzero(gr[..., 3] > 0)
            ty, tx = ys + y0, xs + x0
            ok = (ty >= 0) & (tx >= 0) & (ty < rgba.shape[0]) & (tx < rgba.shape[1])
            rgba[ty[ok], tx[ok]] = gr[ys[ok], xs[ok]]
            tc[ty[ok], tx[ok]] = 0
        x0, y0, r, t = crop(rgba, tc)
        frames.append((x0 - (S.ox - S.axis), y0 - S.oy, r, t))  # relative to the box centre
    return g, frames


# ---- main ----

def fit_front(P, mask, tilt, axis, bw, bh, log, force_yaw=None):
    """Turn, size and height of the model (points P, model units, z up), its origin kept on the unit's point (the turning
    axis: the box centre column + axis), so its outline through the sprite camera from the front (direction 16) covers
    the original's front view. Start: size from heights or widths, facing the camera or away (the better, or force_yaw);
    then a coordinate search."""
    rows, cols = np.nonzero(mask)
    R = camera(tilt, 16 * 360.0 / 32)
    def score(yaw, s, tz, step=2):
        return outline_iou(place(P, yaw, s, np.array([0.0, 0.0, tz])), [mask], tilt, axis, bw, bh, step, dirs=[16])
    best = None
    yaws = (float(force_yaw),) if force_yaw is not None else (0.0, 180.0)
    for yaw in yaws:
        p = place(P, yaw, 1.0, np.zeros(3)) @ R.T
        sh = (rows.max() - rows.min() + 1) / max(np.ptp(p[:, 1]), 1e-9)
        sw = (cols.max() - cols.min() + 1) / max(np.ptp(p[:, 0]), 1e-9)
        for s in (sh, sw, 0.5 * (sh + sw)):
            p2 = place(P, yaw, s, np.zeros(3)) @ R.T
            dv = (rows.max() + 0.5 - bh / 2.0) - p2[:, 1].max()
            tz = -dv / np.cos(np.radians(tilt))
            v = score(yaw, s, tz, 3)
            if best is None or v > best[0]:
                best = [v, yaw, s, tz]
    log('fit: start yaw %.0f, scale %.1f HD px per unit, IoU %.3f' % (best[1], best[2], best[0]))
    v, yaw, s, tz = best
    for rnd in range(4):
        steps = ((2, 0.04 * s), (3, 4.0)) if force_yaw is not None else ((1, 8.0), (2, 0.04 * s), (3, 4.0))
        for k, h in steps:
            hh = h / 2 ** rnd
            for sign in (-1, 1):
                while True:
                    cand = [v, yaw, s, tz]
                    cand[k] += sign * hh
                    vc = score(*cand[1:])
                    if vc > v + 1e-4:
                        v, yaw, s, tz = vc, cand[1], cand[2], cand[3]
                    else:
                        break
    log('fit: yaw %.1f, scale %.1f HD px per unit, height %+.1f HD px, outline IoU %.3f' % (yaw, s, tz, v))
    return yaw, s, np.array([0.0, 0.0, tz]), v


def find_seq(names, want):
    """Exact sequence name, else prefix match (e.g. 'Attack 01'), else 'Stand' / first sequence."""
    if want in names:
        return names.index(want)
    for i, n in enumerate(names):
        if n.startswith(want):
            return i
    if want != 'Stand':
        return find_seq(names, 'Stand')
    return 0


def parse_seq_spec(names, f, spec):
    """Parse 'SeqName' or 'SeqName@FRAC' (FRAC in [0, 1]) into (seq_index, time_ms)."""
    if '@' in spec:
        sname, frac = spec.rsplit('@', 1)
        frac = float(frac)
    else:
        sname, frac = spec, 0.0
    k = find_seq(names, sname)
    t0, t1 = seq_range(f, k)
    return k, t0 + (t1 - t0) * frac


def fit_and_colours(S, mdl, f, a, log, init_g=0, force_yaw=None, scale_mul=1.0, fit_seq='Stand@0', tex_rgba=None, lit_match=False):
    """The fit on the original's front view (Init group, direction 16) and the recolour learnt there."""
    names = sequences(f)
    fit_k, fit_tm = parse_seq_spec(names, f, fit_seq)
    V_raw = skinned(f, *pose_at(f, fit_k, fit_tm))
    if S.shrink_under is not None:
        zmax, rmax, pz, sc, lift = S.shrink_under
        S.under_mask = find_under_verts(V_raw, mdl.F, zmax, rmax)
        S.under_params = (pz, sc, lift)
        log('shrink-under: %d/%d verts (z<%.2f, r<%.2f) scaled %.2f around z=%.2f lift %+.2f'
            % (int(S.under_mask.sum()), len(V_raw), zmax, rmax, sc, pz, lift))
    else:
        S.under_mask = None
        S.under_params = None
    V0 = apply_mesh_adjust(V_raw, S)
    S.rest_stand = V0
    h = np.ptp(V0[:, 2])
    front_i = init_g * 17 + 16 if init_g * 17 + 16 < len(a.frames) else 16
    front = a.frame(front_i)  # stand pose, direction 16: the body facing the sprite camera
    mask = front[..., 3] >= 128
    S.yaw, S.scale, S.t, iou = fit_front(solid_points(V0, mdl.F, h / 60), mask, S.tilt, S.axis, a.box_w, a.box_h, log, force_yaw=force_yaw)
    if scale_mul != 1.0:
        S.scale *= scale_mul
        log('fit: scale_mul %.2f -> scale %.1f HD px per unit' % (scale_mul, S.scale))
    S.fit_iou = iou
    # the recolour: the model's own colours (unlit) where the sprite camera sees it, against the original's there
    Pw = place(V0, S.yaw, S.scale, S.t)
    own = {t: mdl.tex[t] for t in mdl.tex}
    ox, oy = a.box_w / 2.0 + S.axis, a.box_h / 2.0
    rgb, drawn, team, zb = render(mdl, Pw, S.tilt, 16 * 360.0 / 32, a.box_w, a.box_h, ox, oy, own, lit=False)
    rgba_m, tc_m = reduce(rgb, drawn, team)
    tc_o = a.frame(front_i, 'teamcolor')[..., 0] if 'teamcolor' in a.layers else np.zeros(mask.shape, np.uint8)
    both = mask & (rgba_m[..., 3] > 0) & (tc_o < 64) & (tc_m < 64)
    iou_draw = (mask & (rgba_m[..., 3] > 0)).sum() / max(1, (mask | (rgba_m[..., 3] > 0)).sum())
    log('front view: model drawn over the original, outline IoU %.3f; %d px for the recolour' % (iou_draw, both.sum()))
    glows = set(mdl.fglow) - {-1}
    if tex_rgba is not None:
        custom = np.array(Image.open(tex_rgba).convert('RGBA'))
        S.tex = {t: (np.zeros_like(T) if t in glows else (custom[..., :3] if t == 0 else T)) for t, T in mdl.tex.items()}
        S.alpha = dict(mdl.alpha)
        S.alpha[0] = custom[..., 3]
        log('custom RGBA texture loaded for t0 (%dx%d), glow textures zeroed' % (custom.shape[1], custom.shape[0]))
    else:
        from trellis_compose import colour_map
        target_front = front[..., :3].astype(np.float64)
        light_div = 1.0
        if lit_match:
            # Divide out the model's lighting factor so rendering S.tex with lit=True matches Remastered brightness
            white = {t: np.full_like(T, 200) for t, T in mdl.tex.items()}
            wrgb, wdr, wt, _ = render(mdl, Pw, S.tilt, 16 * 360.0 / 32, a.box_w, a.box_h, ox, oy, white, S.light, lit=True)
            wrgba, _ = reduce(wrgb, wdr, wt)
            lmap = np.clip(wrgba[..., 0].astype(np.float64) / 200.0, 0.55, 1.25)
            target_front = np.clip(target_front / lmap[..., None], 0.0, 255.0)
            light_div = float(np.median(lmap[both])) if both.any() else 0.80
            log('lit-match: compensating front lighting (median factor %.2f)' % light_div)
        cmap = colour_map(rgba_m[both][:, :3], target_front[both].astype(np.uint8), gold=S.gold)
        S.tex = {t: (cmap(T) if t not in glows else T) for t, T in mdl.tex.items()}
        # the team areas: the game tints them by their lightness (fp_render.h), and the original's are light grey (white in
        # its diffuse), the mod's dark: their lightness quantile-mapped onto the original's team areas', as grey
        lum = lambda c: c[..., 0] * 0.3 + c[..., 1] * 0.59 + c[..., 2] * 0.11
        ref = np.clip(lum(front[(tc_o > 128) & mask][:, :3].astype(np.float64)) / (light_div if lit_match else 1.0), 0.0, 255.0)
        q = np.linspace(0, 100, 101)
        S.alpha = dict(mdl.alpha)
        for t, al in mdl.alpha.items():
            if t in glows or t not in S.tex or len(ref) < 50:
                continue
            T = S.tex[t].astype(np.float64)
            k = 1.0 - al / 255.0
            team = k > 0.25
            if team.sum() < 50:
                continue
            L = lum(T)
            g = np.interp(L[team], np.percentile(L[team], q), np.percentile(ref, q))
            T[team] = g[:, None]
            S.tex[t] = np.clip(T + 0.5, 0, 255).astype(np.uint8)
            log('team areas of t%d: %d texels, lightness %.0f -> %.0f (the original\'s team areas)' % (t, team.sum(), np.median(L[team]), np.median(g)))
            # and their strength: the mod marks them at part strength (half of 1 - alpha), the original at full; scaled
            # so their median is full, as in the original (in-game, the mod's own models stay as the mod has them)
            gain = min(4.0, 1.0 / max(np.median(k[team]), 0.25))
            S.alpha[t] = np.clip(255 - (255.0 - al) * gain + 0.5, 0, 255).astype(np.uint8)
            log('team strength of t%d: median %.2f, times %.2f' % (t, np.median(k[team]), gain))
    mdl.alpha = S.alpha
    S.zb_front, S.ox_f, S.oy_f = zb, ox, oy
    # to look at: the recoloured textures; the front view: original | the model's own colours | recoloured and lit
    for t, T in S.tex.items():
        Image.fromarray(T).save(os.path.join(S.out, 'recoloured_t%d.png' % t))
    rgb, drawn, team, _ = render(mdl, Pw, S.tilt, 16 * 360.0 / 32, a.box_w, a.box_h, ox, oy, S.tex, S.light)
    lit, lit_tc = reduce(rgb, drawn, team)
    Image.fromarray(np.concatenate([tinted(front, tc_o), tinted(rgba_m, tc_m), tinted(lit, lit_tc)], 1)).save(
        os.path.join(S.out, 'front.png'))
    return front, rgba_m


def attack_glow(S, mdl, a, groups, log):
    """The original's charge glow per attack group (direction 16: one picture for every direction) and the model
    point that carries it: the front view's surface under the glow's centre in the last attack pose that has one."""
    S.glow = {}
    if 'emissive' not in a.layers:
        return
    for g in groups:
        e = a.frame(g * 17 + 16, 'emissive')[..., :3].max(2)
        fr = a.frame(g * 17 + 16)
        lab, n = ndimage.label((e > GLOW_MIN) & (fr[..., 3] >= 128))
        if n == 0:
            continue
        sizes = ndimage.sum_labels(np.ones_like(lab), lab, range(1, n + 1))
        m = ndimage.binary_dilation(lab == 1 + int(np.argmax(sizes)), iterations=2) & (fr[..., 3] >= 128)  # its halo
        if m.sum() < 8:
            continue
        ys, xs = np.nonzero(m)
        y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
        gr = np.zeros((y1 - y0, x1 - x0, 4), np.uint8)
        gr[m[y0:y1, x0:x1]] = fr[y0:y1, x0:x1][m[y0:y1, x0:x1]]
        gr[m[y0:y1, x0:x1], 3] = 255
        S.glow[g] = (gr, (y0, x0))
    if not S.glow:
        return
    gl = max(S.glow, key=lambda g: (S.glow[g][0][..., 3] > 0).sum())
    gr, (y0, x0) = S.glow[gl]
    cy, cx = y0 + gr.shape[0] / 2.0, x0 + gr.shape[1] / 2.0
    # the stand model's nearest surface under that point in the sprite camera: its vertex nearest the ray
    R = camera(S.tilt, 16 * 360.0 / 32)
    Pw = place(S.rest_stand, S.yaw, S.scale, S.t)
    p = Pw @ R.T
    du, dv = p[:, 0] + S.ox_f - cx, p[:, 1] + S.oy_f - cy
    near = np.hypot(du, dv) < 6
    cand = np.flatnonzero(near) if near.any() else np.argsort(np.hypot(du, dv))[:20]
    # of the points under it, the front-most (nearest a level camera in front): the ray from above also meets the
    # body's top edge, which pokes out in side views
    j = cand[np.argmin((Pw[cand] @ camera(0.0, 16 * 360.0 / 32).T)[:, 2])]
    S.glow_vertex = j
    log('attack glow: %d groups (%s), carried by vertex %d (%.0f, %.0f px in the front view)'
        % (len(S.glow), ','.join(map(str, sorted(S.glow))), j, p[j, 0] + S.ox_f, p[j, 1] + S.oy_f))


def foot_travel(S, f, walk, n, log, moved, ticks):
    """How far the model's lowest foot moves against the body over one Walk cycle (sampled at the n script poses: the
    stride, which a walk advances the body by), against the unit's own travel per cycle (its script's moves): game px."""
    a, b = seq_range(f, walk)
    Ps = [place(skinned(f, *pose_at(f, walk, a + (b - a) * k / n)), S.yaw, S.scale, S.t) for k in range(n)]
    j = int(np.argmin(Ps[0][:, 2]))
    xy = np.array([P[j, :2] for P in Ps])
    span = max(np.hypot(*(p - q)) for p in xy for q in xy)
    log('walk: its lowest point (what stands on the ground) moves %.1f game px against the body per cycle; the unit travels %d (in %d ticks)'
        % (span / 4.0, moved, ticks))


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('anim')
    ap.add_argument('m3')
    ap.add_argument('out')
    ap.add_argument('--tilt', type=float, default=36.0, help="the original art's camera, degrees down (the Dragoon: 36)")
    ap.add_argument('--axis', type=float, default=0.0)
    ap.add_argument('--elev', type=float, default=0.0, help='the eye-level camera, degrees down (0: level)')
    ap.add_argument('--light', default='0.55,0.6', help='ambient,diffuse of the game light (fp_render.h: 0.55,0.6)')
    ap.add_argument('--gold', default='none', help='colour_map gold (GAIN,DARKEN; the Protoss buildings 1.6,6; lit, the Dragoon reads closest without: none)')
    ap.add_argument('--attack-ms', type=float, help="how much of the model's Attack the script's attack poses span (default all)")
    ap.add_argument('--no-glow', action='store_true', help='do not paste the original emissive blob onto attack frames')
    ap.add_argument('--yaw', type=float, default=None, help='force model yaw (degrees, e.g. 0 or 180) when front silhouette is symmetric')
    ap.add_argument('--scale-mul', type=float, default=1.0, help='multiply fitted model scale by this factor')
    ap.add_argument('--fit-seq', default='Stand@0', help='sequence[@frac] used to fit scale and height on the front view')
    ap.add_argument('--tex-rgba', default=None, help='custom RGBA PNG for texture 0 diffuse+teamcolour (skips auto recolour)')
    ap.add_argument('--group-poses', default=None, help='override group poses: G:SEQ@FRAC,G:SEQ@FRAC,...')
    ap.add_argument('--axis-scale', default='1,1,1', help='per-axis model scale SX,SY,SZ (e.g. 0.90,0.90,1.18 for upright Dragoon)')
    ap.add_argument('--shrink-under', default=None, help='shrink & tuck underside components: ZMAX,RMAX,PIVOT_Z,SCALE,LIFT')
    ap.add_argument('--lit-match', action='store_true', help='compensate lighting during recolour so lit output matches Remastered brightness')
    ap.add_argument('--groups', help='only these groups, as a preview sheet')
    ap.add_argument('--jobs', type=int, default=6)
    o = ap.parse_args()
    os.makedirs(o.out, exist_ok=True)
    logf = open(os.path.join(o.out, 'log.txt' if not o.groups else 'preview_log.txt'), 'w')
    def log(*x):
        line = ' '.join(str(v) for v in x); print(line, flush=True); logf.write(line + '\n'); logf.flush()
    a = Anim(o.anim)
    name = os.path.basename(o.anim)
    image = int(os.path.splitext(name)[0].split('_')[1])
    ex = os.path.dirname(os.path.dirname(os.path.abspath(o.anim)))
    root = o.m3[:o.m3.index('/Assets/')]
    prefix = os.path.join(o.out, os.path.splitext(os.path.basename(o.m3))[0])
    subprocess.run([M3_OBJ, root, o.m3[len(root) + 1:], prefix], check=True, stdout=subprocess.DEVNULL)
    S = Setup()
    S.anim, S.m3, S.prefix, S.tilt, S.axis, S.elev, S.out = o.anim, o.m3, prefix, o.tilt, o.axis, o.elev, o.out
    S.axis_scale = np.array([float(x) for x in o.axis_scale.split(',')])
    S.shrink_under = tuple(float(x) for x in o.shrink_under.split(',')) if o.shrink_under else None
    S.light = tuple(map(float, o.light.split(',')))
    S.gold = None if o.gold == 'none' else tuple(map(float, o.gold.split(',')))
    f, mdl = M3(o.m3), Model(prefix)
    names = sequences(f)
    log('%s from %s: tilt %.1f, axis %+.1f, eye level at %.0f deg, light %s, gold %s, axis-scale %s'
        % (name, os.path.basename(o.m3), S.tilt, S.axis, S.elev, o.light, o.gold, o.axis_scale))
    script = script_groups(ex, image)
    init_g = script['Init'][0][0] if script['Init'][0] else 0
    fit_and_colours(S, mdl, f, a, log, init_g=init_g, force_yaw=o.yaw, scale_mul=o.scale_mul,
                    fit_seq=o.fit_seq, tex_rgba=o.tex_rgba, lit_match=o.lit_match)
    S.pose_of = {}
    stand_k = find_seq(names, 'Stand')
    stand_t0 = seq_range(f, stand_k)[0]
    for scr, seqname in (('Init', 'Stand'), ('Walking', 'Walk'), ('GndAttkInit', 'Attack'), ('AirAttkInit', 'Attack')):
        groups = script[scr][0]
        if not groups:
            continue
        k = find_seq(names, seqname)
        t0, t1 = seq_range(f, k)
        if seqname == 'Attack' and o.attack_ms:
            t1 = t0 + o.attack_ms
        for j, g in enumerate(groups):
            if g not in S.pose_of:
                S.pose_of[g] = (k, t0 + (t1 - t0) * j / max(1, len(groups)))
        log('%s: groups %s -> %s at %s ms' % (scr, ','.join(map(str, groups)), names[k],
                                               ','.join('%.0f' % S.pose_of[g][1] for g in groups)))
    ngroups = len(a.frames) // 17
    for g in range(ngroups):
        if g not in S.pose_of:
            S.pose_of[g] = (stand_k, float(stand_t0))
            log('group %d is in none of them: %s at %.0f ms' % (g, names[stand_k], stand_t0))
    if o.group_poses:
        for item in o.group_poses.split(','):
            gs, spec = item.split(':', 1)
            g = int(gs)
            k, tm = parse_seq_spec(names, f, spec)
            S.pose_of[g] = (k, float(tm))
            log('override group %d -> %s at %.0f ms' % (g, names[k], tm))
    S.glow = {}
    if not o.no_glow:
        attack_glow(S, mdl, a, script['GndAttkInit'][0] or script['AirAttkInit'][0], log)
    walk_groups, walk_ticks, walk_moved = script['Walking']
    if walk_groups and any(n.startswith('Walk') for n in names):
        foot_travel(S, f, find_seq(names, 'Walk'), len(walk_groups), log, walk_moved, walk_ticks)
    # the canvas: the original's box with room around it
    S.W, S.H = a.box_w + 2 * PAD, a.box_h + 2 * PAD
    S.ox, S.oy = a.box_w / 2.0 + S.axis + PAD, a.box_h / 2.0 + PAD
    todo = [int(x) for x in o.groups.split(',')] if o.groups else list(range(ngroups))
    with Pool(o.jobs) as p:
        done = dict(p.map(group_job, [(S, g) for g in todo]))
    if o.groups:  # preview: the groups' 17 directions as the game would draw them (on black)
        rows = []
        for g in todo:
            tiles = []
            for x, y, r, t in done[g]:
                c = np.zeros((S.H, S.W, 4), np.uint8); ct = np.zeros((S.H, S.W), np.uint8)
                yy, xx = int(round(y + S.oy)), int(round(x + S.ox - S.axis))
                c[yy:yy + r.shape[0], xx:xx + r.shape[1]] = r; ct[yy:yy + r.shape[0], xx:xx + r.shape[1]] = t
                tiles.append((c, ct))
            m = np.zeros((S.H, S.W), bool)
            for c, _ in tiles:
                m |= c[..., 3] > 0
            ys, xs = np.nonzero(m)
            rows.append(np.concatenate([tinted(c, t)[ys.min():ys.max() + 1, xs.min():xs.max() + 1] for c, t in tiles], 1))
        wmax = max(r.shape[1] for r in rows)
        Image.fromarray(np.concatenate([np.pad(r, ((0, 4), (0, wmax - r.shape[1]), (0, 0))) for r in rows], 0)).save(
            os.path.join(o.out, 'preview.png'))
        log('preview: groups %s' % o.groups)
    else:
        placed = []
        for i in range(len(a.frames)):
            g, d = divmod(i, 17)
            if g < ngroups:
                placed.append(done[g][d])
            else:  # not directional (deaths): the original's
                x, y, xo, yo, w, h = a.frames[i]
                rgba = a.frame(i, 'diffuse', boxed=False)
                tc = a.frame(i, 'teamcolor', boxed=False)[..., 0] if 'teamcolor' in a.layers else np.zeros((h, w), np.uint8)
                placed.append((xo - a.box_w / 2.0, yo - a.box_h / 2.0, rgba, tc))
        check = write_placed(a, placed, os.path.join(o.out, name), S.tilt)
        contact_sheet(check, ngroups, os.path.join(o.out, 'sheet.png'))
        log('%s: %d frames (%d groups from the model, %d single frames), box %dx%d (original %dx%d)'
            % (name, len(check.frames), ngroups, len(a.frames) - 17 * ngroups, check.box_w, check.box_h, a.box_w, a.box_h))
