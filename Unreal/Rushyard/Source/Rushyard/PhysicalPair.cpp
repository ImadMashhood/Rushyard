#include "PhysicalPair.h"
#include "CpuTackle.h"
#include "TackleBalance.h"
#if PLATFORM_LINUX
#include <sys/socket.h>
#include <cerrno>
#include <sys/un.h>
#include <unistd.h>
#elif PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#include "Misc/MessageDialog.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#endif

#if PLATFORM_WINDOWS
namespace
{
int64 PipePacket(HANDLE Pipe,void* Data,SIZE_T Bytes,bool Write)
{
    if(!Pipe || Bytes>MAX_uint32)return -1;
    OVERLAPPED Operation{};
    Operation.hEvent=::CreateEventW(nullptr,true,false,nullptr);
    if(!Operation.hEvent)return -1;
    const BOOL Started=Write?::WriteFile(Pipe,Data,DWORD(Bytes),nullptr,&Operation):
        ::ReadFile(Pipe,Data,DWORD(Bytes),nullptr,&Operation);
    DWORD Transferred=0;
    bool Ready=false;
    if(Started || ::GetLastError()==ERROR_IO_PENDING)
    {
        const DWORD Timeout=FParse::Param(FCommandLine::Get(),TEXT("YardOneFrames"))?2000:600;
        Ready=::GetOverlappedResultEx(Pipe,&Operation,&Transferred,Timeout,false)!=0;
        if(!Ready)
        {
            ::CancelIoEx(Pipe,&Operation);
            ::GetOverlappedResult(Pipe,&Operation,&Transferred,true);
        }
    }
    ::CloseHandle(Operation.hEvent);
    return Ready?int64(Transferred):-1;
}
}
#endif

int64 FPhysicalPair::SendPacket(const void* Data,SIZE_T Bytes)
{
#if PLATFORM_LINUX
    return ::send(Socket,Data,Bytes,MSG_NOSIGNAL);
#elif PLATFORM_WINDOWS
    return PipePacket(WorkerPipe,const_cast<void*>(Data),Bytes,true);
#else
    return -1;
#endif
}

int64 FPhysicalPair::ReceivePacket(void* Data,SIZE_T Capacity)
{
#if PLATFORM_LINUX
    if(StagedBytes)
    {
        const SIZE_T Bytes=SIZE_T(StagedBytes);
        StagedBytes=0;
        if(Bytes>Capacity)return -1;
        FMemory::Memcpy(Data,StagedPair,Bytes);
        return int64(Bytes);
    }
    return ::recv(Socket,Data,Capacity,MSG_TRUNC);
#elif PLATFORM_WINDOWS
    return PipePacket(WorkerPipe,Data,Capacity,false);
#else
    return -1;
#endif
}

void FPhysicalPair::Close()
{
    Contact={};
#if PLATFORM_LINUX
    StagedBytes=0;
    if (Socket>=0) ::close(Socket);
#elif PLATFORM_WINDOWS
    if(WorkerPipe)::CloseHandle(WorkerPipe);
    WorkerPipe=nullptr;
    if(WorkerProcess.IsValid())
    {
        if(FPlatformProcess::IsProcRunning(WorkerProcess))
            FPlatformProcess::TerminateProc(WorkerProcess);
        FPlatformProcess::CloseProc(WorkerProcess);
        WorkerProcess.Reset();
    }
#endif
    Socket=-1; PendingMask=ReadyMask=0; Parallel=Adaptive=CpuMode=CpuLocal=false;
}
#if PLATFORM_WINDOWS
bool FPhysicalPair::LaunchWorker(FString& Path)
{
    const FString Root=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("../SOMA"));
    const FString Alternate=Root/TEXT("runtime-gpu/python.exe");
    const FString Python=FParse::Param(FCommandLine::Get(),TEXT("SomaGPU")) && FPaths::FileExists(Alternate)
        ? Alternate : Root/TEXT("runtime/python.exe");
    const FString Entry=Root/TEXT("tools/field/windows_worker.py");
    const FString Id=FGuid::NewGuid().ToString(EGuidFormats::Digits);
    WorkerLog=FPaths::ConvertRelativePathToFull(FPaths::ProjectLogDir()/(TEXT("SOMA-")+Id+TEXT(".log")));
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(WorkerLog),true);
    if(!FPaths::FileExists(Python) || !FPaths::FileExists(Entry))
    {
        WorkerLog=TEXT("Missing bundled SOMA runtime in ")+Root;
        return false;
    }
    Path=TEXT("\\\\.\\pipe\\LOCAL\\Rushyard-SOMA-")+Id;
    FString Args=FString::Printf(TEXT("-I -B -u \"%s\" \"%s\" \"%s\" %u"),
        *Entry,*WorkerLog,*Path,FPlatformProcess::GetCurrentProcessId());
    if(FParse::Param(FCommandLine::Get(),TEXT("SomaGPU")))Args+=TEXT(" --cuda");
    if(FParse::Param(FCommandLine::Get(),TEXT("StepStudy")))Args+=TEXT(" --study");
    WorkerProcess=FPlatformProcess::CreateProc(*Python,*Args,false,true,true,nullptr,0,*Root,nullptr);
    if(!WorkerProcess.IsValid())return false;
    UE_LOG(LogTemp,Display,TEXT("Starting SOMA. Worker log: %s"),*WorkerLog);
    const double Deadline=FPlatformTime::Seconds()+90;
    while(FPlatformTime::Seconds()<Deadline && FPlatformProcess::IsProcRunning(WorkerProcess))
    {
        if(::WaitNamedPipeW(*Path,100))return true;
        FPlatformProcess::Sleep(.04f);
    }
    Close();
    return false;
}

bool FPhysicalPair::CheckWorker()
{
#if !UE_BUILD_SHIPPING
    if(FApp::IsUnattended() && FParse::Param(FCommandLine::Get(),TEXT("BenchFallback")) && FParse::Param(FCommandLine::Get(),TEXT("PolishCheck")))return true;
#endif
    if(!FPlatformProperties::RequiresCookedData())return true;
    if(WorkerFailed)return false;
    DWORD Available=0;
    if(Socket>=0 && WorkerPipe && ::PeekNamedPipe(WorkerPipe,nullptr,0,nullptr,&Available,nullptr) &&
        (!WorkerProcess.IsValid() || FPlatformProcess::IsProcRunning(WorkerProcess)))return true;
    WorkerFailed=true;
    Close();
    const FString Info=TEXT("The SOMA physics worker could not start or stopped responding. " 
        "Extract the entire game folder, including SOMA and its runtime.\n\n")+WorkerLog;
    UE_LOG(LogTemp,Error,TEXT("%s"),*Info);
    if(!FApp::IsUnattended())FMessageDialog::Open(EAppMsgType::Ok,FText::FromString(Info));
    FPlatformMisc::RequestExitWithStatus(false,1);
    return false;
}
#endif

