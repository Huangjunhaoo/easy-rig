// SPDX-License-Identifier: AGPL-3.0-only
// Standalone engine tests. Explicit fixtures only; no AU, host, or settings.
#include "Engine.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <stdexcept>
#include <vector>

namespace {
thread_local bool measured=false;
size_t allocations=0, releases=0, restoreCalls=0, renderCalls=0, identical=0;
void countAlloc() noexcept { if(measured)++allocations; }
void countRelease(void* p) noexcept { if(measured&&p)++releases; }
}
void* operator new(size_t n){
    countAlloc();
    if(auto* p=std::malloc(n?n:1))return p;
    throw std::bad_alloc();
}
void* operator new[](size_t n){return ::operator new(n);}
void* operator new(size_t n,std::align_val_t align){
    countAlloc();void* p=nullptr;
    if(!posix_memalign(&p,size_t(align),n?n:1))return p;
    throw std::bad_alloc();
}
void* operator new[](size_t n,std::align_val_t align){return ::operator new(n,align);}
void operator delete(void* p)noexcept{countRelease(p);std::free(p);}
void operator delete[](void* p)noexcept{::operator delete(p);}
void operator delete(void* p,size_t)noexcept{::operator delete(p);}
void operator delete[](void* p,size_t)noexcept{::operator delete(p);}
void operator delete(void* p,std::align_val_t)noexcept{::operator delete(p);}
void operator delete[](void* p,std::align_val_t)noexcept{::operator delete(p);}
void operator delete(void* p,size_t,std::align_val_t)noexcept{::operator delete(p);}
void operator delete[](void* p,size_t,std::align_val_t)noexcept{::operator delete(p);}

