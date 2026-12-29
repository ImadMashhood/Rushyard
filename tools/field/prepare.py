"""Export our single-character ProtoMotions MuJoCo setup and unaltered motion targets."""
import os, numpy as np, torch, mujoco as mj
from pathlib import Path
from protomotions.agents.evaluators.base_evaluator import BaseEvaluator
from protomotions.inference_agent import main

def export(ev):
    m=ev.env.simulator.model
    out=Path(os.environ['FIELD_CACHE'])
    mj.mj_saveLastXML(str(out/'one.xml'),m)
    arrays={k:getattr(m,k) for k in ('dof_armature','dof_damping','dof_frictionloss','jnt_stiffness','actuator_gear','actuator_gainprm','actuator_biasprm','actuator_biastype','actuator_forcerange','actuator_forcelimited','actuator_ctrllimited','geom_friction')}
    arrays.update({k:np.asarray(getattr(m.opt,k)) for k in ('solver','timestep','integrator','iterations','tolerance','cone','impratio','gravity','ls_iterations','disableflags')})
    np.savez(out/'settings.npz',**arrays)
    d=torch.load('data/motion_for_trackers/anatomic_soma_bones_seed_mini.pt',weights_only=False,map_location='cpu')
    np.savez(out/'seed.npz',**{k:v.numpy() for k,v in d.items() if isinstance(v,torch.Tensor)})
    print('SIZE',m.nbody,m.nq,m.nu,m.opt)
if __name__=='__main__':
    BaseEvaluator.simple_test_policy=export
    main()