void FPhysicalPair::Connect()
{
    // The practice handoff, dive and interception paths also address pose slots
    // with the local fallback. Allocate them even if the external worker is absent.
    Samples.SetNum(16);
    Answers.SetNum(16);
#if !UE_BUILD_SHIPPING
    if(FApp::IsUnattended() && FParse::Param(FCommandLine::Get(),TEXT("BenchFallback")) && FParse::Param(FCommandLine::Get(),TEXT("PolishCheck")))return;
#endif
#if PLATFORM_LINUX
    FString Path;
    if (!FParse::Value(FCommandLine::Get(),TEXT("YardPair="),Path)) return;
    sockaddr_un Addr{};
    Addr.sun_family=AF_UNIX;
    FTCHARToUTF8 Utf(*Path);
    if (Utf.Length()>=int(sizeof(Addr.sun_path))) return;
    FMemory::Memcpy(Addr.sun_path,Utf.Get(),Utf.Length()+1);
    Socket=::socket(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC,0);
    // Bound the wait. A stopped worker must not hang the match.
    // Offline frame capture can stall the shared GPU during a readback.
    const bool Capture=FParse::Param(FCommandLine::Get(),TEXT("YardOneFrames"));
    timeval Timeout{Capture ? 2 : 0, Capture ? 0 : 150000};
    if (Socket<0 || ::setsockopt(Socket,SOL_SOCKET,SO_RCVTIMEO,&Timeout,sizeof(Timeout)) ||
        ::setsockopt(Socket,SOL_SOCKET,SO_SNDTIMEO,&Timeout,sizeof(Timeout)) ||
        ::connect(Socket,reinterpret_cast<const sockaddr*>(&Addr),sizeof(Addr)))
    {
        Close();
        UE_LOG(LogTemp,Warning,TEXT("SOMA offline, using local balance controller"));
        return;
    }
    // Ordinary Linux launches keep the original wire protocol. Trial runs
    // require a warmed CPU worker, including the synchronous reference.
    const bool Trial=FParse::Param(FCommandLine::Get(),TEXT("CpuFirst"));
    if(Trial || FParse::Param(FCommandLine::Get(),TEXT("CpuBaseline")))
    {
        const float Probe[]={8.f,4.f};
        float Reply[3]{};
        if(SendPacket(Probe,sizeof(Probe))!=int64(sizeof(Probe)) ||
           ReceivePacket(Reply,sizeof(Reply))!=int64(sizeof(Reply)) ||
           Reply[0]!=8.f || Reply[1]!=4.f || !FMath::IsFinite(Reply[2]) || Reply[2]>-1.f)
        {
            Close();
            UE_LOG(LogTemp,Error,TEXT("SOMA did not confirm the CPU backend and protocol 4"));
            return;
        }
        CpuMode=Trial && !FParse::Param(FCommandLine::Get(),TEXT("SyncSoma"));
        Parallel=CpuMode && !FParse::Param(FCommandLine::Get(),TEXT("SerialSoma"));
        Adaptive=CpuMode && !FParse::Param(FCommandLine::Get(),TEXT("FullRise"));
        UE_LOG(LogTemp,Display,TEXT("SOMA CPU warmup confirmed: %.0f CPU operations"),-Reply[2]);
        if(CpuMode){UE_LOG(LogTemp,Display,TEXT("CPU-first tackle pipeline enabled"));}
    }
    UE_LOG(LogTemp,Display,TEXT("SOMA contact channel connected"));
#elif PLATFORM_WINDOWS
    FString Path;
    if(WorkerFailed || WorkerPipe)return;
    if(!FParse::Value(FCommandLine::Get(),TEXT("YardPair="),Path))
    {
        if(!FPlatformProperties::RequiresCookedData() || !LaunchWorker(Path))return;
    }
    if(!Path.StartsWith(TEXT("\\\\.\\pipe\\")))return;
    HANDLE Pipe=::CreateFileW(*Path,GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,FILE_FLAG_OVERLAPPED,nullptr);
    DWORD Mode=PIPE_READMODE_MESSAGE;
    if(Pipe==INVALID_HANDLE_VALUE || !::SetNamedPipeHandleState(Pipe,&Mode,nullptr,nullptr))
    {
        if(Pipe!=INVALID_HANDLE_VALUE)::CloseHandle(Pipe);
        UE_LOG(LogTemp,Warning,TEXT("Could not connect to the SOMA named pipe"));
        return;
    }
    WorkerPipe=Pipe;
    // External diagnostic workers retain v1. v2 can receive a pair + a
    // separate recovery batch in one message and returns two ordered replies.
    const bool Version2=WorkerProcess.IsValid();
    const bool GPU=FParse::Param(FCommandLine::Get(),TEXT("SomaGPU"));
    // v4 grants interruptible animation to settled secondary bodies.
    const bool CpuRequested=Version2 && !GPU && !FParse::Param(FCommandLine::Get(),TEXT("CpuBaseline")) &&
        !FParse::Param(FCommandLine::Get(),TEXT("SyncSoma"));
    const float Probe[]={8.f,CpuRequested?4.f:Version2?2.f:1.f};
    float Reply[3]{};
    if(FPlatformProperties::RequiresCookedData() &&
        (SendPacket(Probe,sizeof(Probe))!=sizeof(Probe) || ReceivePacket(Reply,sizeof(Reply))!=sizeof(Reply) ||
         Reply[0]!=8.f || Reply[1]!=Probe[1] || !FMath::IsFinite(Reply[2]) || (GPU?Reply[2]<1:Reply[2]>-1)))
    {
        UE_LOG(LogTemp,Error,TEXT("SOMA did not confirm the requested backend or protocol"));
        Close();
        return;
    }
    Parallel=Version2 && !GPU && !FParse::Param(FCommandLine::Get(),TEXT("SerialSoma"));
    Adaptive=Version2 && !FParse::Param(FCommandLine::Get(),TEXT("FullRise"));
    CpuMode=CpuRequested;
    if(CpuMode){UE_LOG(LogTemp,Display,TEXT("CPU-first tackle pipeline enabled"));}
    if(FPlatformProperties::RequiresCookedData())
    {
        if(GPU){UE_LOG(LogTemp,Display,TEXT("SOMA CUDA warmup confirmed: %.0f CUDA operations"),Reply[2]);}
        else {UE_LOG(LogTemp,Display,TEXT("SOMA CPU warmup confirmed: %.0f CPU operations"),-Reply[2]);}
        UE_LOG(LogTemp,Display,TEXT("SOMA parallel=%d adaptive=%d"),int(Parallel),int(Adaptive));
    }
    Socket=0;
    UE_LOG(LogTemp,Display,TEXT("SOMA contact channel connected"));
#else
    UE_LOG(LogTemp,Display,TEXT("SOMA worker unavailable on this platform; using local contact physics"));
#endif
}

