#pragma once
#include "../AttackDecayParameters.h"
#include "base/Hybrid.hpp"
#include "base/Compressor.generated.hpp"
#include "Envelope.hpp"
#include "OutputLevel.hpp"

namespace pedal {
class CleanMaster {
    Hybrid tone;
    const Hybrid initialTone{}; // Built on the loader, never on the render stack.
    Compressor compressor;
    PerformanceEnvelope envelope;
    OutputPeakLimiter outputLimiter;
    std::array<float,PerformanceEnvelope::latency> dryDelay{};
    int pos=0;
    float blend=1,vol=.5f;
    bool first=true;
    static float move(float x,float target){return x+std::clamp(target-x,-1.f/384,1.f/384);}
public:
    static constexpr int latency=PerformanceEnvelope::latency+OutputPeakLimiter::lookahead;
    static constexpr float captureReturnRatio=.14792577f;
    void clearHistory() noexcept {
        tone=initialTone; compressor=Compressor{};
        envelope.clearHistory(); outputLimiter.clearHistory();
        dryDelay.fill(0); pos=0; first=true;
    }
    void process(const float* input,float* output,int count,const MasterSettings& p){
        if(first){blend=p.blend;vol=p.vol;first=false;}
        envelope.setSensitivity(p.sensitivity);
        while(count>0){
            int n=std::min(count,64);
            float base[64];
            tone.process(input,base,n);
            for(int i=0;i<n;i++){
                float wet=envelope.run(compressor.run(base[i]),input[i],p.attack,p.decay);
                float dry=dryDelay[pos];
                dryDelay[pos]=input[i];pos=(pos+1)%dryDelay.size();
                blend=move(blend,p.blend);vol=move(vol,p.vol);
                float mixed=(1.f-blend)*dry+blend*(wet/captureReturnRatio);
                output[i]=outputLimiter.run(4.f*vol*vol*mixed);
            }
            input+=n;output+=n;count-=n;
        }
    }
};
}
