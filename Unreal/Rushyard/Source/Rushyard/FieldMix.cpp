#include "FieldMix.h"
#include "YardMode.h"
#include "Camera/CameraActor.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "Sound/SoundWaveProcedural.h"
#include "HAL/FileManager.h"
#include "Sound/SoundAttenuation.h"
#include "UnrealClient.h"
#include "AudioMixerBlueprintLibrary.h"

namespace FieldSound
{
struct Set {const TCHAR* Name;int Count;};
constexpr Set Groups[]={
    {TEXT("Step"),5},{TEXT("Land"),5},{TEXT("Clash"),5},{TEXT("Skip"),5},{TEXT("Catch"),5},
    {TEXT("Groan"),2},{TEXT("Whistle"),3},{TEXT("Call"),5},{TEXT("Effort"),7},
    {TEXT("Crush"),3},{TEXT("Cut"),3},{TEXT("Snap"),3},{TEXT("Throw"),3},{TEXT("Tip"),3},{TEXT("Rush"),3}
};
FName Variant(const TCHAR* Group,int Id)
{
    return FName(*FString::Printf(TEXT("%s%d"),Group,Id));
}
}

void AYardHUD::StartFieldSound()
{
    auto& M=MixState;
    M.audit=FParse::Param(FCommandLine::Get(),TEXT("SoundAudit"));
    FParse::Value(FCommandLine::Get(),TEXT("SoundPreview="),M.preview);
    auto Volume=[](const TCHAR* Key,float& V)
    {
        FParse::Value(FCommandLine::Get(),Key,V);
        V=FMath::Clamp(V,0.f,1.f);
    };
    Volume(TEXT("MixMaster="),M.master);
    Volume(TEXT("MixCrowd="),M.stadium);
    Volume(TEXT("MixField="),M.field);
    Volume(TEXT("MixUI="),M.controls);
    if(!M.audit && !M.preview && (M.master==0 || !GetWorld()->AllowAudioPlayback()))return;
    auto Load=[this](FName Name)
    {
        FString Path=FString::Printf(TEXT("/Game/Yard/PlayAudio/%s.%s"),*Name.ToString(),*Name.ToString());
        if(auto* Wave=LoadObject<USoundWave>(nullptr,*Path))FieldBank.Add(Name,Wave);
        else UE_LOG(LogTemp,Error,TEXT("Missing field sound %s"),*Path);
    };
    for(auto Group:FieldSound::Groups)
        for(int I=0;I<Group.Count;I++)Load(FieldSound::Variant(Group.Name,I));
    for(const TCHAR* Name:{TEXT("Stands"),TEXT("Surge"),TEXT("Score"),TEXT("Cheer"),TEXT("Rise"),
        TEXT("Horn"),TEXT("Boot"),TEXT("Slam"),TEXT("Line"),TEXT("Twin"),TEXT("Mesh"),TEXT("Facemask"),TEXT("Spiral"),TEXT("Gear"),TEXT("Laces"),TEXT("Break"),TEXT("Pulse"),TEXT("Race"),TEXT("Salute"),
        TEXT("Tick"),TEXT("Choose"),TEXT("Lock"),TEXT("Back"),TEXT("Deny"),TEXT("Page")})Load(Name);
    FieldPan=NewObject<USoundAttenuation>(this);
    FieldPan->Attenuation.bSpatialize=true;
    FieldPan->Attenuation.bAttenuate=true;
    FieldPan->Attenuation.AttenuationShape=EAttenuationShape::Sphere;
    FieldPan->Attenuation.AttenuationShapeExtents=FVector(1150.f,0,0);
    FieldPan->Attenuation.FalloffDistance=3450.f;
    if(M.preview>0)UAudioMixerBlueprintLibrary::StartRecordingOutput(this,M.preview/30.f+.5f);
    auto Loop=[this](FName Id)->UAudioComponent*
    {
        auto* Wave=FieldBank.FindRef(Id).Get();
        if(!Wave)return nullptr;
        return UGameplayStatics::SpawnSound2D(this,Wave,.001f,1.f,0.f,nullptr,false,false);
    };
    CrowdLoop=Loop(TEXT("Stands"));
    RoarLoop=Loop(TEXT("Surge"));
    UE_LOG(LogTemp,Display,TEXT("Field mix loaded %d sounds, ambience %d/%d"),FieldBank.Num(),CrowdLoop!=nullptr,RoarLoop!=nullptr);
}

