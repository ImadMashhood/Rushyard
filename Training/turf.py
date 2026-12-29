"""Gen 5 shoe contact preset. Training only, no changes to the legacy physics."""

import numpy as np

# Experimental sliding, twist and rolling coefficients. Vary between rollouts.
CLEAT = np.array([1.20, 0.008, 0.0002])


def set_grip(m, factor=1.0):
    if not 0.94 <= factor <= 1.06:
        raise ValueError("Grip scale outside training range")
    shoes = np.isin(
        m.geom_bodyid,
        [
            m.body(side + name).id
            for side in ("Left", "Right")
            for name in ("Foot", "ToeBase")
        ],
    )
    if shoes.sum() != 20:
        raise ValueError("Unexpected foot rig")
    m.geom_condim[shoes] = 6
    m.geom_friction[shoes] = CLEAT * factor
    return shoes