void FPhysicalPair::Step(const Yard::Drive& G,float Dt,bool Reset,bool Exclude)
{
    if (Reset || Serial!=G.serial || Exclude)
    {
        if (!Samples.IsEmpty()) for (auto &S:Samples) S.Delta=0;
        Recovering=HandingBack=false; OtherWeight=0;
        Weight=Exit=0; Tick=-1; Actor[0]=Actor[1]=-1; Serial=G.serial;
    }
    if (Reset || Exclude) return;
    const auto &W=G.wrap;
    const bool Down=G.phase==Yard::Dead && G.hit==W.lead && G.m[G.carrier].down>0;
    const bool Live=G.phase==Yard::Live && !G.passing;
    const bool Escape=Live && !Limp && W.lead<7 && Actor[0]==G.carrier && Tick>=0 &&
        Socket>=0 && !Result.Counter[1] && !G.m[G.carrier].down && !G.late;
    if (Escape && !Recovering)
    {
        Recovering=true; HandingBack=false; ReleaseTick=Tick;
        ReleaseClock=G.clock-1.f/60; StartWeight=Weight;
        UE_LOG(LogTemp,Display,TEXT("Recovery start tick=%d calls=%.0f"),Tick,Result.Counter[3]);
    }
    const float Since=FMath::Max(0.f,G.clock-ReleaseClock);
    const float Age=W.age+(Down?G.after:0.f);
    const int Now=Escape?ReleaseTick+FMath::RoundToInt(60*Since):FMath::RoundToInt(60*Age);
    const bool Done=Down && G.after>1.02f && !G.collision.outCold();
    if (!Escape && (Socket<0 || W.lead<7 || W.stopped || (!Live && !Down) || G.late || Done))
    {
        if (Tick>=0) { Exit=Weight; Fade=0; }
        if (Recovering) Actor[1]=-1;
        Recovering=HandingBack=false;
        Tick=-1;
        Fade+=Dt*(Down && !G.late?2.6f:7.f);
        Weight=Actor[0]<0?0:Exit*(1-FMath::SmoothStep(0.f,1.f,Fade));
        return;
    }
#if PLATFORM_LINUX || PLATFORM_WINDOWS
    const bool Init=!Escape && (Recovering || Tick<0 || Actor[0]!=G.carrier || Actor[1]!=W.lead || Now<Tick);
    if (!Init && Tick==Now && (!Down || Result.Counter[2])) return;
    struct FRequest { float Header[13]; FPhysicalPose Frame[2][2]; };
    static_assert(sizeof(FRequest)==(13+4*87)*sizeof(float) && sizeof(FPacket)==180*sizeof(float));
    const float Stop=Down ? float(FMath::RoundToInt(W.age*60)) : 999.f;
    Limp=W.crush || (Down && G.collision.outCold());
    FRequest Request{{Init?1.f:0.f,float(Now),W.crush?FMath::Min(float(Yard::Drive::WrapState::ReflexTicks),Stop):Stop,Stop,
        W.entry[0].y,-W.entry[0].x,W.entry[1].y,-W.entry[1].x,
        Samples[G.carrier].Delta,W.low?1.f:0.f,W.normal.y,-W.normal.x,Limp?1.f:0.f},{}};
    if (Escape)
    {
        Request.Header[0]=2;
        Request.Header[3]=ReleaseTick;
        const auto V=G.m[G.carrier].v;
        Request.Header[4]=V.y; Request.Header[5]=-V.x;
        Request.Frame[0][0]=Samples[G.carrier].Last;
        Request.Frame[0][1]=Samples[Actor[1]].Last;
    }
    if (Init)
    {
        Recovering=HandingBack=false;
        if (Samples[G.carrier].Delta<=0 || Samples[W.lead].Delta<=0) return;
        Actor[0]=G.carrier; Actor[1]=W.lead;
        for (int K=0;K<2;++K)
        {
            const auto &S=Samples[Actor[K]];
            Request.Frame[0][K]=S.Older;
            Request.Frame[1][K]=S.Last;
        }
        UE_LOG(LogTemp,Display,TEXT("PairStart carrier=%d lead=%d closing=%.2f crush=%d low=%d"),
            G.carrier,W.lead,G.collision.closing,int(W.crush),int(W.low));
    }
    const size_t Bytes=Init?sizeof(Request):sizeof(Request.Header)+(Escape?sizeof(Request.Frame[0]):0);
    struct FRecoveryPacket { FPacket State; float Gate[5]; } Response{};
    FPacket& Reply=Response.State;
    const size_t Expected=Escape?sizeof(Response):sizeof(FPacket);
    bool OK=ReadRecoveries() && SendPacket(&Request,Bytes)==int64(Bytes) &&
        ReceivePacket(&Response,sizeof(Response))==int64(Expected) && Reply.Counter[0]==Now;
    for (const auto& B:Reply.Body)
    {
        if (B.Center().ContainsNaN() || FMath::Abs(B.Hip[2])>4) OK=false;
        for (auto &Q:B.Rot)
            for(float V:Q) if (!FMath::IsFinite(V)) OK=false;
    }
    if (!OK)
    {
        UE_LOG(LogTemp,Warning,TEXT("SOMA transfer failed at %d"),Now);
        Close(); return;
    }
    const bool Changed=Init || Reply.Counter[1]!=Result.Counter[1] || Reply.Counter[2]!=Result.Counter[2];
    const int Advanced=FMath::Max(0,Now-Tick);
    Result=Reply;
    Tick=Now;
    if (Escape)
    {
        FMemory::Memcpy(Stability,Response.Gate,sizeof(Stability));
        OtherWeight=StartWeight*(1-FMath::SmoothStep(0.f,.23f,Since));
        if (!HandingBack && Stability[0]>=8 && (Stability[4]<=6 || Stability[2]<16.f))
        {
            HandingBack=true; Exit=Weight; Fade=0;
            UE_LOG(LogTemp,Display,TEXT("Recovery steady tick=%d calls=%.0f height=%.2f lean=%.1f drift=%.2f plantAgo=%.0f"),
                Tick,Reply.Counter[3],Stability[1],Stability[2],Stability[3],Stability[4]);
        }
        if (HandingBack)
        {
            Fade+=Advanced/(60.f*.22f);
            Weight=Exit*(1-FMath::SmoothStep(0.f,1.f,Fade));
            if (Fade>=1)
            {
                UE_LOG(LogTemp,Display,TEXT("Recovery done tick=%d calls=%.0f"),Tick,Reply.Counter[3]);
                Tick=-1; Weight=Exit=OtherWeight=0; Recovering=HandingBack=false;
                Actor[0]=Actor[1]=-1;
            }
        }
        else Weight=FMath::Lerp(StartWeight,1.f,FMath::SmoothStep(0.f,.11f,Since));
    }
    else Weight=FMath::SmoothStep(0.f,.082f,Age);
    // The spot and boundary are authoritative. Recenter the two bodies
    // together horizontally, preserving separation and vertical momentum.
    const FVector Target(G.m[G.carrier].p.y*100,G.m[G.carrier].p.x*100,0);
    FVector Error=Target-Result.Body[0].Center();
    Error.Z=0;
    Shift=Error-Error.GetClampedToMaxSize(48);
    if (Changed || Now%15==0)
        UE_LOG(LogTemp,Display,TEXT("PairState tick=%d trackingEnded=%.0f/%.0f decisions=%.0f/%.0f contacts=%.0f hips=%.2f/%.2f weight=%.2f"),
            Tick,Reply.Counter[1],Reply.Counter[2],Reply.Counter[3],Reply.Counter[4],Reply.Counter[5],
            Reply.Body[0].Hip[2],Reply.Body[1].Hip[2],Weight);
#endif
}

// One-on-one experiment. The ordinary match's wrap and down timers do not
// participate. The worker tests the last stride for a real collider touch.
void FPhysicalPair::ResetOne(int Runner,int Defender,bool KeepSamples)
{
    ProneFrames=0;NoProbe=false;Securing=false; CoverageLoad=0.f;
    Helper=-1; HelperResult={}; HelpImpulse={};FinishType=0;HeavyMask=HurdleMask=0; DownFraction=1.f;
    DriveHit=Flying=Kick=Slam=KickLive=DefenderDown=HandEscape=false; InjuredMask=0; Flight[0]=Flight[1]=Event=DiveMask=0;
    Tick=-1; Weight=OtherWeight=Fade=Exit=0; Limp=false;
    Actor[0]=Runner; Actor[1]=Defender;
    Wrap={};Stopped=false;
    Grounded=Recovering=HandingBack=Resumed=false;
    Shift=FVector::ZeroVector;
    Result={};
    ClearTicks=0;
    Intent={};
    TurnRate=0;
    if (!KeepSamples) for (auto& S:Samples) S.Delta=0;
}