void AYardHUD::CueField(FName Id,float Gain,float Pitch,int Actor)
{
    if(MatchNet.Host && MatchNet.Active())
    {
        for(int I=0;I<UE_ARRAY_COUNT(FMatchLink::Sounds);++I)
            if(Id==FMatchLink::Sounds[I])
            {
                MatchNet.View.SignalId=I;
                ++MatchNet.View.Signal;
                break;
            }
    }
    auto* Wave=FieldBank.FindRef(Id).Get();
    if(!Wave)return;
    auto& M=MixState;
    const bool MenuCue=Id==TEXT("Tick") || Id==TEXT("Choose") || Id==TEXT("Lock") ||
        Id==TEXT("Back") || Id==TEXT("Deny") || Id==TEXT("Page");
    const bool Fans=Id==TEXT("Horn") || Id==TEXT("Score") || Id==TEXT("Rise") || Id==TEXT("Cheer") ||
        Id==TEXT("Groan0") || Id==TEXT("Groan1");
    Gain*=M.master*(MenuCue?M.controls:Fans?M.stadium:M.field);
    if(Gain<.001f)return;
    float Pan=0;
    if(Actor>=0 && Actor<Yard::lineupSize() && Follow)
    {
        // The Unreal listener follows the camera. Retain world depth,
        // elevation and direction for the entire sound, including rear cues.
        const auto P=Game.m[Actor].p;
        const FVector Eye=Follow->GetActorLocation(),Front=Follow->GetActorForwardVector(),Right=Follow->GetActorRightVector();
        const bool Step=Id.ToString().StartsWith(TEXT("Step"));
        const FVector Origin(P.y*100,P.x*100,Step?7:105);
        FVector Delta=Origin-Eye;
        Pan=FMath::Clamp(float((Delta|Right)/FMath::Max(210.,FMath::Abs(Delta|Front))),-.88f,.88f);
        UGameplayStatics::PlaySoundAtLocation(this,Wave,Origin,Gain,Pitch,0,FieldPan);
    }
    else UGameplayStatics::PlaySound2D(this,Wave,Gain,Pitch);
    if(M.audit)UE_LOG(LogTemp,Display,TEXT("FieldFX %d %s %.4f %.4f %.4f"),M.frame,*Id.ToString(),Gain,Pitch,Pan);
}

void AYardHUD::VaryField(const TCHAR* Group,int Count,float Gain,int Actor,float Pitch)
{
    auto& M=MixState;
    int& Last=M.previous.FindOrAdd(FName(Group));
    Last=(Last+M.variation.RandRange(1,Count-1))%Count;
    CueField(FieldSound::Variant(Group,Last),Gain,Pitch*M.variation.FRandRange(.955f,1.052f),Actor);
}

