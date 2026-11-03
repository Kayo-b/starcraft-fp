"""Check an eye-level anim's directional frames for what relief_eye.py used to leave (the Dragoon, 2026-11-04): pieces
apart from the main one (30 px or more: a cut-off foot), specks (smaller), and bright player-coloured pixels on the
outline (team mask > 64 on a drawn pixel next to an undrawn one, lightness > 0.2), each per frame, beside the
original's numbers. Exits 1 when any frame has a loose piece or a speck that the original frame does not have.

    relief_check.py ORIGINAL.anim EYE.anim     (run with the venv python)"""
import sys
import numpy as np
from scipy import ndimage
from anim import Anim


def stats(an, i):
    rgba = an.frame(i)
    tc = an.frame(i, 'teamcolor')[..., 0] if 'teamcolor' in an.layers else np.zeros(rgba.shape[:2], np.uint8)
    drawn = rgba[..., 3] >= 128
    rim = drawn & ndimage.binary_dilation(~drawn, np.ones((3, 3)))
    lum = (0.3 * rgba[..., 0] + 0.59 * rgba[..., 1] + 0.11 * rgba[..., 2]) / 255.0
    lab, n = ndimage.label(drawn, np.ones((3, 3)))
    sizes = np.sort(ndimage.sum_labels(np.ones_like(lab), lab, range(1, n + 1)))[::-1][1:] if n > 1 else np.array([])
    return np.array([(sizes >= 30).sum(), (sizes < 30).sum(), (rim & (tc > 64) & (lum > 0.2)).sum()])


if __name__ == '__main__':
    o, e = Anim(sys.argv[1]), Anim(sys.argv[2])
    frames = range(len(o.frames) // 17 * 17)
    so = np.array([stats(o, i) for i in frames]); se = np.array([stats(e, i) for i in frames])
    for name, s in (('original', so), ('eye level', se)):
        print('%-9s per frame: loose pieces %.2f, specks %.2f, player-coloured outline px %.1f' % ((name,) + tuple(s.mean(0))))
    bad = [i for i, a, b in zip(frames, so, se) if b[0] > a[0] or b[1] > a[1]]
    print('frames with a loose piece or speck the original does not have: %d%s'
          % (len(bad), (' (first: %s)' % ', '.join(map(str, bad[:10]))) if bad else ''))
    sys.exit(1 if bad else 0)
