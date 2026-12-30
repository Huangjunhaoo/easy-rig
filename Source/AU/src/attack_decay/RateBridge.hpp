#pragma once
#include "CleanMaster.hpp"
#include <memory>
#include <vector>

namespace pedal {
// A causal windowed-sinc converter. Integer clocks avoid a gradual slip between converters.
class RateConverter {
    static constexpr int phases=512, taps=64;
    std::vector<std::array<float,taps>> kernel;
    std::array<float,taps> ring{};
    int head=0;
    int64_t phase=0, step=1, denominator=1;
public:
    static constexpr int delay=taps/2;
    void prepare(double from,double to){
        step=std::llround(from*1000);denominator=std::llround(to*1000);
        double band=.955*std::min(1.,to/from);
        kernel.resize(phases);
        for(int p=0;p<phases;p++){
            double sum=0;
            for(int j=0;j<taps;j++){
                double t=j-delay+double(p)/phases;
                double win=.42+.5*std::cos(M_PI*t/delay)+.08*std::cos(2*M_PI*t/delay);
                double h=std::abs(t)<1e-10?band:std::sin(M_PI*band*t)/(M_PI*t);
                kernel[p][j]=float(win*h);sum+=kernel[p][j];
            }
            for(auto& c:kernel[p])c=float(c/sum);
        }
    }
    void clearHistory() noexcept { ring.fill(0); head=0; phase=0; }
    template<class Sink> void push(float x,Sink&& sink){
        ring[head]=x;
        while(phase<denominator){
            const auto& c=kernel[size_t(phase*phases/denominator)];
            float sum=0;
            for(int j=0;j<taps;j++)sum+=ring[(head-j+taps)%taps]*c[j];
            sink(sum);phase+=step;
        }
        phase-=denominator;head=(head+1)%taps;
    }
};
class HostChannel {
    CleanMaster core;
    RateConverter toCore,fromCore;
    bool native;
    int hostChunk=64;
    std::array<float,256> fifo{};
    int read=0, write=0, initialWrite=0;
    static int reserve(double rate){return int(std::ceil(rate/48000.))+2;}
public:
    static int latency(double rate){
        if(rate==48000)return CleanMaster::latency;
        return int(std::lround((CleanMaster::latency+RateConverter::delay)*rate/48000.))+RateConverter::delay+reserve(rate);
    }
    explicit HostChannel(double rate):native(rate==48000){
        if(!native){
            if(rate<8000 || rate>768000)throw std::runtime_error("Unsupported sample rate");
            toCore.prepare(rate,48000);fromCore.prepare(48000,rate);
            hostChunk=std::clamp(int(std::floor(63*rate/48000.)),1,64);
            initialWrite=write=reserve(rate);
        }
    }
    void clearHistory() noexcept {
        core.clearHistory();
        toCore.clearHistory(); fromCore.clearHistory();
        fifo.fill(0); read=0; write=initialWrite;
    }
    void process(float* data,int count,const MasterSettings& params){
        if(native){core.process(data,data,count,params);return;}
        while(count>0){
            int n=std::min(count,hostChunk),frames=0;
            float work[64];
            for(int i=0;i<n;i++)toCore.push(data[i],[&](float v){work[frames++]=v;});
            if(frames>0)core.process(work,work,frames,params);
            for(int i=0;i<frames;i++)fromCore.push(work[i],[this](float v){fifo[write]=v;write=(write+1)%256;});
            for(int i=0;i<n;i++){data[i]=fifo[read];read=(read+1)%256;}
            data+=n;count-=n;
        }
    }
};
}
