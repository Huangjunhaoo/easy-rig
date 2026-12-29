// SPDX-License-Identifier: AGPL-3.0-only
#include "Processor.h"
#include "Editor.h"
#include "Defaults.h"
namespace {juce::File offsetPreference(){
 if(const char* p=std::getenv("EASY_RIG_PREFS_PATH"))return juce::File(juce::String::fromUTF8(p));
 return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Application Support/Easy Rig/tuner-offset.txt");
}
int savedOffset(){auto f=offsetPreference();return f.existsAsFile()?juce::jlimit(0,4,f.loadFileAsString().getIntValue()):0;}

auto makeNoiseParameter(const rig::NoiseParameter& spec) {
    auto attributes = juce::AudioParameterFloatAttributes().withLabel(spec.unit);
    return std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{spec.id, 4},
        "Noise " + juce::String(spec.label), juce::NormalisableRange<float>{spec.minimum, spec.maximum, .1f},
        spec.initial, attributes);
}

auto makeAttackDecayParameter(const rig::AttackDecayParameter& spec) {
    auto percent=juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction([](float v,int){return juce::String(v*100,1)+"%";})
        .withValueFromStringFunction([](juce::String value){return value.getFloatValue()/100.f;});
    return std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{spec.id,6},
        "Attack Decay " + juce::String(spec.label), juce::NormalisableRange<float>{0,1,.001f},
        pedal::MasterSettings{}.*spec.value, percent);
}
}

// The loader constructs complete, prewarmed engines. The audio thread alone
// owns the current engine and delay cursors. A release/acquire hand-off puts
// the previous engine back on the loader for destruction and replenishment.
struct EasyRigProcessor::EngineSet {
    std::unique_ptr<rig::Engine> active, standby;
    std::atomic<bool> spareReady{false};
    unsigned refillDelay=0; // loader only
    const float slim;
    const bool swell;
    std::vector<std::array<float,2>> dry;
    size_t cursor=0, valid=0;
    unsigned serial=0;
    bool touched=false, pending=false, bypassed=false;

    EngineSet(std::unique_ptr<rig::Engine> initial,float size,bool pedal)
        :active(std::move(initial)),slim(size),swell(pedal),dry(size_t(active->latency)) {}

    // Loader only. Use exactly the resolved assets of this instance.
    void refill(){
        if(spareReady.load(std::memory_order_acquire))return;
        standby.reset();
        auto clean=std::make_unique<rig::Engine>(active->activeNAM,active->activeIR,
                                                 active->sampleRate,slim,swell,true);
        if(clean->latency!=active->latency)throw std::runtime_error("Asset changed");
        standby=std::move(clean);
        spareReady.store(true,std::memory_order_release);
    }

    bool begin(unsigned epoch,bool bypass) noexcept {
        const bool entering=bypass&&!bypassed;
        // The AU wrapper also sends a reset on entering bypass. Keep the
        // already-primed dry line only for this transition, never for a seek.
        if(epoch!=serial && !(entering && epoch-serial==1u))valid=0;
        if((epoch!=serial||entering)&&touched)pending=true;
        serial=epoch;bypassed=bypass;
        if(pending&&spareReady.load(std::memory_order_acquire)){
            active.swap(standby);
            touched=pending=false;
            spareReady.store(false,std::memory_order_release);
        }
        // During reset storms, never play a previous transport position.
        if(!bypass&&!pending)touched=true;
        return !pending;
    }

    std::array<float,2> delay(float l,float r) noexcept {
        if(dry.empty())return {l,r};
        const auto out=valid==dry.size()?dry[cursor]:std::array<float,2>{};
        if(valid<dry.size())++valid;
        dry[cursor]={l,r};
        if(++cursor==dry.size())cursor=0;
        return out;
    }
};

