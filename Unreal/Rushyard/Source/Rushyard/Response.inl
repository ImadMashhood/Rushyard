// Contact responses are part of the fixed-step match, never driven by render
// frame rate, visibility, camera distance or a quality preset. Only a player
// under load evaluates the network. Idle cost is one branch per athlete.
struct Reaction
{
    float input[8]{}, cm[11]{}, goal[11]{};
    V heading{}, displacement{}, drift{};
    float age=1, load=0, next=0;
    int decisions=0, padDecisions=0;
    float pad=0, extra[8]{}, target[8]{};
};
Reaction response[16]{};
float supportPhase[16]{};
bool disableResponse=false;
// Both networks work in the athlete's frame at entry. The sprint model
// supplies the new pad motion while the existing model still places the feet.
void predictResponse(Reaction &r)
{
    r.next+=1.f/30;
    const float t=lo(1,r.next/.60f);
    r.input[6]=t; r.input[7]=t*t;
    RushBalance::infer(r.input,r.goal);
    ++r.decisions;
    for(int j=0;j<11;++j)
        r.goal[j]=RushBalance::Scale[j]*limit(r.goal[j],-1.55f,1.55f)*lo(1,r.load*3);
    if (r.pad<=0) return;
    const float x[6]={r.input[0],r.input[1],r.input[3],r.input[4],t,t*t};
    RushImpact::infer(x,r.target);
    ++r.padDecisions;
    for (int k=0;k<8;++k) r.target[k]*=r.pad;
    for (int k=0;k<3;++k)
        r.goal[k]=r.goal[k]*(1-.72f*r.pad)+.72f*r.target[k==2 ? 4 : k];
}
void react(int i, V push, bool low, float strength, float pad=0)
{
    if(disableResponse || replayLock || push.length()<.01f || strength<.10f) return;
    auto &r=response[i];
    const V prior=r.heading*r.input[0]+V{r.heading.y,-r.heading.x}*r.input[1];
    const V net=push.unit()*limit(strength,0,1)+prior*(.5f*limit(1-r.age/.24f,0,1));
    const float speed=m[i].v.length();
    r.heading=speed>1.1f ? m[i].v.unit() : V{0,float((Yard::offense(i)?1:-1)*dir())};
    const V right{r.heading.y,-r.heading.x};
    r.load=lo(1,net.length());
    r.age=r.next=0;
    r.input[0]=dot(net.unit(),r.heading)*r.load;
    r.input[1]=dot(net.unit(),right)*r.load;
    r.input[2]=low ? -1.f : 1.f;
    // Forward foot separation and height difference in the shoulder frame.
    // Keep this estimate independent of render-rate IK and animation LOD.
    float strideWeight=limit(speed/6.f,0,1);
    const float footCycle=supportPhase[i]*6.28318531f;
    r.input[3]=strideWeight*.86f*__builtin_cosf(footCycle);
    r.input[4]=-strideWeight*.79f*__builtin_cosf(footCycle-1.12f);
    r.input[5]=limit(speed/8.f,0,1);
    r.drift=r.drift+net*.86f;
    r.pad=pad;
    if (pad>0)
    {
        // Begin the response on the contact tick, before group velocity replaces entry speed.
        predictResponse(r);
        for(int k=0;k<8;++k) r.extra[k]+=.5f*(r.target[k]-r.extra[k]);
        for(int k=0;k<11;++k) r.cm[k]+=.5f*(r.goal[k]-r.cm[k]);
    }
    else for(float &value:r.target) value=0;
}
void stepResponses(float dt)
{
    if (disableResponse || replayLock) return;
    for(int i=0;i<lineupSize();++i)
    {
        auto &r=response[i];
        if(phase==Live && m[i].down<=0)
        {
            float speed=m[i].v.length();
            supportPhase[i]+=dt*speed/limit(1.67f+.25f*speed,1.7f,4.68f);
            supportPhase[i]-=int(supportPhase[i]);
        }
        if (r.age>=.8f) continue;
        r.age+=dt;
        if (r.age>=.8f)
        {
            const int count=r.decisions, pads=r.padDecisions;
            r={}; r.decisions=count; r.padDecisions=pads;
            continue;
        }
        if (r.age+1.e-5f>=r.next && r.next<.599f) predictResponse(r);
        for (int k=0;k<8;++k)
            r.extra[k]+=((r.age>.60f ? 0.f : r.target[k])-r.extra[k])*lo(1,dt*32);
        if (phase==Live && i==carrier && wrap.lead>=7 && r.pad>0)
        {
            const V head={r.extra[2],r.extra[3]};
            collision.strain=hi(collision.strain,limit(head.length()/5.f,0,1));
        }
        // Compliant upper-body support. The student's neck and foot offsets
        // change the projected balance point, which feeds back into the grip.
        for(int j=0;j<11;++j)
            r.cm[j]+=((r.age>.60f ? 0.f : r.goal[j])-r.cm[j])*lo(1,dt*32);
        V right{r.heading.y,-r.heading.x};
        V supportTarget=r.heading*(r.cm[0]-.22f*(r.cm[3]+r.cm[6]))+
                  right*(r.cm[1]-.22f*(r.cm[4]+r.cm[7]));
        r.drift=r.drift+(supportTarget*.01f-r.displacement)*(dt*182.f)-r.drift*(dt*19.f);
        r.displacement=r.displacement+r.drift*dt;
    }
}
