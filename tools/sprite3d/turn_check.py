"""Check that an eye-level anim's unit turns to its heading: in every directional pose group, the 17 directions are
different pictures (each pair of neighbours differs: drawn-area IoU under SAME or a mean colour difference over the
shared area of more than 2 levels), and, in the poses whose front view (direction 16) is symmetric (left-right
symmetry, the drawn area's IoU with its mirror about its mass centre column, SYM or more), the side view (8) is
lopsided: its symmetry at least MARGIN below the front's. (A walk's front view is itself lopsided mid-stride, 0.54-0.76
for the Dragoon: there the test says nothing.) The original Dragoon fails: its idle and attack poses are one picture in
all 17 directions, its walk three. Prints both files' numbers; exits 1 when the eye-level file fails a group.

    turn_check.py ORIGINAL.anim EYE.anim [--margin 0.15] [--sym 0.8]     (run with the venv python)"""
import argparse
import sys
import numpy as np
from anim import Anim

SAME = 0.98


def sym(m):
    xs = np.nonzero(m)[1]
    if len(xs) == 0:
        return 1.0
    f = np.roll(m[:, ::-1], int(round(2 * xs.mean() - (m.shape[1] - 1))), axis=1)
    return (m & f).sum() / max(1, (m | f).sum())


def group(an, g):
    fr = [an.frame(g * 17 + d) for d in range(17)]
    m = [f[..., 3] >= 128 for f in fr]
    same = 0
    for d in range(16):
        both = m[d] & m[d + 1]
        iou = both.sum() / max(1, (m[d] | m[d + 1]).sum())
        diff = np.abs(fr[d][both][:, :3].astype(int) - fr[d + 1][both][:, :3].astype(int)).mean() if both.any() else 255
        same += iou >= SAME and diff <= 2
    return same, sym(m[16]), sym(m[8])


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('original')
    ap.add_argument('eye')
    ap.add_argument('--margin', type=float, default=0.15)
    ap.add_argument('--sym', type=float, default=0.8)
    o = ap.parse_args()
    bad = []
    for name, path in (('original', o.original), ('eye level', o.eye)):
        an = Anim(path)
        fails = []
        for g in range(len(an.frames) // 17):
            same, front, side = group(an, g)
            if same or (front >= o.sym and side > front - o.margin):
                fails.append(g)
            print('%-9s group %2d: neighbours alike %2d of 16, symmetry front %.2f side %.2f%s'
                  % (name, g, same, front, side, '' if g not in fails else '  FAIL'))
        print('%s: %d of %d groups fail' % (name, len(fails), len(an.frames) // 17))
        if name == 'eye level':
            bad = fails
    sys.exit(1 if bad else 0)
