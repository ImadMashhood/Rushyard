#pragma once
#include "PhysicalPair.h"
#if PLATFORM_LINUX
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

// Separate from the tackle socket. A slow stride inference must never stall
// contact. One outstanding batch maximum, with accumulated simulation time.
struct FRunTrial
{
    int Channel=-1,Frames=0;
    bool Pending=false,Logged=false,OfflineCapture=false;
    float Spare=0,Age=1,Weight[16]{};
    FPhysicalPose Pose[16]{};
    FRunTrial()
    {
#if PLATFORM_LINUX
        FString Path;
        if(!FParse::Value(FCommandLine::Get(),TEXT("ProtoRun="),Path))return;
        sockaddr_un Addr{};
        Addr.sun_family=AF_UNIX;
        FTCHARToUTF8 Utf(*Path);
        if(Utf.Length()>=int(sizeof(Addr.sun_path)))return;
        FMemory::Memcpy(Addr.sun_path,Utf.Get(),Utf.Length()+1);
        Channel=::socket(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC,0);
        // The offline film recorder can process hundreds of ticks in one
        // render frame. Keep those captures in lockstep only for review.
        OfflineCapture=FParse::Param(FCommandLine::Get(),TEXT("MotionReview"));
        timeval Timeout{0,200000};
        if(Channel<0 || (OfflineCapture && ::setsockopt(Channel,SOL_SOCKET,SO_RCVTIMEO,&Timeout,sizeof(Timeout))) ||
           ::connect(Channel,reinterpret_cast<const sockaddr*>(&Addr),sizeof(Addr)))
            Close();
        else
        {
            int32 Round=0;
            FParse::Value(FCommandLine::Get(),TEXT("ProtoRound="),Round);
            UE_LOG(LogTemp,Display,TEXT("Gen5 live running connected (round %d)"),Round);
        }
#endif
    }
    ~FRunTrial(){Close();}
    void Close()
    {
#if PLATFORM_LINUX
        if(Channel>=0)::close(Channel);
#endif
        Channel=-1;
    }
    void Update(const Yard::Drive& G,float Dt)
    {
#if PLATFORM_LINUX
        if(Channel<0 || Dt<=0)return;
        static_assert(sizeof(Pose)==16*87*sizeof(float));
        Age+=Dt;
        Spare=FMath::Min(.065f,Spare+Dt);
        if(Pending)
        {
            FPhysicalPose Result[16];
            const auto Bytes=::recv(Channel,Result,sizeof(Result),OfflineCapture?0:MSG_DONTWAIT);
            if(Bytes<0 && (errno==EAGAIN || errno==EINTR))return;
            if(Bytes!=sizeof(Result))
            {
                UE_LOG(LogTemp,Warning,TEXT("Gen5 runner disconnected, restoring regular stride"));
                Close();return;
            }
            FMemory::Memcpy(Pose,Result,sizeof(Pose));
            Pending=false;Age=0;++Frames;
        }
        float Command[17]={Spare};
        bool Active=false;
        for(int J=0;J<Yard::lineupSize();++J)
        {
            if(G.m[J].down>0)continue;
            Command[J+1]=G.m[J].v.length();
            Active|=Command[J+1]>1.6f;
        }
        if(!Active){Spare=0;return;}
        if(::send(Channel,Command,sizeof(Command),MSG_DONTWAIT|MSG_NOSIGNAL)==sizeof(Command))
        { Pending=true;Spare=0; }
        else if(errno!=EAGAIN && errno!=EINTR)Close();
#endif
    }
};