bool FPhysicalPair::ContactReady()
{
#if PLATFORM_LINUX
    if(Contact.Pending)
    {
        // Do not spin, change the descriptor flags, or consume a partial
        // batch. No other request can use the socket until FinishOne.
        bool Failed=false;
        if(!StagedBytes)
        {
            const auto N=::recv(Socket,StagedPair,sizeof(StagedPair),MSG_DONTWAIT|MSG_TRUNC);
            if(N>0 && SIZE_T(N)<=sizeof(StagedPair))StagedBytes=int(N);
            else Failed=N>=0 || (errno!=EAGAIN && errno!=EWOULDBLOCK && errno!=EINTR);
        }
        if(StagedBytes)
        {
            if(!PendingMask)return true;
            // Linux returns the full record length with MSG_TRUNC. Leave the
            // second message in place for the existing recovery validator.
            char Head{};
            const auto N=::recv(Socket,&Head,1,MSG_DONTWAIT|MSG_PEEK|MSG_TRUNC);
            if(N>0 && SIZE_T(N)==sizeof(FAnswer)*FMath::CountBits(PendingMask))return true;
            Failed=N>=0 || (errno!=EAGAIN && errno!=EWOULDBLOCK && errno!=EINTR);
        }
        if(!Failed && FPlatformTime::Seconds()-Contact.Started<2.0)return false;
        UE_LOG(LogTemp,Error,TEXT("SOMA asynchronous contact failed at tick %d"),Tick);
        Close();
        return false;
    }
#elif PLATFORM_WINDOWS
    if(Contact.Pending)
    {
        DWORD Available=0,FirstBytes=0;
        if(WorkerPipe && ::PeekNamedPipe(WorkerPipe,nullptr,0,nullptr,&Available,&FirstBytes))
        {
            // For a combined op 9, the first message contains just the pair.
            // Wait for the matching prefetch as well before the next tick
            // can trip over a blocking ReadRecoveries on the game thread.
            const bool Joined=CpuLocal && PendingMask;
            if(Available && (!Joined || Available>FirstBytes))return true;
            // A scheduler hiccup is not proof of worker failure. The process
            // health check still detects a closed pipe on every render.
            if(FPlatformTime::Seconds()-Contact.Started<2.0)return false;
        }
        UE_LOG(LogTemp,Error,TEXT("SOMA asynchronous contact failed at tick %d"),Tick);
        Close();
        return false;
    }
#endif
    return true;
}

void FPhysicalPair::OneStep(Yard::Drive& G,bool Playable,bool Covering,bool Defer)
{
#if PLATFORM_LINUX || PLATFORM_WINDOWS
    Flying=false; Event=0;
    if (Socket<0 || Actor[0]<0 || Actor[1]<0 || Samples[Actor[0]].Delta<=0 || Samples[Actor[1]].Delta<=0) return;
    if(Playable && Tick<0 && !Kick && !Slam)
    {
        auto& ExitGate=Releases[Actor[1]];
        const auto& Runner=G.m[Actor[0]];
        const auto& Stop=G.m[Actor[1]];
        const auto Gap=Stop.p-Runner.p;
        if(ExitGate.Runner==Actor[0])
        {
            // A new lunge or fresh approach after separation can tackle again.
            if(G.clock>=ExitGate.Until || Gap.length()>1.28f || DiveMask ||
               Yard::Drive::dot(Runner.v-Stop.v,Gap.unit())>3.6f)ExitGate={};
            else NoProbe=true;
        }
        // Don't repeatedly feed a still-rising body back into the solver.
        // Independent dives stay eligible in flight and can still be hit.
        for(int Id:Actor)
        {
            const auto& R=Recovery[Id];
            if(R.Active() && (R.Released || R.Ground || R.Fade) && !DiveMask)NoProbe=true;
        }
        if(NoProbe && !Flight[0] && !Flight[1])return;
    }
    if (Tick<0 && !Flight[0] && !Flight[1] && !Kick && !Slam && (G.m[Actor[0]].p-G.m[Actor[1]].p).length()>2.1f)
    {
        CoverageLoad=0.f;
        return;
    }
    // Only coverage entry probes carry the threshold and accumulated load.
    // Tackles, recovery and already active contacts keep their existing wire format.
    const bool TestPressure=Covering && Tick<0 && !Kick && !Slam;
    // The pressure extension and helper extension are mutually exclusive.
    struct FProbe { float Header[13]; FPhysicalPose Frame[2][2]; float Pressure[2]; FPhysicalPose HelpFrame[2]; };
    // Preserve the original and wrap-only versions for matched comparisons.
    const float Variant=Learned ? (ActiveLanding?1.f:2.f) : 0.f;
    const auto Target=Playable && Tick>=0 ? Intent : G.m[Actor[0]].v;
    FProbe Q{{Tick<0?3.f:4.f,float(Tick+1),float(Resumed),Variant,Target.y,-Target.x,
            G.m[Actor[1]].v.y,-G.m[Actor[1]].v.x,Samples[Actor[0]].Delta,Playable?2.f:0.f,
            float(Flight[0]),float(Flight[1]),float((Slam?128:Kick?4:DiveMask)|(HeavyMask<<3)|(HurdleMask<<5)|(Playable?256:0)|(Covering?512:0)|(TestPressure?1024:0)|(NoProbe?2048:0)|(FinishType<<12)|(SoloRise?32768:0))},{},{}};
    if (TestPressure)
    {
        Q.Pressure[0]=G.ability(Actor[0]).catchPressureThreshold(G.ability(Actor[1]));
        Q.Pressure[1]=CoverageLoad;
    }
    if(Tick>=0 && !Grounded && HelpImpulse.length()>.01f)
    {
        if(Trace.Active)Trace.Help=true;
        // Slots 6-7 normally contain defender entry velocity, unused after
        // the collision. Supply a single impulse, never a sustained push.
        Q.Header[12]+=16384.f;
        Q.Header[6]=HelpImpulse.y; Q.Header[7]=-HelpImpulse.x;
        HelpImpulse={};
    }
    const bool Triple=Helper>=0 && !TestPressure;
    if(Playable)
    {
        // Header 9 used to be a boolean. The worker still accepts 0/1 for
        // old clients. 2+ requests per-part impulses and carries missing parts.
        // Above the six kit bits, pack strength in 1/80 units and the
        // shoulder drive flag. This stays exact even in a float32 packet.
        const int Grip=FMath::Clamp(FMath::RoundToInt(80*G.leverage(Actor[1])),1,127);
        Q.Header[9]+=64*Grip+(DriveHit?8192:0);
        Q.Header[9]+=MissingKit[Actor[0]]+4*MissingKit[Actor[1]]+(Triple?16*MissingKit[Helper]:0);
    }
    if(Playable && Tick<0 && !Triple && !Covering && !Kick && !Slam)
    {
        // Exact in a float32. Bits 17..23 carry a signed matchup differential
        // with 64 as neutral. Zero preserves legacy and calibration packets.
        const float Matchup=Yard::tackleMatchup(G,Actor[0],Actor[1]);
        Q.Header[12]+=float(FMath::Clamp(64+FMath::RoundToInt(Matchup),1,127)<<17);
    }
    if(Triple)
    {
        Q.Header[12]+=65536.f;
        Q.Pressure[0]=G.m[Helper].v.y;Q.Pressure[1]=-G.m[Helper].v.x;
        Q.HelpFrame[0]=Samples[Helper].Older;
        Q.HelpFrame[1]=Samples[Helper].Last;
    }
    static_assert(sizeof(Q)==537*sizeof(float));
    const auto RequestSize=Triple?sizeof(Q):sizeof(float)*(TestPressure?363:361);
    for(int K=0;K<2;++K)
    {
        const auto& Solo=Recovery[Actor[K]];
        const bool Independent=Solo.Age && !Solo.Fade && Tick<0;
        Q.Frame[0][K]=Independent?Solo.Previous:Samples[Actor[K]].Older;
        Q.Frame[1][K]=Independent?Solo.Pose:Samples[Actor[K]].Last;
    }
    check(!Contact.Pending);
    static const bool MeasurePair=FParse::Param(FCommandLine::Get(),TEXT("StepStudy"));
    const double Started=MeasurePair?FPlatformTime::Seconds():0.;
    const bool Drained=ReadRecoveries();
    if(Drained && Parallel && (!CpuMode || CpuLocal) && Playable && Tick>=0 && (!Triple || CpuLocal) && !Covering && !Securing &&
       !Kick && !Slam && !KickLive && !G.passing && !PendingMask && !ReadyMask)
        AdvanceRecoveries(G,true,&Q);
    const bool Sent=Drained && Socket>=0 && (PendingMask || SendPacket(&Q,RequestSize)==int64(RequestSize));
    Contact={Sent,Playable,Covering,TestPressure,Triple,Q.Pressure[0],Q.Pressure[1],Q.Header[2],FPlatformTime::Seconds()};
#if PLATFORM_LINUX
    if(CpuLocal && Defer && Sent)return;
#elif PLATFORM_WINDOWS
    if(Defer && Sent)return;
#endif
    FinishOne(G,Sent);
    if(MeasurePair)UE_LOG(LogTemp,Display,TEXT("PaceWait tick=%d ms=%.4f"),Tick,(FPlatformTime::Seconds()-Started)*1000.);
#endif
}

