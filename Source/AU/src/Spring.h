// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace easy {
constexpr double pi = 3.14159265358979323846;
struct Biquad {
    double b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
    void prepare(double sr, double fc, bool highpass) noexcept {
        const double w=2*pi*fc/sr, c=std::cos(w), s=std::sin(w);
        const double alpha=s/std::sqrt(2.0), norm=1/(1+alpha);
        b0=(highpass?(1+c):(1-c))*.5*norm;
        b1=(highpass?-(1+c):(1-c))*norm; b2=b0;
        a1=-2*c*norm; a2=(1-alpha)*norm; reset();
    }
    double tick(double x) noexcept {
        const double y=b0*x+z1;
        z1=b1*x-a1*y+z2; z2=b2*x-a2*y;
        if(std::abs(z1)<1e-25)z1=0;
        if(std::abs(z2)<1e-25)z2=0;
        return y;
    }
    void reset() noexcept {z1=z2=0;}
};
struct Allpass {
    double a1=0,a2=0,z1=0,z2=0;
    // H(z)=(a2+a1*z^-1+z^-2)/(1+a1*z^-1+a2*z^-2), |H|=1.
    double tick(double x) noexcept {
        const double y=a2*x+z1;
        z1=a1*(x-y)+z2;z2=x-a2*y;
        if(std::abs(z1)<1e-25)z1=0;
        if(std::abs(z2)<1e-25)z2=0;
        return y;
    }
};
struct SpringLine {
    std::array<Allpass,72> dispersion;
    std::vector<double> delay;
    size_t index=0;
    int stages=64;
    double feedback=0, lossState=0, lossPole=0, dcState=0, dcPole=0;
    void prepare(double sr,int voice) {
        stages=voice==0?64:72;
        // Conjugate-pole allpasses delay upper-mid frequencies more than bass,
        // producing the upward low-band chirps characteristic of spring tanks.
        // These are original design values, not fitted AB763 measurements.
        for(int i=0;i<stages;++i){
            const double fc=(voice==0?2500.:2720.)+1500.*double(i)/stages;
            const double bw=(voice==0?330.:390.)+120.*double(i)/stages;
            const double r=std::exp(-pi*bw/sr);
            dispersion[size_t(i)].a1=-2*r*std::cos(2*pi*std::min(fc,sr*.42)/sr);
            dispersion[size_t(i)].a2=r*r;
        }
        delay.assign(size_t(std::lround(sr*(voice==0?.0271:.0329))),0);
        lossPole=std::exp(-2*pi*(voice==0?7200.:6600.)/sr);
        dcPole=std::exp(-2*pi*65./sr);
        // Fixed tank, independent of the visible return-level control.
        feedback=voice==0?.902:.908;
        reset();
    }
    void reset() noexcept {
        std::fill(delay.begin(),delay.end(),0.);
        for(auto& ap:dispersion)ap.z1=ap.z2=0;
        index=0; lossState=dcState=0;
    }
    double tick(double x) noexcept {
        const double returning=delay[index];
        lossState=(1-lossPole)*returning+lossPole*lossState;
        dcState=(1-dcPole)*lossState+dcPole*dcState;
        double travelling=.55*x+feedback*(lossState-dcState);
        for(int i=0;i<stages;++i)travelling=dispersion[size_t(i)].tick(travelling);
        delay[index]=travelling;
        if(++index==delay.size())index=0;
        return returning;
    }
};
class Spring {
public:
    void prepare(double rate,float reverb=3) {
        sr=std::clamp(rate,8000.,384000.);
        driveHP.prepare(sr,180,true); driveLP.prepare(sr,std::min(5200.,sr*.3),false);
        recoveryHP.prepare(sr,110,true); recoveryLP.prepare(sr,std::min(4800.,sr*.3),false);
        springs[0].prepare(sr,0); springs[1].prepare(sr,1);
        rampSamples=std::max(1,int(sr*.025));
        reset(reverb);
    }
    void reset(float reverb=3) noexcept {
        for(auto& s:springs)s.reset();
        driveHP.reset();driveLP.reset();recoveryHP.reset();recoveryLP.reset();
        target=gainFor(reverb); gain=target; remaining=0; step=0;
    }
    void setReverb(float r) noexcept {
        const double next=gainFor(r);
        if(next==target)return;
        target=next; remaining=rampSamples; step=(target-gain)/remaining;
    }
    // Call once per audio sample, also at Reverb=0, so raising the return can
    // reveal the already-ringing tank. No allocation, locks, I/O or RNG.
    float wet(float mono) noexcept {
        if(remaining>0){gain+=step;if(--remaining==0)gain=target;}
        double x=std::isfinite(mono)?std::clamp(double(mono),-8.,8.):0.;
        x=driveLP.tick(driveHP.tick(x));
        x=std::tanh(1.25*x)/1.25;
        double y=.55*springs[0].tick(x)+.45*springs[1].tick(x);
        y=recoveryLP.tick(recoveryHP.tick(y*2.4));
        y=std::tanh(1.05*y)/1.05;
        return gain==0?0.f:float(gain*y);
    }
    float currentGain()const noexcept{return float(gain);}
    static double gainFor(float r) noexcept {
        if(!std::isfinite(r))r=0;
        return 1.15*std::pow(std::clamp(double(r)*.1,0.,1.),1.65);
    }
private:
    double sr=48000,gain=0,target=0,step=0;
    int remaining=0,rampSamples=1200;
    Biquad driveHP,driveLP,recoveryHP,recoveryLP;
    std::array<SpringLine,2> springs;
};
}