void AYardHUD::TickFieldSound(float Dt)
{
    if(!FieldBank.Num())return;
    using P=Yard::PassPractice;
    using D=Yard::Drive;
    auto& M=MixState;
    const auto& L=M.last;
    FFieldMix::Frame N;
    ++M.frame;
    Dt=FMath::Clamp(Dt,0.f,.1f);
    for(float* T:{&M.duck,&M.focus,&M.contact,&M.body,&M.reaction,&M.stepGap,&M.blocks,&M.pulse,&M.breath,&M.whistle,&M.ui,&M.voice})
        *T=FMath::Max(0.f,*T-Dt);
    for(float& T:M.steps)T=FMath::Max(0.f,T-Dt);
    N.menu=InMenu && !Fourth && !ArenaStudy;
    N.paused=Halted;
    N.book=Book;
    N.selection=Choice[0]+Yard::ClubCount*Choice[1];
    N.role=PassLab?int(PlayCorner)*16+UserCorner:OneHit?ControlSeat:Game.ctrl;
    N.play=Game.play;
    N.intent=Practice.intent;
    N.pattern=Practice.pattern;
    N.stage=Practice.phase;
    N.ready=PassLab?N.stage==P::Ready:OneHit?!RepStarted:Game.phase==Yard::Huddle;
    N.live=!N.menu && (PassLab?!N.ready&&!Practice.ended&&!RepCall:OneHit?RepStarted&&!RepCall:Game.phase==Yard::Live);
    N.call=OneHit?RepCall:Game.phase>=Yard::Dead?Game.call:0;
    if(PassLab && !N.call && Practice.ended)N.call=Practice.phase==P::Miss?Yard::Incomplete:Yard::Tackle;
    N.carrier=FMath::Clamp(Game.carrier,0,Yard::lineupSize()-1);
    N.flight=PassLab?Practice.airborne && N.stage==P::Flight:Game.passing;
    N.tip=PassLab && (Practice.tipped || Practice.dropped);
    N.bank=Game.banked;
    N.pick=PassLab?HasPick():Game.signal==D::ReturnPick || N.call==Yard::Pick;
    N.hop=Backfield.hops+Practice.hops;
    N.catcher=Backfield.recovered;
    N.stripped=Backfield.fumbled || Game.duel.kind==D::Loose;
    N.signal=Game.signalTime>0?Game.signal:D::Quiet;
    N.flag=Backfield.flag;
    N.physical=Physical.Tick>=0 && !Physical.Resumed && !Physical.SoloRise && !Physical.Securing;
    N.ground=Physical.Grounded || Physical.DefenderDown;
    N.lead=Game.wrap.lead;
    N.help=Game.wrap.help;
    N.burst=Game.burst;
    N.spin=Game.spin;
    N.hurdle=Game.hurdle+Game.vault;
    N.big=BigHit.Active(); N.age=BigHit.Age;
    N.rare=Backfield.highlight>0;
    N.race=Contest.Racing || Game.duel.active();
    N.round=Contest.Round;
    N.taps=Game.duel.taps[0]+Game.clash.taps+Presses;
    N.progress=Contest.Progress[PassLab || OneHit?ControlSeat==1:Game.side!=0];
    N.beat=Contest.Beat; N.released=Contest.Released;
    N.blows=Game.clash.blows;
    N.hot=Game.hot;
    N.stored=Game.highlights.stored;
    N.treated=Game.treated;
    N.scan=false;
    N.score=Game.score[0]+Game.score[1];
    for(int J=0;J<2;J++)N.move[J]=DuelMoves[J].Kind;
    for(int I=0;I<Yard::lineupSize();I++)
    {
        const auto& A=Movers[I];
        N.plant[I]=(A.Planted[0] || A.Supporting[0]) | ((A.Planted[1] || A.Supporting[1])<<1);
        N.stride[I]=A.Step;
        N.block[I]=Game.block[I].other;
    }
    const int Ball=N.carrier;
    const bool Fresh=M.started;
    const bool Reset=N.ready && !L.ready;
    const bool Snap=N.live && (!L.live || L.menu) && !L.flight && !N.call && !N.race && N.beat<0;
    const bool Finish=N.call && N.call!=L.call;
    const bool NewBig=N.big && (!L.big || N.age<L.age);
    const bool Hands=N.signal==D::Secured && L.signal!=N.signal;
    const bool Swat=N.signal==D::Breakup && L.signal!=N.signal;
    const bool Turn=N.pick && !L.pick;
    auto React=[&](FName Id,float Gain,float Wait=1.65f)
    {
        if(M.reaction>0)return;
        CueField(Id,Gain);
        M.reaction=Wait;
    };
    auto Effort=[&](int Id,float Vol)
    {
        if(M.breath>0)return;
        VaryField(TEXT("Effort"),7,Vol,Id);M.breath=.67f;
    };
    if(Fresh && (N.menu!=L.menu || N.paused!=L.paused))
    {
        CueField(N.menu || N.paused?TEXT("Back"):TEXT("Lock"),.43f);
        M.ui=.12f;
    }
    if(Fresh && !M.ui)
    {
        if(N.book!=L.book || (N.ready && (N.pattern!=L.pattern || N.play!=L.play)))
            CueField(TEXT("Page"),.32f);
        else if(N.selection!=L.selection || N.role!=L.role || (N.flight && N.intent!=L.intent))
            CueField(N.menu || N.book?TEXT("Choose"):TEXT("Tick"),N.menu?.32f:.20f);
        else if(N.flag && !L.flag)CueField(TEXT("Deny"),.27f);
        else if(N.treated && !L.treated)CueField(TEXT("Lock"),.39f);
    }
    if(Reset || Snap || N.menu)M.pendingCall=0;
    if(!N.paused && M.pendingCall && (M.delay-=Dt)<=0)
    {
        CueField(M.pendingCall==Yard::Touchdown?TEXT("Whistle2"):M.pendingCall==Yard::Out || M.pendingCall==Yard::Incomplete?TEXT("Whistle1"):TEXT("Whistle0"),.225f,M.variation.FRandRange(.94f,1.04f));
        M.pendingCall=0;
    }
    if(!N.menu && !N.paused && !ArenaStudy && Fresh && !Reset)
    {
        if(Snap)
        {
            VaryField(TEXT("Snap"),3,.39f,Ball);
            if(!M.voice)
            {
                CueField(TEXT("Call2"),.29f,M.variation.FRandRange(.93f,1.04f),Ball);
                M.voice=1.4f;
            }
        }
        if(N.flight && !L.flight)
        {
            const float Speed=PassLab?(Practice.type==P::Bullet?1.19f:Practice.type==P::Lob?.88f:1.f):1.f;
            VaryField(TEXT("Throw"),3,.32f,L.carrier,Speed);
            CueField(TEXT("Laces"),.10f,Speed,L.carrier);
        }
        const float PriorFlight=M.flightAge;
        M.flightAge=N.flight?M.flightAge+Dt:0;
        if(N.flight && M.flightAge>=.125f && PriorFlight<.125f)
            CueField(TEXT("Spiral"),.19f,PassLab && Practice.type==P::Bullet?1.42f:1.f,Game.receiver);
        if(N.bank && !L.bank)VaryField(TEXT("Clash"),5,.39f,-1,1.35f);
        if((N.tip&&!L.tip) || Swat)
        {
            VaryField(TEXT("Tip"),3,.55f,Game.receiver);
            React(TEXT("Groan0"),.22f);
        }
        if(N.hop>L.hop || (Finish && N.call==Yard::Incomplete && !N.hop && !Swat))
            VaryField(TEXT("Skip"),5,.44f/FMath::Max(1,N.hop),-1,1.f+.04f*N.hop);
        if((N.stripped && !L.stripped) || (N.signal==D::Stripped && N.signal!=L.signal))
        {
            VaryField(TEXT("Tip"),3,.64f,Ball,.91f);
            if(!M.voice) {CueField(TEXT("Call4"),.26f,.93f,Ball);M.voice=1.65f;}
            React(TEXT("Groan1"),.33f);
        }
        const bool SkyCatch=Contest.Style==FDuelContest::Moss && N.beat>=0;
        const bool Complete=Turn || Hands || (!SkyCatch && L.flight && !N.flight && N.call!=Yard::Incomplete &&
            !Swat && (N.carrier!=L.carrier || (PassLab && N.stage==P::Complete)));
        if(Complete || (N.catcher>=0 && L.catcher<0))
        {
            VaryField(TEXT("Catch"),5,.51f,Ball);
            if(Turn || N.rare)React(TEXT("Cheer"),.41f);
            else if(!Finish)React(TEXT("Rise"),.24f);
        }
        else if(N.live && L.live && !N.flight && !L.flight && Ball!=L.carrier)
            CueField(TEXT("Mesh"),.4f,.93f,Ball);
        if(N.race && (!L.race || N.round!=L.round))CueField(TEXT("Race"),.45f);
        if((N.progress>L.progress && N.race) || N.taps>L.taps)
            CueField(TEXT("Tick"),.34f,1+FMath::Clamp(N.progress,.0f,1.f)*.6f);
        if(N.race && !M.pulse) {CueField(TEXT("Pulse"),.31f);M.pulse=.53f;}
        if((N.hot && !L.hot) || (N.rare && !L.rare) || NewBig)
        {
            M.focus=1.23f;
            CueField(TEXT("Break"),.36f);
        }
        if(N.stored && !L.stored)CueField(TEXT("Lock"),.34f);
        for(int J=0;J<2;J++)
        {
            if(!N.move[J] || N.move[J]==L.move[J])continue;
            int Who=J?Physical.Actor[1]:Ball;
            if(N.move[J]<=FDuelMove::CutRight)VaryField(TEXT("Cut"),3,.48f,Who);
            else
            {
                VaryField(TEXT("Rush"),3,.28f,Who,N.move[J]==FDuelMove::Spin?1.26f:.94f);
                CueField(TEXT("Gear"),.18f,1.04f,Who);
            }
        }
        if((N.spin>L.spin || N.hurdle>L.hurdle) && !N.move[0])
            VaryField(TEXT("Rush"),3,.37f,Ball,N.spin>0?1.27f:.87f);
        // The orbit starts before impact. Consume the solver hand-off or
        // the particular action's contact beat, never the early camera cue.
        const auto Crossed=[&](int T){return L.beat<T && N.beat>=T;};
        const bool Classic=Contest.Style==FDuelContest::Classic;
        const bool Escape=Contest.Style==FDuelContest::Double && !Contest.DefenderWins;
        const bool AirKick=SkyCatch && Crossed(91);
        const bool Strike=Classic?Crossed(Contest.ContactBeat()+1):
            SkyCatch?AirKick:Escape?Crossed(22):N.released&&!L.released;
        if(SkyCatch && Crossed(24))
        {
            VaryField(TEXT("Catch"),5,.55f,Ball);
            React(TEXT("Cheer"),.34f);
        }
        if(SkyCatch && Crossed(47))VaryField(TEXT("Land"),5,.41f,Ball);
        bool Massive=Strike || (N.beat<0 && NewBig && BigHit.Event!=FHitStick::Cooked && BigHit.Event!=FHitStick::Save);
        bool Contact=(N.physical&&!L.physical) || (N.lead>=0 && L.lead<0) || N.burst>L.burst || N.blows>L.blows ||
            (N.help>=0 && L.help<0) || (Finish && (N.call==Yard::Tackle || N.call==Yard::Sack) && !N.ground);
        if(Massive || (Contact && !M.contact))
        {
            const float Force=FMath::Max(Game.wrap.hitSpeed,Game.collision.severity);
            const bool Heavy=Massive || Force>11 || Game.clash.landed || Game.wrap.crush;
            if(Strike)
            {
                const TCHAR* Signature=Classic?(Contest.DefenderWins?TEXT("Boot"):TEXT("Slam")):
                    AirKick || Escape || !Contest.DefenderWins?TEXT("Boot"):
                    Contest.Style==FDuelContest::Double && Contest.LowWon && Contest.HighWon?TEXT("Twin"):TEXT("Line");
                CueField(Signature,.76f,1.f,Ball);
            }
            else if(Heavy && N.big && (BigHit.Event==FHitStick::Masks || BigHit.Event==FHitStick::KneeHelmet))
                CueField(TEXT("Facemask"),.74f,.965f,Ball);
            else if(Heavy)VaryField(TEXT("Crush"),3,.72f,Ball);
            else VaryField(TEXT("Clash"),5,Force>7?.61f:.47f,Ball);
            Effort(Ball,Heavy?.31f:.21f);
            M.contact=Strike?.55f:.34f;M.duck=Heavy?.39f:.19f;
            if(Heavy) {M.reaction=0;React(TEXT("Groan1"),.43f);}
        }
        if((N.ground && !L.ground) || (Finish && N.call==Yard::Tackle && !N.ground))
        {
            if(!M.body)VaryField(TEXT("Land"),5,M.contact>.26f?.23f:.48f,Ball,.91f);
            M.body=.40f;
        }
        if(NewBig && !Massive && N.beat<0)React(TEXT("Cheer"),.36f);
        if(Finish && !M.whistle)
        {
            M.whistle=1;
            M.pendingCall=N.call;M.delay=Massive?.36f:.19f;
        }
        if((Finish && N.call==Yard::Touchdown) || N.score>L.score)
        {
            CueField(TEXT("Score"),.55f);
            CueField(TEXT("Horn"),.32f);
            CueField(TEXT("Salute"),.52f);
            M.reaction=4;
        }
        else if(Finish && (N.call==Yard::Sack || N.call==Yard::First || N.call==Yard::Turnover))
            React(TEXT("Cheer"),.38f);
        else if(Finish && N.call==Yard::Incomplete)React(TEXT("Groan0"),.24f);
        // Prioritize the player and carrier, then one nearby foot at a time.
        // Actual plant edges take priority over a stride phase crossing.
        if(N.live && !N.race && !N.scan && !N.big)
        {
            int User=PassLab?UserSlot():OneHit?Physical.Actor[ControlSeat==1]:Game.ctrl;
            if(User<0 || User>=Yard::lineupSize())User=Ball;
            for(int J=-2;J<Yard::lineupSize();J++)
            {
                const int I=J==-2?User:J==-1?Ball:J;
                if(OneHit && !PassLab && I!=3 && I!=10)continue;
                if(PassLab && !PracticeActive(I))continue;
                const bool Lead=I==Ball || I==User;
                const float Distance=(Game.m[I].p-Game.m[User].p).length();
                if((PassLab || !OneHit) && N.block[I]>=0 && N.block[I]!=L.block[I] && !M.blocks && Distance<13)
                {
                    VaryField(TEXT("Clash"),5,.19f,I,1.14f);M.blocks=.22f;
                }
                const float Speed=Game.m[I].v.length();
                if(M.steps[I] || Speed<1.15f || Game.m[I].down>0 || (!Lead && (Distance>13 || M.stepGap)))continue;
                if(Movers[I].Dive>.15f || Movers[I].Fall>.12f || (N.physical && !Physical.Recovering &&
                    (I==Physical.Actor[0] || I==Physical.Actor[1])))continue;
                const bool Plant=(N.plant[I]&~L.plant[I])!=0;
                const bool Cross=(N.stride[I]>=.5f)!=(L.stride[I]>=.5f);
                if(!Plant && (!Cross || !Lead || N.plant[I]))continue;
                float Load=FMath::Clamp(Speed*.115f,.36f,1.f);
                VaryField(TEXT("Step"),5,Load*(Lead?.25f:.135f),I,.89f+.16f*Load);
                M.steps[I]=.143f;
                if(!Lead)M.stepGap=.103f;
            }
        }
    }
    if(Fresh && Reset && !N.menu && !M.voice && !Fourth)
    {
        CueField(M.variation.FRand()<.55f?TEXT("Call0"):TEXT("Call1"),.20f,.96f,Ball);M.voice=.66f;
    }
    // Launch velocity during a knockdown isn't an open-field sprint.
    if(!N.paused && N.live && !M.voice && !N.race && !N.flight && !N.stripped && !N.big && Game.committed &&
        !N.physical && !N.ground && !M.contact && !M.focus && N.beat<0 && N.lead<0 &&
        Game.m[Ball].down<=0 && Movers[Ball].Fall<.1f && Movers[Ball].Dive<.1f &&
        Game.m[Ball].v.length()>6.8f && M.variation.FRand()<Dt*.19f)
    {
        CueField(TEXT("Call3"),.15f,.96f,Ball);M.voice=7.f;
    }
    // A rise in intensity comes from the crowd's performance, not a pitch
    // change. Pull both ambience stems under dialogue and transient impacts.
    const float Dip=N.paused?.11f:N.scan?.06f:M.duck>0?.29f:M.focus>0 || N.race?.43f:M.voice>1?.79f:1.f;
    const float Bed=N.menu?.069f:N.live?.217f:.14f;
    const float Roar=N.menu?.009f:N.flight?.165f:N.live?(Game.committed?.213f:.12f):.025f;
    M.bed=FMath::FInterpTo(M.bed,Bed*Dip,Dt,Dip<1?18.f:3.5f);
    M.roar=FMath::FInterpTo(M.roar,Roar*Dip,Dt,Dip<1?18.f:2.6f);
    float A=M.bed*M.master*M.stadium,B=M.roar*M.master*M.stadium;
    if(CrowdLoop)CrowdLoop->SetVolumeMultiplier(A);
    if(RoarLoop)RoarLoop->SetVolumeMultiplier(B);
    if(M.audit)UE_LOG(LogTemp,Display,TEXT("FieldBed %d %.5f %.5f"),M.frame,A,B);
    M.last=N;M.started=true;
    if(M.preview>0)
    {
        if(M.frame<=M.preview && !FParse::Param(FCommandLine::Get(),TEXT("MixOnly")))
            FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Mix%05d.png"),M.frame),false,false);
        if(M.frame==M.preview+1)
            UAudioMixerBlueprintLibrary::StopRecordingOutput(this,EAudioRecordingExportType::WavFile,TEXT("RushyardMix"),TEXT(""));
        if(M.frame>M.preview+24)FPlatformMisc::RequestExit(false);
    }
}

