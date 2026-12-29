float releaseSeconds() const
{
    const float t=limit((duration-.78f)/.74f,0,1);
    const float load=RushAir::LoadTime+.031f*t*t*(3-2*t);
    return lo(load,duration*.34f)*(pressuredRelease?.81f:1.f);
}
void retainRelease(const WrapState &source)
{
    if (replayLock || source.lead<7) return;
    auto &h=releaseHit;
    h.grip=source;
    const V lane=(aim-from).unit();
    h.lateral=dot(source.normal,V{lane.y,-lane.x});
    h.axial=dot(source.normal,lane);
    const float load=source.hitSpeed*(source.low?1.13f:1.f);
    h.force01=limit(.045f*load+.63f*(1-source.balance)+.22f*source.lostSupport,0,1);
    h.falling=h.force01>.48f;
    const int i=source.lead;
    const V motion=source.velocity-source.normal*(1.8f*h.force01);
    m[0].v=motion;
    m[i].v=motion+source.normal*1.15f;
    if (h.falling)
    {
        m[0].down=.78f;
        m[i].down=.57f;
    }
    else stumble[0]=hi(stumble[0],.24f*h.force01);
}
void stepRelease(float dt)
{
    auto &h=releaseHit;
    if (h.active()) { h.elapsed+=dt; return; }
    if (!passing || committed || carrier || replayLock || pressuredRelease ||
        h.grip.lead>=7 || travel>=releaseSeconds()) return;
    // Rushers can arrive between the button press and separation from the hand.
    // Ignore glances, coverage players already tied up, and post-release contact.
    int best=-1;
    float speed=2.5f;
    V axis{};
    for (int i=7;i<14;++i)
    {
        if (m[i].down>0 || stumble[i]>0 || block[i].other>=0) continue;
        const V offset=m[i].p-m[0].p;
        if (offset.length()>1.02f) continue;
        const V n=offset.unit();
        const float closing=dot(m[0].v-m[i].v,n);
        if (closing>speed) { best=i; speed=closing; axis=n; }
    }
    if (best<0) return;
    WrapState entry{};
    entry.lead=best;
    entry.normal=axis;
    entry.velocity=(m[0].v+m[best].v)*.5f;
    entry.hitSpeed=speed*leverage(best);
    entry.low=m[best].dodge>0;
    entry.approach=(aim-from).unit();
    entry.facing=dot(axis,entry.approach);
    entry.flank=dot(axis,V{entry.approach.y,-entry.approach.x});
    padHit(best,axis,axis*-1.f,.74f,.55f,entry.low);
    collision={};
    retainRelease(entry);
    burst=hi(burst,.21f);
}
