// Fixed-step pair constraints. Distances are yards, durations are seconds.
// Cleared by set(). Preserve contact metadata briefly after the whistle so
// the pose solver can hand off from live resistance to the correct fall.
struct WrapState
{
    int lead = -1, help = -1;
    float age = 0, balance = 1, hitSpeed = 0, facing = 0, flank = 0, joined = 0;
    V normal{}, support{}, velocity{}, approach{};
    float orbit=0, rotation=0, fallSide=0, fallForward=0, lostSupport=0;
    // Speeds at first touch, before the wrap solver shares momentum.
    V entry[2]{};
    bool low = false, stopped = false, crush = false;
    static constexpr int ReflexTicks=5;
    static bool crushing(V runner,V defender,V axis,bool belowPads)
    {
        const V dv=runner-defender;
        const float closing=(dv.x*axis.x+dv.y*axis.y)*.9144f;
        // Game tuning. Fast parallel pursuit and low tackles don't qualify.
        const float square=(runner.x*axis.x+runner.y*axis.y)*.9144f;
        return !belowPads && closing>=.90f*dv.length()*.9144f &&
            (closing>=16.7f || (square>=9.f && closing>=9.f && square>=.97f*runner.length()*.9144f));
    }
    bool limp() const { return crush && age+1.e-5f>=ReflexTicks/60.f; }
} wrap;
struct BlockState
{
    int other = -1;
    float age = 0, duration = 0, shed = 0, lateral = 0;
} block[16];
float stumble[16]{};
bool pressuredRelease = false;

bool engaged(int i) const
{
    return phase == Live && wrap.lead >= 7 &&
           (i == carrier || i == wrap.lead || i == wrap.help);
}

// A pass can be live while the original pair are finishing their collision.
// This contact never follows possession to the receiver or settles the down.
struct ReleaseContact
{
    WrapState grip{};
    float elapsed=0, force01=0, lateral=0, axial=0;
    bool falling=false;
    bool active() const { return grip.lead>=7 && elapsed<.84f; }
} releaseHit;
