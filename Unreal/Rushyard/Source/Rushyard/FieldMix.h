#pragma once
#include "CoreMinimal.h"

// A read-only observer of the final pose for each displayed frame. Never
// sample the game RNG or advance the simulation for audio.
struct FFieldMix
{
    struct Frame
    {
        bool menu=false,paused=false,book=false,live=false,ready=false,flight=false,tip=false,
            released=false,bank=false,physical=false,ground=false,big=false,rare=false,race=false,pick=false,
            stripped=false,flag=false,hot=false,stored=false,treated=false,scan=false;
        int selection=0,role=0,play=0,call=0,carrier=0,hop=0,lead=-1,help=-1,signal=0,beat=-1,
            taps=0,stage=0,intent=0,pattern=0,score=0,round=0,blows=0,catcher=-1;
        float burst=0,spin=0,hurdle=0,progress=0,age=0;
        int move[2]{},plant[16]{},block[16]{};
        float stride[16]{};
    } last;
    FRandomStream variation{54223};
    TMap<FName,int> previous;
    float steps[16]{},bed=0,roar=0,focus=0,duck=0,contact=0,body=0,reaction=0,
        stepGap=0,blocks=0,pulse=0,breath=0,whistle=0,ui=0,voice=0;
    int pendingCall=0;
    float delay=0,flightAge=0;
    float master=1,stadium=1,field=1,controls=1;
    bool started=false,audit=false;
    int frame=0,preview=0;
};
