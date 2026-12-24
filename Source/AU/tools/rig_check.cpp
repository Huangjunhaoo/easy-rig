// SPDX-License-Identifier: AGPL-3.0-only
#include "Engine.h"
#include "Defaults.h"
#include "Pitch.h"
#include "TuningOffsets.h"
#include "attack_decay/RateBridge.hpp"
#include <cstdio>
#include <cstdlib>
#include <atomic>
#include <chrono>
#include <stdexcept>
#include <new>
static std::atomic<bool> audio{false};static std::atomic<int> allocations{0};
void* operator new(size_t n){if(audio)++allocations;if(auto p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](size_t n){return ::operator new(n);}
void operator delete(void* p)noexcept{std::free(p);}void operator delete[](void* p)noexcept{std::free(p);}
static void need(bool b,const char* s){if(!b)throw std::runtime_error(s);}
static void checkSwellRouting(){
    constexpr double rate=48000;
    rig::Controls controls;
    controls.gateOn=false;
    controls.attackDecay.attack=.42f;
    controls.attackDecay.decay=.72f;
    rig::Engine integrated(rig::defaultNAM,rig::defaultIR,rate,0,true);
    rig::Engine reference(rig::defaultNAM,rig::defaultIR,rate);
    pedal::HostChannel swell(rate);
    std::vector<float> input(12000),left(input.size()),right(input.size()),
        referenceLeft(input.size()),referenceRight(input.size());
    for(size_t i=0;i<input.size();++i){
        const double t=double(i)/rate;
        input[i]=.08f*float(std::sin(2*easy::pi*110*t)*std::exp(-3*t));
    }
    auto shaped=input;
    audio=true;
    integrated.process(input.data(),left.data(),right.data(),int(input.size()),0,controls);
    for(int offset=0;offset<int(input.size());offset+=rig::Engine::chunk)
        swell.process(shaped.data()+offset,std::min(rig::Engine::chunk,int(input.size())-offset),controls.attackDecay);
    reference.process(shaped.data(),referenceLeft.data(),referenceRight.data(),int(input.size()),0,controls);
    audio=false;
    need(left==referenceLeft&&right==referenceRight,"Swell feeds the NAM input before amp and cabinet processing");
    need(integrated.latency-reference.latency==pedal::HostChannel::latency(rate),"Swell latency reported");
    std::puts("PASS Swell equals independent serial Swell -> NAM -> IR");
}
int main(){try{
    std::array<float,2048> frame{};
    for(double f:{41.2034,82.4069,110.,146.832,195.998,246.942,329.628,440.,880.}){
        for(int i=0;i<2048;++i){double t=i/12000.;frame[size_t(i)]=float(.3*std::sin(2*easy::pi*f*t)+.16*std::sin(4*easy::pi*f*t)+.07*std::sin(6*easy::pi*f*t));}
        auto p=rig::estimatePitch(frame.data(),2048,12000);double cents=1200*std::log2(p.hz/f);
        need(p.hz>0&&std::abs(cents)<3,"tuner error exceeds 3 cents");
        std::printf("Pitch %.4f Hz -> %.4f Hz (%+.3f cents), confidence %.6f PASS\n",f,p.hz,cents,p.confidence);
    }
    for(int preset=0;preset<5;++preset)for(int midi:rig::stringMidi){
        const double hz=rig::targetFrequency(preset,midi);
        need(std::abs(rig::tunerCents(hz,preset,midi))<1e-9,"Offset target centre");
        for(int i=0;i<2048;++i){double t=i/12000.;frame[size_t(i)]=float(.3*std::sin(2*easy::pi*hz*t)+.1*std::sin(4*easy::pi*hz*t));}
        auto pitch=rig::estimatePitch(frame.data(),2048,12000);
        need(pitch.hz>0&&std::abs(rig::tunerCents(pitch.hz,preset,midi))<1.,"Offset measured tuner centre");
    }
    need(rig::offsetFor(4,40)==-12&&rig::offsetFor(4,64)==-3,"low and high E are distinct");
    need(rig::offsetFor(4,69)==0,"other chromatic notes are not offset");
    std::puts("PASS all 30 Offset targets; all measured compensated centres within 1 cent; distinct low/high E");
    frame.fill(0);need(rig::estimatePitch(frame.data(),2048,12000).hz==0,"silent tuner");
    for(double sr:{44100.,48000.,96000.,192000.}){
        auto start=std::chrono::steady_clock::now();rig::Engine engine(rig::defaultNAM,rig::defaultIR,sr);
        std::vector<float> in(size_t(sr),0.f),left(in.size()),right(in.size());
        rig::Controls noisy;noisy.noise=10;
        audio=true;engine.process(in.data(),left.data(),right.data(),int(in.size()),5,noisy);audio=false;
        double idleNoiseEnergy=0;
        for(size_t i=in.size()/2;i<in.size();++i){
            need(std::isfinite(left[i])&&left[i]==right[i],"finite mono output at rest");
            idleNoiseEnergy+=double(left[i])*left[i];
        }
        need(idleNoiseEnergy<1e-12,"enveloped noise stays quiet before playing");
        for(size_t i=0;i<in.size();++i)in[i]=float(.08*std::sin(2*easy::pi*110*double(i)/sr)*std::exp(-3.*double(i)/sr));
        auto dspStart=std::chrono::steady_clock::now();
        audio=true;engine.process(in.data(),left.data(),right.data(),int(in.size()),5,noisy);audio=false;
        double dspSeconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-dspStart).count();
        double peak=0;for(size_t i=0;i<in.size();++i){need(std::isfinite(left[i])&&left[i]==right[i],"finite mono cabinet output");peak=std::max(peak,double(std::abs(left[i])));}
        need(peak>.0001&&peak<10,"real NAM/IR output");
        std::printf("Resolved NAM + IR + spring %.0f Hz: latency %d peak %.6f, elapsed %.3fs PASS\n",sr,engine.latency,peak,std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
        std::printf("DSP only: 1 second audio processed in %.6fs (%.2f%% of one core budget), excluding loading and tuner\n",dspSeconds,dspSeconds*100);
    }
    checkSwellRouting();
    std::printf("C++ processing allocations %d\n",allocations.load());need(allocations==0,"C++ processing allocation");
    return 0;
}catch(const std::exception& e){audio=false;std::fprintf(stderr,"FAIL %s\n",e.what());return 1;}}