void FPhysicalPair::FinishOne(Yard::Drive& G,bool Sent)
{
#if PLATFORM_LINUX || PLATFORM_WINDOWS
    const auto Request=Contact;
    Contact={};
    const bool Playable=Request.Playable, Covering=Request.Covering;
    const bool TestPressure=Request.Pressure, Triple=Request.Triple;
    struct FReply { FPacket State; float Info[5]; FPhysicalPose Extra; } R{};
    static_assert(sizeof(R)==272*sizeof(float));
    const auto ReplySize=Triple?sizeof(R):185*sizeof(float);
    float Packet[272+27]{};
    const auto Received=Sent?ReceivePacket(Packet,sizeof(Packet)):-1;
    const int SocketError=Received<0?errno:0;
    FMemory::Memcpy(&R,Packet,ReplySize);
    const int Count=Triple?3:2;
    const bool Gear=Playable && Received==int64(ReplySize+9*Count*sizeof(float));
    bool OK=Gear || Received==int64(ReplySize);
    if(Gear)
    {
        const float* Forces=Packet+ReplySize/sizeof(float);
        for(int K=0;K<Count;++K)
            for(int Part=0;Part<3;++Part,Forces+=3)
            {
                const FVector Impulse(Forces[0],-Forces[1],Forces[2]);
                if(!Impulse.ContainsNaN())
                    KitLoad[K<2?Actor[K]:Helper][Part]=Impulse.GetClampedToMaxSize(150.);
            }
    }
    if(Triple)
    {
        if(R.Extra.Center().ContainsNaN() || FMath::Abs(R.Extra.Hip[2])>4)OK=false;
        for(auto& Joint:R.Extra.Rot)for(float V:Joint)if(!FMath::IsFinite(V))OK=false;
    }
    const auto &Next=R.State;
    for (const auto& B:Next.Body)
    {
        if (B.Center().ContainsNaN() || FMath::Abs(B.Hip[2])>4) OK=false;
        for (const auto& Rot:B.Rot)
            for (float V:Rot) if (!FMath::IsFinite(V)) OK=false;
    }
    if (!OK || (Tick>=0 && Next.Counter[0]!=Tick+1))
    {
        UE_LOG(LogTemp,Error,TEXT("OneHit invalid solver response expectedTick=%d returnedTick=%.0f sent=%d bytes=%d/%d errno=%d"),
            Tick+1,Next.Counter[0],int(Sent),int(Received),int(ReplySize),SocketError);
        Close();return;
    }
    CoverageLoad=TestPressure && Next.Counter[0]<0 && FMath::IsFinite(R.Info[0]) ?
        FMath::Clamp(R.Info[0],0.f,1.22f) : 0.f;
    if (TestPressure)
    {
        static const bool Review=FParse::Param(FCommandLine::Get(),TEXT("YardThrowsCheck"));
        if (Review && (Next.Counter[0]>=0 || R.Info[1]>0))
            UE_LOG(LogTemp,Display,TEXT("Catch pressure limit=%.3f previous=%.3f load=%.3f entered=%d"),
                Request.Limit,Request.Load,CoverageLoad,int(Next.Counter[0]>=0));
    }
    if (Next.Counter[0]<0)
    {
        if (Next.Counter[0]==-2) { Flying=true; Result=Next; }
        return;
    }
    if (Playable)
    {
        // Opt-in packed contact report from single.py. Integer fits exactly in float32.
        const int Report=int(Next.Counter[2]);
        Event=Report&1023;
        InjuredMask=(Report>>10)&3;
        DefenderDown=(Report&4096)!=0;
        HandEscape=(Report&8192)!=0;
        DownFraction=Next.Counter[1];
        if (Kick || Slam) KickLive=true;
    }
    const bool First=Tick<0;
    if(First && Playable && !Covering && Actor[0]==G.carrier && !G.passing)
    {
        if(Trace.Carrier!=Actor[0])
        {
            Trace.Carrier=Actor[0];
            Trace.FirstY=G.m[Actor[0]].p.y;
        }
        ++Trace.Contacts;
        if(DiveMask&2)++Trace.DiveHits;
        Trace.Help=Triple;
        Trace.Active=true;
    }
    // Both bodies enter physics in the same frame, even on the reversal.
    const bool AlreadyRunning=Resumed;
    const auto LastHip=Result.Body[0].Center();
    const float LastYaw=Result.Body[0].Rotation(0).Rotator().Yaw;
    PreviousRunner=First ? Samples[Actor[0]].Last : Result.Body[0];
    PreviousStopper=First ? Next.Body[1] : Result.Body[1];
    Result=Next;
    // Limit both the visible body and the authoritative spot. The solver
    // may keep simulating a get-up long after the play has been whistled.
    if (Playable)
        for (auto& B:Result.Body)
        {
            B.Hip[0]=FMath::Clamp(B.Hip[0],-Yard::BackLine,Yard::FieldLength+Yard::BackLine);
            B.Hip[1]=FMath::Clamp(B.Hip[1],-Yard::Sideline-5.5f,Yard::Sideline+5.5f);
        }
    if(Triple)
    {
        HelperResult=R.Extra;
        auto& Third=G.m[Helper];
        Third.p={FMath::Clamp(-R.Extra.Hip[1],-Yard::Sideline-5.5f,Yard::Sideline+5.5f),
                 FMath::Clamp(R.Extra.Hip[0],-Yard::BackLine,Yard::FieldLength+Yard::BackLine)};
        Third.v={};
        if(First || Tick==20 || Tick==60 || Tick==120 || Tick==300)
            UE_LOG(LogTemp,Display,TEXT("Triple solver tick=%.0f hips=%.2f/%.2f/%.2f"),
                Next.Counter[0],Next.Body[0].Hip[2],Next.Body[1].Hip[2],R.Extra.Hip[2]);
    }
    Tick=int(Next.Counter[0]);
    const bool Changed=Grounded!=(R.Info[0]>0) || (!Recovering && R.Info[1]>0);
    Grounded=R.Info[0]>0;
    ClearTicks=int(R.Info[2]);
    ProneFrames=0;
    if (!Recovering && R.Info[1]>0) { Recovering=true; ReleaseClock=G.clock; }
    OtherWeight=(Resumed || KickLive) ? 1.f : FMath::SmoothStep(0.f,3.f,float(Tick));
    // The live drill checks sustained balance before a gradual blend. A hit
    // during the fade returns ownership to physics and resets the gate.
    if (!Resumed && !Grounded && Recovering)
    {
        HandingBack=ClearTicks>=(Playable?PlayBalance:60);
        // A brief slip during handback should feather into the simulation
        // again instead of restoring 100% physical influence in one frame.
        if (!HandingBack) Fade=Playable ? FMath::Max(0.f,Fade-1.f/8.f) : 0.f;
    }
    if (Grounded && !Resumed) { HandingBack=false; Fade=0; Recovering=false; }
    if (HandingBack && !Resumed && !Grounded)
    {
        Fade+=1.f/(Playable?PlayBlend:18);
        if (Fade>=.999f)
        {
            Resumed=true; Fade=1;
            ProtectExit(G.clock);
            UE_LOG(LogTemp,Display,TEXT("Contact escape runner=%d tackler=%d age=%d grips=%.0f"),Actor[0],Actor[1],Tick,R.Info[3]);
        }
    }
    Weight=OtherWeight*(1-FMath::SmoothStep(0.f,1.f,Fade));
    // Follow the solved hips. Running animation stays in phase underneath
    // the blend so there is no correction back to a pre-contact path.
    for (int K=0;K<2;++K)
    {
        if (!K && (Playable ? AlreadyRunning : (Resumed || HandingBack))) continue;
        auto& P=G.m[Actor[K]];
        const auto &B=Result.Body[K];
        P.p={-B.Hip[1],B.Hip[0]};
        if (!K && Playable)
        {
            // Keep user intent separate from actual speed. Use hip travel to
            // pace the stride and inherit momentum on the last blend frame.
            if (First) Intent=P.v;
            else
            {
                const auto Delta=(B.Center()-LastHip)*.6;
                const Yard::V Velocity{float(Delta.Y),float(Delta.X)};
                const auto Measured=Velocity.unit()*FMath::Min(11.f,Velocity.length());
                P.v=P.v*.44f+Measured*.56f;
                const float Yaw=B.Rotation(0).Rotator().Yaw;
                TurnRate=.76f*TurnRate+.24f*60*FMath::FindDeltaAngleDegrees(LastYaw,Yaw);
                if (Resumed && P.v.length()<.15f) P.v={};
            }
        }
    }
    if(First)Wrap={};
    const auto& HeldRunner=G.m[Actor[0]];
    Stopped=Wrap.update(int(R.Info[3]),HeldRunner.p.y*(Yard::offense(Actor[0])?1.f:-1.f),
        HeldRunner.v.length(),Yard::tackleMatchup(G,Actor[0],Actor[1]),
        Playable && !Covering && !Resumed && !Grounded && !KickLive && !HurdleMask && G.carrier==Actor[0]);
    if (First || Changed || Tick%30==0 || (ClearTicks==77 && Fade>=1 && Request.PriorResume==0))
        UE_LOG(LogTemp,Display,TEXT("OneHit tick=%d contacts=%.0f grip=%.0f calls=%.0f/%.0f hip=%.3f/%.3f lean=%.1f down=%d recovery=%d stable=%d blend=%.2f resumed=%d"),
            Tick,Result.Counter[5],R.Info[3],Result.Counter[3],Result.Counter[4],
            Result.Body[0].Hip[2],Result.Body[1].Hip[2],R.Info[4],int(Grounded),int(Recovering),ClearTicks,Weight,int(Resumed));
#endif
}

