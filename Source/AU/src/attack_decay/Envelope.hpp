#pragma once
#include <Accelerate/Accelerate.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include "PickColor.hpp"

namespace pedal {
// Independent time-frequency envelopes, calibrated at the recorded knob positions.
class PerformanceEnvelope {
    static constexpr int size=1024,hop=128,bins=size/2+1;
    static constexpr double dt=hop/48000.;
    std::array<float,size> ring{},ola{},window{},re{},im{};
    struct Band {double level=0, valley=0, prev=0, gain=0, mag=0, peak=0, age=1000;};
    std::array<Band,bins> bands{};
    FFTSetup fft=vDSP_create_fftsetup(10,kFFTRadix2);
    int pos=0,untilFrame=hop;
    const PickColor *color=nullptr;
    float sensitivityTarget=.5f;
    double sensitivity=.5;
    bool firstFrame=true;
    float guitarPeak=0;
    int activeFrames=0;
    bool pulsePending=false;float fuzzy=0,sustainFloor=0;
    static double geometric(double a,double b,double t){return a*std::pow(b/a,t);}
    void transform(double attack,double decay){
        for(int i=0;i<size;i++){re[i]=ring[(pos+i)%size]*window[i];im[i]=0;}
        DSPSplitComplex z{re.data(),im.data()};
        vDSP_fft_zip(fft,&z,1,10,FFT_FORWARD);
        const double rise=attack<.42 ? geometric(.004,.465,attack/.42) : geometric(.465,4.22,(attack-.42)/.58);
        const double up=-std::expm1(-dt/rise),down=-std::expm1(-dt/.030);
        const double t20=decayTime(decay);
        // The steady and fading 220 Hz returns diverge strongly near three o'clock.
        // Fit that extra attenuation to the fall from the partial's own peak.
        const double fallSensitivity=decay<.5 ? 2.5*(decay/.5) :
            (decay<.8 ? geometric(2.5,.116,(decay-.5)/.3) : .116*(1-decay)/.2);
        const double fallStart=attack<=.00001 ? 0. : 2.3*rise;
        const double decayFactor=std::exp(-std::log(10.)*dt/t20);
        // Slew the detector over about 15 ms when the knob moves during a note.
        if(firstFrame || std::abs(sensitivityTarget-sensitivity)<1e-6)
            sensitivity=sensitivityTarget;
        else
            sensitivity+=.16*(sensitivityTarget-sensitivity);
        firstFrame=false;
        // During a rest the Muff snapshot has a small residual of its own.
        // Extend above-noon detection only while there is guitar activity;
        // allow 128 ms for the model path and the end of a plucked note.
        if(guitarPeak>.000025f)activeFrames=48;
        else if(activeFrames>0)--activeFrames;
        guitarPeak=0;
        const double activeSensitivity=activeFrames>0?sensitivity:std::min(sensitivity,.5);
        const double spacing=std::exp2(1.-2.*activeSensitivity);
        const double contrast=spacing*spacing;
        const double levelFloor=.00040*contrast;
        const double valleyRatio=1.+1.4*contrast;
        const double frameRatio=1.+.12*contrast;
        const double rearmSeconds=.036*spacing;
        for(int k=0;k<bins;k++){
            if(color && fuzzy>0){float voiced=color->gain(k,fuzzy);re[k]*=voiced;im[k]*=voiced;}
            auto &b=bands[k];
            double level=std::hypot(re[k],im[k]);
            if(level>std::max(levelFloor,b.valley*valleyRatio) && level>b.prev*frameRatio && b.age>rearmSeconds){
                b.age=0;b.valley=level;b.gain=1;b.peak=0;
            }
            // In the measured Harmonix setting sustained partials can open again.
            // Restart only sounding bins, after a refractory interval, with the fuzz engaged.
            if(pulsePending && fuzzy>.01f && decay<.99999 && level>.003*contrast && b.age>.10*spacing){
                b.age=0;b.gain+=fuzzy*(1.-b.gain);b.peak=b.mag;
            }
            // A running trough follows a stable partial and detects a fresh pluck of the same note.
            b.valley=std::min(level,b.valley+(level-b.valley)*.12);
            b.level+=(level>b.level?up:down)*(level-b.level);
            double riseGain=attack<=.00001?1.:std::clamp(b.level/std::max(level,1e-12),0.,1.15);
            b.mag+=(level>b.mag?.72:.26)*(level-b.mag);
            if(b.age<=fallStart+dt)b.peak=b.mag;
            b.peak=std::max(b.peak,b.mag);
            if(b.age>=fallStart)b.gain*=decayFactor;
            double fallGain=b.gain;
            if(decay<.99999 && b.age>=fallStart && b.peak>1e-7 && b.mag<b.peak){
                double loss=std::min(45.,20*std::log10(b.peak/std::max(1e-10,b.mag)));
                fallGain*=std::exp(-.11512925465*fallSensitivity*loss*loss);
            }
            if(sustainFloor>0 && decay<.99999){
                double floor=sustainFloor*std::min(1.,decay/.45);
                fallGain+=(1.-fallGain)*floor;
            }
            double gain=riseGain*(decay>=.99999?1.:fallGain);
            re[k]*=gain;im[k]*=gain;
            if(k>0 && k<size/2){re[size-k]=re[k];im[size-k]=-im[k];}
            b.age+=dt;b.prev=level;
        }
        vDSP_fft_zip(fft,&z,1,10,FFT_INVERSE);
        for(int i=0;i<size;i++)ola[(pos+i)%size]+=re[i]*window[i]/(4*size);
    }
public:
    void clearHistory() noexcept {
        ring.fill(0); ola.fill(0); bands.fill(Band{});
        pos=0; untilFrame=hop; firstFrame=true;
        sensitivityTarget=.5f; sensitivity=.5; activeFrames=0;
        guitarPeak=fuzzy=sustainFloor=0; pulsePending=false;
    }
    void setSensitivity(float position){sensitivityTarget=std::clamp(position,0.f,1.f);}
    void setColor(const PickColor *curve){color=curve;}
    static constexpr int latency=size;
    static double decayTime(double d){
        if(d<.50)return geometric(.023,.310,d/.50);
        if(d<.80)return geometric(.310,19.7,(d-.50)/.30);
        return 19.7/std::max(.000001,(1.-d)/.20);
    }
    PerformanceEnvelope(){if(!fft)throw std::runtime_error("FFT initialization failed");
        for(int i=0;i<size;i++)window[i]=std::sin(M_PI*(i+.5)/size);}
    ~PerformanceEnvelope(){if(fft)vDSP_destroy_fftsetup(fft);}
    PerformanceEnvelope(const PerformanceEnvelope&)=delete;
    float run(float x,float guitarInput,double attack,double decay,bool trigger=false,float fuzzMix=0,float holdFloor=0){
        guitarPeak=std::max(guitarPeak,std::abs(guitarInput));
        pulsePending|=trigger;fuzzy=fuzzMix;sustainFloor=fuzzMix*holdFloor;
        float output=ola[pos];ola[pos]=0;ring[pos]=x;pos=(pos+1)%size;
        if(--untilFrame==0){untilFrame=hop;transform(attack,decay);pulsePending=false;}
        return output;
    }
};
}
