#include "SonyPad.h"
#if PLATFORM_WINDOWS
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "Windows/WindowsApplication.h"
#include "Windows/AllowWindowsPlatformTypes.h"

namespace
{
class FYardSonyPad final : public IWindowsMessageHandler
{
    HANDLE Current=nullptr,Ignored=nullptr;
    unsigned Model=0,Sent=0;
    YardSony::State Latest;
    TArray<unsigned> Changes;
    bool Live=false,Registered=false;
    int Simulated=0;
    FDelegateHandle Frame;
    double LastReport=0;
public:
    bool Active() const {return Live;}
    void TestFrame(int F){Simulated=F;}
    void Start()
    {
        if(Frame.IsValid() || !FSlateApplication::IsInitialized() ||
           FParse::Param(FCommandLine::Get(),TEXT("NoSonyPad")))return;
        // Offscreen UE uses FNullApplication, not a native window manager.
        if(FParse::Param(FCommandLine::Get(),TEXT("RenderOffScreen")) ||
           FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
        {
#if !UE_BUILD_SHIPPING
            if(FParse::Param(FCommandLine::Get(),TEXT("SonyPadCheck")))
                Frame=FCoreDelegates::OnBeginFrame.AddRaw(this,&FYardSonyPad::Pump);
#endif
            return;
        }
        auto* App=static_cast<FWindowsApplication*>(FSlateApplication::Get().GetPlatformApplication().Get());
        if(!App)return;
        // Foreground gamepad collection only. Never capture keyboard or mouse.
        RAWINPUTDEVICE Device{1,5,RIDEV_DEVNOTIFY,nullptr};
        if(!RegisterRawInputDevices(&Device,1,sizeof(Device)))
        {
            UE_LOG(LogTemp,Warning,TEXT("SonyPad registration failed %u"),unsigned(GetLastError()));
            return;
        }
        App->AddMessageHandler(*this);
        Registered=true;
        Frame=FCoreDelegates::OnBeginFrame.AddRaw(this,&FYardSonyPad::Pump);
        UE_LOG(LogTemp,Display,TEXT("SonyPad gamepad input registered"));
    }
    void Stop()
    {
        if(!Frame.IsValid())return;
        FCoreDelegates::OnBeginFrame.Remove(Frame);Frame.Reset();
        if(!Registered)return;
        Registered=false;
        if(FSlateApplication::IsInitialized())
        {
            auto* App=static_cast<FWindowsApplication*>(FSlateApplication::Get().GetPlatformApplication().Get());
            if(App)App->RemoveMessageHandler(*this);
        }
        RAWINPUTDEVICE Device{1,5,RIDEV_REMOVE,nullptr};
        RegisterRawInputDevices(&Device,1,sizeof(Device));
        Current=Ignored=nullptr;Sent=Model=0;Latest={};Live=false;Changes.Reset();
    }
    void Report(unsigned Product,const unsigned char* Data,unsigned Size)
    {
        YardSony::State Next;
        if(!YardSony::Decode(Product,Data,Size,Next,Latest.Buttons))return;
        if(!Live)UE_LOG(LogTemp,Display,TEXT("SonyPad connected model=%04x report=%02x bytes=%u"),Product,unsigned(Data[0]),Size);
        if(Next.Buttons!=Latest.Buttons && Changes.Num()<64)Changes.Add(Next.Buttons);
        Latest=Next;
        Live=true;LastReport=FPlatformTime::Seconds();
    }
    bool ProcessMessage(HWND, uint32 Msg, WPARAM W, LPARAM L, int32&) override
    {
        if(Msg==WM_INPUT_DEVICE_CHANGE && W==GIDC_REMOVAL)
        {
            if(Current==reinterpret_cast<HANDLE>(L)){Current=nullptr;LastReport=0;}
            if(Ignored==reinterpret_cast<HANDLE>(L))Ignored=nullptr;
        }
        if(Msg!=WM_INPUT || GET_RAWINPUT_CODE_WPARAM(W)!=RIM_INPUT)return false;
        alignas(RAWINPUT) unsigned char Buf[1024];
        UINT N=sizeof(Buf);
        const UINT Got=GetRawInputData(reinterpret_cast<HRAWINPUT>(L),RID_INPUT,Buf,&N,sizeof(RAWINPUTHEADER));
        if(Got==UINT(-1) || Got<sizeof(RAWINPUTHEADER)+8)return false;
        const auto& Raw=*reinterpret_cast<const RAWINPUT*>(Buf);
        if(Raw.header.dwType!=RIM_TYPEHID || !Raw.header.hDevice || Raw.header.hDevice==Ignored)return false;
        if(Raw.header.hDevice!=Current)
        {
            RID_DEVICE_INFO Info{};
            Info.cbSize=sizeof(Info);UINT Bytes=sizeof(Info);
            if(GetRawInputDeviceInfoW(Raw.header.hDevice,RIDI_DEVICEINFO,&Info,&Bytes)==UINT(-1) ||
               Info.dwType!=RIM_TYPEHID || Info.hid.usUsagePage!=1 || Info.hid.usUsage!=5 ||
               !YardSony::Known(Info.hid.dwVendorId,Info.hid.dwProductId))
            {
                Ignored=Raw.header.hDevice;return false;
            }
            if(Current && Live)return false;
            Current=Raw.header.hDevice;Model=Info.hid.dwProductId;
        }
        const auto& Hid=Raw.data.hid;
        const auto Offset=Hid.bRawData-Buf;
        if(!Hid.dwSizeHid || Offset>Got || Hid.dwCount>(Got-Offset)/Hid.dwSizeHid)return false;
        for(DWORD I=0;I<Hid.dwCount;++I)Report(Model,Hid.bRawData+I*Hid.dwSizeHid,Hid.dwSizeHid);
        return false;
    }
    void Pump()
    {
#if !UE_BUILD_SHIPPING
        if(Simulated)
        {
            unsigned char D[64]={1,128,128,128,128,0,0,0,8};
            // Synthetic USB Square hold and taps for the unattended contest check.
            if((Simulated>=1083 && Simulated<1109) ||
               (Simulated>=1114 && Simulated<=1154 && (Simulated-1114)%5==0))D[8]|=0x10;
            switch(Simulated)
            {
                case 30:case 52:case 76:D[8]|=0x20;break;
                case 33:D[1]=0;break;
                case 36:case 67:D[5]=255;break;
                case 39:D[8]=4;break;
                case 43:case 64:case 70:D[6]=255;break;
                case 58:D[4]=0;break;
            }
            Report(0x0ce6,D,sizeof(D));
        }
#endif
        if(!Live || !FSlateApplication::IsInitialized())return;
        if((!Simulated && !FApp::HasFocus()) || FPlatformTime::Seconds()-LastReport>1.5)
        {
            Latest={};Changes.Reset();Live=false;
        }
        static const FKey Keys[]={
            EKeys::Gamepad_FaceButton_Left,EKeys::Gamepad_FaceButton_Bottom,EKeys::Gamepad_FaceButton_Right,EKeys::Gamepad_FaceButton_Top,
            EKeys::Gamepad_LeftShoulder,EKeys::Gamepad_RightShoulder,EKeys::Gamepad_LeftTrigger,EKeys::Gamepad_RightTrigger,
            EKeys::Gamepad_Special_Left,EKeys::Gamepad_Special_Right,EKeys::Gamepad_LeftThumbstick,EKeys::Gamepad_RightThumbstick,
            EKeys::Gamepad_DPad_Up,EKeys::Gamepad_DPad_Right,EKeys::Gamepad_DPad_Down,EKeys::Gamepad_DPad_Left,
            EKeys::Gamepad_LeftStick_Left,EKeys::Gamepad_LeftStick_Right,EKeys::Gamepad_LeftStick_Down,EKeys::Gamepad_LeftStick_Up,
            EKeys::Gamepad_RightStick_Left,EKeys::Gamepad_RightStick_Right,EKeys::Gamepad_RightStick_Down,EKeys::Gamepad_RightStick_Up};
        static const FKey Axes[]={EKeys::Gamepad_LeftX,EKeys::Gamepad_LeftY,EKeys::Gamepad_RightX,EKeys::Gamepad_RightY,
            EKeys::Gamepad_LeftTriggerAxis,EKeys::Gamepad_RightTriggerAxis};
        auto& Mapper=IPlatformInputDeviceMapper::Get();
        const auto User=Mapper.GetPrimaryPlatformUser();
        const auto Id=Mapper.GetDefaultInputDevice();
        auto Handler=FSlateApplication::Get().GetPlatformApplication()->GetMessageHandler();
        auto Apply=[&](unsigned Now)
        {
            for(int I=0;I<24;++I)if((Sent^Now)&(1u<<I))
            {
                if(Now&(1u<<I))Handler->OnControllerButtonPressed(Keys[I].GetFName(),User,Id,false);
                else Handler->OnControllerButtonReleased(Keys[I].GetFName(),User,Id,false);
            }
            Sent=Now;
        };
        for(unsigned Buttons:Changes)Apply(Buttons);
        Changes.Reset();Apply(Latest.Buttons);
        for(int I=0;I<6;++I)Handler->OnControllerAnalog(Axes[I].GetFName(),User,Id,Latest.Axis[I]);
    }
};
FYardSonyPad YardPad;
}
bool YardSony::Active(){return YardPad.Active();}
void YardSony::TestFrame(int Frame){YardPad.TestFrame(Frame);}
void StartYardSonyPad(){YardPad.Start();}
void StopYardSonyPad(){YardPad.Stop();}
#include "Windows/HideWindowsPlatformTypes.h"
#endif
