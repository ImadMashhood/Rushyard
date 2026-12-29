// Each possession has at most one wrap with two defenders. A blocker
// cannot also be a carrier or a tackler. Handles are indices into m[].
void resetContacts()
{
    wrap = {};
    collision = {};
    pressuredRelease = false;
    releaseHit = {};
    for (int i = 0; i < MaxPlayers; ++i)
    {
        response[i]={};
        supportPhase[i]=.14f+i*.381966f;
        supportPhase[i]-=int(supportPhase[i]);
        stumble[i] = 0;
        block[i] = {};
    }
}
static float dot(V a, V b) { return a.x * b.x + a.y * b.y; }
float leverage(int i) const
{
    const int t = Yard::offense(i) ? side : 1 - side;
    return limit(force[t][m[i].id] * form[t][m[i].id] * (1-.0016f*wear[t][m[i].id][1]), .62f, 1.55f);
}
void detach(int i, float recovery)
{
    int j = block[i].other;
    if (j < 0) return;
    for (int p = 0; p < 2; ++p)
    {
        const int at = p ? j : i;
        block[at].other = -1;
        block[at].shed = recovery;
        m[at].contact = 0;
    }
}
// Resolve a decisive pad collision before attempting an upright block.
// Compare only momentum into the opponent. Parallel runners cannot truck.
int truck(int a,int b)
{
    if(a==carrier || b==carrier || m[a].down>0 || m[b].down>0 || engaged(b) ||
       block[a].other>=0 || block[b].other>=0 || block[a].shed>0 || block[b].shed>0 ||
       m[b].dodge>0)return -1;
    const V normal=(m[b].p-m[a].p).unit();
    const float va=dot(m[a].v,normal), vb=-dot(m[b].v,normal);
    if(va+vb<4.55f || hi(va,vb)<3.8f)return -1;
    auto power=[&](int j,float speed){
        return (hi(0,speed)+2.f)*leverage(j)*ability(j).driveHit();
    };
    const float edge=power(a,va)-power(b,vb);
    if(mag(edge)<2.55f)return -1;
    const int winner=edge>0?a:b, loser=edge>0?b:a;
    const V axis=normal*(edge>0?1.f:-1.f);
    m[winner].v=m[winner].v*.74f;
    m[loser].v=axis*limit(mag(edge)*.48f,1.8f,4.f);
    m[loser].down=limit(.55f+.046f*mag(edge),.72f,1.2f);
    block[winner].shed=.35f;
    block[loser].shed=m[loser].down+.15f;
    react(loser,axis,true,1.f);
    react(winner,axis*-1,false,.25f);
    return loser;
}
void punch(int a, int b)
{
    if (a == carrier || block[a].other >= 0 || block[b].other >= 0 ||
        block[a].shed > 0 || block[b].shed > 0 || engaged(b) || m[b].dodge > 0)
        return;
    const float outside = (m[b].p.x - m[a].p.x > 0) ? 1.f : -1.f;
    const float edge = mag(m[b].v.x - m[a].v.x);
    const float durationNow = limit((committed ? .54f : 1.02f) +
        .92f * (leverage(a) - leverage(b)) - .037f * edge, .19f, 1.48f);
    const V line=(m[b].p-m[a].p).unit();
    const float load=limit(.10f+.045f*dot(m[a].v-m[b].v,line),.14f,.74f);
    react(a,line*-1,false,load*leverage(b)/leverage(a));
    react(b,line,false,load*leverage(a)/leverage(b));
    block[a] = {b, 0, durationNow, 0, outside};
    block[b] = {a, 0, durationNow, 0, outside};
}
// The match swaps rosters on a pick. Practice keeps the original player
// indices, so its escort comes from the other side of the roster.
int returnAssignment(int guard, int candidates, int direction, V& screenPoint) const
{
    const auto& runner=m[carrier];
    const V lane=(runner.v+V{0,5.f*direction}).unit();
    const V ahead=runner.p+lane*2.4f;
    screenPoint=ahead+V{m[guard].p.x<runner.p.x?-1.35f:1.35f,0};
    int best=-1;
    float cost=1.e6f;
    for(int j=0;j<MaxPlayers;++j)
    {
        if(!(candidates&(1<<j)) || j==carrier || j==guard || m[j].down>0 ||
           engaged(j) || block[j].other>=0 || block[j].shed>0 || m[j].dodge>0)continue;
        const V gap=m[j].p-runner.p;
        const float reach=(m[j].p-m[guard].p).length();
        const float along=dot(gap,lane);
        if(along < -2.f && reach>1.65f && dot(m[j].v-runner.v,lane)<=0)continue;
        // Meet the pursuer on the ball side of his projected path. Favor
        // immediate shoulder contact over chasing a distant assignment.
        const float lead=limit((reach-.9f)/14.f,0,.42f);
        const V meet=m[j].p+m[j].v*lead;
        const V intercept=meet+(runner.p+runner.v*lead-meet).unit()*.50f;
        const float risk=(gap+(m[j].v-runner.v)*.24f).length();
        const float priority=.8f*(intercept-m[guard].p).length()+.56f*risk+
                          hi(0,-along)*.65f-(reach<=.98f?6.f:0.f);
        if(priority<cost){best=j;screenPoint=intercept;cost=priority;}
    }
    return best;
}
// Check the takeoff corridor before an AI pursuer commits to a dive.
// A teammate in another lane must never suppress a clean tackle.
bool screensLane(int guard,int chaser) const
{
    if(guard==carrier || m[guard].down>0 || block[guard].other>=0 || block[guard].shed>0)return false;
    const V chase=m[carrier].p-m[chaser].p;
    const V offset=m[guard].p-m[chaser].p;
    const float along=dot(offset,chase.unit());
    if(along<0 || along>lo(4.2f,chase.length()))return false;
    const float lead=lo(.21f,along/13.f);
    const V path=(chase+m[carrier].v*lead).unit();
    const V shoulder=offset+m[guard].v*lead;
    return (shoulder-path*dot(shoulder,path)).length()<1.02f;
}
void resolveBlocks(float dt,int escort=-1)
{
    const int direction=Yard::offense(escort)?dir():-1;
    for (int a = escort<0?0:escort; a < (escort<0?7:escort+1); ++a)
    {
        BlockState &pair = block[a];
        const int b = pair.other;
        if (b < 0) continue;
        Man &guard = m[a], &rush = m[b];
        V gap = rush.p - guard.p;
        if (a == carrier || guard.down || rush.down || engaged(b) || gap.length() > 1.48f)
        {
            detach(a, .12f);
            continue;
        }
        pair.age += dt;
        block[b].age = pair.age;
        // A sustained drive can buckle either side before a normal shed.
        const float leverageGap=leverage(a)*ability(a).driveHit()-leverage(b)*ability(b).driveHit();
        if(committed && pair.age>.28f && mag(leverageGap)*pair.age>.117f)
        {
            const int lost=leverageGap>0?b:a;
            const V push=gap.unit()*(leverageGap>0?1.f:-1.f);
            detach(a,.57f);
            m[lost].down=.73f;
            m[lost].v=push*2.65f;
            react(lost,push,true,.9f);
            continue;
        }
        if (pair.age >= pair.duration)
        {
            // The outside arm clears the pad. Give the rusher an escape lane
            // and prevent the same pair re-locking on the very next step.
            rush.v = V{pair.lateral * 4.5f, -4.2f * direction};
            guard.v = V{-pair.lateral * 1.4f, -1.2f * direction};
            detach(a, .38f);
            continue;
        }
        const V axis = gap.length() > .001f ? gap.unit() : V{0.f, float(direction)};
        const V across{axis.y, -axis.x};
        const float left = pair.duration - pair.age;
        const float slide = limit((.19f - left) * 6, 0, 1);
        const float anchor = leverage(a), power = leverage(b);
        const float drive = limit((anchor - power) * 4 + (committed ? .75f+leverageGap*6.f : -.67f), -3.6f, 3.5f);
        // Couple only the relative normal speed. Preserve a damped tangential
        // component so a rusher can work around a planted blocker.
        const V sway=(response[a].displacement+response[b].displacement)*1.95f;
        const V shared = sway + axis * drive + across * (.27f * dot(guard.v + rush.v, across));
        const V adjust = axis * (limit(gap.length() - .83f, -.14f, .16f) * .43f);
        guard.p = guard.p + adjust;
        rush.p = rush.p - adjust;
        const V lateral{slide * pair.lateral * 3.f, 0.f};
        guard.v = shared - lateral * .23f;
        rush.v = shared + lateral;
        guard.contact = rush.contact = .12f;
    }
}
void slip(int i, float durationNow)
{
    detach(i, .20f);
    Man &def = m[i];
    react(i,def.p-m[carrier].p,false,.91f);
    if (response[carrier].age>.42f) react(carrier,m[carrier].p-def.p,false,.29f);
    def.down = durationNow;
    def.v = (def.p - m[carrier].p).unit() * 4.8f + def.v * .2f;
    def.dodge = 0;
    burst = .22f;
    beatDefender();
}
void releaseGrip(bool passed)
{
    if (wrap.lead < 7) return;
    const int i = wrap.lead;
    if (passed)
    {
        pressuredRelease = true;
        stumble[i] = .30f;
        m[i].v = wrap.normal * -2.4f;
    }
    else
    {
        slip(i, .75f);
        stumble[carrier] = .29f;
        m[carrier].v = wrap.velocity * .55f + V{-wrap.normal.x * 3.2f, dir() * 5.2f};
    }
    clash.driven=clash.braced=false;
    wrap = {};
    collision = {};
}
void latch(int i)
{
    if (wrap.help >= 7 || i == wrap.lead || block[i].other >= 0 || stumble[i] > 0)
        return;
    Man &runner = m[carrier], &def = m[i];
    V axis = (def.p - runner.p).unit();
    if (axis.length() < .99f) axis = {0, float(dir())};
    if (wrap.lead >= 7)
    {
        if (dot(axis, wrap.normal) > .52f) return;
        wrap.help = i;
        wrap.joined = wrap.age;
        wrap.support = axis;
        padHit(i,axis,axis*-1,.63f*leverage(i),.55f,def.dodge>0);
        wrap.orbit=wrap.orbit*.44f+.095f*dot(def.v,V{axis.y,-axis.x});
        wrap.velocity = wrap.velocity * .69f + def.v * .31f;
        wrap.balance = hi(.16f, wrap.balance - .20f);
        return;
    }
    wrap = {};
    collision = {};
    if (shoulderContest(i,axis)) return;
    wrap.lead = i;
    wrap.low = def.dodge > 0;
    wrap.entry[0]=runner.v;
    wrap.entry[1]=def.v;
    wrap.crush=WrapState::crushing(runner.v,def.v,axis,wrap.low);
    wrap.normal = axis;
    V heading = runner.v.length() > 1 ? runner.v.unit() : V{0, float(dir())};
    wrap.approach=heading;
    wrap.facing = dot(axis, heading);
    wrap.flank = dot(axis, V{heading.y, -heading.x});
    const float drive=arcade && !replayLock ? ability(i).driveHit() : 1.f;
    wrap.hitSpeed = (runner.v - def.v).length() * leverage(i)*drive;
    const float ratio = leverage(carrier) / (leverage(i)*drive + leverage(carrier));
    wrap.velocity = runner.v * ratio + def.v * (1 - ratio);
    const V relative = def.v-runner.v;
    const V tangent{axis.y,-axis.x};
    const float closing=hi(0,-dot(relative,axis));
    if (wrap.low) clash.lowClosing=closing*leverage(i);
    if (clash.driven) wrap.balance=.78f;
    if (clash.braced) wrap.velocity=wrap.velocity+heading*1.45f;
    wrap.orbit=limit(dot(relative,tangent)*.37f,-5.f,5.f);
    const float intensity=limit(.15f+.052f*closing+.018f*relative.length(),.12f,1.f);
    const V impulse=axis*-1.f+relative.unit()*.42f;
    padHit(i,axis,impulse,intensity*(1-ratio)*2,intensity*ratio*1.55f,wrap.low);
    // Both bodies absorb the first impulse. Store the closing speed before
    // the impulse, since their velocities will converge during the struggle.
    runner.v = wrap.velocity - tangent*(wrap.orbit*(1-ratio));
    def.v = wrap.velocity + tangent*(wrap.orbit*ratio);
    def.dodge = 0;
    burst = clash.driven?.31f:.15f;
}
void bindTackler(int i, V &axis, float dt, float ageNow)
{
    Man &def = m[i], &runner = m[carrier];
    V gap = def.p - runner.p;
    if (gap.length() > .02f)
        axis = (axis * (1 - dt * 5) + gap.unit() * (dt * 5)).unit();
    const float settle = limit(ageNow * 8, 0, 1);
    const float radius = i == wrap.help ? .72f : wrap.low ? .78f : .655f;
    const V fix = (gap - axis * radius) * (.32f + settle * .39f);
    runner.p = runner.p + fix * .28f;
    def.p = def.p - fix * .72f;
    def.v = wrap.velocity+V{axis.y,-axis.x}*(wrap.orbit*.66f);
}
void sustain(float dt, bool effortNow)
{
    if (wrap.lead < 7) return;
    wrap.age += dt;
    const int i = wrap.lead;
    const bool assisted = wrap.help >= 7;
    const float strength = leverage(carrier), resistance = leverage(i);
    const float advantage = strength - resistance;
    const float rear = hi(0, -wrap.facing);
    const float hitLoad = limit(wrap.hitSpeed / 21, 0, 1);
    const bool surge = spin > .08f || shove > .04f || m[carrier].dodge > .05f;
    const bool driveThrough = effortNow && advantage + rear * .27f - hitLoad * .2f > .29f;
    if (!wrap.limp() && !assisted && wrap.age > .09f && wrap.balance > .17f &&
        ((surge && (!wrap.low || spin > 0)) || (driveThrough && wrap.age > .24f)))
    {
        releaseGrip(false);
        return;
    }
    // Transfer the runner's intended movement to the engaged group. A
    // square hit redirects the pair, a trailing grip preserves more drive.
    const V want = wrap.limp() ? wrap.velocity : m[carrier].v;
    const V drive = want * (.40f + rear * .17f) -
                    wrap.normal * ((.65f + 2.6f * hitLoad) * resistance);
    wrap.velocity = wrap.velocity + (drive - wrap.velocity) * lo(1, dt * (assisted ? 8 : 4.2f));
    if (assisted) wrap.velocity = wrap.velocity * (1 - lo(1, 4 * dt));
    // Integrate off-centre momentum around the contact axis. Preserve the
    // runner's entry frame while the defender swings into the new lane.
    wrap.orbit += dt*(limit(dot(want,V{-wrap.normal.y,wrap.normal.x}),-4,4)*.83f
                       -wrap.orbit*(assisted ? 10.f : 4.2f));
    const float turn=dt*wrap.orbit;
    wrap.rotation=limit(wrap.rotation+turn,-1.2f,1.2f);
    wrap.normal=(wrap.normal+V{wrap.normal.y,-wrap.normal.x}*turn).unit();
    bindTackler(i, wrap.normal, dt, wrap.age);
    if (assisted) bindTackler(wrap.help, wrap.support, dt, wrap.age - wrap.joined);
    const Reaction &body=response[carrier];
    const V projection=body.displacement+body.drift*.056f;
    const V lateral{wrap.approach.y,-wrap.approach.x};
    const float planted=__builtin_cosf(6.28318531f*supportPhase[carrier]);
    const float support=limit(.124f+.045f*planted*wrap.flank+.025f*advantage,.055f,.22f);
    wrap.lostSupport=limit((projection.length()-support)*6.f,0,1);
    const V correction=projection*(1.85f*wrap.lostSupport);
    wrap.velocity=wrap.velocity+correction*(dt*6.5f);
    m[carrier].v = wrap.velocity-V{wrap.normal.y,-wrap.normal.x}*(.32f*wrap.orbit);
    wrap.fallForward=limit(dot(wrap.velocity,wrap.approach)*.20f-wrap.facing*.55f+
                           dot(projection,wrap.approach)*2.8f,-1,1);
    wrap.fallSide=limit(dot(wrap.velocity,lateral)*.19f-wrap.flank*.65f+
                        dot(projection,lateral)*2.8f+wrap.rotation*.4f,-1,1);
    const float rate = 1.55f + hitLoad * 1.76f + (wrap.low ? 1.4f : 0) +
                       (assisted ? 3.2f : 0) - 1.25f * advantage - rear * .38f - (effortNow ? .16f : 0);
    const float load=rate+wrap.lostSupport*1.8f+.20f*mag(wrap.orbit)
                    -.31f*limit(1-projection.length()*8,0,1);
    wrap.balance = hi(0, wrap.balance - dt * hi(.97f, load));
    if (wrap.balance > 0 && !(wrap.limp() && wrap.age>=.23f)) return;
    ball = m[carrier].p;
    if (distance(ball.y) >= FieldLength && mag(ball.x) < Boundary) { end(Touchdown); return; }
    if (mag(ball.x) >= Boundary) { end(distance(ball.y) <= 0 ? Safety : Out); return; }
    // An evenly matched, slow standstill ends at forward progress. Keep
    // both participants standing and suppress the late-hit opportunity.
    wrap.stopped = committed && !assisted && !wrap.low && wrap.hitSpeed < 5.f &&
                   wrap.velocity.length() < 1.72f && mag(advantage) < .18f;
    if (assisted) m[wrap.help].down = 1.1f;
    end(distance(ball.y) <= 0 ? Safety : (carrier == 0 && !committed ? Sack : Tackle), i);
}
