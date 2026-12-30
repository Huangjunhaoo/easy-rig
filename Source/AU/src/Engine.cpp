// SPDX-License-Identifier: AGPL-3.0-only
#include "Engine.h"
#include "attack_decay/RateBridge.hpp"
#include <stdexcept>
#include <mutex>
#include <atomic>
#include <NAM/slimmable.h>
#include "AssetLoader.h"

namespace rig {
namespace {
constexpr std::uint64_t seedStep=0x9e3779b97f4aULL;
std::atomic<std::uint64_t> resetSeed{0x428a2f98d728ULL};
}
Engine::Engine(const std::string& namPath,const std::string& irPath,double hostRate,float slim,bool enableAttackDecay):sampleRate(hostRate){
    // AudioDSPTools initialises shared Lanczos lookup tables lazily. Serialise
    // model setup across instances, entirely outside the audio callback.
    static std::mutex setupMutex;std::lock_guard<std::mutex> setupGuard(setupMutex);
    if(hostRate<8000||hostRate>192000)throw std::runtime_error("Unsupported host sample rate");
    nam::DspLoadOptions opts;opts.prewarm=false;
    assets::resolve(namPath,true,activeNAM,[&](const std::filesystem::path& file){
        hasSlim=false;resampler.reset();latency=0;
        nam::dspData data;
        amp=nam::get_dsp(file,data,opts);
        if(data.architecture=="Linear" && std::none_of(data.weights.begin(),data.weights.end(),[](float v){return v!=0.f;}))
            throw std::runtime_error("Silent linear model");
        if(!amp)throw std::runtime_error("Invalid model");
        if(amp->NumInputChannels()!=1||amp->NumOutputChannels()!=1)throw std::runtime_error("Choose a mono guitar NAM model");
        if(auto* adjustable=dynamic_cast<nam::SlimmableModel*>(amp.get())){hasSlim=true;adjustable->SetSlimmableSize(std::clamp(double(slim),0.,1.));}
        hasInputCalibration=amp->HasInputLevel();if(hasInputCalibration)inputLevel=amp->GetInputLevel();
        hasOutputCalibration=amp->HasOutputLevel();if(hasOutputCalibration)outputLevel=amp->GetOutputLevel();
        hasLoudness=amp->HasLoudness();if(hasLoudness)loudness=amp->GetLoudness();
        modelRate=amp->GetExpectedSampleRate();if(modelRate<=0)modelRate=48000;
        if(amp->SupportsArbitrarySampleRate())modelRate=hostRate;
        const int maxFrames=std::max(chunk,int(std::ceil(chunk*modelRate/hostRate)));
        amp->SetPrewarmOnReset(true);amp->Reset(modelRate,maxFrames);
        amp->capturePreparedState();
        if(std::abs(modelRate-hostRate)>.01){
            resampler=std::make_unique<dsp::ResamplingContainer<float,1,12>>(modelRate);
            resampler->Reset(hostRate,chunk);latency=resampler->GetLatency();
        }
        callback=[this](float** x,float** y,int n){amp->process(x,y,n);};
    });
    assets::resolve(irPath,false,activeIR,[&](const std::filesystem::path& file){
        nam::dspData data;
        cab=nam::get_dsp(file,data,opts);
        if(std::none_of(data.weights.begin(),data.weights.end(),[](float v){return v!=0.f;}))
            throw std::runtime_error("Silent IR");
        if(!cab)throw std::runtime_error("Invalid IR");
        cabOutputs=cab->NumOutputChannels();cabRate=cab->GetExpectedSampleRate();if(cabRate<=0)cabRate=48000;
        if(cab->NumInputChannels()!=1||cabOutputs<1||cabOutputs>2)throw std::runtime_error("Choose a mono or stereo cabinet IR");
        cab->SetPrewarmOnReset(false);cab->Reset(hostRate,chunk);
        cab->capturePreparedState();
    });
    if(enableAttackDecay){
        attackDecay=std::make_unique<pedal::HostChannel>(hostRate);
        latency+=pedal::HostChannel::latency(hostRate);
    }
    spring.prepare(hostRate,3);fade=0;
    burstFrames=int(std::ceil(.100*hostRate));
    static std::atomic<std::uint64_t> noiseSeed{0x6a09e667f3bcULL};
    const auto seed = noiseSeed.fetch_add(seedStep,std::memory_order_relaxed);
    hiss.prepare(hostRate,seed);
    whispers.prepare(hostRate, seed ^ 0xbb67ae8584caULL);
    eq.prepare(hostRate,chunk);
    trigger.SetSampleRate(hostRate);trigger.SetParams({.01,-80,.1,.005,.01,.05});
    trigger.AddListener(&gate);
    double* z[]={detector.data()};trigger.Process(z,1,chunk);gate.Process(z,1,chunk);
}
Engine::~Engine() = default;

// The loader captured the fully warmed model once. The render thread owns
// all mutable histories. Rewind in place, including convolution overlap,
// without reopening assets, touching an FFT plan or waiting for a worker.
void Engine::restorePreparedState() noexcept {
    if(amp)amp->restorePreparedState();
    if(cab)cab->restorePreparedState();
    if(resampler)resampler->RestorePriming();
    if(attackDecay)attackDecay->clearHistory();
    spring.reset();
    eq.clearHistory();
    // An isolated reset must sound exactly like a newly prepared instance.
    // Treat resets less than 100 ms apart as a burst. The gate's 10 ms
    // detector, hold and 50 ms release extend beyond the 15 ms fade. Resetting
    // the detector on every repeat can drive a live signal back below -120 dB.
    // Keep only gain and detector continuity, never the previous audio.
    if(!rewound || wetSinceReset>=burstFrames){
        fade=0;
        trigger.SetParams({.01,-80,.1,.005,.01,.05});
        trigger.ClearHistory();
    }
    rewound=true;
    wetSinceReset=0;
    const auto seed=resetSeed.fetch_add(seedStep,std::memory_order_relaxed);
    hiss=Noise{};
    hiss.prepare(sampleRate,seed);
    whispers.resetPlayback(seed ^ 0xbb67ae8584caULL);
    whisperGain=1.;
    gainsInitialised=false;
    dcX[0]=dcX[1]=dcY[0]=dcY[1]=0.;
    inputPeak=outputPeak=0;
}

void Engine::process(const float* mono,float* left,float* right,int n,float reverb,const Controls& p)noexcept{
    if(wetSinceReset<burstFrames)wetSinceReset=std::min(burstFrames,wetSinceReset+n);
    spring.setReverb(reverb);inputPeak=outputPeak=0;
    hiss.setShape(p.noiseTone,p.noiseTexture,p.noiseAttack,p.noiseRelease);
    hiss.setAmount(p.noise);
    const bool whisperWasActive = whispers.active();
    whispers.setAmount(p.whisper);
    const bool hasWhisper = whispers.active();
    const double whisperTarget = hasWhisper ? std::pow(10., p.output / 20.) : 1.;
    if (!whisperWasActive) whisperGain = whisperTarget;
    double inDB=p.input;
    if(p.calibrate&&hasInputCalibration)inDB+=p.inputCalibration-inputLevel;
    double outDB=p.output;
    if(p.outputMode==1&&hasLoudness)outDB+=-18.-loudness;
    if(p.outputMode==2&&hasOutputCalibration)outDB+=outputLevel-p.inputCalibration;
    if(cab&&p.irOn&&!p.legacyRaw)outDB+=-18.+20.*std::log10(48000./cabRate);
    const double targetIn=std::pow(10.,inDB/20.),targetOut=std::pow(10.,outDB/20.);
    if(!gainsInitialised){inputGain=targetIn;outputGain=targetOut;gainsInitialised=true;}
    const double slew=1.-std::exp(-1./(.005*sampleRate));
    if(p.bass!=lastBass||p.middle!=lastMiddle||p.treble!=lastTreble){eq.set(p.bass,p.middle,p.treble);lastBass=p.bass;lastMiddle=p.middle;lastTreble=p.treble;}
    trigger.SetParams({.01,p.threshold,.1,.005,.01,.05});
    const double dcAlpha=1./(1.+2.*easy::pi*5./sampleRate);
    for(int offset=0;offset<n;offset+=chunk){
        const int count=std::min(chunk,n-offset);
        for(int i=0;i<count;++i){
            inputGain+=slew*(targetIn-inputGain);
            const float x=std::isfinite(mono[offset+i])?mono[offset+i]:0;
            input[size_t(i)]=float(inputGain*x);detector[size_t(i)]=input[size_t(i)];
            inputPeak=std::max(inputPeak,std::abs(input[size_t(i)]));
        }
        double* detect[]={detector.data()};
        if(p.gateOn)trigger.Process(detect,1,size_t(count));
        if(attackDecay)attackDecay->process(input.data(),count,p.attackDecay);
        float* in[]={input.data()};float* out[]={amplified.data()};
        if(resampler)resampler->ProcessBlock(in,out,count,callback);
        else if(amp)amp->process(in,out,count);
        else std::copy_n(input.data(),count,amplified.data());
        for(int i=0;i<count;++i)eqInput[size_t(i)]=std::isfinite(amplified[size_t(i)])?amplified[size_t(i)]:0;
        double* tone[]={eqInput.data()};double** shaped=p.gateOn?gate.Process(tone,1,size_t(count)):tone;
        if(p.eqOn)shaped=eq.process(shaped,count);
        for(int i=0;i<count;++i){const float x=float(shaped[0][i]);springMix[size_t(i)]=x+spring.wet(x);}
        // Give the noise the same speaker colour as the guitar without
        // feeding it into the spring's long decay.
        if (hiss.active()) {
            for (int i = 0; i < count; ++i)
                springMix[size_t(i)] += float(hiss.next(mono[offset + i]));
        }
        float* cabIn[]={springMix.data()};float* cabOut[]={cabLeft.data(),cabRight.data()};
        if(cab&&p.irOn)cab->process(cabIn,cabOut,count);
        else {
            // Clock any remaining convolution tail in real time while bypassed.
            // No reset, buffer resize or allocation in the callback.
            if(cab){
                std::array<float,chunk> silence{};
                float* zeroIn[]={silence.data()};
                cab->process(zeroIn,cabOut,count);
            }
            std::copy_n(springMix.data(),count,cabLeft.data());
        }
        for(int i=0;i<count;++i){
            fade=std::min(1.f,fade+float(1./(.015*sampleRate)));
            outputGain+=slew*(targetOut-outputGain);
            double values[]={cabLeft[size_t(i)],cab&&p.irOn&&cabOutputs==2?cabRight[size_t(i)]:cabLeft[size_t(i)]};
            for(int c=0;c<2;++c){double x=values[c];
                if(!p.legacyRaw){double y=dcAlpha*(dcY[c]+x-dcX[c]);dcX[c]=x;dcY[c]=y;x=y;}
                values[c]=std::isfinite(x)?x:0;
            }
            std::array<double, 2> room{};
            if (hasWhisper) {
                whisperGain += slew * (whisperTarget - whisperGain);
                // Model and IR compensation affect the guitar only. Feed
                // their actual mix level into Whisper before the user fader.
                const double guitarTrim = outputGain / std::max(1.e-8, whisperGain);
                room = whispers.next(detector[size_t(i)], values[0] * guitarTrim, values[1] * guitarTrim);
            }
            for(int c=0;c<2;++c){
                values[c]=values[c]*fade*outputGain;
                if (room[size_t(c)] != 0.) values[c] += room[size_t(c)] * fade * whisperGain;
                outputPeak=std::max(outputPeak,float(std::abs(values[c])));
            }
            left[offset+i]=float(values[0]);right[offset+i]=float(values[1]);
        }
    }
}
}
