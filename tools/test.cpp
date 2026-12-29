#include "test-fixture.h"
#include "../Unreal/Rushyard/Source/Rushyard/FourthPace.h"

static void checkFourthDown()
{
    namespace Clock = FourthPace;
    Drive d{};
    configure(d, 0, 1);
    d.spot = 25;
    d.goal = 35;
    d.down = 4;
    d.score[0] = 5;
    d.score[1] = 6;
    d.play = 2;
    d.set();
    d.replayLock = true; // Match BeginFourth() using the original play clock.
    int tick = -1;
    for (int frame = 0; frame <= 586; ++frame)
    {
        const int cue = Clock::Cue(frame);
        assert(cue >= Clock::Cue(frame - 1) && cue <= Clock::Cue(frame - 1) + 1);
        assert((cue < 48) == (frame < 109));
        assert((cue < 124) == (frame < 242));
        if (frame >= 344)
            assert(cue == frame - 194);
        while (tick < Clock::Tick(frame))
        {
            ++tick;
            d.step(Step, d.committed ? V{0, 1} : V{}, tick == 0 ? Snap : tick == 60 ? SlotPass : 0, Boost);
        }
        assert((d.phase == Huddle) == (frame < 192));
        assert(d.passing == (frame >= 236 && frame < 270));
        assert(d.carrier == (frame < 270 ? 0 : 6));
        assert((d.phase == Dead) == (frame >= 344));
    }
    assert(d.hit == 13 && d.call == Turnover && d.gain > 8 && d.gain < yards(d.goal - d.spot));
}

