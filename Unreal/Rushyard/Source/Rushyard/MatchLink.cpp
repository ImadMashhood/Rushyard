#include "MatchLink.h"
#include "MatchSquads.h"
#include "Sockets.h"
#include "Misc/Compression.h"
#include "SocketSubsystem.h"
#include "IPAddress.h"
#include "GameFramework/PlayerController.h"

namespace
{
const FKey* Buttons(int& Count)
{
    static const FKey List[]={
        EKeys::W,EKeys::A,EKeys::S,EKeys::D,EKeys::Left,EKeys::Right,EKeys::Up,EKeys::Down,
        EKeys::SpaceBar,EKeys::Enter,EKeys::Tab,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,
        EKeys::Q,EKeys::E,EKeys::X,EKeys::F,EKeys::G,EKeys::H,EKeys::K,EKeys::P,EKeys::L,EKeys::M,
        EKeys::LeftMouseButton,EKeys::RightMouseButton,EKeys::LeftControl,EKeys::LeftShift,
        EKeys::Gamepad_FaceButton_Bottom,EKeys::Gamepad_FaceButton_Left,EKeys::Gamepad_FaceButton_Right,
        EKeys::Gamepad_FaceButton_Top,EKeys::Gamepad_LeftShoulder,EKeys::Gamepad_RightShoulder,
        EKeys::Gamepad_DPad_Left,EKeys::Gamepad_DPad_Right,EKeys::Gamepad_DPad_Up,EKeys::Gamepad_DPad_Down,
        EKeys::Gamepad_LeftTrigger,EKeys::Gamepad_RightTrigger,EKeys::Gamepad_RightThumbstick,
        EKeys::NumPadOne,EKeys::NumPadTwo,EKeys::NumPadThree,EKeys::NumPadFour,EKeys::R,EKeys::N,EKeys::T,EKeys::Gamepad_LeftThumbstick};
    static_assert(UE_ARRAY_COUNT(List)<=64);
    Count=UE_ARRAY_COUNT(List);
    return List;
}
uint64 Button(FKey K)
{
    int N;const auto* B=Buttons(N);
    for(int I=0;I<N;++I)if(B[I]==K)return 1ull<<I;
    return 0;
}
ISocketSubsystem* SystemSockets(){return ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);}
void ReleaseSocket(FSocket*& S)
{
    if(S){S->Close();SystemSockets()->DestroySocket(S);S=nullptr;}
}
struct Hello {uint32 Magic,Width;};
template<class T> void Queue(TArray<uint8>& Out,const T& Item)
{
    static_assert(std::is_trivially_copyable_v<T>);
    Out.Append(reinterpret_cast<const uint8*>(&Item),sizeof(T));
}
}
bool FMatchLink::Pad::Press(FKey K)const{return (Edge&Button(K))!=0;}
bool FMatchLink::Pad::Down(FKey K)const{return (Held&Button(K))!=0;}
float FMatchLink::Pad::Axis(FKey K)const
{
    return (K==EKeys::Gamepad_LeftX?X:K==EKeys::Gamepad_LeftY?Y:K==EKeys::Gamepad_RightX?RX:K==EKeys::Gamepad_RightY?RY:0)/32767.f;
}
void FMatchLink::Pad::Read(APlayerController* PC)
{
    int N;const auto* B=Buttons(N);
    Held=0;
    for(int I=0;I<N;++I)
    {
        if(PC->WasInputKeyJustPressed(B[I]))Edge|=1ull<<I;
        if(PC->IsInputKeyDown(B[I]))Held|=1ull<<I;
    }
    auto Get=[&](FKey K){return int16(32767*FMath::Clamp(PC->GetInputAnalogKeyState(K),-1.f,1.f));};
    X=Get(EKeys::Gamepad_LeftX);Y=Get(EKeys::Gamepad_LeftY);
    RX=Get(EKeys::Gamepad_RightX);RY=Get(EKeys::Gamepad_RightY);
}

