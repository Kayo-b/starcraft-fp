"""Eye-level frames out to PNGs for editing by hand, and back into the anim (the user, 2026-11-04: "i wanna edit the
frames for the zergling and the firebat").

    anim_frames.py export ANIM OUT_DIR [--original ORIG.anim]
    anim_frames.py import OUT_DIR NEW.anim [--force]
    anim_frames.py selftest ANIM
Run with the venv python from this directory. DATA_DIR: the extracted game files (the animation script, the original
sprite when --original is not given).

export: every frame on one canvas aligned on the unit's position (the union of the frames' tiles plus MARGIN px), so
flipping through them the unit stands still:
- OUT_DIR/dirDD/gGG.png         the picture (RGBA; the game draws alpha >= 128)
- OUT_DIR/dirDD/team/gGG.png    where the player colour goes (greyscale, white = full)
- OUT_DIR/dirDD/original/gGG.png and preview/gGG.png    for reference, never read back: the original sprite's frame in
                                the same place, and the frame as a red player sees it
- OUT_DIR/deaths/fNNN.png (+ team/), index.png (every frame: a row per pose, a column per direction), README.txt (which
  animation plays each pose), manifest.json (the source and its md5, the canvas's place in the sprite box, each
  frame's file and a hash of what the game draws from it).
import: a frame whose drawn pixels (alpha >= 128, their colour and mask) are as exported is kept byte for byte; an
edited one is stored as the game draws it (alpha 0 or 255) in a tile that keeps the old one's 4x4 block grid, and
every block whose drawn pixels did not change gets the source's own bytes back after encoding, so only the blocks
holding an edit are encoded again. Refuses when the source anim changed since export (--force) or a picture has no
alpha. Lists the edited frames with their changed pixels and their loose pieces and specks before and after.
selftest: export to a temporary folder, import unedited (every frame identical), erase 6x6 px of one frame and import
(only that frame's blocks holding the patch differ). Exits 0 when both hold."""
import argparse
import hashlib
import json
import os
import re
import struct
import sys
import tempfile
import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage
from anim import Anim

MARGIN = 8
DATA = os.environ.get('DATA_DIR', '/home/kxyx/projects/starcraft-data/casc-scratch/extracted')
# the animation entries of an image's script, in header order (OpenBW's iscript anim ids)
ANIMS = ['Init', 'Death', 'GndAttkInit', 'AirAttkInit', 'Unused1', 'GndAttkRpt', 'AirAttkRpt', 'CastSpell',
         'GndAttkToIdle', 'AirAttkToIdle', 'Unused2', 'Walking', 'WalkingToIdle', 'SpecialState1', 'SpecialState2',
         'AlmostBuilt', 'Built', 'Landing', 'LiftOff', 'IsWorking', 'WorkingToIdle', 'WarpIn', 'Unused3',
         'StarEditInit', 'Disable', 'Burrow', 'UnBurrow', 'Enable']