int main()
{
    checkFourthDown();
    Drive d{};
    // Points cap, budget and play recap must agree.
    d.init();
    d.style = 93;
    d.award(35, 1);
    d.award(10, 7);
    assert(d.nCredits == 1 && d.credits[0].points == 7 && d.earned == 7 && d.style == 100);
    d.step(Step, {}, Power, 0);
    d.award(10, 7);
    assert(d.nCredits == 0 && d.earned == 0);
    d.init();
    for (int i = 0; i < 9; i++)
        d.award(3, 2);
    int subtotal = 0;
    for (int i = 0; i < d.nCredits; i++)
        subtotal += d.credits[i].points;
    assert(d.nCredits == 5 && subtotal == d.earned && subtotal == 27);
    // Missed second input cannot repeat the opening attack. One clean follow-up is allowed.
    d.init();
    d.side = 1;
    d.set();
    d.step(Step, {}, Snap, 0);
    d.m[7].p=d.m[0].p+V{0,-.9f};
    d.end(Tackle, 7);
    d.freeze = 0;
    d.step(Step, {}, Move, 0);
    float reduced = d.form[1][0], before = d.style;
    d.step(Step, {}, Move, 0);
    assert(d.late && !d.secondHit && d.form[1][0] == reduced);
    for (int i = 0; i < 43; i++)
        d.step(Step, {}, 0, 0);
    assert(d.counterWindow() && d.form[1][0]<reduced && d.style==before+10);
    reduced=d.form[1][0]; before=d.style;
    d.step(Step, {}, Move, 0);
    assert(d.secondHit && d.style == before && d.form[1][0] == reduced && d.swing > 0);
    for (int i = 0; i < 19; i++)
        d.step(Step, {}, 0, 0);
    assert((d.m[d.attacker].p - d.m[d.victim].p).length() < .70f);
    for (int i = 0; i < 78; i++)
        d.step(Step, {}, Move, 0);
    assert(d.style == before + 12 && d.form[1][0] < reduced);
    d.advance();
    assert(!d.late && !d.secondHit && !d.follow && !d.nCredits);
    // Steering can recover a slightly early lock. Timeout costs one shot.
    d.init();
    d.step(Step, {}, Juice, 0);
    for (int i = 0; i < 39; i++)
        d.step(Step, i < 12 ? V{1, 0} : V{}, 0, 0);
    d.step(Step, {}, Juice, 0);
    assert(!d.timing && d.precision >= 77 && d.change == 10);
    d.init();
    d.step(Step, {}, Juice, 0);
    for (int i = 0; i < 85; i++)
        d.step(Step, {}, 0, 0);
    assert(!d.timing && !d.precision && d.change == -10 && d.shots == 1);

    d.init();
    d.step(Step, {}, Handoff, 0);
    assert(d.phase == Live && d.carrier == 3 && d.committed);
    // Wall vault leaves the field in the air and returns inside the sideline.
    for (int sign : {-1, 1})
    {
        d.init();
        d.step(Step, {}, Snap, 0);
        d.m[0].p = d.ball = {sign * (Boundary-1.f), 11};
        d.step(Step, {}, Move, 0);
        float far = 0;
        for (int i = 0; i*Step < VaultSeconds+.05f; i++)
        {
            d.step(Step, {0, 1}, 0, 0);
            far = hi(far, mag(d.ball.x));
        }
        assert(far > Boards-1 && far < Boards && mag(d.ball.x) < Boundary && d.phase == Live);
    }
    // A failed timing check costs speed, a successful one keeps an injured starter.
    d.init();
    d.step(Step, {}, Juice, 0);
    d.step(Step, {}, Juice, 0);
    assert(d.form[0][0] < 1);
    d.m[0].v = {0, 11};
    d.m[7].v = {0, -11};
    d.end(Tackle, 7);
    d.freeze = 0;
    assert(d.injury == 2 && d.patient == 0);
    d.step(Step, {}, Juice, 0);
    for (int i = 0; i < 48; i++)
        d.step(Step, {}, 0, 0);
    d.step(Step, {}, Juice, 0);
    assert(d.treated);
    d.advance();
    assert(d.picks[0][0] == 0);
    d.init();
    d.side = 1;
    d.set();
    d.m[0].v = {0, -11};
    d.m[7].v = {0, 11};
    d.end(Tackle, 7);
    d.freeze = 0;
    d.step(Step, {}, Move, 0);
    d.step(Step, {}, Finish, 0);
    assert(d.late && d.injury != 3);
    for (int i=0;i<45;++i) d.step(Step,{},0,0);
    assert(d.canCharge());
    for (int i=0;i<6;++i) {
        d.step(Step,{},Rally,0);
        d.step(Step,{},0,0);
    }
    assert(d.clash.kicking && d.injury!=3);
    for (int i=0;i<34;++i) d.step(Step,{},0,0);
    assert(d.clash.landed && d.injury == 3 && d.clash.cut>0);
    d.advance();
    assert(d.out[1][0] == 3 && d.picks[1][0] == 7);
    // Exercise the same bank route in space and against tight coverage.
    for (bool open : {true, false})
    {
        configure(d, 0, 1);
        d.step(Step, {}, Next, 0);
        assert(d.play == 1);
        d.step(Step, {}, Snap, 0);
        for (int i = 0; i < 45; i++)
            d.step(Step, {}, 0, 0);
        if (open)
            for (int k = 7; k < 14; ++k)
                d.m[k].p = {12, 55};
        d.step(Step, {}, LeftPass | Bank, 0);
        assert(d.passing && d.bankIntent);
        for (int i = 0; i < 150 && d.passing; i++)
        {
            d.step(Step, {}, 0, 0);
            assert(mag(d.ball.x) <= Boards);
        }
        assert(d.banked);
        if (open)
            assert(d.carrier == 1 && d.style >= 35);
        else
            assert(d.call == Pick && d.style == 0);
    }
    d.init();
    d.step(Step, {}, Snap, 0);
    d.m[0].p = {Boundary-.01f, 12*YardMetres};
    d.m[0].v = {6, 0};
    d.step(Step, {1, 0}, 0, 0);
    assert(d.call == Out && mag(d.gain - 2) < .001f);
    d.advance();
    assert(mag(yards(d.spot)-12) < .001f && d.down == 2);
    d.init();
    d.style = 100;
    d.down = 4;
    d.end(Incomplete);
    d.advance();
    assert(d.side == 1 && d.style == 100 && d.down == 1);
    d.step(Step, {}, Power, 0);
    assert(d.plays == 3 && d.style == 0);
    for (int i = 0; i < 3; i++)
    {
        d.step(Step, {}, Snap | Power, 0);
        d.award(90, 1);
        assert(d.style == 0);
        d.end(Incomplete);
        d.advance();
        assert(d.plays == 2 - i);
    }
    d.init();
    d.step(Step, {}, Juice, 0);
    assert(d.shots == 1 && d.timing);
    for (int f = 0; f < 49; f++)
        d.step(Step, {}, 0, 0);
    d.step(Step, {}, Juice, 0);
    assert(d.shots == 1 && d.form[0][0] > 1);
    d.step(Step, {}, Snap, 0);
    d.ball.y = 26*YardMetres;
    d.end(Tackle, 7);
    d.advance();
    assert(mag(yards(d.goal)-41) < .001f && mag(yards(d.spot)-26) < .001f && d.down == 1);
    d.side = 1;
    d.set();
    d.step(Step, {}, Snap, 0);
    d.end(Tackle, 9);
    d.freeze = 0;
    d.step(Step, {}, Move, 0);
    assert(d.late);
    auto style = d.style;
    d.step(Step, {}, Move, 0);
    assert(d.style == style);
    d.init();
    d.score[0] = 6;
    d.score[1] = 6;
    d.end(Touchdown);
    d.advance();
    assert(d.phase == Final && d.score[0] == 7);
    int outcomes[11] = {}, snaps = 0;
    for (int a = 0; a < 4; a++)
        for (int b = 0; b < 4; b++)
            if (a != b)
            {
                configure(d, a, b);
                for (int i = 0; i < 60 * 1200 && d.phase != Final; i++)
                {
                    int actions = 0;
                    if (d.phase == Huddle)
                    {
                        actions = Snap;
                        snaps++;
                        if (d.serial % 3 == 0)
                            actions |= Next;
                        if (d.style == 100 && !d.side)
                            actions |= Power;
                    }
                    if (d.phase == Dead)
                        actions = Snap;
                    if (!d.side && d.phase == Live)
                    {
                        if (!d.carrier && !d.passing && d.clock > 1.36f)
                            actions |= d.serial % 2 ? LeftPass : RightPass;
                        if (d.carrier && d.cool == 0)
                            actions |= Move;
                    }
                    int phase = d.phase;
                    d.step(Step, {0, (!d.side && d.carrier) ? 1.f : 0.f}, actions,
                           Boost | (d.serial % 2 ? Bank : 0));
                    if (d.phase == Dead && phase == Live)
                        outcomes[d.call]++;
                    assert(d.side == 0 || d.side == 1);
                    assert(d.down >= 1 && d.down <= 4 && d.style >= 0 && d.style <= 100 && d.spot >= 0 &&
                           d.spot <= FieldLength);
                    for (auto &p : d.m)
                        assert(mag(p.p.x) <= Boards && p.p.y >= -EndZone && p.p.y <= FieldLength+EndZone);
                }
                assert(d.phase == Final && (d.score[0] == 7 || d.score[1] == 7));
                printf("%s %d : %d %s\n", Clubs[a], d.score[0], d.score[1], Clubs[b]);
            }
    printf("%d snaps, %d tackles, %d touchdowns, %d first downs\n", snaps, outcomes[Tackle],
           outcomes[Touchdown], outcomes[First]);
    assert(outcomes[Tackle] > 0 && outcomes[First] > 0 && outcomes[Touchdown] >= 84);
    return 0;
}
