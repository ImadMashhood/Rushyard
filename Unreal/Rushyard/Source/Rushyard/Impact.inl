// Big upper-pad impacts only. "Awareness" is a tuning value for the game.
// The policy estimates motion. It was never trained to diagnose an injury.
struct ImpactState
{
    float severity=0, closing=0, strain=0;
    int awareness=100;
    bool confirmed=false, padContact=false;
    bool outCold() const { return confirmed && awareness<=20; }
    bool dazed() const { return confirmed && awareness<=60; }
} collision;

void padHit(int defender, V axis, V impulse, float load, float counter, bool low)
{
    const V relative=m[carrier].v-m[defender].v;
    const float closing=hi(0,dot(relative,axis));
    const float effective=closing * limit(1+.52f*(leverage(defender)-leverage(carrier)),.72f,1.28f);
    // Don't use total speed. Brushing a runner at full speed can transfer
    // very little momentum. Keep shin/hip tackles on the low-hit controller.
    const float strength=low || replayLock ? 0 : limit((effective-8.f)/6.f,0,1);
    if (!low && !replayLock) collision.padContact=true;
    if (strength>0)
    {
        collision.closing=hi(collision.closing,closing);
        collision.severity=hi(collision.severity,effective)+.25f*lo(collision.severity,effective);
    }
    react(carrier,impulse,low,load,strength);
    react(defender,impulse*-1.f,false,counter,strength);
}

// Short-lived gameplay modifier, indexed by roster ID (not position).
float recentLoad[2][10]{};
void confirmImpact()
{
    if (replayLock || wrap.stopped || collision.severity<=8.f) return;
    // A live wrap can still end in an escape, a throw or a score. Only
    // charge the carrier once the play actually ends on the tackle.
    collision.confirmed=true;
    float loss=(collision.severity-8.f)*5.25f + collision.strain*7.f +
               wrap.lostSupport*5.f + mag(wrap.rotation)*3.f;
    // The top end must be reachable in a normal match, where pursuit
    // steers toward a lead point and rarely produces maximum closing speed.
    float &recent=recentLoad[side][m[carrier].id];
    loss+=4.8f*hi(0,collision.severity-16.f)+recent;
    collision.awareness=int(limit(100.5f-loss,0,100));
    if (wrap.crush) collision.awareness=int(lo(20.f,float(collision.awareness)));
    recent=lo(14.f,recent+limit((collision.severity-10.f)*1.4f,0,12));
}