// The receiver alone enters the airborne-to-ground controller. Sample at
// glove contact and send the next protected kneel as the motor reference.
void FPhysicalPair::SecureStep(Yard::V Velocity)
{
#if PLATFORM_LINUX || PLATFORM_WINDOWS
    if (Socket<0 || Actor[1]<0 || Tick>=59 || (Grounded && Tick>=40)) return;
    const auto& Frame=Samples[Actor[1]];
    if (Frame.Delta<=0) return;
    struct FSecure { float Header[5]; FPhysicalPose Prior,Goal; };
    const FSecure Request{{5.f,float(Tick+1),Frame.Delta,Velocity.y,-Velocity.x},Frame.Older,Frame.Last};
    FPacket Response{};
    if (!ReadRecoveries() || SendPacket(&Request,sizeof(Request))!=int64(sizeof(Request)) ||
        ReceivePacket(&Response,sizeof(Response))!=int64(sizeof(Response)) ||
        Response.Counter[0]!=Tick+1 || Response.Counter[3]<1 ||
        Response.Body[0].Center().ContainsNaN())
    {
        UE_LOG(LogTemp,Warning,TEXT("Possession controller unavailable, holding protected kneel"));
        Close();
        Securing=false; Weight=OtherWeight=0; Tick=-1;
        return;
    }
    Securing=true;
    ++Tick;
    Result.Body[1]=Response.Body[0];
    // Preserve the entry rate through the handoff. Harder running catches
    // need the live motor sooner. Open gathers take an extra plant beat.
    if(Tick==0)StartWeight=FMath::Lerp(12.f,5.f,FMath::SmoothStep(1.f,8.f,Velocity.length()));
    OtherWeight=FMath::SmoothStep(0.f,StartWeight,float(Tick));
    const FVector Error=Frame.Last.Center()-Result.Body[1].Center();
    Shift=FVector(Error.X,Error.Y,0);
    Shift-=Shift.GetClampedToMaxSize(35.);
    Grounded|=Tick>6 && Response.Counter[1]>0;
    if (Tick%10==0 || Tick==59)
        UE_LOG(LogTemp,Display,TEXT("Secure SOMA tick=%d calls=%.0f hip=%.3f ground=%d drift=%.2f"),
            Tick,Response.Counter[3],Result.Body[1].Hip[2],int(Grounded),Error.Size2D());
#endif
}