EasyRigProcessor::EasyRigProcessor()
 :AudioProcessor(BusesProperties().withInput("Guitar",juce::AudioChannelSet::stereo(),true)
                                   .withOutput("Output",juce::AudioChannelSet::stereo(),true)),
 Thread("Easy Rig loader and tuner"),
 state(*this,nullptr,"EasyRig",{
   std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"reverb",1},"Reverb",juce::NormalisableRange<float>{0,10,.001f},3.f),
   std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"tunerMute",1},"Tuner mute",false),
   std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"input",2},"Input",juce::NormalisableRange<float>{-20,20,.1f},0.f),
   std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"gateThreshold",2},"Threshold",juce::NormalisableRange<float>{-100,0,.1f},-80.f),
   std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"bass",2},"Bass",juce::NormalisableRange<float>{0,10,.1f},5.f),
   std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"middle",2},"Middle",juce::NormalisableRange<float>{0,10,.1f},5.f),
   std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"treble",2},"Treble",juce::NormalisableRange<float>{0,10,.1f},5.f),
   std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"output",2},"Output",juce::NormalisableRange<float>{-40,40,.1f},0.f),
   std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"gateOn",2},"NoiseGateActive",true),
   std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"eqOn",2},"ToneStack",true),
   std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"irOn",2},"IRToggle",true),
   std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"calibrateInput",2},"CalibrateInput",false),
   std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"inputCalibration",2},"InputCalibrationLevel",juce::NormalisableRange<float>{-60,60,.1f},12.f),
   std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"outputMode",2},"OutputMode",juce::StringArray{"Raw","Normalized","Calibrated"},1),
   std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"slim",2},"Slim",juce::NormalisableRange<float>{0,1,.01f},0.f),
   std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"tunerOffset",2},"Offset",juce::StringArray{"Standard","Sweetened GTR","Electric Sweet","G Compensation","James Taylor"},savedOffset()),
   std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"noise",3},"Noise",juce::NormalisableRange<float>{0,10,.001f},0.f),
   makeNoiseParameter(rig::noiseParameters[rig::noiseTone]),
   makeNoiseParameter(rig::noiseParameters[rig::noiseTexture]),
   makeNoiseParameter(rig::noiseParameters[rig::noiseAttack]),
   makeNoiseParameter(rig::noiseParameters[rig::noiseRelease]),
   std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"whisper",5},"Whisper",juce::NormalisableRange<float>{0,10,.001f},0.f),
   std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"attackDecayOn",6},"Swell",false),
   makeAttackDecayParameter(rig::attackDecayParameters[0]),
   makeAttackDecayParameter(rig::attackDecayParameters[1]),
   makeAttackDecayParameter(rig::attackDecayParameters[2]),
   makeAttackDecayParameter(rig::attackDecayParameters[3]),
   makeAttackDecayParameter(rig::attackDecayParameters[4])}),
 namPath(juce::String::fromUTF8(rig::defaultNAM)),irPath(juce::String::fromUTF8(rig::defaultIR)),savedNam(namPath),savedIr(irPath){
    reverb=state.getRawParameterValue("reverb");mute=state.getRawParameterValue("tunerMute");
    noise=state.getRawParameterValue("noise");
    whisper=state.getRawParameterValue("whisper");
    attackDecayOn=state.getRawParameterValue("attackDecayOn");
    for(size_t i=0;i<attackDecayDetail.size();++i)
        attackDecayDetail[i]=state.getRawParameterValue(rig::attackDecayParameters[i].id);
    for (size_t i = 0; i < noiseDetail.size(); ++i)
        noiseDetail[i] = state.getRawParameterValue(rig::noiseParameters[i].id);
    const char* keys[]={"input","gateThreshold","bass","middle","treble","output","gateOn","eqOn","irOn","calibrateInput","inputCalibration","outputMode","slim"};
    for(size_t i=0;i<gateway.size();++i)gateway[i]=state.getRawParameterValue(keys[i]);
    offset=state.getRawParameterValue("tunerOffset");preferenceFile=offsetPreference();persistedOffset=int(offset->load());
    tuner.prepare(48000);requestBuild();startThread();
}
EasyRigProcessor::~EasyRigProcessor(){signalThreadShouldExit();notify();stopThread(-1);if(offset&&offsetPreset()!=persistedOffset){preferenceFile.getParentDirectory().createDirectory();preferenceFile.replaceWithText(juce::String(offsetPreset()));}published.store(nullptr);owner.reset();retired.clear();}
void EasyRigProcessor::requestBuild(){failed.store(false);loading.store(true);generation.fetch_add(1);notify();}
void EasyRigProcessor::prepareToPlay(double sr,int){rate.store(sr);tuner.prepare(sr);muteGain=1;reset();requestBuild();}
void EasyRigProcessor::reset(){resetEpoch.fetch_add(1,std::memory_order_release);}
bool EasyRigProcessor::isBusesLayoutSupported(const BusesLayout& b)const{
    const auto in=b.getMainInputChannelSet(),out=b.getMainOutputChannelSet();
    return (in==juce::AudioChannelSet::mono()&&(out==in||out==juce::AudioChannelSet::stereo()))
          ||(in==juce::AudioChannelSet::stereo()&&out==in);
}
void EasyRigProcessor::chooseFile(bool nam,const juce::File& file){
    {std::lock_guard<std::mutex> guard(settingsMutex);(nam?namPath:irPath)=file.getFullPathName();status="Loading...";requestBuild();}
}
juce::File EasyRigProcessor::selectedFile(bool nam)const{
    std::lock_guard<std::mutex> guard(settingsMutex);
    const auto& path=nam?namPath:irPath;
    const auto& active=nam?actualNam:actualIr;
    return juce::File(path==(nam?rig::defaultNAM:rig::defaultIR)?active:path);
}
juce::Array<juce::File> EasyRigProcessor::siblingFiles(bool nam)const{
    const auto file=selectedFile(nam);juce::Array<juce::File> files;
    if(file==juce::File{})return files;
    for(const auto& candidate:file.getParentDirectory().findChildFiles(juce::File::findFiles,false,"*"))
        if(candidate.hasFileExtension(nam?"nam":"wav"))files.add(candidate);
    std::sort(files.begin(),files.end(),[](const auto& a,const auto& b){return a.getFileName().compareNatural(b.getFileName())<0;});
    return files;
}
bool EasyRigProcessor::stepFile(bool nam,int direction){
    const auto current=selectedFile(nam);const auto files=siblingFiles(nam);
    if(files.size()<2||direction==0)return false;
    int index=files.indexOf(current);if(index<0)index=direction>0?-1:0;
    index=(index+(direction>0?1:-1)+files.size())%files.size();chooseFile(nam,files[index]);return true;
}
juce::String EasyRigProcessor::namName()const{return selectedFile(true).getFileName();}
juce::String EasyRigProcessor::irName()const{return selectedFile(false).getFileName();}
juce::String EasyRigProcessor::statusText()const{std::lock_guard<std::mutex> guard(settingsMutex);return status;}
bool EasyRigProcessor::waitUntilReady(int timeoutMs){
    const auto deadline=juce::Time::getMillisecondCounter()+unsigned(timeoutMs);
    while(!ready()&&!failed.load()&&juce::Time::getMillisecondCounter()<deadline)juce::Thread::sleep(5);
    return ready();
}
void EasyRigProcessor::run(){
    unsigned built=~0u;float requestedSlim=gateway[12]->load();
    bool requestedAttackDecay=attackDecayEnabled();
    while(!threadShouldExit()){
        const float currentSlim=gateway[12]->load();
        const bool currentAttackDecay=attackDecayEnabled();
        // Keep the host value for the next model, without restarting a fixed model.
        if(!modelHasSlim.load())requestedSlim=currentSlim;
        if(currentSlim!=requestedSlim||currentAttackDecay!=requestedAttackDecay){
            requestedSlim=currentSlim;requestedAttackDecay=currentAttackDecay;requestBuild();
        }
        const int selectedOffset=offsetPreset();
        if(selectedOffset!=persistedOffset){preferenceFile.getParentDirectory().createDirectory();if(preferenceFile.replaceWithText(juce::String(selectedOffset)))persistedOffset=selectedOffset;}
        const auto want=generation.load();
        if(want!=built){
            juce::String np,ip;
            {std::lock_guard<std::mutex> guard(settingsMutex);np=namPath;ip=irPath;}
            try{
                auto next=std::make_unique<rig::Engine>(np.toStdString(),ip.toStdString(),rate.load(),requestedSlim,requestedAttackDecay);
                if(want!=generation.load()||requestedAttackDecay!=attackDecayEnabled()
                   ||(next->hasSlim && requestedSlim!=gateway[12]->load()))continue;
                auto readySet=std::make_unique<EngineSet>(std::move(next),requestedSlim,requestedAttackDecay);
                readySet->refill();
                if(want!=generation.load() || requestedAttackDecay!=attackDecayEnabled()
                   || (readySet->active->hasSlim && requestedSlim!=gateway[12]->load()))continue;
                setLatencySamples(readySet->active->latency);
                // All ownership and reclamation happens on this worker. The
                // audio callback publishes only its non-owning hazard pointer.
                std::lock_guard<std::mutex> commit(settingsMutex);
                if(want!=generation.load() || np!=namPath || ip!=irPath)continue;
                const auto& unit=*readySet->active;
                modelHasSlim.store(unit.hasSlim);modelHasInputCalibration.store(unit.hasInputCalibration);modelHasOutputCalibration.store(unit.hasOutputCalibration);
                auto old=std::move(owner);owner=std::move(readySet);
                savedNam=np;savedIr=ip;
                actualNam=juce::String::fromUTF8(unit.activeNAM.c_str());
                actualIr=juce::String::fromUTF8(unit.activeIR.c_str());
                published.store(owner.get(),std::memory_order_seq_cst);
                loadedGeneration.store(want);
                loadedSlim.store(requestedSlim);
                loadedAttackDecay.store(requestedAttackDecay);
                if(old)retired.push_back(std::move(old));
                status="Ready";failed.store(false);
                loading.store(false);built=want;
            }catch(const std::exception&){
                std::lock_guard<std::mutex> guard(settingsMutex);
                if(want!=generation.load() || np!=namPath || ip!=irPath)continue;
                status=namPath!=savedNam?"NAM":(irPath!=savedIr?"IR":"Relink");
                namPath=savedNam;irPath=savedIr;
                failed.store(true);loading.store(false);built=want;
            }
        }
        if(owner&&!owner->spareReady.load(std::memory_order_acquire)&&built==generation.load()){
            if(owner->refillDelay) --owner->refillDelay;
            else {
                try{owner->refill();}
                catch(const std::exception&){
                    // Re-resolve defaults once. Back off if the source file was
                    // removed, rather than reopening it on every 10 ms tick.
                    owner->refillDelay=100;
                    if(!failed.load())requestBuild();
                }
            }
        }
        const auto inUse=hazard.load(std::memory_order_seq_cst);
        std::erase_if(retired,[&](const auto& p){return p.get()!=inUse;});
        tuner.analyse();wait(10);
    }
}
void EasyRigProcessor::render(juce::AudioBuffer<float>& b,bool bypass)noexcept{
    juce::ScopedNoDenormals denorm;
    EngineSet* engines;
    do{engines=published.load(std::memory_order_seq_cst);hazard.store(engines,std::memory_order_seq_cst);}
    while(engines!=published.load(std::memory_order_seq_cst));
    const bool matched=engines&&std::abs(engines->active->sampleRate-rate.load())<.01;
    const bool usable=matched&&engines->begin(resetEpoch.load(std::memory_order_acquire),bypass);
    auto* engine=usable?engines->active.get():nullptr;
    const int ins=getTotalNumInputChannels(),outs=getTotalNumOutputChannels();
    const float amount=reverb->load(std::memory_order_relaxed);
    rig::Controls controls;
    controls.input=gateway[0]->load();controls.threshold=gateway[1]->load();controls.bass=gateway[2]->load();controls.middle=gateway[3]->load();controls.treble=gateway[4]->load();controls.output=gateway[5]->load();
    controls.gateOn=gateway[6]->load()>.5f;controls.eqOn=gateway[7]->load()>.5f;controls.irOn=gateway[8]->load()>.5f;controls.calibrate=gateway[9]->load()>.5f;
    controls.inputCalibration=gateway[10]->load();controls.outputMode=int(gateway[11]->load());
    if(controls.outputMode!=0)legacyRaw.store(false);
    controls.legacyRaw=legacyRaw.load();
    controls.noise=noise->load(std::memory_order_relaxed);
    controls.noiseTone = noiseDetail[rig::noiseTone]->load(std::memory_order_relaxed);
    controls.noiseTexture = noiseDetail[rig::noiseTexture]->load(std::memory_order_relaxed);
    controls.noiseAttack = noiseDetail[rig::noiseAttack]->load(std::memory_order_relaxed);
    controls.noiseRelease = noiseDetail[rig::noiseRelease]->load(std::memory_order_relaxed);
    controls.whisper = whisper->load(std::memory_order_relaxed);
    for(size_t i=0;i<attackDecayDetail.size();++i)
        controls.attackDecay.*rig::attackDecayParameters[i].value=attackDecayDetail[i]->load(std::memory_order_relaxed);
    float inputPeak=0,outputPeak=0;
    const bool muted=mute->load(std::memory_order_relaxed)>.5f;
    if(usable&&(muted||bypass))engine->clearWhisperResponse();
    if(muted)controls.whisper=0;
    const float step=float(1./(.01*rate.load()));
    for(int pos=0;pos<b.getNumSamples();pos+=rig::Engine::chunk){
        const int n=std::min(rig::Engine::chunk,b.getNumSamples()-pos);
        for(int i=0;i<n;++i){
            float l=b.getSample(0,pos+i),r=ins>1?b.getSample(1,pos+i):l;
            if(!std::isfinite(l))l=0;if(!std::isfinite(r))r=0;
            mono[size_t(i)]=ins>1?.5f*l+.5f*r:l;tuner.push(mono[size_t(i)]);
            const auto dry=matched?engines->delay(l,r):std::array<float,2>{l,r};
            if(bypass){
                b.setSample(0,pos+i,dry[0]);
                if(outs>1)b.setSample(1,pos+i,dry[1]);
            }
        }
        if(usable&&!bypass){engine->process(mono.data(),left.data(),right.data(),n,amount,controls);
            inputPeak=std::max(inputPeak,engine->inputPeak);outputPeak=std::max(outputPeak,engine->outputPeak);}
        for(int i=0;i<n;++i){
            const float target=muted?0.f:1.f;
            muteGain+=std::clamp(target-muteGain,-step,step);
            if(!bypass){
                b.setSample(0,pos+i,usable?left[size_t(i)]*muteGain:0);
                if(outs>1)b.setSample(1,pos+i,usable?right[size_t(i)]*muteGain:0);
            }
        }
    }
    inputMeter.store(inputPeak);outputMeter.store(outputPeak*muteGain);
    hazard.store(nullptr,std::memory_order_seq_cst);
}
void EasyRigProcessor::processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer& m){m.clear();render(b,false);}
void EasyRigProcessor::processBlockBypassed(juce::AudioBuffer<float>& b,juce::MidiBuffer& m){m.clear();render(b,true);}
juce::AudioProcessorEditor* EasyRigProcessor::createEditor(){return new EasyRigEditor(*this);}
void EasyRigProcessor::getStateInformation(juce::MemoryBlock& dest){
    auto copy=state.copyState();
    copy.setProperty("engineReady",ready(),nullptr);
    copy.setProperty("tunerHz",double(tuner.frequency.load()),nullptr);
    const double hz=tuner.frequency.load();
    copy.setProperty("tunerCents",rig::nearestTarget(hz,offsetPreset()).cents,nullptr);
    {std::lock_guard<std::mutex> guard(settingsMutex);copy.setProperty("namPath",savedNam,nullptr);copy.setProperty("irPath",savedIr,nullptr);}
    copy.setProperty("version",2,nullptr);copy.setProperty("legacyRaw",legacyRaw.load(),nullptr);if(auto xml=copy.createXml())copyXmlToBinary(*xml,dest);
}
void EasyRigProcessor::setStateInformation(const void* data,int size){
    if(auto xml=getXmlFromBinary(data,size))if(xml->hasTagName("EasyRig")){
        auto tree=juce::ValueTree::fromXml(*xml);
        {std::lock_guard<std::mutex> guard(settingsMutex);
            // A recalled project owns its paths even when a file needs relinking.
            auto migrate=[](juce::String value,bool model){
                if(rig::factoryPath(value.toStdString(),model))return juce::String(model?rig::defaultNAM:rig::defaultIR);
                return value;
            };
            if(tree.hasProperty("namPath"))savedNam=namPath=migrate(tree["namPath"].toString(),true);
            if(tree.hasProperty("irPath"))savedIr=irPath=migrate(tree["irPath"].toString(),false);}
        const bool old=int(tree.getProperty("version",1))<2;
        // Old sessions keep their original raw level and processing. New
        // instances use Gateway defaults; choosing a non-Raw mode leaves this.
        legacyRaw.store(old||bool(tree.getProperty("legacyRaw",false)));
        auto merged=state.copyState();
        // Missing effect values in older presets use their factory defaults.
        // Apply these before overlaying the values supplied by the preset.
        for (auto child : merged) {
            const auto id = child["id"].toString();
            if (id == "noise" || id == "whisper" || id == "attackDecayOn") child.setProperty("value", 0, nullptr);
            for (const auto& spec : rig::noiseParameters)
                if (id == spec.id) child.setProperty("value", spec.initial, nullptr);
            for (const auto& spec : rig::attackDecayParameters)
                if (id == spec.id) child.setProperty("value", pedal::MasterSettings{}.*spec.value, nullptr);
        }
        for(int i=0;i<tree.getNumChildren();++i){auto child=tree.getChild(i);auto id=child["id"].toString();
            for(int j=0;j<merged.getNumChildren();++j)if(merged.getChild(j)["id"].toString()==id)merged.removeChild(j,nullptr);
            merged.addChild(child.createCopy(),-1,nullptr);
        }
        if(old){for(const auto* id:{"gateOn","eqOn","outputMode"})for(int j=0;j<merged.getNumChildren();++j)if(merged.getChild(j)["id"]==juce::var(id))merged.getChild(j).setProperty("value",0,nullptr);}
        state.replaceState(merged);requestBuild();
    }
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new EasyRigProcessor;}
