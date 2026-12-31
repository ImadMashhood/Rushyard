#pragma once

// Pure policy functions shared by the game and the portable regression tests.
namespace RushCpu
{
    inline bool Approaches(float X,float Y,float VX,float VY,float Radius)
    {
        const float VV=VX*VX+VY*VY;
        const float Raw=VV>.001f ? -(X*VX+Y*VY)/VV : 0.f;
        const float T=Raw<0 ? 0.f : Raw>.4f ? .4f : Raw;
        X+=VX*T; Y+=VY*T;
        return X*X+Y*Y <= Radius*Radius;
    }

    inline bool Permit(bool Clear,bool Assisted,int& Frames,int Required)
    {
        if(!Clear) Frames=Assisted ? -1 : 0;
        else if(Frames>=0 && Frames<Required) ++Frames;
        return Frames>=Required;
    }

    // The soft cap only replaces safe, established get-ups. Live impacts
    // and nearby threats can exceed it. Keep admitted animations stable as
    // other players finish or a new tackler becomes the primary defender.
    inline unsigned AnimateMask(unsigned Eligible,unsigned Continuing,
                                const float* Distance,int Active,int Budget)
    {
        unsigned Mask=Eligible & Continuing;
        for(unsigned Bits=Mask;Bits;Bits&=Bits-1)--Active;
        while(Active>Budget)
        {
            int Best=-1;
            for(int I=0;I<16;++I)
                if((Eligible & ~Mask & (1u<<I)) && (Best<0 || Distance[I]>Distance[Best]))Best=I;
            if(Best<0)break;
            Mask|=1u<<Best;
            --Active;
        }
        return Mask;
    }

    // Called after subtracting the current fixed tick. A queued contact
    // ends this render's simulation loop, so only the last tick may defer.
    inline bool CanDefer(bool Requested,bool Sync,float Remaining,float Step)
    {
        return Requested && !Sync && Remaining<Step;
    }

    struct FrameKey
    {
        int Play=-1,Carrier=-1,Runner=-1,Stopper=-1,Help=-1,Step=-1;
        bool Follows(const FrameKey& Last) const
        {
            return Step>0 && Last.Step==Step-1 && Play==Last.Play && Carrier==Last.Carrier &&
                   Runner==Last.Runner && Stopper==Last.Stopper && Help==Last.Help;
        }
    };
    inline float Fraction(double Elapsed)
    {
        return Elapsed<=0 ? 0.f : Elapsed>=1./60 ? 1.f : float(Elapsed*60.);
    }
}
