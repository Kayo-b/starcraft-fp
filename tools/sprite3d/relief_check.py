"""Check an eye-level anim's directional frames for what relief_eye.py used to leave (the Dragoon, 2026-11-04): pieces
apart from the main one (30 px or more: a cut-off foot), specks (smaller), and bright player-coloured pixels on the
outline (team mask > 64 on a drawn pixel next to an undrawn one, lightness > 0.2), each per frame, beside the
original's numbers. Exits 1 when any frame has a loose piece or a speck that the original frame does not have.
--visor (the Firebat, 2026-11-04): also red pixels inside the green visor, not on its outline (anim_tidy.visor), per
frame; exits 1 when an eye-level frame has more than VISOR_MAX (3: what DXT puts back where a 4x4 block holds the red
rim and the visor). The original's count is shown but not compared: its rim crosses its visor (up to 28 px).

    relief_check.py ORIGINAL.anim EYE.anim [--visor]     (run with the venv python)"""
import sys
import numpy as np
from scipy import ndimage
from anim import Anim

VISOR_MAX = 3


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
    args = [a for a in sys.argv[1:] if a != '--visor']
    o, e = Anim(args[0]), Anim(args[1])
    frames = range(len(o.frames) // 17 * 17)
    so = np.array([stats(o, i) for i in frames]); se = np.array([stats(e, i) for i in frames])
    for name, s in (('original', so), ('eye level', se)):
        print('%-9s per frame: loose pieces %.2f, specks %.2f, player-coloured outline px %.1f' % ((name,) + tuple(s.mean(0))))
    bad = [i for i, a, b in zip(frames, so, se) if b[0] > a[0] or b[1] > a[1]]
    print('frames with a loose piece or speck the original does not have: %d%s'
          % (len(bad), (' (first: %s)' % ', '.join(map(str, bad[:10]))) if bad else ''))
    red = []
    if '--visor' in sys.argv:
        from anim_tidy import visor
        vo = np.array([visor(o.frame(i, 'diffuse', boxed=False), inner=True)[2].sum() for i in frames])
        ve = np.array([visor(e.frame(i, 'diffuse', boxed=False), inner=True)[2].sum() for i in frames])
        red = [i for i, v in zip(frames, ve) if v > VISOR_MAX]
        print('red px inside the visor per frame: original %.2f (max %d), eye level %.2f (max %d); eye-level frames with any: '
              '%d, with more than %d: %d%s' % (vo.mean(), vo.max(), ve.mean(), ve.max(), int((ve > 0).sum()), VISOR_MAX,
                                               len(red), (' (first: %s)' % ', '.join(map(str, red[:10]))) if red else ''))
    sys.exit(1 if bad or red else 0)