// Preserve the simulated orientation and velocity at separation. The next
// tackle may reuse Actor[1] immediately without stealing this get-up.
void FPhysicalPair::Detach(int I,int Delay,bool PassiveFall)
{
    if(Socket<0 || I<0 || Recovery[I].Active() || Samples[I].Delta<=0)return;
    auto& R=Recovery[I];
    R.Mode=PassiveFall?3:2; R.Hold=Delay; R.Released=true; R.Passive=PassiveFall;
    const int Role=Actor[0]==I?0:1;
    const bool Solved=Tick>=0 && Actor[Role]==I;
    R.Pose=Solved?Result.Body[Role]:Samples[I].Last;
    R.Previous=Solved?(Role?PreviousStopper:PreviousRunner):Samples[I].Older;
}

// A standalone prefetch can still be running at the next render. Check
// the whole record before any simulation callback can block on its read.
// Combined requests are ordered and handled exclusively by ContactReady.
bool FPhysicalPair::RecoveryReady()
{
    if(!PendingMask || Contact.Pending)return true;
#if PLATFORM_LINUX || PLATFORM_WINDOWS
    const auto Bytes=sizeof(FAnswer)*FMath::CountBits(PendingMask);
    bool Waiting=false;
#if PLATFORM_LINUX
    char Head{};
    const auto N=::recv(Socket,&Head,1,MSG_DONTWAIT|MSG_PEEK|MSG_TRUNC);
    if(N>0 && SIZE_T(N)==Bytes)return true;
    Waiting=N<0 && (errno==EAGAIN || errno==EWOULDBLOCK || errno==EINTR);
#else
    DWORD Available=0;
    if(WorkerPipe && ::PeekNamedPipe(WorkerPipe,nullptr,0,nullptr,&Available,nullptr))
    {
        if(Available>=Bytes)return true;
        Waiting=true;
    }
#endif
    if(!Waiting || FPlatformTime::Seconds()-RecoveryStarted>=2.)
    {
        UE_LOG(LogTemp,Error,TEXT("SOMA asynchronous recovery failed"));
        Close(); ClearRecoveries();
    }
    return false;
#else
    return true;
#endif
}

bool FPhysicalPair::ReadRecoveries()
{
#if PLATFORM_LINUX || PLATFORM_WINDOWS
    if(!PendingMask) return true;
    FAnswer Packet[16];
    const int Count=FMath::CountBits(PendingMask);
    const auto Bytes=sizeof(FAnswer)*Count;
    static const bool MeasureGetup=FParse::Param(FCommandLine::Get(),TEXT("StepStudy"));
    const double GetupStart=MeasureGetup?FPlatformTime::Seconds():0.;
    if(ReceivePacket(Packet,sizeof(Packet))!=int64(Bytes)) return false;
    if(MeasureGetup)UE_LOG(LogTemp,Display,TEXT("PaceGetup ms=%.4f"),(FPlatformTime::Seconds()-GetupStart)*1000.);
    int Row=0;
    for(int I=0; I<16; ++I)
    {
        if(!(PendingMask & (1u<<I))) continue;
        const auto& Answer=Packet[Row++];
        if(Answer.Id!=I) return false;
        // A whistle, reset or a new pair can retire this job in flight.
        const auto& R=Recovery[I];
        if(!R.Active() || R.Fade) continue;
        if(Answer.Age!=R.Age+1)
        {
            if(!R.Age && R.Mode) continue;
            return false;
        }
        Answers[I]=Answer;
        ReadyMask|=1u<<I;
    }
    PendingMask=0;
#endif
    return true;
}

// Simulation relevance is independent of the camera. Predict the closest
// approach over 0.4 s, including crossing runners, returns and reversals.
static bool IsolatedRise(const Yard::Drive& G,int I)
{
    const auto& Body=G.m[I];
    if(G.phase!=Yard::Live || G.passing || G.carrier==I || G.ctrl==I ||
       G.block[I].other>=0 || Body.contact>0 || (G.ball-Body.p).length()<6.f)return false;
    for(int J=0;J<Yard::lineupSize();++J)if(J!=I)
    {
        const auto Delta=G.m[J].p-Body.p, V=G.m[J].v-Body.v;
        const float T=FMath::Clamp(-Yard::Drive::dot(Delta,V)/FMath::Max(.001f,Yard::Drive::dot(V,V)),0.f,.4f);
        const auto Nearest=Delta+V*T;
        if(Yard::Drive::dot(Nearest,Nearest)<3.25f*3.25f)return false;
    }
    return true;
}

// A grounded teammate is not an incoming hit. Keep full control for the
// ball, a live tackle, the selected player and any possible crossing runner.
static bool BackgroundRecovery(const FPhysicalPair& Pair,const Yard::Drive& G,int I)
{
    const auto& B=G.m[I];
    if(Pair.ProtectLoose || G.phase!=Yard::Live || G.passing || Pair.Securing ||
       I==G.carrier || I==G.ctrl || I==Pair.ProtectedUser || I==Pair.ProtectedOpponent || I==Pair.Helper ||
       I==Pair.Actor[0] || I==Pair.Actor[1] || G.block[I].other>=0 ||
       B.contact>0 || (B.p-G.ball).length()<5.f)return false;
    for(int J=0; J<Yard::lineupSize(); ++J)if(J!=I)
    {
        const bool Primary=J==G.carrier || J==Pair.Actor[0] || J==Pair.Actor[1] ||
            J==Pair.Helper || J==G.ctrl || J==Pair.ProtectedUser || J==Pair.ProtectedOpponent;
        const auto D=G.m[J].p-B.p,V=G.m[J].v-B.v;
        if(!Primary && Pair.Recovery[J].Ground>=6 && V.length()<.5f)continue;
        if(RushCpu::Approaches(D.x,D.y,V.x,V.y,Primary?4.5f:2.5f))return false;
    }
    return true;
}

