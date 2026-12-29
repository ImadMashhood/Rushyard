// One world's joints, contacts and support forces never alias another world.
// Mirrors Rise.support for a solo, live body (no pile clearance vector).
#include <mujoco/mujoco.h>
#include <algorithm>

struct Job {
    mjModel* m;
    mjData* d;
    const double* target;
    double height, stand, power;
    int steps;
};

static void support(const Job& j)
{
    auto& d=*j.d;
    const double weight=j.m->body_subtreemass[1]*j.power;
    for(int i=0;i<2;++i)
        d.xfrc_applied[6+i]=weight*std::clamp(-6.*d.qvel[i],-6.,6.);
    const double dz=j.height-d.xpos[5];
    d.xfrc_applied[8]=weight*std::clamp(7.4-3.2*j.stand+115*dz-23*d.qvel[2],-8.,14.);
    for(int bone : {1,10}) {
        double inverse[4], error[4], delta[3];
        mju_negQuat(inverse,d.xquat+4*bone);
        mju_mulQuat(error,j.target,inverse);
        mju_quat2Vel(delta,error,1.);
        const double gain=bone==1?310:155, drag=bone==1?28:17, cap=bone==1?150:85;
        for(int k=0;k<3;++k)
            d.xfrc_applied[6*bone+3+k]=j.power*std::clamp(gain*delta[k]-drag*d.cvel[6*bone+k],-cap,cap);
    }
}

extern "C" void recover_step(const Job* jobs,int count,int workers)
{
    #pragma omp parallel for num_threads(workers) schedule(dynamic,1) if(workers>1)
    for(int i=0;i<count;++i) {
        const auto& j=jobs[i];
        for(int k=0;k<j.steps;++k) {
            if(j.target && (k==0 || k==j.steps/2))support(j);
            mj_step(j.m,j.d);
        }
        mj_forward(j.m,j.d);
    }
}
