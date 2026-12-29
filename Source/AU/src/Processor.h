// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "NoiseParameters.h"
#include "Pitch.h"
#include "TuningOffsets.h"
#include <mutex>
class EasyRigProcessor final:public juce::AudioProcessor,private juce::Thread {
public:
    EasyRigProcessor();
    ~EasyRigProcessor()override;
    const juce::String getName()const override{return "ECAmp";}
    void prepareToPlay(double,int)override;
    void releaseResources()override{}
    void reset()override;
    bool isBusesLayoutSupported(const BusesLayout&)const override;
    void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&)override;
    void processBlockBypassed(juce::AudioBuffer<float>&,juce::MidiBuffer&)override;
    bool hasEditor()const override{return true;}
    juce::AudioProcessorEditor* createEditor()override;
    double getTailLengthSeconds()const override{return 12.5;}
    bool acceptsMidi()const override{return false;}
    bool producesMidi()const override{return false;}
    int getNumPrograms()override{return 1;}
    int getCurrentProgram()override{return 0;}
    void setCurrentProgram(int)override{}
    const juce::String getProgramName(int)override{return "Default";}
    void changeProgramName(int,const juce::String&)override{}
    void getStateInformation(juce::MemoryBlock&)override;
    void setStateInformation(const void*,int)override;
    void chooseFile(bool nam,const juce::File&);
    juce::File selectedFile(bool nam)const;
    juce::Array<juce::File> siblingFiles(bool nam)const;
    bool stepFile(bool nam,int direction);
    juce::String namName()const;
    juce::String irName()const;
    juce::String statusText()const;
    bool ready()const noexcept{return published.load()!=nullptr&&!loading.load()&&!failed.load()&&loadedGeneration.load()==generation.load()&&(!modelHasSlim.load()||loadedSlim.load()==gateway[12]->load())&&loadedAttackDecay.load()==attackDecayEnabled();}
    bool waitUntilReady(int timeoutMs);
    juce::AudioProcessorValueTreeState state;
    rig::Tuner tuner;
    std::atomic<bool> loading{true};
    std::atomic<float> inputMeter{0},outputMeter{0};
    std::atomic<bool> modelHasSlim{false},modelHasInputCalibration{false},modelHasOutputCalibration{false};
    int offsetPreset()const noexcept{return int(offset->load());}
private:
    void run()override;
    void requestBuild();
    void render(juce::AudioBuffer<float>&,bool bypass)noexcept;
    bool attackDecayEnabled()const noexcept{return attackDecayOn->load(std::memory_order_relaxed)>.5f;}
    std::atomic<float>* reverb=nullptr;
    std::atomic<float>* mute=nullptr;
    std::array<std::atomic<float>*,13> gateway{};
    std::atomic<float>* offset=nullptr;
    std::atomic<float>* noise=nullptr;
    std::atomic<float>* whisper=nullptr;
    std::array<std::atomic<float>*, rig::noiseParameters.size()> noiseDetail{};
    std::atomic<float>* attackDecayOn=nullptr;
    std::array<std::atomic<float>*, rig::attackDecayParameters.size()> attackDecayDetail{};
    std::atomic<bool> legacyRaw{false};
    juce::File preferenceFile;
    int persistedOffset=0;
    struct EngineSet;
    std::atomic<EngineSet*> published{nullptr},hazard{nullptr};
    std::atomic<unsigned> resetEpoch{0};
    std::atomic<double> rate{48000};
    std::atomic<unsigned> generation{0};
    std::atomic<unsigned> loadedGeneration{~0u};
    std::atomic<float> loadedSlim{-1};
    std::atomic<bool> loadedAttackDecay{false};
    std::atomic<bool> failed{false};
    std::unique_ptr<EngineSet> owner;
    std::vector<std::unique_ptr<EngineSet>> retired;
    mutable std::mutex settingsMutex;
    // The browser may show an in-flight selection. Never persist it before publication.
    juce::String actualNam,actualIr;
    juce::String namPath,irPath,savedNam,savedIr,status="Loading...";
    std::array<float,rig::Engine::chunk> mono{},left{},right{};
    float muteGain=1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EasyRigProcessor)
};
