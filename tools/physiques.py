"""Fixed-pivot player sculpts for the South rig.

Coordinates are in centimetres, +X forward. Every region is a smooth
deformation of the dressed *surface*, including fabric trim and equipment.
All variants can use the original skeleton and the same contact markers.
"""
from dataclasses import dataclass
import numpy as np


def kit_colors(team):
    # Keep artist-facing Blender material swatches aligned with the game.
    scheme = (
        ('B51B38', 'FFAC42', '23152F', '361635', '35152E'),
        ('3430AE', 'B4D7FF', '121942', 'F3F6FF', 'F3F6FF'),
        ('007467', 'FFBD65', '092B30', '00897B', '0A2028'),
        ('67CCFE', 'FF4E5C', '162345', 'F7F3E9', '172643'),
    )[team]
    result = dict(zip(('Jersey', 'Gold', 'Band', 'Shell', 'Pants'), scheme))
    result.update(Ice='F9FAFF', Glove=scheme[2], Boot=scheme[2])
    return result


@dataclass(frozen=True)
class Build:
    # Waist, shoulder, upper arm, quadriceps and calf girth changes as ratios.
    waist: float
    pads: float
    arm: float
    quad: float
    calf: float
    # Forward abdominal projection, shoulder height, jaw breadth in cm.
    belly: float
    cap: float
    jaw: float


BUILDS = (
    Build(+.03, +.06, +.08, +.04, -.03, +.4, +.45, +.20),  # passing
    Build(-.11, -.14, -.10, -.065, -.12, -.6, -1.20, -.45), # perimeter
    Build(-.04, +.13, +.24, +.16, +.07, +.3, +.95, +.50),  # burst
    Build(+.32, +.25, +.32, +.20, +.13, +1.9, +2.0, +.90), # trenches
)


def ramp(a, b, x):
    t = np.clip((x-a)/(b-a), 0., 1.)
    return t*t*(3.-2.*t)


def bell(center, scale, x):
    return np.exp(-np.square((x-center)/scale))