// Queue short blocks of the user's 48 kHz stereo S16 tracks. Keep one
// component through all pregame pages. In-match pause and play calls are silent.
void AYardHUD::MenuMusic()
{
    if(!GameFlow || !GetWorld()->AllowAudioPlayback())return;
    const bool Pregame=FromHome && Overlay!=EOverlay::Off && !MatchNet.Active();
    const bool Skip=Pregame && (PlayerOwner->WasInputKeyJustPressed(EKeys::F6) ||
        PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_RightThumbstick));
    if(MenuSong && (Skip || !Pregame))
    {
        MenuSong->FadeOut(.32f,0);
        MenuSong=nullptr;MusicStream=nullptr;MusicFile.Reset();
        // Keep the previous title across skips and menu re-entry. The HUD
        // draws it only while MenuSong exists.
        UE_LOG(LogTemp,Display,TEXT("Menu music fade"));
    }
    if(!Pregame)return;
    if(!MenuSong)
    {
        static const TCHAR* TracksList[]={
            TEXT("GHOST"),TEXT("POP YA CHEST"),TEXT("Godspeed"),TEXT("THIEVEN"),TEXT("HOPE HAPPY"),
            TEXT("This Is Literally Hardf"),TEXT("Kanye Leak"),
            TEXT("82.481"),TEXT("Don't"),TEXT("Feel Nothing"),TEXT("Forget To Hold On"),
            TEXT("nadong acid new"),TEXT("Opted Out"),TEXT("untitled"),TEXT("World's Finest"),
            TEXT("Written In The Stars")
        };
        // Use a separate random stream so changing songs never advances
        // the gameplay random sequence. TrackIndex holds the unplayed bits.
        static FRandomStream MusicRandom(static_cast<int32>(FGuid::NewGuid().A));
        constexpr int Count=UE_ARRAY_COUNT(TracksList);
        static_assert(Count>0 && Count<31);
        int& Remaining=TrackIndex;
        const FString MusicFolder=FPaths::ProjectContentDir()/TEXT("League/MenuMusic");
        FString Paths[Count];
        int Available=0,Previous=0;
        for(int I=0;I<Count;++I)
        {
            Paths[I]=MusicFolder/(FString(TracksList[I])+TEXT(".pcm"));
            if(IFileManager::Get().FileSize(*Paths[I])>0)Available|=1<<I;
            if(NowPlaying==TracksList[I])Previous=1<<I;
        }
        while(Available && !MusicFile)
        {
            Remaining&=Available;
            if(!Remaining)Remaining=Available;
            // Exclude the last track only for this draw. It still belongs
            // to the next round, and a single playable song may loop.
            const int Eligible=(Remaining&~Previous)?(Remaining&~Previous):Remaining;
            int Bag[Count],Size=0;
            for(int I=0;I<Count;++I)if(Eligible&(1<<I))Bag[Size++]=I;
            const int Pick=Bag[MusicRandom.RandRange(0,Size-1)];
            Available&=~(1<<Pick);
            Remaining&=~(1<<Pick);
            MusicFile.Reset(IFileManager::Get().CreateFileReader(*Paths[Pick],FILEREAD_Silent));
            if(MusicFile)NowPlaying=TracksList[Pick];
        }
        if(!MusicFile){NowPlaying.Reset();return;}
        MusicStream=NewObject<USoundWaveProcedural>(this);
        MusicStream->SetSampleRate(48000);
        MusicStream->NumChannels=2;
        MusicStream->Duration=INDEFINITELY_LOOPING_DURATION;
        MusicStream->bLooping=false;
        MenuSong=UGameplayStatics::CreateSound2D(this,MusicStream,1.f,1.f,0,nullptr,false,true);
        if(!MenuSong){MusicFile.Reset();MusicStream=nullptr;NowPlaying.Reset();return;}
        MenuSongStartedAt=FPlatformTime::Seconds();
        UE_LOG(LogTemp,Display,TEXT("Menu music playing %s"),*NowPlaying);
    }
    if(MusicFile && MusicStream->GetAvailableAudioByteCount()<96000)
    {
        uint8 Bytes[48000];
        const int N=int(FMath::Min<int64>(sizeof(Bytes),MusicFile->TotalSize()-MusicFile->Tell()));
        if(N>0)
        {
            MusicFile->Serialize(Bytes,N);
            if(!MusicFile->IsError())MusicStream->QueueAudio(Bytes,N);
        }
        if(N<=0 || MusicFile->IsError())MusicFile.Reset();
    }
    MenuSong->SetVolumeMultiplier(.38f*MixState.master);
    if(!MenuSong->IsPlaying())MenuSong->FadeIn(.38f);
    if(!MusicFile && MusicStream->GetAvailableAudioByteCount()==0)
    {
        MenuSong->Stop();MenuSong=nullptr;MusicStream=nullptr;
    }
}