void FPhysicalPair::AdvanceRecoveries(Yard::Drive& G,bool Prefetch,const void* PairStep)
{
#if PLATFORM_LINUX || PLATFORM_WINDOWS
#if !UE_BUILD_SHIPPING
    if(Prefetch && FParse::Param(FCommandLine::Get(),TEXT("BenchSync")))return;
#endif
    if(Prefetch && (Socket<0 || PendingMask || ReadyMask)) return;
    if(!PendingMask && !ReadyMask)
    {
        bool Active=false;
        for(const auto& R:Recovery) if(R.Active()){Active=true; break;}
        if(!Active) return;
    }
    if(!Prefetch && !ReadRecoveries())
    {
        UE_LOG(LogTemp,Error,TEXT("SOMA recovery read failed"));
        Close(); ClearRecoveries(); return;
    }
    // Once rising, the worker no longer reads any animation target. Earlier
    // rows require this frame's final skeleton. Never split a batch because
    // its original count controls integration precision.
    if(PairStep)
        for(const auto& R:Recovery)
            if(R.Active() && !R.Fade && !R.Mode && R.Age>=9 && !R.Rise)return;
    struct FRequest {float Header[7];FPhysicalPose Before,Now;};
    struct FBatch {float Op; FRequest Row[16];};
    static_assert(sizeof(FRequest)==181*sizeof(float) && sizeof(FAnswer)==93*sizeof(float));
    FBatch Request;
    Request.Op=7;
    int Count=0;
    uint32 Animate=0;
    if(Adaptive && CpuLocal)
    {
        static const int Budget=[](){
            int Limit=4;
            FParse::Value(FCommandLine::Get(),TEXT("SomaBudget="),Limit);
            return FMath::Clamp(Limit,0,16);
        }();
        int Active=Tick>=0?(Helper>=0?3:2):0;
        float Distance[16]{};
        uint32 Eligible=0, Continuing=0;
        for(int I=0;I<16;++I)
        {
            const auto& R=Recovery[I];
            if(!R.Active() || R.Fade || (Tick>=0 && (I==Actor[0] || I==Actor[1] || I==Helper)))continue;
            ++Active;
            if(R.Mode || R.Rise<12 || R.Ground<6 || R.ClearFrames<0 ||
               R.RiseHit.length()>.01f || !BackgroundRecovery(*this,G,I))continue;
            Eligible|=1u<<I;
            Distance[I]=(G.m[I].p-G.ball).length();
            if(R.Assisted)Continuing|=1u<<I;
        }
        Animate=RushCpu::AnimateMask(Eligible,Continuing,Distance,Active,Budget);
    }
    for(int I=0; I<16; ++I)
    {
        auto& R=Recovery[I];
        if(!R.Active())continue;
        if(Prefetch && (R.Mode || R.Fade || R.Age<9))continue;
        if(Socket<0 || (Tick>=0 && (Actor[0]==I || Actor[1]==I || Helper==I)))
        {
            if(!Prefetch) R={};
            continue;
        }
        auto& M=G.m[I];
        if(R.Fade)
        {
            R.Weight=1.f-FMath::SmoothStep(0.f,16.f,float(R.Fade));
            R.Pose.Hip[0]=M.p.y; R.Pose.Hip[1]=-M.p.x;
            if(++R.Fade>16) R={};
            continue;
        }
        const auto& S=Samples[I];
        if(S.Delta<=0){if(!Prefetch) R={};continue;}
        if((ReadyMask & (1u<<I)) && R.Age && !R.Mode) continue;
        const auto Delta=(R.Pose.Center()-R.Previous.Center())*.6;
        const bool Released=R.Mode>=2;
        // CPU-first grants animation only after landing. Other protocols
        // retain their existing residual controller.
        // Once threatened, stay on full control for the rest of this rise.
        const bool Clear=Adaptive && (!CpuMode || CpuLocal) && !R.Mode && (CpuLocal ?
            ((Animate & (1u<<I))!=0) :
            (R.Rise>=12 && R.Ground>=6 && I!=Actor[0] && I!=Actor[1] && I!=Helper && IsolatedRise(G,I)));
        const bool Light=RushCpu::Permit(Clear,R.Assisted,R.ClearFrames,CpuLocal?3:6);
        if(Light)R.Assisted=true;
        // Continuations no longer need the launch velocity. A -2 request
        // uses those slots for a bounded change of velocity in worker axes.
        const bool Impact=!R.Mode && (CpuLocal || R.Rise) && R.RiseHit.length()>.01f;
        const float Forward=Released?FMath::Clamp(float(Delta.X),-8.f,8.f):M.v.y;
        const float Left=Released?FMath::Clamp(float(-Delta.Y),-8.f,8.f):-M.v.x;
        Request.Row[Count++]={{6,float(I),float(R.Mode),
            Impact?R.RiseHit.y:Forward,Impact?-R.RiseHit.x:Left,
            S.Delta,Impact?-2.f:Light?(CpuLocal?-4.f:-1.f):float(R.Hold)},Released?R.Previous:S.Older,Released?R.Pose:S.Last};
        R.RiseHit={};
        PendingMask|=1u<<I;
    }
    if(Count)
    {
        const auto Bytes=sizeof(float)+Count*sizeof(FRequest);
        if(PairStep)
        {
            // Op 9 = marker, continuing pair or triple, standard op 7.
            // Consume the pair as usual, then ReadRecoveries on the next step.
            constexpr SIZE_T MaxContact=537*sizeof(float);
            const SIZE_T PairBytes=Helper>=0?MaxContact:361*sizeof(float);
            uint8 Combined[sizeof(float)+MaxContact+sizeof(FBatch)];
            static_assert(sizeof(Combined)<=16384);
            const float Op=9;
            FMemory::Memcpy(Combined,&Op,sizeof(Op));
            FMemory::Memcpy(Combined+sizeof(Op),PairStep,PairBytes);
            FMemory::Memcpy(Combined+sizeof(Op)+PairBytes,&Request,Bytes);
            const SIZE_T Size=sizeof(Op)+PairBytes+Bytes;
            if(SendPacket(Combined,Size)!=int64(Size)){Close();ClearRecoveries();}
            return;
        }
        if(Prefetch)RecoveryStarted=FPlatformTime::Seconds();
        if(SendPacket(&Request,Bytes)!=int64(Bytes) || (!Prefetch && !ReadRecoveries()))
        {
            UE_LOG(LogTemp,Error,TEXT("SOMA recovery batch failed"));
            Close(); ClearRecoveries(); return;
        }
    }
    if(Prefetch) return;
    const uint32 Ready=ReadyMask;
    ReadyMask=0;
    for(int I=0; I<16; ++I)
    {
        auto& R=Recovery[I];
        if(!(Ready & (1u<<I)) || !R.Active() || R.Fade) continue;
        auto& M=G.m[I];
        const auto& Answer=Answers[I];
        const bool Released=R.Mode>=2;
        if(Answer.Age!=R.Age+1 || Answer.Pose.Center().ContainsNaN() || FMath::Abs(Answer.Pose.Hip[2])>4)
        {
            UE_LOG(LogTemp,Error,TEXT("SOMA recovery unavailable for actor %d"),I);
            Close(); ClearRecoveries();return;
        }
        for(const auto& Q:Answer.Pose.Rot)
            for(float V:Q) if(!FMath::IsFinite(V))
            {
                UE_LOG(LogTemp,Error,TEXT("Invalid recovery rotation for actor %d"),I);
                Close(); ClearRecoveries();return;
            }
        R.Previous=(R.Age || Released)?R.Pose:Samples[I].Last;
        R.Pose=Answer.Pose;
        R.Pose.Hip[0]+=R.Offset.y;
        R.Pose.Hip[1]-=R.Offset.x;
        R.Age=int(Answer.Age);
        R.Ground=int(Answer.Ground);
        R.Rise=int(Answer.Rise);
        R.Weight=Released || R.Weight>=1 ? 1.f:FMath::SmoothStep(0.f,8.f,Answer.Age);
        R.Mode=0;
        R.Pose.Hip[0]=FMath::Clamp(R.Pose.Hip[0],-Yard::BackLine,Yard::FieldLength+Yard::BackLine);
        R.Pose.Hip[1]=FMath::Clamp(R.Pose.Hip[1],-Yard::Sideline-5.5f,Yard::Sideline+5.5f);
        if(R.Released || R.Age>9) M.p={-R.Pose.Hip[1],R.Pose.Hip[0]};
        if(R.Released || R.Ground>0 || R.Age>=36)
        {
            M.v={};
            M.down=Answer.Done ? 0.f:.06f;
        }
        if(Answer.Done) R.Fade=1;
        if(R.Age==1 || R.Age%30==0 || Answer.Rise==1 || Answer.Done)
            UE_LOG(LogTemp,Display,TEXT("Independent SOMA actor=%d age=%d hip=%.2f floor=%d rise=%.0f done=%.0f calls=%.0f pair=%d/%d tick=%d"),
                I,R.Age,R.Pose.Hip[2],R.Ground,Answer.Rise,Answer.Done,Answer.Calls,Actor[0],Actor[1],Tick);
    }
#endif
}
