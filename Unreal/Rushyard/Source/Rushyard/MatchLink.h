#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "DraftFlow.h"

class FSocket;
class APlayerController;

// Both supported desktops are little-endian. No pointers, native bools,
// variable lengths or client-authored world state cross the wire.
struct FMatchLink
{
    static constexpr uint32 Version=0x52590105;
    static constexpr int CodeLength=10;
    static constexpr TCHAR Symbols[]=TEXT("ABCDEFGHJKLMNPQRSTUVWXYZ23456789");
    enum Page {Offline,Menu,Enter,Connecting,Waiting,Lobby,Playing};
    struct Pad
    {
        uint64 Edge=0,Held=0;
        int16 X=0,Y=0,RX=0,RY=0;
        bool Press(FKey K) const;
        bool Down(FKey K) const;
        float Axis(FKey K) const;
        void Read(APlayerController* PC);
    };
    struct Command
    {
        Pad Keys{};
        uint32 Stage=0,Ack=0;
        int32 Club=1,Pick=-1,Ready=0,DraftPick=-1;
        int32 Lineup[2][8]{};
    };
    struct Pose
    {
        int16 Q[4],T[3],S;
        void Store(const FTransform& M);
        FTransform Load() const;
    };
    struct Actor
    {
        int32 Id,Visible;
        Pose Body,Mark,Bones[59];
    };
    enum Phase {Kick,Book,Line,Ready,Live,Dead,Try,Interval,Final};
    struct Frame
    {
        uint32 Stage;
        int32 PlayingNow,Club[2],Locked[2],Score[2],Period,Clock,Down,Need,Possession,Role,Slot[2],PhaseId;
        int32 TossReceiver=-1;
        float TossAge=0;
        int32 DraftMode=0;
        Yard::DraftFlow Draft{};
        int32 DraftPool[2][10]{};
        int32 Lineup[2][2][8]{};
        int32 KickStep,Power,Aim,Accuracy,Contest[2],Signal,SignalId,Passing;
        Pose Camera,Ball;
        int32 Fov;
        Actor Players[16];
    };
    Page State=Offline;
    bool Host=false,Authenticated=false,Leaving=false;
    int Row=0;
    FProcHandle Bridge;
    bool Routed=false;
    void Launch(bool Hosting);
    FString Entry,Notice,BridgeTicket;
    TSharedPtr<struct FRoomLookup> Lookup;
    double LastIn=0,LastOut=0,Start=0;
    FSocket *Server=nullptr,*Peer=nullptr;
    TArray<uint8> In,Out;
    int Sent=0;
    Command Local{},Remote{};
    static constexpr const TCHAR* Sounds[]={TEXT("Snap0"),TEXT("Snap1"),TEXT("Snap2"),
        TEXT("Whistle0"),TEXT("Whistle1"),TEXT("Whistle2"),TEXT("Spiral"),TEXT("Slam"),
        TEXT("Score"),TEXT("Horn"),TEXT("Boot"),TEXT("Cheer"),TEXT("Race"),TEXT("Break"),
        TEXT("Catch0"),TEXT("Catch1"),TEXT("Catch2"),TEXT("Catch3"),TEXT("Catch4"),
        TEXT("Crush0"),TEXT("Crush1"),TEXT("Crush2")};
    int32 LastSignal=0;
    Frame View{},Baseline{};
    uint32 Published=0,Payload=0;
    int Seat()const{return Host?0:1;}
    bool Active()const{return State==Playing;}
    FString Code()const;
#if !UE_BUILD_SHIPPING
    static bool CheckInvites();
#endif
    static FString ParseCode(const FString& Raw);
    void Close(const FString& Info=FString());
    void Listen(bool Draft=false);
    void Join();
    bool Poll();
    void Send();
    void Drop();
    void Flush();
};
