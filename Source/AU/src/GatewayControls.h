// SPDX-License-Identifier: AGPL-3.0-only
// EQ mappings derived from Steven Atkinson's MIT-licensed NAM ToneStack.cpp.
#pragma once
#include "AttackDecayParameters.h"
#include <NoiseGate.h>
#include <RecursiveLinearFilter.h>
namespace rig {
struct Controls {
    float input=0,threshold=-80,bass=5,middle=5,treble=5,output=0;
    bool gateOn=true,eqOn=true,irOn=true,calibrate=false;
    float inputCalibration=12;
    int outputMode=1;
    bool legacyRaw=false;
    float noise=0;
    float noiseTone=5,noiseTexture=3,noiseAttack=1.5f,noiseRelease=28;
    float whisper=0;
    pedal::MasterSettings attackDecay;
};
class GatewayEQ {
public:
    void prepare(double rate,int frames){
        sr=rate;set(5,5,5);
        std::vector<double> zero(size_t(frames),0.);double* ptr[]={zero.data()};
        process(ptr,frames);
    }
    void clearHistory() noexcept {
        bass.ClearHistory(); middle.ClearHistory(); treble.ClearHistory();
    }
    void set(double b,double m,double t){
        bass.SetParams({sr,150,.707,4*(b-5)});
        const double midDB=3*(m-5);
        middle.SetParams({sr,425,midDB<0?1.5:.7,midDB});
        treble.SetParams({sr,1800,.707,2*(t-5)});
    }
    double** process(double** ptr,int frames){
        return treble.Process(middle.Process(bass.Process(ptr,1,size_t(frames)),1,size_t(frames)),1,size_t(frames));
    }
private:
    double sr=48000;
    recursive_linear_filter::LowShelf bass;
    recursive_linear_filter::Peaking middle;
    recursive_linear_filter::HighShelf treble;
};
}