namespace {
using rig::Engine;
using rig::Controls;
using Samples=std::vector<float>;
struct Stereo {
    Samples left,right;
    explicit Stereo(int n):left(n),right(n){}
};
void need(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
void rewindEngine(Engine& e){
    measured=true;e.restorePreparedState();measured=false;
    ++restoreCalls;
}
void block(Engine& e,const float* x,float* left,float* right,int n,float reverb,const Controls& controls){
    measured=true;
    e.process(x,left,right,n,reverb,controls);
    measured=false;
    ++renderCalls;
    for(int i=0;i<n;++i)need(std::isfinite(left[i])&&std::isfinite(right[i]),"nonfinite sample");
}
Samples stimulus(int n,int rate,double phase=.127){
    Samples x(n);
    for(int i=0;i<n;i++)x[i]=float(.11*std::sin(2*M_PI*(197.33*i/rate+phase))
                                    +.024*std::sin(2*M_PI*(457.27*i/rate+.239)));
    return x;
}
double rms(const Samples& x,size_t i=0,size_t n=0){
    if(!n)n=x.size()-i;
    double energy=0;
    for(size_t k=i;k<i+n;k++)energy+=double(x[k])*x[k];
    return std::sqrt(energy/n);
}
Stereo render(Engine& e,const Samples& x,float reverb,const Controls& p,int period=0,bool variable=false){
    const int sizes[]={64,1,31,128,256,13,97,32};
    Stereo out(int(x.size()));
    for(int i=0,j=0;i<int(x.size());++j){
        const int n=std::min(int(x.size())-i,variable?sizes[j%8]:64);
        if(period && j%std::abs(period)==0){
            rewindEngine(e);
            if(period<0)rewindEngine(e);
        }
        block(e,x.data()+i,out.left.data()+i,out.right.data()+i,n,reverb,p);
        i+=n;
    }
    return out;
}
void same(const Stereo& a,const Stereo& b,const char* what){
    auto compare=[&](const Samples& u,const Samples& v){
        need(u.size()==v.size(),what);
        if(std::memcmp(u.data(),v.data(),u.size()*sizeof(float))){
            for(size_t i=0;i<u.size();i++)if(std::memcmp(&u[i],&v[i],sizeof(float))){
                std::fprintf(stderr,"sample %zu, got %.9g, expected %.9g\n",i,u[i],v[i]);break;
            }
            need(false,what);
        }
        identical+=u.size();
    };
    compare(a.left,b.left);compare(a.right,b.right);
}
void repeated(const char* model,const char* cab,bool gate,bool recurrent){
    constexpr int rate=48000,frames=64*384;
    const auto x=stimulus(frames,rate);
    Controls p;p.gateOn=gate;
    auto e=std::make_unique<Engine>(model,cab,rate);
    const auto normal=render(*e,x,0,p);
    const double baseline=rms(normal.left,1024);
    need(baseline>1e-4,"missing clean reference");
    for(int period:{1,-1,2,4,8,12,32,64,74}){
        // Start after a long uninterrupted section, like a transport change.
        render(*e,x,0,p);
        const auto out=render(*e,x,0,p,period);
        double minimum=1,settled=1;
        int silent=0,quiet=0,quietAfter=0;
        for(int i=0;i<frames;i+=64){
            double level=std::min(rms(out.left,i,64),rms(out.right,i,64));
            minimum=std::min(minimum,level);
            if(i>=1024)settled=std::min(settled,level);
            if(level==0)++silent;
            if(level<1.e-6){++quiet;if(i>=1024)++quietAfter;}
        }
        const double level=rms(out.left,1024);
        std::printf("repeat sr=48000 block=64 gate=%d every=%d count=%d reference_rms=%.9g rms=%.9g rel_db=%.4f first_rms=%.9g min_rms=%.9g settled_min=%.9g zero_blocks=%d below_minus120dBFS=%d below_after_1024=%d model=%s\n",
                    int(gate),std::abs(period),period<0?2:1,baseline,level,20*std::log10(level/baseline),
                    rms(out.left,0,64),minimum,settled,silent,quiet,quietAfter,recurrent?"test-LSTM":"factory");
        need(silent==0,"silent 64-frame block during continuous input");
        // A single isolated event starts the original 15 ms envelope again.
        // Shorter intervals must allow both gate and fade to finish opening.
        if(std::abs(period)*64<4800){
            need(quietAfter==0 && settled>baseline*.05,"fade/gate never opened");
            need(level>baseline*.15,"rapid reset lost more than 16.5 dB");
        }
    }
}
void single(const char* model,const char* cab,int sr,bool swell,bool recurrent){
    auto dirty=std::make_unique<Engine>(model,cab,sr,0,swell);
    auto clean=std::make_unique<Engine>(model,cab,sr,0,swell);
    Controls p;p.bass=7.2f;p.middle=3.4f;p.treble=6.1f;p.input=-.8f;p.output=1.3f;
    p.attackDecay.blend=.76f;
    const auto pre=stimulus(9341,sr,.353), test=stimulus(11023,sr);
    Controls old=p;old.bass=2.1f;old.middle=7.5f;old.output=-6.f;old.noise=4.f;old.whisper=3.f;
    render(*dirty,pre,9.f,old,0,true);
    rewindEngine(*dirty);
    auto first=render(*dirty,test,5.f,p,0,true);
    auto reference=render(*clean,test,5.f,p,0,true);
    same(first,reference,"isolated reset differs from fresh engine");
    need(rms(reference.left)>1.e-6,"silent post-reset result");
    need(dirty->latency==clean->latency,"latency changed");
    if(recurrent&&sr!=48000&&!swell)need(dirty->latency>0,"resampling not exercised");
    // Untouched reference continues with the previous model/IR/spring tail.
    Samples silence(13319);
    auto tail=render(*clean,silence,5.f,p,0,true);
    need(rms(tail.left)>1.e-7,"no unreset tail in control");
    rewindEngine(*dirty);
    auto restored=render(*dirty,silence,5.f,p,0,true);
    auto newSilent=std::make_unique<Engine>(model,cab,sr,0,swell);
    same(restored,render(*newSilent,silence,5.f,p,0,true),"prior tail survived reset");
    // Repeat against a previously excited engine even before its ramp finishes.
    if(!swell){
        render(*dirty,pre,9.f,old,0,true);
        auto quiet=render(*dirty,silence,5.f,p,1);
        need(rms(quiet.left)==0 && rms(quiet.right)==0,"history leaked through repeated resets");
    }
    std::printf("single model=%s sr=%d swell=%d latency=%d rendered_rms=%.9g old_tail=%.9g fresh_tail=%.9g exact=yes\n",
                recurrent?"test-LSTM":"factory",sr,int(swell),dirty->latency,rms(first.left),rms(tail.left),rms(restored.left));
}
void modelTail(const char* model){
    // Isolate recurrence: no cabinet, gate, EQ, DC filter, spring or Swell.
    Controls p;p.gateOn=false;p.eqOn=false;p.legacyRaw=true;
    auto ref=std::make_unique<Engine>(model,"",48000);
    auto reset=std::make_unique<Engine>(model,"",48000);
    Samples excitation(3071,.085f),silence(64);
    same(render(*reset,excitation,0,p),render(*ref,excitation,0,p),"LSTM control divergence");
    auto tail=render(*ref,silence,0,p);
    rewindEngine(*reset);
    auto cleared=render(*reset,silence,0,p);
    need(rms(tail.left)>1.e-4&&rms(cleared.left)==0&&rms(cleared.right)==0,"isolated LSTM residual");
    std::printf("isolated test-LSTM tail before=%.9g after=%.9g\n",rms(tail.left),rms(cleared.left));
}
void impulse(int sr){
    Controls p;p.attackDecay.blend=0;p.gateOn=false;p.eqOn=false;p.legacyRaw=true;
    auto e=std::make_unique<Engine>("","",sr,0,true);
    Samples x(4201);x[0]=.25f;
    const int expected=sr==48000?1072:int(std::lround(1104.*sr/48000.))+32+int(std::ceil(sr/48000.))+2;
    auto clean=render(*e,x,0,p,0,true);
    render(*e,stimulus(6263,sr),8,p,0,true);
    rewindEngine(*e);
    auto wet=render(*e,x,0,p,0,true);
    same(wet,clean,"Swell delay differs after reset");
    const auto peak=std::max_element(wet.left.begin(),wet.left.end(),[](float a,float b){return std::abs(a)<std::abs(b);});
    const int offset=int(peak-wet.left.begin());
    std::printf("Swell dry impulse sr=%d latency=%d peak_sample=%d peak=%.9g\n",sr,e->latency,offset,*peak);
    need(e->latency==expected && offset==expected && std::abs(*peak)>.1f,"Swell delay");
}
}
int main(int argc,char** argv){
    std::setvbuf(stdout,nullptr,_IOLBF,0);
    try {
        need(argc==4,"expected paths to factory NAM, factory IR and test LSTM");
        for(bool gate:{false,true})for(bool lstm:{false,true})
            repeated(lstm?argv[3]:argv[1],argv[2],gate,lstm);
        modelTail(argv[3]);
        for(int sr:{44100,48000,96000}){
            impulse(sr);
            for(bool swell:{false,true})for(bool lstm:{false,true})
                single(lstm?argv[3]:argv[1],argv[2],sr,swell,lstm);
        }
        need(!allocations&&!releases,"C++ allocation or release in reset or rendering");
        std::printf("PASS restores=%zu renders=%zu exact_samples=%zu cpp_allocations=%zu cpp_releases=%zu\n",
                    restoreCalls,renderCalls,identical,allocations,releases);
        return 0;
    }catch(const std::exception& err){
        measured=false;
        std::fprintf(stderr,"FAIL %s cpp_allocations=%zu cpp_releases=%zu\n",err.what(),allocations,releases);
        return 1;
    }
}