void FMatchLink::Pose::Store(const FTransform& M)
{
    const auto Rotation=M.GetRotation();
    const double R[]={Rotation.X,Rotation.Y,Rotation.Z,Rotation.W};
    for(int I=0;I<4;++I)Q[I]=int16(FMath::RoundToInt(FMath::Clamp(R[I],-1.,1.)*32767));
    for(int I=0;I<3;++I)T[I]=int16(FMath::RoundToInt(FMath::Clamp(M.GetLocation()[I]*2.,-32767.,32767.)));
    S=int16(FMath::Clamp(M.GetScale3D().X*4096.,0.,32767.));
}
FTransform FMatchLink::Pose::Load()const
{
    const auto R=FQuat(Q[0],Q[1],Q[2],Q[3]).GetNormalized();
    return FTransform(R,FVector(T[0],T[1],T[2])*.5,FVector(FMath::Clamp(S/4096.,0.,4.)));
}
FString FMatchLink::Format(const FString& Raw)
{
    FString Text;
    for(int I=0;I<Raw.Len();++I){if(I && !(I%4))Text+=TEXT("-");Text.AppendChar(Raw[I]);}
    return Text;
}
FString FMatchLink::Code()const
{
    return Entry;
}
void FMatchLink::Drop()
{
    ReleaseSocket(Peer);
    In.Reset();Out.Reset();Sent=0;Authenticated=false;Remote={};
}
void FMatchLink::Close(const FString& Info)
{
    Drop();ReleaseSocket(Server);
    if(Bridge.IsValid())
    {
        if(FPlatformProcess::IsProcRunning(Bridge))FPlatformProcess::TerminateProc(Bridge);
        FPlatformProcess::CloseProc(Bridge);
    }
    *this=FMatchLink{};
    Notice=Info;
    if(!Info.IsEmpty())State=Menu;
}
void FMatchLink::Listen(bool Draft){Launch(true);View.DraftMode=int(Draft);}
void FMatchLink::Join()
{
    if(Entry.Len()!=CodeLength){Notice=TEXT("Paste the full invitation from your host.");return;}
    Launch(false);
}
void FMatchLink::Launch(bool Hosting)
{
    const FString Ticket=Entry;
    Close();
    Host=Hosting;Local.Club=Host?0:1;State=Host?Waiting:Connecting;
    if(!Host)Entry=Ticket;
    auto* SS=SystemSockets();
    auto Addr=SS->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
    Addr->SetIp(0x7f000001u);Addr->SetPort(0);
    Server=SS->CreateSocket(NAME_Stream,TEXT("Rushyard local bridge"),FNetworkProtocolTypes::IPv4);
    if(!Server || !Server->SetNonBlocking(true) || !Server->Bind(*Addr) || !Server->Listen(1))
        return Close(TEXT("Could not create the local game connection."));
    FString Name=TEXT("rushyard-link");
#if PLATFORM_WINDOWS
    Name+=TEXT(".exe");
#endif
    FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Binaries")/FPlatformProcess::GetBinariesSubdirectory()/Name);
    if(!FPaths::FileExists(Path))Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("../../tools/match-link/target/release")/Name);
    if(!FPaths::FileExists(Path))return Close(TEXT("Missing rushyard-link. Build the online helper first."));
    Bridge=FPlatformProcess::CreateProc(*Path,*FString::FromInt(Server->GetPortNo()),false,true,true,nullptr,0,nullptr,nullptr);
    Start=LastIn=FPlatformTime::Seconds();
    if(!Bridge.IsValid())Close(TEXT("Cannot launch the online helper."));
}
bool FMatchLink::Poll()
{
    const double Now=FPlatformTime::Seconds();
    auto Lost=[&]()
    {
        Close(Authenticated?TEXT("Opponent disconnected."):TEXT("Connection failed. Check your internet, field size and code."));
        return false;
    };
    if(!Bridge.IsValid())return false;
    if(!FPlatformProcess::IsProcRunning(Bridge))return Lost();
    if(Now-LastIn>(Authenticated?12.:Host && Entry.Len() && !Routed?900.:35.))return Lost();
    if(Server && !Peer)
    {
        bool Pending=false;
        if(Server->HasPendingConnection(Pending) && Pending)
        {
            Peer=Server->Accept(TEXT("Rushyard bridge"));
            if(Peer)
            {
                Peer->SetNonBlocking(true);Peer->SetNoDelay(true);ReleaseSocket(Server);
                Out.Add(Host?0:1);
                if(!Host)for(TCHAR C:Entry)Out.Add(uint8(C));
            }
        }
    }
    if(!Peer)return false;
    const uint32 Width=FParse::Param(FCommandLine::Get(),TEXT("NarrowEight"))?8:7;
    Flush();
    if(!Routed)
    {
        uint32 Available=0;
        while(Peer->HasPendingData(Available) && Available)
        {
            uint8 B=0;int32 N=0;
            if(!Peer->Recv(&B,1,N) || N!=1)return Lost();
            if(B==43)
            {
                Routed=true;LastIn=Now;
                if(!Host){Queue(Out,Hello{Version,Width});Flush();}
                break;
            }
            if(!Host || Entry.Len()>=CodeLength || !FCString::Strchr(Symbols,TCHAR(B)))return Lost();
            Entry.AppendChar(TCHAR(B));
        }
        if(!Routed)return false;
    }
    bool Received=false;
    for(int Step=0;Step<10;++Step)
    {
        const int Size=!Authenticated?int(sizeof(Hello)):Host?int(sizeof(Command)):Payload?int(Payload):int(sizeof(Payload));
        uint32 Available=0;
        if(!Peer->HasPendingData(Available) || !Available)break;
        int32 N=0,Old=In.Num();
        In.SetNumUninitialized(Size);
        if(!Peer->Recv(In.GetData()+Old,Size-Old,N) || N<=0)return Lost();
        In.SetNum(Old+N,EAllowShrinking::No);
        if(In.Num()<Size)break;
        LastIn=Now;
        if(!Authenticated)
        {
            Hello H;FMemory::Memcpy(&H,In.GetData(),sizeof(H));
            if(H.Magic!=Version || H.Width!=Width)return Lost();
            if(Host)Queue(Out,H);
            State=Lobby;Authenticated=true;Notice.Reset();
        }
        else if(Host)
        {
            const auto Edges=Remote.Keys.Edge;
            FMemory::Memcpy(&Remote,In.GetData(),Size);
            if(Remote.Ack>Published || Remote.Club<0 || Remote.Club>=16 || Remote.Pick< -1 || Remote.Pick>=56 ||
               Remote.DraftPick< -1 || Remote.DraftPick>=160 ||
               Remote.Ready<0 || Remote.Ready>1)return Lost();
            if(Remote.Stage!=View.Stage){Remote.Keys={};Remote.Pick=Remote.DraftPick=-1;}
            Remote.Keys.Edge|=Edges;
        }
        else
        {
            if(!Payload)
            {
                FMemory::Memcpy(&Payload,In.GetData(),sizeof(Payload));
                if(!Payload || Payload>sizeof(Frame)+256)return Lost();
                In.Reset();continue;
            }
            Frame Delta{};
            if(!FCompression::UncompressMemory(NAME_Zlib,&Delta,sizeof(Delta),In.GetData(),Payload))return Lost();
            auto* Bytes=reinterpret_cast<uint8*>(&Baseline);
            for(size_t I=0;I<sizeof(Frame);++I)Bytes[I]^=reinterpret_cast<const uint8*>(&Delta)[I];
            Payload=0;View=Baseline;++Local.Ack;
            if(View.Club[0]<0 || View.Club[0]>=16 || View.Club[1]<0 || View.Club[1]>=16 ||
               View.Role<0 || View.Role>1 || View.Possession<0 || View.Possession>1 ||
               View.TossReceiver< -1 || View.TossReceiver>1 ||
               View.DraftMode<0 || View.DraftMode>1 || View.Draft.Phase<Yard::DraftFlow::Off || View.Draft.Phase>Yard::DraftFlow::Lineups ||
               View.Draft.First<0 || View.Draft.First>1 || View.Draft.Count<0 || View.Draft.Count>20 ||
               View.Draft.Last< -1 || View.Draft.Last>=160 || !FMath::IsFinite(View.Draft.Age) || !FMath::IsFinite(View.TossAge) ||
               View.PhaseId<Kick || View.PhaseId>Final)return Lost();
            for(int I:View.Slot)if(I<0 || I>=16)return Lost();
            for(const auto& A:View.Players)if(A.Id<0 || A.Id>9)return Lost();
            if(View.DraftMode)
            {
                Yard::MatchSquads Squads;
                if(!Squads.loadDraft(View.Club[0],View.Club[1],View.Draft.First,View.Draft.Count,View.DraftPool))
                    return Lost();
                if(View.Draft.Phase==Yard::DraftFlow::Reveal &&
                    (!View.Draft.Count || View.Draft.Last!=View.DraftPool[View.Draft.picker()][(View.Draft.Count-1)/2]))
                    return Lost();
                if((View.PlayingNow || View.Draft.Phase==Yard::DraftFlow::Lineups) && View.Draft.Count!=20)
                    return Lost();
            }
            if(Local.Stage!=View.Stage){Local.Stage=View.Stage;Local.Pick=Local.DraftPick=-1;Local.Keys={};Row=0;}
            Received=true;
        }
        In.Reset();
    }
    return Received;
}
void FMatchLink::Send()
{
    if(!Peer || !Authenticated)return;
    Flush();
    const double Now=FPlatformTime::Seconds();
    if(Out.Num() || (Host && Now-LastOut<1./32.) || (!Host && !Local.Keys.Edge && Now-LastOut<1./90.))return;
    LastOut=Now;
    if(Host)
    {
        // Bound the queue end-to-end, even when the relay is slower than simulation.
        // Only the latest state is encoded once space opens in the window.
        if(Published-Remote.Ack>=4)return;
        Frame Delta{};
        for(size_t I=0;I<sizeof(Frame);++I)
            reinterpret_cast<uint8*>(&Delta)[I]=reinterpret_cast<const uint8*>(&View)[I]^reinterpret_cast<const uint8*>(&Baseline)[I];
        int64 N=sizeof(Frame)+256;
        Out.SetNumUninitialized(int(N)+4);
        if(!FCompression::CompressMemory(NAME_Zlib,Out.GetData()+4,N,&Delta,sizeof(Delta),COMPRESS_BiasSpeed))
        {
            Out.Reset();return;
        }
        const uint32 Size=uint32(N);
        FMemory::Memcpy(Out.GetData(),&Size,4);
        Out.SetNum(int(N)+4,EAllowShrinking::No);
        Baseline=View;++Published;
    }
    else {Queue(Out,Local);Local.Keys.Edge=0;}
    Flush();
}

void FMatchLink::Flush()
{
    if(!Peer || !Out.Num())return;
    int32 Written=0;
    if(Peer->Send(Out.GetData()+Sent,Out.Num()-Sent,Written) && Written>0)
    {
        Sent+=Written;
        if(Sent==Out.Num()){Sent=0;Out.Reset();}
    }
}