def fit_build(verts, bind, build, team):
    """Sculpt a dressed model in place without changing topology or skin weights."""
    f = BUILDS[build]
    p = np.array(verts, dtype=np.float64)
    original = p.copy()
    anchor = np.array([max(w, key=w.get) for w in bind])
    sleeve = np.isin(anchor, ['BicepA', 'BicepB', 'ForeA', 'ForeB'])
    shell = anchor == 'Base'
    legs = np.isin(anchor, ['ShinA', 'ShinB', 'ThighA', 'ThighB'])
    face = anchor == 'Head'

    # Treat the thighs, fitted trouser stripes and belt as one continuous
    # volume. Keep the groin seam closed and the cleat/sock join immobile.
    m = legs | (shell & (p[:, 2] < 111))
    x, y, z = p[m].T
    a = abs(y)
    side = np.sign(y)
    calf = f.calf * ramp(17, 34, z) * (1-ramp(41, 56, z))
    thigh = f.quad * ramp(43, 73, z)
    hip = ramp(81, 103, z)
    axis = np.interp(z, (20, 38, 55, 74, 94), (21.5, 19.7, 16.2, 13.4, 10.5))
    forward = np.interp(z, (20, 38, 55, 74, 94), (0, -1, 2, 4.3, 2))
    # Conserve the medial seam. Bias quad volume above the kneecap and
    # hamstring/glute volume slightly higher and farther back.
    front = ramp(-2, 6, x)
    bulk = calf + thigh * (.78 + .36*bell(72, 13, z)*front + .26*bell(85, 11, z)*(1-front))
    dx = (x-forward)*bulk
    dy = (a-axis)*bulk*ramp(0, 8, a)
    # A firmer teardrop above the knee, lateral quad ridge and calf heads.
    dx += front * (.54+1.45*f.quad) * bell(63, 6, z) * bell(-3, 5, a-axis)
    dy += (.49+1.9*f.quad) * bell(74, 11, z) * ramp(5, 10, a-axis)
    dx -= (.60+f.calf) * bell(37, 7, z) * ramp(0, 7, forward-x)
    waist = f.waist*ramp(92, 113, z)
    glutes = 1.15*bell(96, 7, z)*(1-front)*(.8+f.quad)
    p[m, 0] += (1-hip)*dx + hip*((x-2.4)*waist + front*f.belly*bell(111, 9, z)-glutes)
    p[m, 1] += side * ((1-hip)*dy + hip*a*waist)

    # Keep the front and back print windows at their original axes and
    # curvature. Shape the side seams, flanks, belt, chest and shoulder ridge.
    m = shell & (p[:, 2] >= 111)
    x, y, z = p[m].T
    a = abs(y)
    forward = ramp(-2, 6, x)
    field = ramp(13.8, 20.2, a)
    low = 1-ramp(113, 124, z)
    # On a broad build a longer flank sweep ties the waist into the ribs.
    waist = f.waist*(low+(1-low)*field*(1-ramp(122, 146 if build==3 else 141, z)))
    chest = field*ramp(122, 144, z)
    p[m, 0] += (x-2.4)*(waist+.81*f.pads*chest) + low*f.belly*forward*bell(111, 9, z)
    p[m, 1] *= 1 + waist + .51*f.pads*chest
    p[m, 2] += f.cap*field*ramp(147, 162, z)

    # Move the outside pad edge and deltoid together. Keep a tight seam
    # between the arms and sleeve openings when the shoulders are raised.
    m = sleeve & (p[:, 2] > 96)
    x, y, z = p[m].T
    a = abs(y)
    axis = np.interp(z, (96, 105, 115, 123, 133, 141, 151, 157, 164),
                      (35, 34, 33, 32, 29.6, 29.1, 26.7, 25, 15))
    forward = np.interp(z, (96, 112, 121, 135, 149), (6.4, 2.9, 1.1, .6, 1.3))
    cap = ramp(137, 148, z)
    biceps = bell(131, 6.5, z)
    forearm = bell(112, 7, z)
    # Leave the wrist socket, elbow bend and all finger phalanges alone.
    arm = f.arm*(.42+.63*biceps+.40*forearm)*ramp(96, 105, z)
    bulk = arm*(1-cap)+f.pads*cap
    outer = ramp(0, 5, a-axis)
    p[m, 0] += (x-forward)*bulk + biceps*(.52+f.arm)*ramp(1, 5, x-forward)
    p[m, 0] -= (.27+f.arm)*bell(133, 5, z)*ramp(1, 6, forward-x)
    p[m, 1] += np.sign(y)*((a-axis)*bulk + cap*6.2*f.pads
                           + .4*biceps*outer + .46*forearm*outer)
    p[m, 2] += f.cap*ramp(147, 162, z)*ramp(11, 21, a)

    # A different jaw, cheek, brow, chin and nose under every helmet. Leave
    # the cranium alone to avoid protruding through the fixed shell or visor.
    x, y, z = p[face].T
    a = abs(y)
    cheek = (.23, -.21, .15, -.07)[team]
    chin = (-.18, .09, .24, -.12)[(team+build) % 4]
    nose = (.09, -.19, .25, -.06)[(team+2*build) % 4]
    jaw = bell(169.4, 3.9, z)*ramp(162, 167, z)
    upper = ramp(5, 13, x)
    p[face, 1] += np.sign(y)*ramp(0, 6, a)*(f.jaw*jaw + cheek*upper*bell(174, 1.9, z))
    p[face, 0] += upper*(chin*bell(167, 2.3, z) + nose*bell(173, 1.8, z)*bell(0, 1.8, y)
                          + .5*cheek*bell(178, 1.35, z))
    if not np.isfinite(p).all():
        raise ValueError('Non-finite mesh coordinate')
    # A regression here changes contact timing or the submitted badge fit.
    locked = np.isin(anchor, ['Helmet', 'Faceguard', 'Visor', 'ShoeA', 'ShoeB']) | (sleeve & (original[:, 2] <= 96))
    locked |= shell & (abs(original[:, 1]) <= 13.8) & (original[:, 2] >= 124)
    if not np.array_equal(p[locked], original[locked]):
        raise ValueError('Moved a protected contact surface')
    verts[:] = list(map(tuple, p))
