"""Offline CPU experiment. No weights from this script are loaded by the game."""
from pathlib import Path
import argparse
import sys
import time
import numpy as np

def features(sim, rise):
    # Capture immediately before teacher inference, never after integration.
    d = sim.d
    return np.r_[d.qpos[7:59], np.clip(d.qvel[6:58], -12., 12.),
                 sim.landing.goal[0], d.qpos[2], rise.elapsed/120.]

def collect(episodes):
    import recovery
    from field import engine
    from contact import WIDTH
    pool = recovery.RecoveryPool(engine(False), 1)
    rng = np.random.default_rng(2027)
    teacher = recovery.predict_solo
    x, y, groups = [], [], []
    def observe(requests):
        pending = [(sim, features(sim, ground.rising[0])) for sim, ground in requests
                   if ground is not None and 12 < ground.rising[0].elapsed <= 118]
        teacher(requests)
        for sim, row in pending:
            x.append(row)
            y.append(.27*(sim.d.ctrl[:52]-sim.landing.goal[0]))
            groups.append(episode)
    recovery.predict_solo = observe
    try:
        for episode in range(episodes):
            cmd = np.zeros(7+2*WIDTH, dtype='<f4')
            velocity = rng.uniform([.75,-3.], [7.5,3.])
            cmd[:7] = [6, 0, 2, *velocity, 1/60, rng.integers(18,41)]
            poses = cmd[7:].reshape(2, WIDTH)
            poses[:,2] = 1.02
            poses[:,6::4] = 1.
            poses[0,:2] = -velocity/60.
            poses[0,2] += rng.uniform(0., .035)
            for _ in range(320):
                state = pool.update(cmd)
                cmd[2] = 0
                if not np.isfinite(state).all():
                    raise ValueError("invalid teacher trajectory")
                if state[4]:
                    break
            else:
                raise RuntimeError("teacher did not finish")
    finally:
        recovery.predict_solo = teacher
        if pool.pool:
            pool.pool.shutdown()
    if len(set(groups)) != episodes:
        raise ValueError("missing teacher decisions in a recovery")
    return np.asarray(x), np.asarray(y), np.asarray(groups)

def predict(model,x):
    z = np.tanh((x-model['mean'])*model['scale'] @ model['w1'] + model['b1'])
    return np.clip(z @ model['w2'] + model['b2'], -.35, .35)

def fit(x,y,groups):
    if x.shape != (len(groups),158) or y.shape != (len(groups),52):
        raise ValueError("wrong observation or action shape")
    if not (np.isfinite(x).all() and np.isfinite(y).all()):
        raise ValueError("invalid training data")
    # Every fifth rollout is unseen, including all its adjacent frames.
    test = np.asarray(groups)%5 == 4
    if not test.any() or test.all():
        raise ValueError("missing held-out or training trajectories")
    a,b = x[~test],y[~test]
    mean = a.mean(0)
    scale = 1./np.maximum(a.std(0), .05)
    rng = np.random.default_rng(450)
    w1 = rng.normal(0.,158**-.5,(158,64))
    b1 = rng.uniform(-.5,.5,64)
    # Fixed nonlinear features, ridge-fit the 52 joint residuals together.
    h = np.tanh((a-mean)*scale @ w1 + b1)
    hc = h-h.mean(0)
    w2 = np.linalg.solve(hc.T@hc + np.eye(64)*.25, hc.T@(b-b.mean(0)))
    b2 = b.mean(0)-h.mean(0)@w2
    model = {k:v.astype('f4') for k,v in dict(mean=mean,scale=scale,
              w1=w1,b1=b1,w2=w2,b2=b2).items()}
    predicted = predict(model,x[test].astype('f4'))
    return model, float(np.mean(y[test]**2)), float(np.mean((y[test]-predicted)**2))

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--episodes',type=int,default=40)
    parser.add_argument('--out',type=Path,default=Path('candidate.npz'))
    args = parser.parse_args()
    if args.episodes < 10:
        parser.error('use at least 10 episodes')
    if args.out.exists():
        parser.error('choose a new output file')
    x,y,groups = collect(args.episodes)
    model, baseline, error = fit(x,y,groups)
    print('Teacher samples', len(x), 'held-out procedural MSE',baseline,'student MSE',error)
    if not (np.isfinite(error) and error < baseline):
        raise SystemExit('No improvement on unseen episodes, candidate discarded')
    one = x[-1].astype('f4')
    t = time.perf_counter()
    for _ in range(5000):
        predict(model,one)
    print('Forward microseconds excluding observation construction', (time.perf_counter()-t)*200)
    with args.out.open('xb') as f:
        np.savez(f,**model)
    print('Research weights only',args.out,args.out.stat().st_size,'bytes')

if __name__ == '__main__':
    sys.path.insert(0,str(Path(__file__).resolve().parent))
    main()
