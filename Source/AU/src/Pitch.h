// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Spring.h"
#include <atomic>
#include <array>
#include <algorithm>
#include <cmath>

namespace rig {
struct Pitch {double hz=0,confidence=0,rms=0;};
// Original YIN-style cumulative mean normalised difference estimator.
// Runs off the audio thread, on 2048 samples at about 12kHz.
inline Pitch estimatePitch(const float* x,int n,double sr) noexcept {
    constexpr int maxLag=512;
    std::array<double,maxLag+1> d{};
    const int lo=std::max(2,int(sr/1400)),hi=std::min({maxLag,int(sr/35),n/3});
    const int count=n-hi;double mean=0,energy=0;
    for(int i=0;i<n;++i)mean+=x[i];mean/=n;
    for(int i=0;i<n;++i)energy+=(x[i]-mean)*(x[i]-mean);
    Pitch out;out.rms=std::sqrt(energy/n);if(out.rms<1e-4)return out;
    for(int lag=1;lag<=hi;++lag){
        double sum=0;for(int i=0;i<count;++i){double v=double(x[i])-x[i+lag];sum+=v*v;}d[size_t(lag)]=sum;
    }
    double cumulative=0;
    for(int lag=1;lag<=hi;++lag){cumulative+=d[size_t(lag)];d[size_t(lag)]=cumulative>1e-20?d[size_t(lag)]*lag/cumulative:1.;}
    int best=0;
    for(int lag=lo;lag<hi;++lag)if(d[size_t(lag)]<.12){
        while(lag+1<hi&&d[size_t(lag+1)]<d[size_t(lag)])++lag;best=lag;break;
    }
    if(!best)return out;
    double period=best;
    const double a=d[size_t(best-1)],b=d[size_t(best)],c=d[size_t(best+1)],denom=a-2*b+c;
    if(std::abs(denom)>1e-15)period+=std::clamp(.5*(a-c)/denom,-.5,.5);
    out.hz=sr/period;out.confidence=std::clamp(1-b,0.,1.);return out;
}

class Tuner {
public:
    void prepare(double sr) noexcept {
        stride=std::max(1,int(std::lround(sr/12000.)));phase=0;
        lowpass.prepare(sr,std::min(3000.,sr*.25),false);
        analysisRate.store(sr/stride);frequency.store(0);confidence.store(0);
        epoch.fetch_add(1);
    }
    void push(float x) noexcept {
        const float sample=float(lowpass.tick(x));if(++phase<stride)return;phase=0;
        const auto w=write.load(std::memory_order_relaxed),r=read.load(std::memory_order_acquire);
        if(w-r>=capacity)return;
        queue[w%capacity]=sample;write.store(w+1,std::memory_order_release);
    }
    void analyse() noexcept {
        const int e=epoch.load();
        if(e!=seenEpoch){filled=0;seenEpoch=e;}
        auto r=read.load(std::memory_order_relaxed);const auto w=write.load(std::memory_order_acquire);
        // The unsigned SPSC cursors wrap after about 99 hours at 12 kHz.
        // Equality remains valid across wrap; ordering does not.
        while(r!=w){
            frame[size_t(filled++)]=queue[r%capacity];++r;
            if(filled==int(frame.size())){
                auto result=estimatePitch(frame.data(),int(frame.size()),analysisRate.load());
                frequency.store(float(result.hz));confidence.store(float(result.confidence));
                std::move(frame.begin()+512,frame.end(),frame.begin());filled-=512;
            }
        }
        read.store(r,std::memory_order_release);
    }
    std::atomic<float> frequency{0},confidence{0};
private:
    static constexpr unsigned capacity=8192;
    std::array<float,capacity> queue{};
    std::atomic<unsigned> write{0},read{0};
    std::array<float,2048> frame{};
    std::atomic<double> analysisRate{12000};
    std::atomic<int> epoch{0};
    int stride=4,phase=0,filled=0,seenEpoch=-1;
    easy::Biquad lowpass;
};
}
