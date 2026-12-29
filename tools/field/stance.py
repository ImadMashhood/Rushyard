from pathlib import Path
field=Path(__file__).resolve().parents[2]/'art/Field'
import mujoco as m,numpy as np
from scipy.optimize import least_squares
from scipy.spatial.transform import Rotation as R
a=m.MjModel.from_xml_path(str(field/'Controller/one.xml')); d=m.MjData(a)
s=np.load(field/'Controller/seed.npz');i=s['length_starts'][6]
d.qpos[:3]=[0,0,.86]; d.qpos[3:7]=np.roll((R.from_rotvec([0,0,np.pi])*R.from_quat(s['grs'][i,0])).as_quat(),1);d.qpos[7:59]=s['dps'][i]
m.mj_kinematics(a,d)
print(d.xpos[[1,17,23,24,27,37,44,52]], d.qpos[3:7])
x=d.qpos.copy()
dof=np.r_[0:12,16:23,26:33,36:52]
def obj(q):
 d.qpos[2]=q[0]
 d.qpos[7+dof]=q[1:]
 m.mj_kinematics(a,d)
 return np.r_[(q[1:]-x[7+dof])*.109,(q[0]-.76)*1.7,((d.xpos[[44,52]]-[[-.04,-.27,.061],[-.04,.27,.061]])*[12,8,21]).ravel(),(d.xquat[[44,52],1:]*1.4).ravel(),(d.xpos[27]-[.42,-.06,.16])*8,(d.xpos[37]-[.36,.3,.36])*2,(d.xpos[17]-[.54,0,.85])*1.2,(d.xpos[23]-[.4,-.2,.68])*1.6]
lo,hi=a.jnt_range[dof+1].T
q=least_squares(obj,np.r_[.77,np.clip(x[7+dof],lo,hi)],bounds=(np.r_[.55,lo],np.r_[.9,hi]),max_nfev=55)
obj(q.x)
print(d.xpos[[1,17,23,24,27,37,44,52]].round(3))
print(d.qpos[7:59].round(3))
np.save(field/'stance.npy',d.qpos[:59])
