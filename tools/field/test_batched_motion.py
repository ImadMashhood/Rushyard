"""Compare rotations and filtered contacts to scalar calculations."""
from types import SimpleNamespace
import numpy as np
from scipy.spatial.transform import Rotation
from contact import CHAINS, HINGES, OFFSET, TRIO_OFFSET, WIDTH, coordinates
from single import Single
from recovery import pack
from contact import INDEX, Pair


def reference(poses, limits):
    n = len(poses)
    q = np.zeros((n, 59))
    q[:, :3] = poses[:, :3]
    raw = Rotation.from_quat(poses[:, 3:].reshape(-1, 4))
    m = (raw * (OFFSET if n == 2 else TRIO_OFFSET)).as_matrix().reshape(n, -1, 3, 3)
    q[:, 3:7] = Rotation.from_matrix(m[:, 0]).as_quat()[:, [3, 0, 1, 2]]
    a = q[:, 7:]

    def local(c, p):
        return Rotation.from_matrix(m[:, p].transpose(0, 2, 1) @ m[:, c])

    for j, c, p, order, sign in CHAINS:
        a[:, j:j+3] = local(c, p).as_euler(order)*sign
    a[:, 3:6] = a[:, 6:9] = (local(2, 1)**.5).as_euler('ZXY')*[1, -1, 1]
    for j, c, p, axis, sign in HINGES:
        a[:, j] = local(c, p).as_rotvec()[:, axis]*sign
    np.clip(a, *limits.T, out=a)
    return q


def check():
    rng = np.random.default_rng(537)
    limits = np.tile([-4., 4.], (52, 1))
    for count in (2, 3):
        for pose in rng.normal(size=(180, count, WIDTH)):
            np.testing.assert_allclose(coordinates(pose, limits), reference(pose, limits), atol=1e-12, rtol=0)
    for n in (1, 3, 14):
        sims = []
        for _ in range(n):
            quat = rng.normal(size=(107, 4))
            quat /= np.linalg.norm(quat, axis=1, keepdims=True)
            orig = np.array([1, 54])
            sims.append(SimpleNamespace(d=SimpleNamespace(xquat=quat, xpos=rng.normal(size=(107, 3))),
                                        orig=orig, ids=orig[:, None]+INDEX, tick=0, contacts=0,
                                        disabled=[0, 0], calls=[0, 0]))
        batch = np.empty((n, 6+WIDTH), dtype='<f4')
        pack(sims, batch)
        expected = [Pair.snapshot(s)[9:6+WIDTH] for s in sims]
        np.testing.assert_allclose(batch[:, 9:], expected, atol=1e-6, rtol=0)
    class Contacts:
        def __len__(self):
            return len(self.geom)
    for n in (0, 1, 12, 64, 500):
        patches = Contacts()
        patches.geom = rng.integers(0, 107, (n, 2))
        patches.pos = rng.normal(size=(n, 3))
        patches.dist = rng.normal(size=n)
        sim = SimpleNamespace(body=np.arange(107), d=SimpleNamespace(contact=patches))
        got = [(i, j, tuple(p)) for i, j, p in Single.touches(sim)]
        expect = []
        for pair, dist, pos in zip(patches.geom, patches.dist, patches.pos):
            i, j = sorted(pair)
            if 0 < i <= 53 < j and dist <= 0:
                expect.append((i, j, tuple(pos)))
        assert got == expect
    print("360 pose conversions and all contact filter comparisons passed")


if __name__ == '__main__':
    check()
