// Read only. Return the indices in MuJoCo's original order so the same
// contact point wins if multiple patches touch an arm in one substep.
#include <mujoco/mujoco.h>
#include <cstdint>

extern "C" int scan_pairs(const mjModel* m, const mjData* d, int* rows,
                          int capacity, const uint8_t* ground, int* grounded)
{
    if (d->ncon > capacity) return -1;
    int used = 0, mask = 0;
    for (int k = 0; k < d->ncon; ++k) {
        const auto& c = d->contact[k];
        if (!(c.dist <= 0)) continue;
        int a = m->geom_bodyid[c.geom[0]], b = m->geom_bodyid[c.geom[1]];
        if (a > b) { const int tmp = a; a = b; b = tmp; }
        if (a > 0 && a <= 53 && b > 53) {
            rows[used++] = k;
        } else if ((c.geom[0] == 0 || c.geom[1] == 0) && b > 0 && b <= 106) {
            if (ground[(b-1)%53+1]) mask |= 1 << ((b-1)/53);
        }
    }
    *grounded = mask;
    return used;
}
