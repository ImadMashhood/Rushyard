#include "YardMode.h"
#include "SouthUniforms.h"
#include "ClubCodes.h"
#include "Components/PoseableMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "UnrealClient.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"

// Foundry Park. All field and stadium dimensions are in centimetres.
namespace Foundry
{
using V=FVector;
using UV=FVector2D;
constexpr double Length=Yard::FieldCm,
    Zone=Yard::EndZone*100., BackLine=Length*.5+Zone,
    BowlX=BackLine+720., BowlY=Yard::Boards*100., Radius=900.;
const V U(0,0,1),X(1,0,0),Y(0,1,0),Center(Length*.5,0,0);
constexpr uint32 White=0xffffff, Steel=0x547188, Coal=0x152237, Ink=0x0f1823, Chrome=0xacc2c9,
    Blue=0x109dbe, Amber=0xffad37, Mint=0x4affdf, Ice=0xa9dfff, Rubber=0x162c40;
struct Rect { double X=0,Y=0,W=1,H=1; };
Rect Stamp(int A,int B,int W,int H)
{
    return {(A+3)/4096.,(B+3)/2048.,(W-6)/4096.,(H-6)/2048.};
}
Rect Strip(int K) {return Stamp((K%4)*1024,1152+(K/4)*256,1024,256);}
FColor Color(uint32 Key,double Power=1)
{
    return (FLinearColor::FromSRGBColor(FColor(Key>>16,Key>>8,Key))*Power).ToFColor(false);
}
struct Batch
{
    TArray<V> P,N;
    TArray<int32> Tri;
    TArray<UV> Coords,Micro;
    TArray<FColor> Paint;
    TArray<FProcMeshTangent> Tangents;
    bool bGround=false;
    void Quad(V A,V B,V C,V D,uint32 Tint,Rect R={},double Gain=1)
    {
        const int I=P.Num();
        V Normal=V::CrossProduct(B-A,D-A).GetSafeNormal();
        P.Append({A,B,C,D});
        Tri.Append({I,I+2,I+1,I,I+3,I+2});
        Coords.Append({{R.X,R.Y},{R.X+R.W,R.Y},{R.X+R.W,R.Y+R.H},{R.X,R.Y+R.H}});
        const FColor L=Color(Tint,Gain);
        for(int K=I;K<I+4;K++)
        {
            N.Add(Normal);Paint.Add(L);
            if(bGround)
            {
                Micro.Add({P[K].X/242,P[K].Y/242});
                Tangents.Add(FProcMeshTangent(X,false));
            }
        }
    }
    void Panel(V P0,V Right,V Up,uint32 Tint,Rect R={},double Gain=1)
    {
        const V A=Right*.5,B=Up*.5;
        Quad(P0-A+B,P0+A+B,P0+A-B,P0-A-B,Tint,R,Gain);
    }
    void Block(V O,V A,V B,V C,uint32 Tint)
    {
        if(V::DotProduct(A^B,C)<0) B=-B;
        Panel(O-B*.5,A,C,Tint);
        Panel(O+B*.5,-A,C,Tint);
        Panel(O+A*.5,B,C,Tint);
        Panel(O-A*.5,-B,C,Tint);
        Panel(O+C*.5,A,-B,Tint);
        Panel(O-C*.5,A,B,Tint);
    }
    void Box(V O,double L,double W,double H,uint32 Tint){Block(O,X*L,Y*W,U*H,Tint);}
    void Beam(V A,V B,double Width,uint32 Tint)
    {
        V Dir=(B-A).GetSafeNormal(),S,T;
        Dir.FindBestAxisVectors(S,T);
        Block((A+B)*.5,B-A,S*Width,T*Width,Tint);
    }
    void Tube(V A,V B,double TubeRadius,uint32 Tint,int Sides=12)
    {
        V D=(B-A).GetSafeNormal(),S,T;
        D.FindBestAxisVectors(S,T);
        if(((S^T)|D)<0) T=-T;
        int I=P.Num();
        FColor C=Color(Tint);
        for(int K=0;K<Sides;K++)
        {
            double Phi=K*2.*PI/Sides;
            V Normal=S*FMath::Cos(Phi)+T*FMath::Sin(Phi);
            for(V End:{A,B}){P.Add(End+Normal*TubeRadius);N.Add(Normal);Paint.Add(C);Coords.Add({0,0});}
            int M=I+2*K,J=I+2*((K+1)%Sides);
            Tri.Append({M,M+1,J,J,J+1,M+1});
            if(K>0&&K<Sides-1)Tri.Append({I,M,J,I+1,J+1,M+1});
        }
    }
    void Submit(UProceduralMeshComponent* Mesh,int Section,const TCHAR* Mat)
    {
        if(!P.Num())return;
        FString Path=FString::Printf(TEXT("/Game/Yard/Foundry/M_%s.M_%s"),Mat,Mat);
        auto* M=LoadObject<UMaterialInterface>(nullptr,*Path);
        if(!ensureMsgf(M,TEXT("Missing stadium surface %s"),*Path))return;
        Mesh->CreateMeshSection(Section,P,Tri,N,Coords,Micro,{}, {},Paint,Tangents,false);
        Mesh->SetMaterial(Section,M);
    }
};
// Five-column stadium lettering, shared by the end zone and video board.
// Combine each lit span into one quad, with the club colors behind it.
void Wordmark(Batch& Mesh,int Club,V At,V Right,V Up)
{
    static constexpr uint8 Rows[][7]={
        {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{15,16,16,16,16,16,15},
        {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
        {15,16,16,23,17,17,14},{17,17,17,31,17,17,17},{31,4,4,4,4,4,31},
        {31,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
        {17,27,21,21,17,17,17},{17,25,25,21,19,19,17},{14,17,17,17,17,17,14},
        {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
        {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
        {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4},{31,1,2,4,8,16,31}};
    const auto* Code=Yard::ID3[Club];
    const int Count=FCString::Strlen(Code);
    Right/=17.;Up/=7.;
    for(int I=0;I<Count;++I)for(int Row=0;Row<7;++Row)
    {
        const int Bits=Rows[Code[I]-'A'][Row];
        for(int Col=0;Col<5;)
        {
            if(!(Bits&(16>>Col))){++Col;continue;}
            const int Start=Col++;
            while(Col<5 && (Bits&(16>>Col)))++Col;
            const double Offset=(I-.5*Count)*6+(Start+Col+1)*.5;
            Mesh.Panel(At+Right*Offset+Up*(3-Row),Right*(Col-Start),Up,White);
        }
    }
}
UProceduralMeshComponent* Part(AActor* Rig,USceneComponent* Root,bool Shadows=false)
{
    auto* C=NewObject<UProceduralMeshComponent>(Rig);
    C->SetupAttachment(Root);
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    C->SetCanEverAffectNavigation(false);
    C->SetCastShadow(Shadows);
    C->RegisterComponent();
    return C;
}
void Ground(Batch& F,Batch& Deck,Batch& Paint,Batch& Hardware,Batch* Posts)
{
    const double HalfWidth=Yard::Sideline*100.;
    F.bGround=Deck.bGround=Paint.bGround=true;
    // Broad penumbra from the canopy with two cooler pools under the light banks.
    // Share paint values across tile edges and preserve the continuous yard-line UVs.
    // Shared grid vertices let the wear map depress the surface without
    // rebuilding geometry on each plant. The material retains fine sole detail.
    constexpr int NX=896,NY=464;
    constexpr int Count=(NX+1)*(NY+1);
    F.P.Reserve(Count); F.N.Reserve(Count); F.Coords.Reserve(Count); F.Micro.Reserve(Count);
    F.Tangents.Reserve(Count); F.Paint.Reserve(Count); F.Tri.Reserve(6*NX*NY);
    for(int J=0;J<=NY;J++)for(int I=0;I<=NX;I++)
    {
        const double Along=double(I)/NX,Across=2.*J/NY-1.;
        const V Pt(Length*Along,HalfWidth*Across,0);
        const double Strip=Along+Across*.17;
        const double Sunlight=FMath::SmoothStep(.05,.30,Strip)*(1-FMath::SmoothStep(.58,.83,Strip));
        const double Wash=.15*FMath::Exp(-FMath::Square((FMath::Abs(Across)-.65)*4));
        F.P.Add(Pt); F.N.Add(U); F.Tangents.Add(FProcMeshTangent(X,false));
        F.Coords.Add({Along,double(J)/NY}); F.Micro.Add({Pt.X/242,Pt.Y/242});
        F.Paint.Add(Color(White,.64+.29*Sunlight+Wash));
        if(I<NX && J<NY)
        {
            const int A=J*(NX+1)+I,B=A+NX+1;
            F.Tri.Append({A,B+1,A+1,A,B,B+1});
        }
    }
    // Stay below even the deepest displaced part of the pitch.
    Deck.Panel(Center-U*3,X*(2*BowlX+700),-Y*(2*BowlY+650),White);
    for(double D:{-1.,1.})
    {
        Batch& Goal=Posts[D>0];
        const V End=Center+X*D*(Length*.5);
        auto Stripe=[&](V O,double L,double W,uint32 C=0xc5cac0)
        {
            Hardware.Box(O+U*.32,L,W,.64,C);
        };
        // White perimeter outside the lines. A separate dashed lane keeps the
        // bench and yardage crew off the playing field.
        constexpr double Border=182.88;
        // These stripes are paint on grass. Keep route guides on their
        // independent, higher mesh so mud can never erase a digital overlay.
        Paint.Panel(Center+Y*D*(HalfWidth+Border*.5)+U*.08,X*(2*(BackLine+Border)),Y*Border,0xdee0d5);
        Paint.Panel(End+X*D*(Zone+Border*.5)+U*.08,X*Border,Y*(2*HalfWidth),0xdee0d5);
        Paint.Panel(End+X*D*10.16+U*.08,X*20.32,Y*(2*HalfWidth),0xdee0d5);
        Stripe(Center+Y*D*(HalfWidth+Border+6),2*(BackLine+Border),5,Amber);
        Stripe(End+X*D*(Zone+Border+6),5,2*(HalfWidth+Border),Amber);
        for(int J=-29;J<=29;J++)
            Stripe(Center+X*J*182.88+Y*D*(HalfWidth+365.76),91.44,10.16);
        for(double Sign:{-1.,1.})
        {
            for(double Dist:{0.,Zone})
            {
                V Base=End+X*D*Dist+Y*Sign*(HalfWidth+5.08);
                Hardware.Box(Base+U*22.86,10.16,10.16,45.72,0xff4b0c);
                Hardware.Box(Base+U*42,10.6,10.6,3,0xffc68a);
            }
            const V Post=End+X*D*Zone+Y*Sign*281.94;
            Goal.Tube(Post+U*299.8,Post+U*1219.2,5.3,0xffcc32,16);
            Goal.Tube(Post+U*1214,Post+U*1224,6,0xfc7e0e);
            Goal.Quad(Post+U*1219,Post+U*1219+X*58+Y*10,
                Post+U*1210+X*58+Y*10,Post+U*1201,0xe13423);
        }
        const V Stem=End+X*D*(Zone+175);
        Goal.Tube(Stem,Stem+U*218,10,0xffcc32);
        Goal.Tube(Stem+U*216,Stem-X*D*175+U*299.8,10,0xffcc32);
        Goal.Tube(Stem-X*D*175+U*299.8-Y*281.94,Stem-X*D*175+U*299.8+Y*281.94,5,0xffcc32);
        Goal.Tube(Stem,Stem+U*186,27,Rubber,24);
        for(int J:{9,20,164,176}) Goal.Tube(Stem+U*J,Stem+U*(J+6),27.6,Amber,24);
        // Player benches, aluminium slats, drink carts, bottles and gear trunks.
        for(double S:{-1.,1.})
        {
            V Bench=Center+Y*D*(HalfWidth+535)+X*S*1828.8;
            for(int J=-2;J<=2;J++)Hardware.Box(Bench+Y*J*10+U*45,635,9,5,Chrome);
            for(int J=0;J<3;J++)Hardware.Box(Bench+Y*D*28+U*(64+J*12),635,6,10,Steel);
            for(int K:{-272,-90,90,272})
            {
                V Foot=Bench+X*K;
                Hardware.Box(Foot+U*23,9,45,45,Coal);
                Hardware.Box(Foot+U*4,18,60,7,Steel);
                Hardware.Box(Foot+Y*D*28+U*63,6,6,56,Chrome);
            }
            Yard::Arena.add({float(Bench.Y*.01),float(Bench.X*.01)},{.31f,3.175f},.94f);
            V Cart=Bench+S*X*428;
            Yard::Arena.add({float(Cart.Y*.01),float(Cart.X*.01)},{.36f,.78f},1.23f);
            Hardware.Box(Cart+U*32,150,62,45,Ink);
            Hardware.Box(Cart+U*56,156,66,6,Chrome);
            for(double J:{-1.,1.})
            {
                V A=Cart+X*J*35;
                Hardware.Tube(A+U*60,A+U*115,27,0xe55516,20);
                Hardware.Tube(A+U*115,A+U*123,28,White,20);
                Hardware.Tube(A+U*75,A+U*84,27.4,White,20);
                Hardware.Box(A-Y*D*29+U*72,6,11,7,White);
                Hardware.Tube(Cart+X*J*57-Y*35+U*10,Cart+X*J*57+Y*35+U*10,10,Ink);
            }
            V Case=Bench-S*X*422;
            Yard::Arena.add({float(Case.Y*.01),float(Case.X*.01)},{.43f,.72f},.95f);
            Hardware.Box(Case+U*34,140,83,68,Coal);
            Hardware.Box(Case+U*60,143,85,4,Steel);
            for(int K:{-54,54})Hardware.Box(Case+X*K+U*34,4,86,68,Chrome);
            for(int K=0;K<6;K++)
            {
                V Bottle=Case+X*(K*15-37);
                Hardware.Tube(Bottle+U*68,Bottle+U*90,5,0x138c72,8);
                Hardware.Tube(Bottle+U*90,Bottle+U*95,4,0xff7d00,8);
            }
        }
    }
}

// Field-level press, operating cameras on tripods or standing on the bench
// side of the dashed lane. Built once as a single shadow-casting mesh.
void Sidelines(Batch& Props)
{
    const double HalfWidth=Yard::Sideline*100.;
    FRandomStream Rand(975);
    auto Staff=[&](V Foot,V LookAt,bool Broadcast,bool Photo)
    {
        const V F=(LookAt-Foot).GetSafeNormal(),R=U^F;
        const uint32 SkinTones[]={0xb97552,0x663e33,0xda9e75,0x925638,0x4c3026};
        const uint32 Skin=SkinTones[Rand.RandRange(0,4)];
        const uint32 Shirt=Broadcast?0x253141:Photo?0x957550:Rand.FRand()<.55?0x2e3945:0xb9c1c4;
        const uint32 Pants=Rand.FRand()<.75?0x202532:0x695d50;
        const double H=Rand.FRandRange(94,102);
        const V Hip=Foot+U*H,Head=Hip+F*7+U*66;
        auto Box=[&](V Loc,double A,double B,double C,uint32 Tint)
        {Props.Block(Loc,R*A,F*B,U*C,Tint);};
        auto Profile=[&](V P,double A,double B,double W,double Z,double W2,double Z2,uint32 Tint)
        {
            auto Edge=[&](int I,double L,double T,double Vt)
            {
                return P+R*(L*FMath::Cos(I*PI/5))+F*(T*FMath::Sin(I*PI/5))+U*Vt;
            };
            for(int I=0;I<10;I++)
                Props.Quad(Edge(I,W,Z,A),Edge(I+1,W,Z,A),Edge(I+1,W2,Z2,B),Edge(I,W2,Z2,B),Tint);
        };
        Profile(Hip,-12,5,18,12,16,13,Pants);
        Profile(Hip,4,44,18,14,23,16,Shirt);
        Profile(Hip,44,54,23,16,11,10,Shirt);
        Profile(Head,-16,-9,8,8,7,7,Skin);
        Profile(Head,-11,2,7,9,10,11,Skin);
        Profile(Head,2,9,10,11,10,11,Ink);
        Profile(Head,9,13,10,11,1,1,Ink);
        Box(Head+U*3+F*13,16,9,1.2,Ink);
        Box(Hip+F*16+U*30,9,1,13,0xd9d6c4);
        Box(Hip+F*16.6+U*34,9,1,3,0x32528b);
        Yard::Arena.add({float(Foot.Y*.01),float(Foot.X*.01)},{.24f,.24f},float(Head.Z*.01+.13));
        const V Lens=Head+F*43+R*6;
        if(Photo || Broadcast)Yard::Arena.add({float(Lens.Y*.01),float(Lens.X*.01)},{.37f,.37f},float(Lens.Z*.01+.2),Broadcast?0.f:float(Lens.Z*.01-.15));
        for(int D:{-1,1})
        {
            V Shoe=Foot+R*D*Rand.FRandRange(12,23)+F*D*10;
            V Knee=(Shoe+Hip)*.5+F*6+R*D*4;
            Props.Tube(Shoe+U*6,Knee,7.5,Pants,7);
            Props.Tube(Knee-U*3,Hip+R*D*9,10,Pants,8);
            Props.Tube(Shoe+U*6-F*5,Shoe+U*5+F*19,6,Ink,8);
            Box(Shoe+U*2+F*7,12,26,3,0x9d9f99);
            V Shoulder=Hip+R*D*20+U*44;
            V Elbow=Shoulder+R*D*6-U*26+F*((Photo||Broadcast)?14:4);
            V Hand=(Photo||Broadcast)?Lens-F*9+R*D*11-U*8:Hip+R*D*17+F*16+U*9;
            Props.Tube(Shoulder,Elbow,7,Shirt,8);
            Props.Tube(Elbow,Hand,5,Skin,8);
            Props.Tube(Hand-U*4,Hand+U*4,5.5,Skin,7);
            Props.Tube(Head+R*8*D,Head+R*13*D,6,Coal,8);
        }
        if(!Photo&&!Broadcast)return;
        Box(Lens-F*13,20,34,21,Ink);
        Props.Tube(Lens,Lens+F*37,9,Photo?0xd8d9d6:Coal,12);
        for(int I:{7,20,34})Props.Tube(Lens+F*I,Lens+F*(I+4),9.4,Ink,12);
        Props.Tube(Lens+F*38,Lens+F*39,7,0x213443);
        if(!Broadcast)return;
        Box(Lens+F*35,28,18,24,Ink);
        Box(Lens+F*45,22,2,17,0x20354b);
        Box(Lens+U*16,16,6,11,Coal);
        Box(Lens+U*22,7,4,2,0xff3b2a);
        V Mount=Lens-U*17;
        Box(Mount,18,19,10,Steel);
        for(int I=0;I<3;I++)
        {
            V End=Foot+F*(50+42*FMath::Cos(I*2*PI/3))+R*42*FMath::Sin(I*2*PI/3);
            Props.Tube(Mount,End,2.8,Ink,6);
            Props.Tube(Mount,(Mount+End)*.5,3.6,Steel,6);
        }
    };
    for(int D:{-1,1})
    {
        for(int S:{-1,1})
        {
            for(int J=0;J<8;J++)
            {
                const double A=S*(385+131*J+Rand.FRandRange(-37,37));
                Staff(Center+X*A+Y*D*(HalfWidth+Rand.FRandRange(425,625)),Center+X*Rand.FRandRange(-800,800),false,false);
            }
            Staff(Center+X*S*2820+Y*D*(HalfWidth+570),Center,true,false);
            Staff(Center+X*S*3960+Y*D*(HalfWidth+454),Center,false,true);
            Staff(Center+X*D*(BackLine+495)+Y*S*1505,Center+X*D*3540,true,false);
            Staff(Center+X*D*(BackLine+406)+Y*S*884,Center+X*D*3680,false,true);
        }
    }
}

// One spectator uses tapered rings with smooth normals. The UV pair supplies
// an individual motion phase and a height weight to the crowd material.
void Fan(Batch& B,V Feet,V R,V O,FRandomStream& Rand,bool Upper,int Block,bool Standing=false)
{
    constexpr uint32 Kits[]={0x212c48,0xb72540,0x30389c,0x172d47,0x37384c,0x4c6474,0x23518c,
        0x952535,0xad4138,0x742436,0xc8cdd7,0xf2ebd6,0xf69c22,0x21404d,0x312d34};
    constexpr uint32 Faces[]={0xc48765,0x794324,0x583121,0xeac4a0,0xb27552,0xab6640};
    const double Gain=Rand.FRandRange(.23,.76)*(Upper?.63:.91);
    const uint32 Dye=Kits[Rand.FRand()<.43f? (Block%2 ? 2 : 7):Rand.RandRange(0,14)];
    const uint32 Skin=Faces[Rand.RandRange(0,5)];
    const double Phase=Rand.FRandRange(.0,1.0), Lean=Rand.FRandRange(-.12,.12);
    const double H=Standing?Rand.FRandRange(131,160):Rand.FRandRange(78,105)+(Rand.FRand()<.20f?28:0);
    const int Count=Upper?5:6;
    auto Ring=[&](V Base,double Height,double Wide,double Thick,uint32 Tint,bool Join,double Weight)
    {
        int First=B.P.Num();
        FColor L=Color(Tint,Gain);
        for(int I=0;I<Count;I++)
        {
            double A=I*2.*PI/Count;
            V Along=R*FMath::Cos(A),Out=O*FMath::Sin(A);
            B.P.Add(Base+Along*Wide+Out*Thick+U*Height);
            B.N.Add((Along+Out+U*.2).GetSafeNormal());
            B.Coords.Add({Phase,Weight}); B.Paint.Add(L);
            if(Join)
            {
                int M=First+I,J=First+(I+1)%Count;
                B.Tri.Append({M-Count,M,J-Count,J-Count,M,J});
            }
        }
    };
    const double Turn=Rand.FRandRange(-.46,.46);
    const V Front=O*FMath::Cos(Turn)+R*FMath::Sin(Turn);
    R=R*FMath::Cos(Turn)-O*FMath::Sin(Turn);
    O=Front;
    const double Build=Rand.FRandRange(.77,1.12);
    const bool Hat=Rand.FRand()<.34f;
    const uint32 Accent=Block%2?0xeaf3ff:0xffbd52;
    const bool Scarf=Rand.FRand()<(Upper?.095f:.19f);
    const bool Upright=Standing || H>115;
    auto Patch=[&](V At,V Right,V Up,uint32 Hue,double Sway)
    {
        int First=B.P.Num();
        B.Panel(At,Right,Up,Hue,{},Gain);
        for(int I=First;I<First+4;I++)B.Coords[I]={Phase,Sway};
    };
    V Head=Feet+U*H+R*H*Lean-O*Rand.FRandRange(1,10);
    V Waist=Feet+U*(Upright?H*.55:36.)+R*H*Lean*.4;
    if(!Upper || Upright)
    {
        for(double D:{-1.,1.})
        {
            V Hip=Waist+R*D*9;
            V Boot=Feet+R*D*12-O*(Upright?2:30);
            Ring(Boot,0,7,12,0x151b24,false,0);
            Ring(Boot,9,6,8,0x354052,true,.04);
            Ring(Boot,37,8,9,0x28354b,true,.09);
            Ring(Hip,0,10,11,0x223047,true,.22);
        }
    }
    else Ring(Feet,0,15,14,0x202835,false,0);
    Ring(Waist,-5,18*Build,13,Dye,Upper && !Upright,.20);
    Ring(Waist,6,17*Build,14,Dye,true,.29);
    Ring(Head,-12,24*Build,15,Dye,true,.72);
    Ring(Head,-5,20*Build,13,Dye,true,.79);
    Ring(Head,0,9,9,Scarf?Accent:Dye,true,.84);
    if(Scarf)
    {
        Patch(Head-O*15-R*9-U*21,R*8,U*33,Accent,.62);
        Patch(Head-O*15.5-R*9-U*29,R*8,U*5,Dye,.62);
    }
    if(!Upper && !Scarf)
    {
        const float Top=Rand.FRand();
        const uint32 Print=Dye==0xf2ebd6 || Dye==0xc8cdd7?Coal:Accent;
        if(Top<.13f)
        {
            // Supporter sash and thin contrasting border.
            Patch(Head-O*16-U*21,R*8-U*5,U*31+R*22,Print,.67);
            Patch(Head-O*16.5-U*21,R*4-U*2,U*31+R*22,Dye,.67);
        }
        else if(Top<.34f)
        {
            Patch(Head-O*16-U*22,R*24,U*5,Print,.65);
            Patch(Head-O*16-U*28,R*24,U*2,Print,.61);
        }
        else if(Top<.47f)
        {
            Patch(Head-O*16-U*23,R*11,U*15,Print,.64);
            Patch(Head-O*16.5-U*23,R*5,U*9,Dye,.64);
        }
    }
    Ring(Head,0,7,8,Skin,false,.84);
    Ring(Head-O*2,7,10,10,Skin,true,.91);
    Ring(Head,16,10,11,Skin,true,1);
    const uint32 Hair=Hat?Dye:Rand.FRand()<.82f?0x211f23:0x876549;
    Ring(Head,16,11,12,Hair,false,1);
    Ring(Head,22,9,9,Hair,true,1);
    Ring(Head,25,.2,.2,Hair,true,1);
    if(Hat)Patch(Head+U*16-O*12,R*19,O*13-U*2,Dye,1.);
    else if(!Upper && Rand.FRand()<.24f)
        Ring(Head+O*9,-4,10,7,Hair,true,.8);
    if(!Upper)
    {
        for(double D:{-1.,1.})Patch(Head-O*12+U*12+R*4*D,R*3,U*1.8,0x31252a,.96);
        Patch(Head-O*12.3+U*6,R*6,U*1.8,0x633431,.94);
    }
    const float Pose=Rand.FRand();
    const int Lead=Rand.FRand()<.5f?-1:1;
    for(int Side:{-1,1})
    {
        const bool Cheer=!Standing && (Pose<.13f || (Side==Lead && Pose<.37f));
        if(Upper && !Cheer)continue;
        V Arm=Head+R*(Side*19*Build);
        double Lift=Cheer?Rand.FRandRange(23,46):Pose<.59?-8:-38;
        V Elbow=Arm+R*Side*(Cheer?11:3)-O*(Cheer?6:11);
        V Hand=Arm+R*Side*(Cheer?Rand.FRandRange(1,16):Pose<.59?-14:-4)-O*(Cheer?10:22);
        Ring(Arm,-11,7,7,Dye,false,.75);
        Ring(Elbow,Cheer?8:-27,6,6,Dye,true,Cheer?1.24:.51);
        Ring(Hand,Lift-4,4,4,Skin,true,Cheer?1.89:.57);
        Ring(Hand,Lift+3,4.6,4.6,Skin,true,Cheer?1.95:.60);
        Ring(Hand,Lift+7,.5,.5,Skin,true,Cheer?2.:.61);
        if(Cheer && Side==Lead && Pose<.065f)
        {
            V Tip=Hand+U*(Lift+16);
            Patch(Tip,R*34,U*19,Accent,2.);
            Patch(Tip-O*.5,R*25,U*6,Dye,2.);
        }
    }

}
// The row coordinate grows out from the field. R points viewer-right as
// seen from midfield, O points toward the outside of the bowl.
struct Sector
{
    V Origin,O,R;
    double Width,Spread;
    V At(double A,double D,double Z) const {return Origin+R*A+O*D+U*Z;}
    double Span(double D) const {return Width+2*D*Spread;}
};
#include "FoundryMarket.inl"
void Seats(const Sector& S,Batch& Fin,Batch& LED,Batch& Lamps,Batch& Market,Batch& Fans,FRandomStream& G,int Side)
{
    const bool Corner=S.Spread>0;
    const bool End=!Corner&&FMath::Abs(S.O.X)>.9;
    const int Bays=Corner?1:End?6:12;
    auto Block=[&](double A,double D,double Z,double L,double W,double H,uint32 C)
    {
        Fin.Block(S.At(A,D,Z),S.R*L,S.O*W,U*H,C);
    };
    auto Trim=[&](double A,double D,double Z,double L,double H,uint32 C,double Intensity=.45)
    {
        Lamps.Panel(S.At(A,D,Z),S.R*L,U*H,C,{},Intensity);
    };
    auto Sign=[&](double A,double D,double Z,double L,double H,int I)
    {
        LED.Panel(S.At(A,D,Z),S.R*L,U*H,White,Strip(I));
    };
    // Impact padding and inset pitchside advertising.
    const double Gap=End?262:0;
    for(int J=0;J<(End?2:1);J++)
    {
        double Len=End?S.Width*.5-Gap:S.Width;
        double A=End?(J?1:-1)*(Gap+Len*.5):0;
        Block(A,0,69,Len+3,34,138,Rubber);
        Block(A,0,143,Len+3,41,14,Steel);
        Trim(A,-21,137,Len,3,Ice,.033);
        int Count=FMath::Max(1,FMath::RoundToInt(Len/793));
        for(int K=0;K<Count;K++)
        {
            double T=A+Len*((K+.5)/Count-.5);
            Block(T,-19,69,Len/Count-2,7,101,Ink);
            Sign(T,-23,68,FMath::Min(477.,Len/Count-26),69,4+((K/2+Side+J)%4));
        }
        for(int K=0;K<=Count;K++)
        {
            V Base=S.At(A+Len*(double(K)/Count-.5),50,135);
            Fin.Tube(Base,Base+U*105,3.5,Steel,6);
        }
        for(int K:{160,202,240})Fin.Tube(S.At(A-Len*.5,50,K),S.At(A+Len*.5,50,K),3.4,Steel,6);
    }
    if(End)
    {
        // Deep access tunnel with returns, light portals and a ribbed ceiling.
        Block(0,430,0,529,923,8,Coal);
        Block(0,887,238,525,24,476,Ink);
        for(int D:{-1,1})Block(D*271,432,211,22,902,430,Coal);
        Block(0,417,432,553,880,36,Steel);
        for(int I=0;I<7;I++)
        {
            for(int D:{-1,1})
            {
                Block(252*D,128*I,205,23,32,410,Ink);
                Trim(244*D,128*I-17,213,7,379,Amber,.69);
            }
            Block(0,128*I,401,520,32,32,Ink);
            Trim(0,128*I-18,396,491,8,Ice);
        }
        Block(0,0,481,557,73,86,Ink);
        Sign(0,-38,480,408,69,2);
    }
    const bool Terrace=!Corner && !End;
    if(Terrace)MarketDeck(S,Fin,Lamps,Market,Fans,Side);
    for(int J=0;J<(Terrace?16:24);J++)
    {
        bool High=J>=13;
        double D=132+J*79+(High?178:0), Z=166+J*43+(High?318+(J-13)*6:0);
        double Len=S.Span(D);
        double Hole=End&&J<8?281:0;
        for(int H=0;H<(Hole?2:1);H++)
        {
            double L=Hole?Len*.5-Hole:Len;
            Block(Hole?(H?1:-1)*(Hole+L*.5):0,D,Z-50,L+6,83,100,High?Ink:Coal);
        }
        // Aisles continue through each tier. Two treads per seating row.
        for(int B=0;B<Bays;B++)
        {
            double W=Len/Bays;
            double Mid=(B+.5)*W-Len*.5;
            double Aisle=Mid-W*.5;
            if(!Corner && FMath::Abs(Aisle)>Hole+12)
            {
                for(int K=0;K<2;K++)Block(Aisle+44,D+K*40-20,Z+K*20-6,88,40,13,Steel);
                if(J%2==0)Trim(Aisle+44,D-42,Z-7,51,4,0xffdf9b,.33);
                if(J%3==0)
                {
                    Fin.Tube(S.At(Aisle+46,D,Z),S.At(Aisle+46,D,Z+88),3,Chrome,6);
                    if(J<(Terrace?15:21)&&J!=12)Fin.Tube(S.At(Aisle+46,D,Z+88),S.At(Aisle+46,D+237,Z+217),3,Chrome,6);
                }
            }
            int Count=FMath::Max(1,int((W-(Corner?0:94))/60));
            double Start=Mid-W*.5+(Corner?0:94);
            for(int K=0;K<Count;K++)
            {
                double A=Start+(K+.5)*(Mid+W*.5-Start)/Count;
                if((Hole&&FMath::Abs(A)<Hole+18)||G.FRand()<.045f)continue;
                Fan(Fans,S.At(A+G.FRandRange(-4,4),D+G.FRandRange(-8,8),Z),S.R,S.O,G,High,Side*5+B);
                if(G.FRand()<.009f)Trim(A,D-27,Z+84,5,6,Ice);
            }
        }
    }
    // Press boxes, continuous illuminated suite rail and second-tier ribbon.
    double Len=S.Span(1130);
    Block(0,1175,852,Len+4,174,315,Ink);
    int Glass=FMath::Max(3,int(Len/131));
    for(int J=0;J<Glass;J++)
    {
        double A=((J+.5)/Glass-.5)*Len;
        Block(A,1087,822,Len/Glass-7,10,147,G.FRand()<.4f?0x264967:0x11283a);
        if(G.FRand()<.35f)Trim(A,1080,869,Len/Glass-19,7,0xffd898,.3);
        Block(A,1079,816,Len/Glass-8,3,6,Coal);
    }
    Block(0,1090,959,Len+6,60,116,Coal);
    int Panels=FMath::Max(1,FMath::RoundToInt(Len/870));
    for(int J=0;J<Panels;J++)
    {
        double A=Len*((J+.5)/Panels-.5);
        if((J+Side)%2)Sign(A,1058,960,FMath::Min(490.,Len/Panels-7),77,((J+Side)%4==1)?1:9);
        else for(int K:{-1,1})Trim(A,1058,960+K*9,Len/Panels-16,4,0x7497b6,.055);
    }
    Trim(0,1058,1016,Len,5,0xffbb72,.145);
    Trim(0,1058,905,Len,4,Ice,.075);
    // Deep club concourse behind the press row. Glass is split into panes,
    // with a stepped soffit, interior light and recesses for suite entrances.
    const double Club=S.Span(2190);
    Block(0,2220,1840,Club+28,110,530,Ink);
    const int Suites=FMath::Max(2,FMath::RoundToInt(Club/455));
    for(int J=0;J<Suites;J++)
    {
        const double W=Club/Suites,A=W*(J+.5)-Club*.5;
        bool Open=(J+Side)%4==0;
        Block(A,2100,1805,W-14,18,195,Open?0x0d131a:0x283543);
        for(int I=-2;I<=2;I++)
        {
            double L=A+I*W*.19;
            if(!Open)
            {
                Block(L,2087,1802,W*.19-6,9,162,G.FRand()<.42?0x5e5549:0x2f3c48);
                Trim(L,2081,1867,W*.19-14,6,0xffdcb6,.085);
                Block(L,2078,1781,W*.19,4,6,Ink);
                if(G.FRand()<.44)Block(L,2065,1750,31,12,77,Coal);
            }
        }
        Block(A-W*.5,2077,1818,20,111,230,0x26313c);
        Block(A,2009,1705,W+1,48,45,Ink);
        Block(A,1998,1899,W+1,48,26,Coal);
        Trim(A,1973,1896,W*.86,6,0xffdea2,.175);
        Trim(A,2040,1901,W*.8,9,0xffdeac,.21);
        if(Open)LED.Panel(S.At(A,2086,1825),S.R*101,U*46,White,Stamp(((J+Side)%16)*256,1920,256,128));
        Block(A,2032,1740,W,17,70,Coal);
        Fin.Beam(S.At(A-W*.5,2018,1780),S.At(A+W*.5,2018,1780),6,Chrome);
    }
    // Overhanging upper deck. Keep its leading edge parallel to the ribbon.
    const double Front=S.Span(1760);
    Block(0,2010,1940,S.Span(2010),528,57,0x242931);
    Block(0,2050,1672,S.Span(2050),251,38,0x18202b);
    Trim(0,1922,1674,S.Span(1922),8,0xffb358,.105);
    Block(0,1770,2024,Front+25,65,160,Ink);
    // Recessed warm strip beneath the concrete overhang.
    for(int J=0;J<Suites;J++)
        Lamps.Panel(S.At(((J+.5)/Suites-.5)*Front,1860,1909),S.R*(Front/Suites*.68),S.O*9,0xffdca5,{},.13);
    Trim(0,1736,2098,Front,5,0xffddac,.20);
    Trim(0,1736,1947,Front,4,Ice,.12);
    int Sections=FMath::Max(1,FMath::RoundToInt(Front/965));
    for(int J=0;J<Sections;J++)
    {
        const double W=Front/Sections,A=W*(J+.5)-Front*.5;
        if((Side+J)%3==0)Sign(A,1735,2021,W*.78,112,0);
        else
        {
            for(int K=-1;K<=1;K++)
                Lamps.Panel(S.At(A,1735,2020+K*21),S.R*(W-9),U*(K?4:11),K?0x527898:0xf3ae4a,{},.043);
        }
    }
    for(int J=0;J<15;J++)
    {
        const double D=1870+J*79,Z=2115+J*51,L=S.Span(D);
        Block(0,D,Z-51,L+8,86,102,0x263139);
        const int Divisions=Corner?2:Bays;
        for(int B=0;B<Divisions;B++)
        {
            const double W=L/Divisions,A=W*B-L*.5;
            const bool Gate=J<4&&B%2==0;
            double Space=Gate?157:80;
            int Num=int((W-Space)/62);
            if(End&&FMath::Abs(A+W*.5)<1560)continue; // videowall service bay
            if(Gate)
            {
                Block(A+79,D,Z+47,151,82,103,Ink);
                if(J==0)Trim(A+79,D-43,Z+92,125,7,0xffc790,.10);
            }
            else
            {
                Block(A+40,D,Z+4,75,80,9,0x74818b);
                if(J%2==0)Trim(A+40,D-41,Z,38,4,0xffd9aa,.09);
                if(J<14)Fin.Beam(S.At(A+40,D,Z+65),S.At(A+40,D+79,Z+116),5,Chrome);
            }
            for(int I=0;I<Num;I++)
            {
                if(G.FRand()<.069f)continue;
                V Feet=S.At(A+Space+(I+.5)*(W-Space)/Num,D,Z);
                Fan(Fans,Feet,S.R,S.O,G,true,Side+B);
            }
        }
    }
    double Back=S.Span(3145);
    Block(0,3170,1710,Back+51,104,3480,0x19232c);
    Block(0,3114,3035,Back,16,48,Steel);
    Trim(0,3104,3070,Back,10,0xffce93,.17);
    const int Piers=FMath::Max(2,FMath::RoundToInt(Back/440));
    for(int J=0;J<Piers;J++)
    {
        const double W=Back/Piers,A=W*(J+.5)-Back*.5;
        Block(A,3098,3244,W-17,18,300,J%4?0x425061:0x16222e);
        for(int I=0;I<4;I++)Block(A,3085,3121+73*I,W,11,9,Ink);
        Block(A-W*.5,3084,3270,27,82,470,Steel);
    }
}

// A continuous cantilever roof. The rim is a rounded rectangle with the
// sidelines bowed outward and a saddle profile over the end stands. Compute
// the height from world position so adjacent sectors share the same seam.
void Canopy(const Sector& S,Batch& Iron,Batch& Glow)
{
    const int Bays=FMath::Max(1,FMath::RoundToInt(S.Width/680));
    auto Point=[&](double T,double Q)
    {
        const double D=FMath::Lerp(3250.,680.,Q);
        V P=S.At((T-.5)*S.Span(D),D,0);
        const double Side=FMath::Clamp(FMath::Abs(P.Y)/(BowlY+D),0.,1.);
        const double Along=FMath::Clamp(FMath::Abs(P.X-Center.X)/(BowlX+D),0.,1.);
        P.X-=Q*Q*260*Side*Side*(P.X-Center.X)/BowlX;
        P.Y-=Q*Q*395*Along*Along*P.Y/BowlY;
        return P+U*(3430+Q*(261+477*(1-Along*Along))+296*FMath::Sin(PI*Q));
    };
    auto Keel=[&](double T,double Q){return Point(T,Q)-U*(365-246*Q);};
    const uint32 Truss=0x81919c,Seam=0x414e5a;
    for(int I=0;I<Bays;I++)
    {
        double A=double(I)/Bays,B=double(I+1)/Bays;
        Iron.Beam(Point(A,0)-U*1190,Point(A,0),58,Seam);
        Iron.Beam(Point(A,0)-U*470,Keel(A,.28),34,Truss);
        for(int J=0;J<8;J++)
        {
            const double Q=J/8.,E=(J+1)/8.;
            const V L=Point(A,Q),R=Point(B,Q),N=Point(A,E),M=Point(B,E);
            Iron.Quad(L,R,M,N,J>5?0x8c989f:(J%2?0x43515c:0x4b5864));
            Iron.Beam(L,R,13,Seam);
            Iron.Beam(L,N,24,Truss);
            Iron.Beam(Keel(A,Q),Keel(A,E),22,Truss);
            Iron.Beam(J%2?L:N,Keel(A,J%2?E:Q),13,Truss);
            if(J==1||J==5)
            {
                Iron.Beam(Keel(A,Q),Keel(B,Q),14,Steel);
                Iron.Beam(L,Keel(B,Q),8,Steel);
                Iron.Beam(R,Keel(A,Q),8,Steel);
            }
            for(double F:{.25,.5,.75})Iron.Beam(FMath::Lerp(L,R,F),FMath::Lerp(N,M,F),6,Seam);
        }
        // Inner maintenance walk, guard rail and segmented task lights.
        const V WalkL=Keel(A,.76),WalkR=Keel(B,.76);
        Iron.Block((WalkL+WalkR)*.5,WalkR-WalkL,S.O*93,U*10,Coal);
        for(int H:{42,86})
            Iron.Beam(WalkL+U*H-S.O*40,WalkR+U*H-S.O*40,4,Truss);
        for(double M:{0.,.25,.5,.75})
        {
            const V Post=FMath::Lerp(WalkL,WalkR,M)-S.O*40;
            Iron.Beam(Post,Post+U*86,5,Truss);
        }
        Glow.Panel((WalkL+WalkR)*.5-U*7,(WalkR-WalkL)*.70,S.O*11,0xffdea8,{},.13);
        V L=Point(A,1),R=Point(B,1);
        Iron.Quad(L,R,R-U*146,L-U*146,Coal);
        Iron.Beam(L-U*133,R-U*133,19,Chrome);
        Iron.Beam(L,R,17,Steel);
        Glow.Quad(L-S.O*8-U*25,R-S.O*8-U*25,R-S.O*8-U*33,L-S.O*8-U*33,0xffd39c,{},.26);
        // Luminaire trays tilt down toward midfield. Leave service breaks
        // between banks for access, cable drops and PA line arrays.
        V Dir=(R-L).GetSafeNormal(),In=U^Dir;
        const double W=(R-L).Size();
        const V Down=In*.60-U*.80;
        V Mid=(L+R)*.5-U*155;
        if(I%3!=1 && W>225)
        {
            Iron.Block(Mid+Down*48,Dir*W*.86,Down*102,(In*.8+U*.6)*27,Ink);
            for(int J=0;J<3;J++)
                for(int K=0;K<11;K++)
                {
                    V Bulb=Mid+Down*(16+J*31)+Dir*(W*(K-5)*.076)+In*18+U*8;
                    Glow.Panel(Bulb,Dir*(W*.064),-Down*25,0xe1f4ff,{},1.0);
                }
            for(int K:{-1,1})Iron.Beam(Mid+Dir*K*W*.32,Mid+Dir*K*W*.32+Down*94,9,Steel);
        }
        else if(W>310)
        {
            Iron.Beam(Mid,Mid-U*62,10,Steel);
            for(int K=0;K<6;K++)
                Iron.Block(Mid-U*(72+K*27)+In*(K*K*.64),Dir*78,In*54,U*25,0x0a1016);
        }
    }
}

// Both scoreboards use one transform for the housing and live score graphics.
V Wall(double D) {return Center+X*D*(BowlX+1560)+U*2370;}
void Videowall(double D,Batch& Frame,Batch& Signs,Batch& Glow)
{
    const V O=X*D,R=Y*D,C=Wall(D);
    Frame.Block(C+O*122,R*3660,O*230,U*1190,Ink);
    Frame.Block(C+O*262,R*3610,O*381,U*1120,Coal);
    for(int I:{-1,1})
    {
        Frame.Block(C+R*I*1842+O*105,R*57,O*259,U*1236,Steel);
        Frame.Block(C+R*I*1785,R*57,O*14,U*1190,Coal);
        Frame.Block(C+U*I*604,R*3735,O*158,U*40,Steel);
        Glow.Panel(C+U*I*559,R*3502,U*9,Ice,{},.16);
        Glow.Panel(C+R*I*1788-O*9,R*8,U*1130,Amber,{},.40);
        Glow.Panel(C+R*I*40+U*95,R*12,U*530,Ice,{},.19);
        Frame.Beam(C+O*160+R*I*1400,C+O*160+R*I*1400+U*1260,47,Steel);
        for(int J=0;J<3;J++)
        {
            V Base=C+R*I*(1955+J*156)+O*115;
            Frame.Block(Base,R*140,O*115,U*1110,0x374550);
            for(int K=-10;K<=10;K++)Frame.Block(Base+U*K*50-O*70,R*140,O*41,U*17,Coal);
        }
    }
    Frame.Block(C+U*731+O*69,R*2290,O*130,U*218,Ink);
    Signs.Panel(C+U*731,R*2020,U*172,White,Strip(0));
    Signs.Panel(C-U*406-R*1111,R*779,U*158,White,Strip(2));
    Signs.Panel(C-U*406+R*1111,R*827,U*162,White,Strip(8));
}

void SkyDome(Batch& Sky)
{
    // Map azimuth and elevation independently. The roof hides the actual
    // horizon, so frame the sun in the opening over the west end seats.
    constexpr int Segments=128, Rows=40;
    auto Point=[](double S,double T)
    {
        const double A=(S-.602)*2*PI-.145;
        const double E=PI*.5-T*(PI*.5-.273);
        return Center+V(FMath::Cos(A)*FMath::Cos(E),FMath::Sin(A)*FMath::Cos(E),FMath::Sin(E))*72000.;
    };
    for(int I=0;I<Segments;I++)
    {
        double A=double(I)/Segments,B=double(I+1)/Segments;
        for(int J=0;J<Rows;J++)
        {
            const double Top=double(J)/Rows,Bottom=double(J+1)/Rows;
            // Hold highlight detail through the film curve. Cool the upper sky
            // and warm the scattered light near the sun, with a continuous seam.
            auto Tint=[](double S,double T)
            {
                const double Beam=FMath::Exp(-FMath::Square((S-.602)*10.));
                const double Sunset=Beam*FMath::SmoothStep(.78,.98,T);
                return FLinearColor(.22+.39*Sunset,.27-.025*Sunset,.42-.30*Sunset).ToFColor(false);
            };
            Sky.Quad(Point(A,Top),Point(B,Top),Point(B,Bottom),Point(A,Bottom),White,
                     {A,.002+.994*Top,B-A,.994/Rows});
            Sky.Paint.Last(3)=Tint(A,Top); Sky.Paint.Last(2)=Tint(B,Top);
            Sky.Paint.Last(1)=Tint(B,Bottom); Sky.Paint.Last()=Tint(A,Bottom);
        }
        // Fade to a cool horizon below the cloud bank at upper-deck camera heights.
        const FColor East=Sky.Paint.Last(),West=Sky.Paint.Last(1);
        Sky.Quad(Point(A,1),Point(B,1),Point(B,1)-U*30500,Point(A,1)-U*30500,White,{A,.996,B-A,0});
        Sky.Paint.Last(3)=East; Sky.Paint.Last(2)=West;
        Sky.Paint.Last(1)=Sky.Paint.Last()=Color(0x957a84,.63);
    }
}
} // namespace Foundry

void AYardHUD::BuildStadium(AActor* Rig,USceneComponent* Base)
{
    using namespace Foundry;
    Batch Turf,Floor,SidelineGear,LED,Glow,Iron,Stone,Sky,Market;
    Batch Posts[2];
    Batch WhitePaint;
    Yard::Arena.reset();
    Ground(Turf,Floor,WhitePaint,SidelineGear,Posts);
    Sidelines(SidelineGear);
    SkyDome(Sky);
    FRandomStream Random(7819);
    // Keep seat spacing and spectator height independent of playing area.
    // Each corner segment fans out with distance to maintain a closed bowl.
    const double Half=PI/16;
    int ID=0;
    for(double D:{-1.,1.})
    {
        for(int B=0;B<6;B++)
        {
            V Out=D*(B==0?X:Y);
            V Origin=Center+Out*(B==0?BowlX:BowlY);
            double Width=2*((B==0?BowlY:BowlX)-Radius),Spread=0;
            if(B>1)
            {
                double Angle=(B-1.5)*PI/8;
                Out=D*V(FMath::Cos(Angle),FMath::Sin(Angle),0);
                Origin=Center+D*V(BowlX-Radius,BowlY-Radius,0)+Out*Radius;
                Spread=FMath::Tan(Half);Width=2*Radius*Spread;
            }
            const Sector S{Origin,Out,U^Out,Width,Spread};
            Batch Supporters;
            if(B==0)
            {
                // Separate end seating so a camera behind the goal only
                // removes its near obstruction. The far end stays populated.
                Batch Concrete,Board,Lamps;
                Seats(S,Concrete,Board,Lamps,Market,Supporters,Random,ID++);
                auto* Stand=Part(Rig,Base);
                EndStands[D>0]=Stand;
                Concrete.Submit(Stand,0,TEXT("Structure"));
                Board.Submit(Stand,1,TEXT("Board"));
                Lamps.Submit(Stand,2,TEXT("Light"));
                Supporters.Submit(Stand,3,TEXT("Fans"));
                auto* Frame=Part(Rig,Base,true);
                GoalFrames[D>0]=Frame;
                Posts[D>0].Submit(Frame,0,TEXT("Structure"));
                Canopy(S,Iron,Glow);
                continue;
            }
            Seats(S,Stone,LED,Glow,Market,Supporters,Random,ID++);
            Canopy(S,Iron,Glow);
            Supporters.Submit(Part(Rig,Base),0,TEXT("Fans"));
            if(B>=2)
            {
                Out.X*=-1;
                Origin=Center+D*V(Radius-BowlX,BowlY-Radius,0)+Out*Radius;
                Batch Others;
                Canopy({Origin,Out,U^Out,Width,Spread},Iron,Glow);
                Seats({Origin,Out,U^Out,Width,Spread},Stone,LED,Glow,Market,Others,Random,ID++);
                Others.Submit(Part(Rig,Base),0,TEXT("Fans"));
            }
        }
        Videowall(D,Iron,LED,Glow);
    }
    auto* Pitch=Part(Rig,Base);
    Turf.Submit(Pitch,0,TEXT("Pitch"));
    BindTracks(Pitch);
    Floor.Submit(Pitch,1,TEXT("Apron"));
    auto* PermanentLines=Part(Rig,Base);
    WhitePaint.Submit(PermanentLines,0,TEXT("FieldPaint"));
    BindTracks(PermanentLines);
    SidelineGear.Submit(Part(Rig,Base,true),0,TEXT("Structure"));
    auto* Facade=Part(Rig,Base);
    Stone.Submit(Facade,0,TEXT("Structure"));
    Iron.Submit(Part(Rig,Base),0,TEXT("Structure"));
    LED.Submit(Facade,1,TEXT("Board"));
    Glow.Submit(Facade,2,TEXT("Light"));
    Market.Submit(Facade,3,TEXT("Market"));
    StadiumSky=Part(Rig,Base);
    Sky.Submit(StadiumSky,0,TEXT("Dusk"));
    StadiumSigns=Part(Rig,Base);
    RefreshStadium();
}
void AYardHUD::RefreshStadium()
{
    using namespace Foundry;
    if(!StadiumSigns)return;
    const double HalfWidth=Yard::Sideline*100.;
    const int Key=((((Squads.brand(Choice[0])*Yard::MatchSlots+Squads.brand(Choice[1]))*10+Game.score[0])*10+Game.score[1])*6+Game.down);
    const bool Scored=Game.call==Yard::Touchdown&&(Game.phase==Yard::Dead||Game.phase==Yard::Final);
    const int State=HashCombineFast(uint32(Key*2+int(Scored)),
        uint32(FMath::RoundToInt(Game.spot*100))*10000u+uint32(FMath::RoundToInt(Game.goal*100)));
    if(State==StadiumKey)return;
    StadiumKey=State;
    Batch Zones,Signs,Markers,Ribbons;
    auto RGB=[](const char* Hex){return uint32(FCString::Strtoi(UTF8_TO_TCHAR(Hex),nullptr,16));};
    Zones.bGround=true;
    for(double D:{-1.,1.})
    {
        const V O=X*D,R=Y*D;
        const int Team=Squads.brand(Choice[D<0?0:1]);
        V End=Center+O*((Length+Zone)*.5);
        const auto& Uniform=South::Colors[Team];
        const uint32 ColorCode=RGB(Uniform.Jersey);
        Zones.Panel(End,R*(2*HalfWidth),O*Zone,White,{0,(Team+.006)/Yard::ClubCount,1,.988/Yard::ClubCount});
        // A pair of home/away ribbons marks the team sides of the park.
        for(double Edge:{-1.,1.})
        {
            const double W=BowlX-Radius;
            const V Rail=Center+Y*Edge*(BowlY+1054)+O*(W*.5);
            Ribbons.Panel(Rail+U*1012,X*(W-1),U*12,ColorCode,{},.055);
            Ribbons.Panel(Rail+U*910,X*(W-1),U*8,ColorCode,{},.055);
        }
        V Screen=Wall(D);
        for(int J=0;J<2;J++)
        {
            int T=Squads.brand(Choice[J]),Points=FMath::Clamp(Game.score[J],0,9);
            double Side=J?1:-1;
            if(T>=4)
            {
                const V Tile=Screen+R*Side*1075+U*101;
                Markers.Panel(Tile,R*1235,U*725,RGB(South::Colors[T].Jersey));
                Wordmark(Markers,T,Tile-O*2,R*875,U*403);
            }
            else Signs.Panel(Screen+R*Side*1075+U*101,R*1235,U*725,White,Stamp(T*1024,0,1024,512));
            Signs.Panel(Screen+R*Side*234+U*101,R*328,U*516,White,Stamp(Points*256,768,256,366));

        }
        const int Down=FMath::Clamp(Game.down,1,4);
        if(Scored)Signs.Panel(Screen-U*406,R*992,U*215,White,Strip(11));
        else Signs.Panel(Screen-U*406,R*400,U*191,White,Stamp(2560+(Down-1)*384,768,384,384));

        V Flag(Game.spot*100,D*(HalfWidth+216),0),Line(Game.goal*100,D*(HalfWidth+267),0);
        for(V Pole:{Flag,Line})
        {
            Markers.Tube(Pole,Pole+U*12,21,Ink);
            Markers.Tube(Pole+U*12,Pole+U*170,4,0xff6211);
            for(int H=30;H<160;H+=40)
                Markers.Tube(Pole+U*H,Pole+U*(H+13),4.5,Ink);
        }
        Markers.Box(Flag+U*169,59,13,71,0xff5a04);
        Markers.Box(Flag+U*169,50,16,62,Ink);
        Signs.Panel(Flag+U*169-Y*D*8.5,-X*D*33,U*47,White,Stamp(Down*256,768,256,366));
        Markers.Tube(Line+U*166-Y*8,Line+U*166+Y*8,31,0xff5208,24);
        Markers.Tube(Line+U*166-Y*9,Line+U*166+Y*9,21,Ink,24);
        Markers.Tube(Line+U*166-Y*10,Line+U*166+Y*10,13,0xff5208,24);
    }
    StadiumSigns->ClearMeshSection(0);
    StadiumSigns->ClearMeshSection(4);
    Zones.Submit(StadiumSigns,0,TEXT("Endzones"));
    if(Zones.P.Num())BindTracks(StadiumSigns);
    Signs.Submit(StadiumSigns,1,TEXT("Board"));
    Markers.Submit(StadiumSigns,2,TEXT("Structure"));
    Ribbons.Submit(StadiumSigns,3,TEXT("Light"));
}

#include "GearCheck.inl"
// Deterministic environment review using the same world and materials as kickoff.
void AYardHUD::ArenaCamera()
{
    using namespace Foundry;
    ++TestFrame;
    if(FieldGuide)FieldGuide->SetVisibility(false);
#if !UE_BUILD_SHIPPING
    if(KitCheck && FParse::Param(FCommandLine::Get(),TEXT("GearCheck"))){EquipmentReview();return;}
#endif
    if(KitCheck)
    {
        // The same live wardrobe, numbering and skinning as gameplay. Four
        // matchup views followed by front/back rows of five for every club.
        const int Age=TestFrame-66, Shot=FMath::Max(0,Age/17);
        if(Shot>=20){if(Age>=343)FPlatformMisc::RequestExit(false);return;}
        const bool Pair=Shot<4, Rear=!Pair && ((Shot-4)%4>=2);
        const int Club=Pair?Shot:(Shot-4)/4;
        Choice[0]=Club;
        Downs.home=Club;
        Choice[1]=(Club+1)%4;
        Game.side=0;
        Game.phase=Yard::Live;
        Backfield.spread=Backfield.hasBack=true;
        for(int J=1;J<=5;++J)
        {
            Game.m[J].id=(Shot%2 && !Pair?5:0)+J-1;
            Game.m[J].v={};
            if(Age==0 || (Age>0 && Age%17==0))KitIDs[J]=-1;
        }
        if(Age==0 || (Age>0 && Age%17==0))KitIDs[7]=-1;
        Pose();
        for(int J=0;J<Yard::lineupSize();J++)
        {
            const bool Show=Pair?(J==1 || J==7):(J>=1 && J<=5);
            Bodies[J]->SetVisibility(Show,true);
            if(!Show)continue;
            const double Offset=Pair?(J==1?77.:-77.):(3-J)*123.;
            const double Yaw=Pair?(J==1?-28.:28.):Rear?180.:0.;
            Bodies[J]->SetWorldLocationAndRotation(Center+Y*Offset,FRotator(0,Yaw,0));
        }
        BallMesh->SetVisibility(false);
        Follow->SetActorLocationAndRotation(Center+X*(Pair?370:766)+U*(Pair?121:102),FRotator(0,180,0));
        Follow->GetCameraComponent()->SetFieldOfView(Pair?45.f:44.f);
        if(Age>=0 && Age%17==16)
            FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("South%02d.png"),Shot),false,false);
        return;
    }
    Pose();
    struct View { V From,To,Look; float Lens; };
    if(FParse::Param(FCommandLine::Get(),TEXT("FieldReview")))
    {
        // Fixed lighting and registration for close inspection. Only this
        // development camera calls the isolated, repeatable wear exercise.
        const V QB=Bodies[0]->GetComponentLocation()*V(1,1,0);
        const V Away=Bodies[7]->GetComponentLocation()*V(1,1,0);
        const V Test=Center+X*457.2+Y*906;
        const View Detail[]={
            {{3140,1030,370},{},{5010,4970,1350},74},
            {{4390,3860,1440},{},{4820,5204,1440},78},
            {{4860,2590,345},{},{4750,3800,427},54},
            {QB+V(201,-247,133),{},QB+U*128,45},
            {Away+V(-203,221,135),{},Away+U*124,47},
            {Test+V(-129,-152,110),{},Test,65},
            {Test+V(-129,-152,110),{},Test,65},
            {Test+V(-129,-152,110),{},Test,65},
            {Test+V(-104,-63,26),{},Test,61}};
        const int Age=TestFrame-90, Step=Age/18, Last=UE_ARRAY_COUNT(Detail);
        if(Step>=Last){if(Step>Last || Age%18>=3)FPlatformMisc::RequestExit(false);return;}
        const auto& Shot=Detail[FMath::Max(0,Step)];
        if(FieldGuide && Step>=5 && Step<=7)
        {
            if(Age==5*18)
            {
                Game.goal=(Test.X+62.)*.01;
                RoutePaint();
                FieldGuide->SetMeshSectionVisible(0,false);
                FieldGuide->SetMeshSectionVisible(1,false);
                FieldGuide->SetMeshSectionVisible(2,true);
            }
            FieldGuide->SetVisibility(true);
        }
        if(Tracks && Age>=0 && Age%18==0 && (Step==6 || Step==7))
        {
            // A pair of knee paths, sliding forearm and a cleat pivot. Add
            // displaced repeat passes at the same spot for the third view.
            const int Passes=Step==6?1:7;
            FRandomStream Rand(801+Step);
            for(int K=0;K<Passes;K++)
            {
                V Offset=Step==6?V::ZeroVector:V(Rand.FRandRange(-19,17),Rand.FRandRange(-10,12),0);
                for(int J=-1;J<=1;J++)
                {
                    V A=Test+Offset+V(-104+22*J,34*J-22,0);
                    for(int L=1;L<=22;L++)
                    {
                        V B=Test+Offset+V(-104+22*J+9*L,34*J-22+1.8*L+9*sin(L*.13),0);
                        TurfWear.Trace(A,B,X,10,8+J,.12f,L==1?.47f:.119f,false);
                        A=B;
                    }
                }
                TurfWear.Trace(Test+Offset+V(-53,-75,0),Test+Offset+V(-27,-57,0),X,8,6,.9f,.44f,true);
            }
        }
        Follow->SetActorLocationAndRotation(Shot.From,(Shot.Look-Shot.From).Rotation());
        Follow->GetCameraComponent()->SetFieldOfView(Shot.Lens);
        if(Age>=0 && Age%18==17)
            FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("FieldReview%02d.png"),Step),false,false);
        return;
    }
    const View Views[]={
        {{-1960,-3210,2810},{-1470,-2520,2620},{4040,150,905},98},
        {{1150,-2360,156},{2890,-2375,188},{8600,240,685},76},
        {{4530,2950,2120},{5820,2750,2100},{4530,0,120},84},
        {{8380,2010,158},{8850,1450,154},{12310,0,1660},72},
        {{186,-228,159},{316,188,166},{1490,0,155},73},
        {{-1380,460,2120},{-1050,0,1660},{3240,0,90},84}};
    constexpr int Count=UE_ARRAY_COUNT(Views);
    const int Frame=TestFrame-128,ShotFrames=ArenaReel?66:9;
    if(Frame>=Count*ShotFrames+3){FPlatformMisc::RequestExit(false);return;}
    const View& Shot=Views[FMath::Clamp(Frame/ShotFrames,0,Count-1)];
    double T=ArenaReel?FMath::Clamp(double(Frame%ShotFrames)/ShotFrames,0.,1.):.5;
    V Eye=FMath::Lerp(Shot.From,Shot.To,T);
    Follow->SetActorLocationAndRotation(Eye,(Shot.Look-Eye).Rotation());
    Follow->GetCameraComponent()->SetFieldOfView(Shot.Lens);
    if(Frame>=0&&Frame<Count*ShotFrames&&(ArenaReel||Frame%ShotFrames==ShotFrames-1))
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Foundry%04d.png"),ArenaReel?Frame:Frame/ShotFrames),false,false);
}
