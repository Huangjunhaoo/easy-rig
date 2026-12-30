// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Spring.h"
#include <NAM/get_dsp.h>
#include "GatewayControls.h"
#include "Noise.h"
#include "Whisper.h"
// Constants expected by AudioDSPTools' iPlug-independent resampler header.
namespace iplug {inline constexpr double PI=easy::pi;}
namespace dsp {inline constexpr int DEFAULT_BLOCK_SIZE=256;}
namespace pedal { class HostChannel; }
#include <ResamplingContainer/ResamplingContainer.h>
#include <array>
#include <memory>
#include <string>

namespace rig {
class Engine {
public:
    static constexpr int chunk=256;
    Engine(const std::string& namPath,const std::string& irPath,double hostRate,float slim=0,bool enableAttackDecay=false);
    ~Engine();
    void restorePreparedState() noexcept;
    void process(const float* mono,float* left,float* right,int n,float reverb,const Controls& controls=Controls{})noexcept;
    void clearWhisperResponse() noexcept { if (whispers.active()) whispers.clear(); }
    std::string activeNAM,activeIR;
    double sampleRate=48000,modelRate=48000;
    int latency=0,cabOutputs=1;
    bool hasSlim=false,hasInputCalibration=false,hasOutputCalibration=false,hasLoudness=false;
    float inputPeak=0,outputPeak=0;
private:
    std::unique_ptr<nam::DSP> amp,cab;
    std::unique_ptr<pedal::HostChannel> attackDecay;
    std::unique_ptr<dsp::ResamplingContainer<float,1,12>> resampler;
    dsp::ResamplingContainer<float,1,12>::BlockProcessFunc callback;
    easy::Spring spring;
    Noise hiss;
    Whisper whispers;
    double whisperGain = 1.;
    GatewayEQ eq;
    dsp::noise_gate::Trigger trigger;
    dsp::noise_gate::Gain gate;
    std::array<double,chunk> detector{},eqInput{};
    double inputLevel=0,outputLevel=0,loudness=0,cabRate=48000;
    double inputGain=1,outputGain=1,lastBass=5,lastMiddle=5,lastTreble=5;
    bool gainsInitialised=false;
    double dcX[2]{},dcY[2]{};
    std::array<float,chunk> input{},amplified{},springMix{},cabLeft{},cabRight{};
    float fade=0;
    // Wet frames since the previous rewind, saturated at the burst boundary.
    int wetSinceReset=0, burstFrames=0;
    bool rewound=false;
};
}
