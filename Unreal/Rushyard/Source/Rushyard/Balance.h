#pragma once
#include "BalanceWeights.h"

// Identical dense layers to Balance.onnx. This is deliberately independent of
// Unreal, shader support, dynamic libraries, drivers and tensor allocators.
namespace RushBalance
{
template<int In, int Out>
inline void dense(const float (&x)[In],const float (&w)[Out][In+1],float (&y)[Out],bool rectify)
{
    for(int i=0;i<Out;++i)
    {
        float sum=w[i][In];
        for(int j=0;j<In;++j) sum+=x[j]*w[i][j];
        y[i]=rectify && sum<0 ? 0.f : sum;
    }
}
inline void infer(const float (&input)[8],float (&output)[11])
{
    float a[48],b[32];
    dense(input,W0,a,true);
    dense(a,W1,b,true);
    dense(b,W2,output,false);
}
}

#include "ImpactWeights.h"
namespace RushImpact
{
inline void infer(const float (&input)[6],float (&cm)[8])
{
    float a[48],b[32];
    RushBalance::dense(input,W0,a,true);
    RushBalance::dense(a,W1,b,true);
    RushBalance::dense(b,W2,cm,false);
    for(int k=0;k<8;++k)
        cm[k]=Scale[k]*(cm[k]<-1.5f ? -1.5f : cm[k]>1.5f ? 1.5f : cm[k]);
}
}
