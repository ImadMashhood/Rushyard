// One world's joints, contacts and support forces never alias another world.
// Mirrors Rise.support for a solo, live body (no pile clearance vector).
#include <mujoco/mujoco.h>
#include <algorithm>
static_assert(sizeof(mjtNum)==sizeof(double));
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <atomic>
#endif

struct Job {
    mjModel* m;
    mjData* d;
    const double* target;
    double height, stand, power;
    int steps;
    int grounded;
    float* rotations;
    const int* joints;
    const double *cosine, *sine;
    const double* goal;
    double blend;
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

// Follow the same side-specific joint curve as the scalar fallback.
// The independent SOMA skeleton has one free root and 52 hinges.
static void animate(const Job& j)
{
    auto& d=*j.d;
    double previous[59], goal[59];
    std::copy_n(d.qpos,59,previous);
    std::copy_n(previous,2,goal);
    goal[2]=j.height;
    std::copy_n(j.target,4,goal+3);
    std::copy_n(j.goal,52,goal+7);
    mj_differentiatePos(j.m,d.qvel,1.,previous,goal);
    const double vertical=.055/j.blend, angular=.20/j.blend;
    d.qvel[2]=std::clamp(d.qvel[2],-vertical,vertical);
    for(int k=3;k<58;++k)d.qvel[k]=std::clamp(d.qvel[k],-angular,angular);
    mj_integratePos(j.m,d.qpos,d.qvel,j.blend);
    mj_fwdPosition(j.m,j.d);
    double lift=0;
    for(int k=0;k<d.ncon;++k)lift=std::max(lift,-d.contact[k].dist);
    if(lift>0){
        d.qpos[2]=std::min(d.qpos[2]+lift,previous[2]+.062);
        mj_kinematics(j.m,j.d);
    }
    mj_differentiatePos(j.m,d.qvel,1./60,previous,d.qpos);
    std::fill_n(d.qacc_warmstart,58,0.);
    std::fill_n(d.xfrc_applied,6*j.m->nbody,0.);
    std::copy_n(d.qpos+7,52,d.ctrl);
}

// Only independent worlds enter this loop. A zero-step row is animated.
static void integrate(Job& j)
{
    for(int k=0;k<j.steps;++k) {
        if(j.target && (k==0 || k==j.steps/2))support(j);
        mj_step(j.m,j.d);
    }
    if(j.steps)mj_forward(j.m,j.d);
    else animate(j);
    j.grounded=0;
    if(j.steps && j.d->qpos[2]<.68) {
        for(int k=0;k<j.d->ncon;++k) {
            const auto& c=j.d->contact[k];
            if(c.dist>.003 || (c.geom[0]!=0 && c.geom[1]!=0))continue;
            const int g=std::max(c.geom[0],c.geom[1]);
            const int b=j.m->geom_bodyid[g];
            if(b>=1 && b<=53){j.grounded=1;break;}
        }
    }
    if(!j.rotations)return;
    for(int k=0;k<21;++k) {
        const double* q=j.d->xquat+4*j.joints[k];
        const double c=j.cosine[k], s=j.sine[k];
        float* out=j.rotations+4*k;
        out[0]=float(q[1]*c+q[0]*s);
        out[1]=float(q[2]*c+q[3]*s);
        out[2]=float(q[3]*c-q[2]*s);
        out[3]=float(q[0]*c-q[1]*s);
    }
}

#ifdef _WIN32
// Use the OS pool so a packaged build needs no OpenMP redistributable.
struct Batch { Job* jobs; int count; std::atomic<int> next{0}; };
static void CALLBACK drain(PTP_CALLBACK_INSTANCE,void* context,PTP_WORK)
{
    auto& b=*static_cast<Batch*>(context);
    for(int i;(i=b.next.fetch_add(1))<b.count;)integrate(b.jobs[i]);
}
#endif

extern "C" int recovery_abi(){return int(sizeof(Job));}
extern "C" void recover_step(Job* jobs,int count,int workers)
{
#ifdef _WIN32
    Batch batch{jobs,count};
    PTP_WORK work=workers>1?CreateThreadpoolWork(drain,&batch,nullptr):nullptr;
    if(work)for(int i=1;i<workers;++i)SubmitThreadpoolWork(work);
    drain(nullptr,&batch,nullptr);
    if(work){WaitForThreadpoolWorkCallbacks(work,FALSE);CloseThreadpoolWork(work);}
#else
    #pragma omp parallel for num_threads(workers) schedule(dynamic,1) if(workers>1)
    for(int i=0;i<count;++i)integrate(jobs[i]);
#endif
}