def pose_names(ex, image):
    """Directional group -> the script animations whose code plays it (followed through jumps, not branches)."""
    from model_anim import ISCRIPT_OPS as ops
    im = open(os.path.join(ex, 'arr/images.dat'), 'rb').read()
    want = struct.unpack_from('<999I', im, 999 * 10)[image]
    raw = open(os.path.join(ex, 'scripts/iscript.bin'), 'rb').read()
    p = struct.unpack_from('<I', raw, 0)[0]
    while True:
        sid, addr = struct.unpack_from('<hH', raw, p)
        p += 4
        if sid == -1:
            return {}
        if sid == want:
            break
    highest = struct.unpack_from('<I', raw, addr + 4)[0]
    starts = struct.unpack_from('<%dH' % ((highest + 2) & ~1), raw, addr + 8)
    out = {}
    for a, pc in enumerate(starts[:len(ANIMS)]):
        seen = set()
        while pc and pc not in seen and pc < len(raw):
            seen.add(pc)
            op = raw[pc]
            pc += 1
            if op not in ops:
                break
            if op == 0:  # playfram
                out.setdefault(struct.unpack_from('<H', raw, pc)[0] // 17, []).append(ANIMS[a])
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
    return {g: sorted(set(v), key=ANIMS.index) for g, v in out.items()}


def frame_file(i, ndir):
    if i < ndir:
        g, d = divmod(i, 17)
        return 'dir%02d' % d, 'g%02d.png' % g
    return 'deaths', 'f%03d.png' % i


def drawn_form(rgba, team):
    """What the game draws from a picture and its mask: the drawn pixels (alpha >= 128), their colour and mask."""
    m = rgba[..., 3] >= 128
    return m, np.where(m[..., None], rgba[..., :3], 0).astype(np.uint8), np.where(m, team, 0).astype(np.uint8)


def digest(rgba, team):
    m, rgb, t = drawn_form(rgba, team)
    return hashlib.sha1(m.tobytes() + rgb.tobytes() + t.tobytes()).hexdigest()


def tinted(rgba, team, pc=(244, 4, 4)):
    """A frame as the game draws it for a player of colour pc (fp_render.h: the diffuse's lightness times 1.6 under
    the mask), alpha kept."""
    rgb = rgba[..., :3].astype(float)
    k = (team / 255.0)[..., None]
    lum = ((0.3 * rgb[..., 0] + 0.59 * rgb[..., 1] + 0.11 * rgb[..., 2]) / 255.0 * 1.6)[..., None]
    out = rgb * (1 - k) + np.array(pc, float) * lum * k
    return np.dstack([np.clip(out, 0, 255).astype(np.uint8), np.where(rgba[..., 3] >= 128, 255, 0).astype(np.uint8)])


def md5(path):
    return hashlib.md5(open(path, 'rb').read()).hexdigest()


def export(anim_path, out, original=None, ex=DATA):
    a = Anim(anim_path)
    name = os.path.basename(anim_path)
    mo = re.match(r'main_(\d+)\.anim$', name)
    image = int(mo.group(1)) if mo else -1
    if original is None and image >= 0 and os.path.exists(os.path.join(ex, 'anim', name)):
        original = os.path.join(ex, 'anim', name)
    o = Anim(original) if original else None
    tcl = 'teamcolor' in a.layers
    ndir = len(a.frames) // 17 * 17
    # the canvas, in box coordinates: every tile plus MARGIN on each side
    x0 = min(f[2] for f in a.frames) - MARGIN
    y0 = min(f[3] for f in a.frames) - MARGIN
    x1 = max(f[2] + f[4] for f in a.frames) + MARGIN
    y1 = max(f[3] + f[5] for f in a.frames) + MARGIN
    W, H = x1 - x0, y1 - y0
    poses = pose_names(ex, image) if image >= 0 else {}
    man = {'anim': os.path.abspath(anim_path), 'md5': md5(anim_path), 'original': original and os.path.abspath(original),
           'canvas': [W, H], 'origin': [x0, y0], 'box': [a.box_w, a.box_h], 'frames': {}}
    cells = {}
    for i in range(len(a.frames)):
        x, y, xo, yo, w, h = a.frames[i]
        pic = np.zeros((H, W, 4), np.uint8)
        team = np.zeros((H, W), np.uint8)
        pic[yo - y0:yo - y0 + h, xo - x0:xo - x0 + w] = a.frame(i, 'diffuse', boxed=False)
        if tcl:
            team[yo - y0:yo - y0 + h, xo - x0:xo - x0 + w] = a.frame(i, 'teamcolor', boxed=False)[..., 0]
        folder, fn = frame_file(i, ndir)
        for sub in ('', 'team', 'original', 'preview'):
            os.makedirs(os.path.join(out, folder, sub), exist_ok=True)
        Image.fromarray(pic, 'RGBA').save(os.path.join(out, folder, fn))
        Image.fromarray(team, 'L').save(os.path.join(out, folder, 'team', fn))
        Image.fromarray(tinted(pic, team), 'RGBA').save(os.path.join(out, folder, 'preview', fn))
        if o is not None and i < len(o.frames):  # the original's frame, its box centre on this box centre
            ox, oy, oxo, oyo, ow, oh = o.frames[i]
            px = int(round(oxo - o.box_w / 2.0 + a.box_w / 2.0)) - x0
            py = int(round(oyo - o.box_h / 2.0 + a.box_h / 2.0)) - y0
            ref = np.zeros((H, W, 4), np.uint8)
            src = o.frame(i, 'diffuse', boxed=False)
            sx0, sy0 = max(0, -px), max(0, -py)
            dx0, dy0 = max(0, px), max(0, py)
            cw, ch = min(ow - sx0, W - dx0), min(oh - sy0, H - dy0)
            if cw > 0 and ch > 0:
                ref[dy0:dy0 + ch, dx0:dx0 + cw] = src[sy0:sy0 + ch, sx0:sx0 + cw]
            Image.fromarray(ref, 'RGBA').save(os.path.join(out, folder, 'original', fn))
        man['frames'][str(i)] = {'file': folder + '/' + fn, 'hash': digest(pic, team)}
        cells[i] = tinted(pic, team)
    # index.png: a row per pose, a column per direction (deaths on the last row), each frame cropped to what it draws
    # and shown at twice its size, so the sheet reads at a glance (the canvas keeps room for the widest pose)
    crops = {}
    for i, c in cells.items():
        ys, xs = np.nonzero(c[..., 3] > 0)
        crops[i] = c[ys.min():ys.max() + 1, xs.min():xs.max() + 1] if len(ys) else np.zeros((1, 1, 4), np.uint8)
    sized = [t for i, t in crops.items() if i < ndir] or list(crops.values())  # deaths shrink to fit
    cw = 2 * max(t.shape[1] for t in sized) + 8
    ch = 2 * max(t.shape[0] for t in sized) + 8
    lab = 14
    rows = ndir // 17 + (1 if len(a.frames) > ndir else 0)
    sheet = Image.new('RGB', (44 + 17 * cw, lab + rows * (ch + lab)), (40, 40, 40))
    dr = ImageDraw.Draw(sheet)
    for d in range(17):
        dr.text((44 + d * cw + 4, 2), 'dir%02d' % d, fill=(220, 220, 120))
    for i, c in crops.items():
        r, col = (i // 17, i % 17) if i < ndir else (ndir // 17, i - ndir)
        if col >= 17:
            continue
        z = min(2.0, (cw - 8) / c.shape[1], (ch - 8) / c.shape[0])
        tile = Image.fromarray(c, 'RGBA').resize((max(1, int(z * c.shape[1])), max(1, int(z * c.shape[0]))), Image.NEAREST)
        y = lab + r * (ch + lab)
        sheet.paste(tile, (44 + col * cw + (cw - tile.width) // 2, y + ch - tile.height - 4), tile)  # standing on the cell's floor
        dr.text((44 + col * cw + 4, y + ch), ('g%02d' % r if i < ndir else 'f%03d' % i), fill=(150, 150, 150))
        if col == 0:
            dr.text((2, y + ch // 2), 'g%02d' % r if i < ndir else 'death', fill=(220, 220, 120))
    sheet.save(os.path.join(out, 'index.png'))
    json.dump(man, open(os.path.join(out, 'manifest.json'), 'w'), indent=1)
    lines = ['Eye-level frames of %s, exported by tools/sprite3d/anim_frames.py.' % name, '',
             'Edit:  dirDD/gGG.png        the picture (RGBA). The game draws pixels with alpha 128 or more; erase to transparent.',
             '       dirDD/team/gGG.png   where the player colour goes (white = full, black = none). Under it the',
             "                            picture's lightness becomes the player colour's shading: paint those parts grey.",
             '       deaths/fNNN.png      the death frames (not directional), team/ beside them.',
             'Look:  dirDD/original/      the original sprite\'s frame in the same place (the top-down art)',
             '       dirDD/preview/       the frame as a red player sees it (made at export, not updated by edits)',
             '       index.png            every frame: a row per pose (gGG), a column per direction (dirDD)',
             '', 'Keep each PNG\'s size (%dx%d) and name: the unit\'s position is the same pixel in all of them.' % (W, H),
             'Directions: dir00 faces away from you (north), dir08 to your right (east), dir16 toward you (south).',
             'dir01-dir15 are also drawn mirrored for the other side, so an edit there shows on both sides.',
             'Open a dirDD folder\'s gGG.png in Aseprite (or another editor that loads a numbered sequence) to see that',
             'direction\'s poses in order; the walk plays them one after another, so keep an edit across its frames.', '',
             'Poses (from the game\'s animation script):']
    for g in range(ndir // 17):
        lines.append('  g%02d  %s' % (g, ', '.join(poses.get(g, [])) or 'not played by the script'))
    lines += ['', 'Put back (run from tools/sprite3d with the venv python):',
              '  anim_frames.py import %s NEW.anim' % os.path.abspath(out),
              'Then check it: relief_check.py ORIGINAL.anim NEW.anim, and copy NEW.anim over the eye-level file the game loads.']
    open(os.path.join(out, 'README.txt'), 'w').write('\n'.join(lines) + '\n')
    return man


def read_png(path, size, alpha):
    im = Image.open(path)
    if alpha and not (im.mode in ('RGBA', 'LA', 'PA') or 'transparency' in im.info):
        raise SystemExit('%s: saved without alpha (keep the picture RGBA)' % path)
    a = np.asarray(im.convert('RGBA' if alpha else 'L'))
    if a.shape[1] != size[0] or a.shape[0] != size[1]:
        raise SystemExit('%s: %dx%d, the export was %dx%d (keep the canvas size)' % (path, a.shape[1], a.shape[0], size[0], size[1]))
    return a


def bits(mask):
    """Loose pieces (30 px or more apart from the largest) and specks (smaller) of a drawn mask."""
    lab, n = ndimage.label(mask, np.ones((3, 3)))
    if n < 2:
        return 0, 0
    s = np.sort(ndimage.sum_labels(mask, lab, range(1, n + 1)))[::-1][1:]
    return int((s >= 30).sum()), int((s < 30).sum())


def copy_blocks(path, src, new_rects, src_rects, same):
    """Overwrite, in the anim at `path`, each frame's blocks listed in same[i] (block col, row in the new tile) with the
    source anim's bytes for the same pixels."""
    raw = bytearray(open(path, 'rb').read())
    new = Anim(path)
    for layer, bs in (('diffuse', 16), ('teamcolor', 8)):
        if layer not in new.layers or layer not in src.layers:
            continue
        noff, nw, _ = new.layers[layer]
        soff, sw, _ = src.layers[layer]
        for i, blocks in same.items():
            nx, ny = new.frames[i][0], new.frames[i][1]
            sx, sy = src.frames[i][0], src.frames[i][1]
            (bx, by, _, _), (sxo, syo, _, _) = new_rects[i], src_rects[i]
            for c, r in blocks:
                # the same box pixels: new tile local (4c, 4r) is source tile local (bx + 4c - sxo, by + 4r - syo)
                lx, ly = bx + 4 * c - sxo, by + 4 * r - syo
                ni = ((ny + 4 * r) // 4) * (nw // 4) + (nx + 4 * c) // 4
                si = ((sy + ly) // 4) * (sw // 4) + (sx + lx) // 4
                raw[noff + 128 + ni * bs:noff + 128 + (ni + 1) * bs] = src.raw[soff + 128 + si * bs:soff + 128 + (si + 1) * bs]
    open(path, 'wb').write(bytes(raw))


def import_(out, new_path, force=False, log=print):
    from eyelevel_anim import write_placed
    man = json.load(open(os.path.join(out, 'manifest.json')))
    if md5(man['anim']) != man['md5'] and not force:
        raise SystemExit('%s changed since the export (md5); export again, or --force' % man['anim'])
    a = Anim(man['anim'])
    tcl = 'teamcolor' in a.layers
    W, H = man['canvas']
    x0, y0 = man['origin']
    placed, new_rects, src_rects, same, edited = [], {}, {}, {}, []
    for i in range(len(a.frames)):
        x, y, xo, yo, w, h = a.frames[i]
        src_rgba = a.frame(i, 'diffuse', boxed=False)
        src_tc = a.frame(i, 'teamcolor', boxed=False)[..., 0] if tcl else np.zeros((h, w), np.uint8)
        src_rects[i] = (xo, yo, w, h)
        f = man['frames'].get(str(i))
        if f is None:  # not exported: kept
            pic = None
        else:
            pic = read_png(os.path.join(out, f['file']), (W, H), True)
            team = read_png(os.path.join(out, os.path.dirname(f['file']), 'team', os.path.basename(f['file'])), (W, H), False)
            if digest(pic, team) == f['hash']:
                pic = None
        if pic is None:  # kept: its own tile, every block copied back
            placed.append((xo - a.box_w / 2.0, yo - a.box_h / 2.0, src_rgba, src_tc))
            new_rects[i] = (xo, yo, w, h)
            same[i] = [(c, r) for r in range((h + 3) // 4) for c in range((w + 3) // 4)]
            continue
        m, rgb, t = drawn_form(pic, team)
        # the tile: the old one, grown by whole blocks where the edit draws outside it (so the old block grid stays)
        tx0, ty0, tx1, ty1 = xo - x0, yo - y0, xo - x0 + w, yo - y0 + h  # in canvas coordinates
        ys, xs = np.nonzero(m)
        if len(ys):
            if xs.min() < tx0:
                tx0 -= (tx0 - xs.min() + 3) // 4 * 4
            if ys.min() < ty0:
                ty0 -= (ty0 - ys.min() + 3) // 4 * 4
            tx1, ty1 = max(tx1, xs.max() + 1), max(ty1, ys.max() + 1)
        if tx0 < 0 or ty0 < 0:
            raise SystemExit('frame %d: the edit reaches the canvas edge in a way that cannot keep its block grid' % i)
        tile = np.zeros((ty1 - ty0, tx1 - tx0, 4), np.uint8)
        tile[..., :3] = rgb[ty0:ty1, tx0:tx1]
        tile[..., 3] = np.where(m[ty0:ty1, tx0:tx1], 255, 0)
        ttc = t[ty0:ty1, tx0:tx1]
        bx, by = tx0 + x0, ty0 + y0  # box coordinates
        placed.append((bx - a.box_w / 2.0, by - a.box_h / 2.0, tile, ttc))
        new_rects[i] = (bx, by, tx1 - tx0, ty1 - ty0)
        # blocks whose drawn pixels are as in the source keep the source's bytes
        sm, srgb, stc = drawn_form(src_rgba, src_tc)
        bm = np.zeros((H + 8, W + 8), bool); brgb = np.zeros((H + 8, W + 8, 3), np.uint8); btc = np.zeros((H + 8, W + 8), np.uint8)
        bm[yo - y0:yo - y0 + h, xo - x0:xo - x0 + w] = sm
        brgb[yo - y0:yo - y0 + h, xo - x0:xo - x0 + w] = srgb
        btc[yo - y0:yo - y0 + h, xo - x0:xo - x0 + w] = stc
        mm = np.zeros_like(bm); mm[:H, :W] = m
        mrgb = np.zeros_like(brgb); mrgb[:H, :W] = rgb
        mtc = np.zeros_like(btc); mtc[:H, :W] = t
        keep = []
        for r in range((ty1 - ty0 + 3) // 4):
            for c in range((tx1 - tx0 + 3) // 4):
                cx, cy = tx0 + 4 * c, ty0 + 4 * r
                lx, ly = cx - (xo - x0), cy - (yo - y0)  # source tile local
                if lx < 0 or ly < 0 or lx >= (w + 3) // 4 * 4 or ly >= (h + 3) // 4 * 4:
                    continue  # outside the old tile's blocks
                sl = (slice(cy, cy + 4), slice(cx, cx + 4))
                if (bm[sl] == mm[sl]).all() and (brgb[sl] == mrgb[sl]).all() and (btc[sl] == mtc[sl]).all():
                    keep.append((c, r))
        same[i] = keep
        before = np.zeros((H, W), bool); before[yo - y0:yo - y0 + h, xo - x0:xo - x0 + w] = sm
        changed = int((before != m).sum() + ((before & m) & ((np.any(bm[:H, :W, None] & (brgb[:H, :W] != mrgb[:H, :W]), -1)) | (btc[:H, :W] != mtc[:H, :W]))).sum())
        edited.append((i, man['frames'][str(i)]['file'], changed, bits(before), bits(m)))
    write_placed(a, placed, new_path, a.tilt10 / 10.0)
    copy_blocks(new_path, a, new_rects, src_rects, same)
    log('%s: %d frames, %d edited' % (os.path.basename(new_path), len(a.frames), len(edited)))
    for i, fn, n, (lb, sb), (la, sa) in edited:
        log('  frame %3d %-14s %5d px changed; loose pieces %d -> %d, specks %d -> %d' % (i, fn, n, lb, la, sb, sa))
    return edited


def selftest(anim_path):
    ok = True
    a = Anim(anim_path)
    with tempfile.TemporaryDirectory() as tmp:
        out, new = os.path.join(tmp, 'frames'), os.path.join(tmp, 'new.anim')
        man = export(anim_path, out)
        import_(out, new, log=lambda *x: None)
        b = Anim(new)
        same = all(a.frames[i][2:] == b.frames[i][2:] and (a.frame(i, 'diffuse', boxed=False) == b.frame(i, 'diffuse', boxed=False)).all()
                   and (a.frame(i, 'teamcolor', boxed=False) == b.frame(i, 'teamcolor', boxed=False)).all() for i in range(len(a.frames)))
        print('  %s  an unedited round trip keeps every frame (%d)' % ('ok  ' if same else 'FAIL', len(a.frames)))
        ok &= same
        # erase a 6x6 patch inside the directional frame that draws the most
        ndir = len(a.frames) // 17 * 17
        k = max(range(ndir), key=lambda i: int((a.frame(i, 'diffuse', boxed=False)[..., 3] >= 128).sum()))
        f = man['frames'][str(k)]
        path = os.path.join(out, f['file'])
        pic = np.array(Image.open(path).convert('RGBA'))
        inside = ndimage.binary_erosion(pic[..., 3] >= 128, np.ones((6, 6), bool), border_value=0)
        ys, xs = np.nonzero(inside)
        py, px = ys[len(ys) // 2] - 3, xs[len(xs) // 2] - 3
        pic[py:py + 6, px:px + 6, 3] = 0
        Image.fromarray(pic, 'RGBA').save(path)
        edited = import_(out, new, log=lambda *x: None)
        b = Anim(new)
        others = all(a.frames[i][2:] == b.frames[i][2:] and (a.frame(i, 'diffuse', boxed=False) == b.frame(i, 'diffuse', boxed=False)).all()
                     for i in range(len(a.frames)) if i != k)
        print('  %s  one edited frame (%d, %s): the others keep every pixel' % ('ok  ' if others else 'FAIL', k, f['file']))
        ok &= others
        # the edited frame: drawn where it was less the patch; differs only in the 4x4 blocks holding the patch
        A, B = a.frame(k, 'diffuse'), b.frame(k, 'diffuse')
        x0, y0 = man['origin']
        pb = np.zeros(A.shape[:2], bool)
        pb[py + y0:py + y0 + 6, px + x0:px + x0 + 6] = True
        xo, yo = a.frames[k][2], a.frames[k][3]
        blk = np.zeros_like(pb)  # the blocks of the old tile's grid that hold the patch
        for yy, xx in zip(*np.nonzero(pb)):
            by, bx = yo + (yy - yo) // 4 * 4, xo + (xx - xo) // 4 * 4
            blk[by:by + 4, bx:bx + 4] = True
        gone = (A[..., 3] >= 128) & pb & ~(B[..., 3] >= 128)
        outside_same = (A[~blk] == B[~blk]).all()
        print('  %s  and in it the 36 erased px are gone (%d), nothing outside their blocks changed' % (
            'ok  ' if gone.sum() == 36 and outside_same and len(edited) == 1 else 'FAIL', int(gone.sum())))
        ok &= bool(gone.sum() == 36 and outside_same and len(edited) == 1)
    print('ANIM_FRAMES SELFTEST %s' % ('PASSED' if ok else 'FAILED'))
    return ok


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest='cmd', required=True)
    e = sub.add_parser('export'); e.add_argument('anim'); e.add_argument('out'); e.add_argument('--original')
    i = sub.add_parser('import'); i.add_argument('out'); i.add_argument('new'); i.add_argument('--force', action='store_true')
    s = sub.add_parser('selftest'); s.add_argument('anim')
    o = ap.parse_args()
    if o.cmd == 'export':
        man = export(o.anim, o.out, o.original)
        print('%s: %d frames to %s (canvas %dx%d)' % (os.path.basename(o.anim), len(man['frames']), o.out, *man['canvas']))
    elif o.cmd == 'import':
        import_(o.out, o.new, o.force)
    else:
        sys.exit(0 if selftest(o.anim) else 1)
