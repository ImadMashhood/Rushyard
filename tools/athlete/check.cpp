// Compile from the project root with g++ -O3 -std=c++20 tools/athlete/check.cpp
#include "../test-fixture.h"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <string>
#include <cmath>
#include <vector>
using Clock = std::chrono::steady_clock;
int main()
{
    std::ifstream f("art/Athlete/Parity.csv");
    std::string row;
    int rows=0;
    double error=0;
    float inputs[8]{},outputs[11]{};
    while(std::getline(f,row)){
        const char* pos=row.c_str();
        for(int j=0;j<19;++j){
            char *end=nullptr;
            float value=strtof(pos,&end);
            assert(end!=pos && std::isfinite(value));
            pos=end+1;
            if(j<8)inputs[j]=value;
            if(j==7)RushBalance::infer(inputs,outputs);
            if(j>=8) {
                assert(std::isfinite(outputs[j-8]));
                error=std::max(error,std::abs(double(outputs[j-8]-value)));
            }
        }
        ++rows;
    }
    assert(rows==1296 && error<.00001);
    printf("ONNX parity %d poses, maximum difference %.8f\n",rows,error);
    Drive drive{};
    drive.init();
    drive.phase=Live;
    drive.carrier=3;
    drive.m[3].v={0,8};
    Drive off=drive;
    off.disableResponse=true;
    off.react(3,{1,0},false,.86f);
    off.stepResponses(Step);
    assert(!off.response[3].decisions);
    Drive a=drive,b=drive,c=drive;
    a.react(3,{1,0},false,.86f);
    b.react(3,{-1,0},false,.86f);
    c.react(3,{1,0},true,.86f);
    for(int i=0;i<9;++i) for(auto actor:{&a,&b,&c})actor->stepResponses(Step);
    printf("Right, left, low right push torso change %.1f %.1f %.1f cm\n",
        a.response[3].cm[1],b.response[3].cm[1],c.response[3].cm[1]);
    assert(a.response[3].cm[1]>3 && b.response[3].cm[1]<-3 && c.response[3].cm[1]<-3);
    for(int i=0;i<60;++i)a.stepResponses(Step);
    assert(a.response[3].decisions==18 && a.response[3].displacement.length()==0);
    a.set();
    assert(!a.response[3].decisions);
    std::vector<double> samples;
    double checksum=0;
    // Stress the expensive update, 14 new impacts every frame.
    for(int i=0;i<11000;++i){
        auto t=Clock::now();
        for(int k=0;k<14;k++){
            drive.m[k].v={0,8};
            drive.react(k,{1,.5f},k%2,.14f+float(i%73)/100);
        }
        drive.stepResponses(Step);
        double ms=std::chrono::duration<double,std::milli>(Clock::now()-t).count();
        if(i>=1000)samples.push_back(ms);
        for(auto &r:drive.response)checksum+=r.cm[1];
    }
    std::sort(samples.begin(),samples.end());
    printf("14 simultaneous reactions, milliseconds p50=%.5f p95=%.5f p99=%.5f sum=%.3f\n",
            samples[5000],samples[9500],samples[9900],checksum);
}
