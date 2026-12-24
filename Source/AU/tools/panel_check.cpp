// SPDX-License-Identifier: AGPL-3.0-only
#include "../src/Editor.h"
#include "../src/Defaults.h"
#include <cstdio>
#include <thread>
static void need(bool v,const char* s){if(!v){std::fprintf(stderr,"FAIL %s\n",s);std::exit(1);}}
int main(int argc,char**argv){
    juce::ScopedJuceInitialiser_GUI gui;EasyRigProcessor p;
    p.prepareToPlay(48000,128);need(p.waitUntilReady(30000),p.statusText().toRawUTF8());
    need(p.getName()=="ECAmp","name");need(p.getParameters().size()==28,"original and Attack Decay parameters");
    need(p.state.getRawParameterValue("noise")->load()==0,"Noise defaults off");
    p.state.getParameter("reverb")->setValueNotifyingHost(.73f);
    juce::MemoryBlock saved;p.getStateInformation(saved);
    EasyRigProcessor second;second.setStateInformation(saved.getData(),int(saved.getSize()));
    second.prepareToPlay(48000,128);need(second.waitUntilReady(30000),"second load");
    need(std::abs(second.state.getRawParameterValue("reverb")->load()-7.3)<.002,"state parameter");
    need(second.namName()==p.namName()&&second.irName()==p.irName(),"state model paths");
    // Every Gateway parameter plus the selected tuner preset must survive a
    // project save independently of the last-used global tuner preference.
    for(auto* param:p.getParameters()){float value=.3f;if(param->isDiscrete())value=std::round(value*(param->getNumSteps()-1))/(param->getNumSteps()-1);param->setValueNotifyingHost(value);}
    p.state.getParameter("tunerOffset")->setValueNotifyingHost(1.f);
    juce::MemoryBlock allParameters;p.getStateInformation(allParameters);
    second.setStateInformation(allParameters.getData(),int(allParameters.getSize()));
    need(second.waitUntilReady(30000),"full state model ready");
    for(int i=0;i<p.getParameters().size();++i){float a=p.getParameters()[i]->getValue(),b=second.getParameters()[i]->getValue();std::printf("State %s %.9f -> %.9f\n",p.getParameters()[i]->getName(100).toRawUTF8(),a,b);need(std::abs(a-b)<1e-6,"every parameter restored");}
    need(second.offsetPreset()==4,"project Offset overrides global default");
    p.setStateInformation(saved.getData(),int(saved.getSize()));need(p.waitUntilReady(30000),"restore defaults");
    p.state.getParameter("reverb")->setValueNotifyingHost(.3f);
    // Feed the actual processor and its tuner FIFO, rather than setting a
    // display value. The screenshot therefore reads a measured synthetic DI.
    juce::AudioBuffer<float> b(2,128);juce::MidiBuffer midi;
    for(int block=0;block<100;++block){for(int i=0;i<128;++i){const float x=float(.1*std::sin(2*easy::pi*110*(block*128+i)/48000.));b.setSample(0,i,x);b.setSample(1,i,x);}p.processBlock(b,midi);}
    juce::Thread::sleep(100);
    need(p.tuner.frequency.load()>0&&std::abs(1200*std::log2(p.tuner.frequency.load()/110.))<3,"actual tuner FIFO pitch");
    std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
    need(editor->getWidth()==560&&editor->getHeight()==370,"compact 560x370 panel");
    int rotary=0;int centre=-1;
    for(auto* child:editor->getChildren())if(auto* slider=dynamic_cast<juce::Slider*>(child);slider&&slider->getY()>40&&slider->getSliderStyle()==juce::Slider::RotaryHorizontalVerticalDrag){
        ++rotary;if(centre<0)centre=slider->getBounds().getCentreY();need(slider->getBounds().getCentreY()==centre,"all seven knobs share one row");
    }
    need(rotary==7,"seven original main knobs");
    bool foundNoise=false;for(auto* child:editor->getChildren())if(auto* slider=dynamic_cast<juce::Slider*>(child);slider&&slider->getName()=="Noise"){
        foundNoise=true;need(slider->getWidth()==30&&slider->getHeight()==30&&slider->getBottom()<=40,"small Noise knob in header");slider->setValue(7.5,juce::sendNotificationSync);need(std::abs(p.state.getRawParameterValue("noise")->load()-7.5)<.002,"Noise attachment");
        slider->setValue(0,juce::sendNotificationSync);
    }need(foundNoise,"one Noise control");
    juce::Slider* whisperSlider = nullptr;
    for (auto* child : editor->getChildren())
        if (auto* slider = dynamic_cast<juce::Slider*>(child); slider && slider->getName() == "Whisper")
            whisperSlider = slider;
    need(whisperSlider && whisperSlider->getBounds() == juce::Rectangle<int>(318,8,30,30), "Whisper next to Noise in header");
    need(whisperSlider->getValue() == 0, "Whisper defaults off");
    whisperSlider->setValue(6.8, juce::sendNotificationSync);
    need(std::abs(p.state.getRawParameterValue("whisper")->load() - 6.8) < .002, "Whisper control attached");
    whisperSlider->setValue(0, juce::sendNotificationSync);
    auto findButton=[&](const juce::String& name){for(auto* child:editor->getChildren())if(auto* b=dynamic_cast<juce::TextButton*>(child);b&&b->getName()==name)return b;return static_cast<juce::TextButton*>(nullptr);};
    auto* settings=findButton("Settings");auto* panel=editor->findChildWithID("Advanced settings");
    if(!panel)for(auto* child:editor->getChildren())if(child->getName()=="Advanced settings")panel=child;
    need(settings && panel && !panel->isVisible(), "advanced controls hidden by default");
    settings->onClick();
    need(panel->isVisible(), "settings reveal existing controls");
    for (const auto& spec : rig::noiseParameters) {
        auto* slider = dynamic_cast<juce::Slider*>(panel->findChildWithID(spec.id));
        need(slider && panel->getLocalBounds().contains(slider->getBounds()), "visible Noise detail slider");
        need(std::abs(slider->getValue() - spec.initial) < .001, "Noise detail defaults");
        slider->setValue(spec.maximum, juce::sendNotificationSync);
        need(std::abs(p.state.getRawParameterValue(spec.id)->load() - spec.maximum) < .001, "Noise detail attachment");
        slider->setValue(spec.initial, juce::sendNotificationSync);
    }
    if (argc > 2) {
        auto screenshot = editor->createComponentSnapshot(editor->getLocalBounds(), true, 1.5f);
        juce::File file(juce::String::fromUTF8(argv[2]));
        file.deleteFile();
        juce::FileOutputStream stream(file);
        juce::PNGImageFormat png;
        need(png.writeImageToStream(screenshot, stream), "Noise Settings screenshot");
    }
    auto* attackSwitch=dynamic_cast<juce::ToggleButton*>(editor->findChildWithID("attackDecayOn"));
    auto* attackPage=dynamic_cast<juce::TextButton*>(panel->findChildWithID("attackDecayPage"));
    juce::ToggleButton* gate=nullptr;
    for(auto* child:editor->getChildren())
        if(auto* toggle=dynamic_cast<juce::ToggleButton*>(child);toggle&&toggle->getButtonText()=="Noise Gate")gate=toggle;
    need(attackSwitch && attackPage && gate && attackSwitch->getButtonText()=="Swell"
         && attackSwitch->getRight()<gate->getX() && attackSwitch->getY()==gate->getY()
         && !attackSwitch->getToggleState(),"Swell switch left of Noise Gate and off by default");
    int attackSliders=0;
    for(auto* child:editor->getChildren())if(dynamic_cast<juce::Slider*>(child)&&child->getName().startsWith("Attack Decay"))++attackSliders;
    need(attackSliders==0,"no Attack Decay knobs on main page");
    const int originalLatency=p.getLatencySamples();
    attackSwitch->setToggleState(true,juce::sendNotificationSync);
    need(p.waitUntilReady(30000)&&p.getLatencySamples()>originalLatency,"Attack Decay switch opens DSP and reports latency");
    attackPage->onClick();
    for(const auto& spec:rig::attackDecayParameters){
        auto* slider=dynamic_cast<juce::Slider*>(panel->findChildWithID(spec.id));
        need(slider && slider->isVisible() && panel->getLocalBounds().contains(slider->getBounds()),"Attack Decay parameters on separate page");
        slider->setValue(.7,juce::sendNotificationSync);
        need(std::abs(p.state.getRawParameterValue(spec.id)->load()-.7)<.001,"Attack Decay slider attachment");
        slider->setValue(pedal::MasterSettings{}.*spec.value,juce::sendNotificationSync);
    }
    if(argc>3){
        auto shot=editor->createComponentSnapshot(editor->getLocalBounds(),true,1.5f);
        juce::File file(juce::String::fromUTF8(argv[3]));
        juce::FileOutputStream stream(file);
        juce::PNGImageFormat png;
        need(png.writeImageToStream(shot,stream),"Attack Decay settings screenshot");
    }
    attackPage->onClick();
    attackSwitch->setToggleState(false,juce::sendNotificationSync);
    need(p.waitUntilReady(30000)&&p.getLatencySamples()==originalLatency,"switch off restores original latency");
    settings->onClick();
    need(!panel->isVisible(), "settings close");
    for(bool isNam:{true,false}){
        const auto original=p.selectedFile(isNam);const auto files=p.siblingFiles(isNam);need(files.size()>1,"real sibling file collection");
        const int index=files.indexOf(original);need(index>=0,"current file indexed");
        auto* next=findButton(isNam?"Next NAM":"Next IR");auto* previous=findButton(isNam?"Previous NAM":"Previous IR");need(next&&previous,"navigation buttons present");
        next->onClick();need(p.selectedFile(isNam)==files[(index+1)%files.size()],"next file requested");need(p.waitUntilReady(30000),"next file really loaded");
        previous->onClick();need(p.selectedFile(isNam)==original,"previous returns original");need(p.waitUntilReady(30000),"previous really loaded");
        p.chooseFile(isNam,files.getLast());next->onClick();need(p.selectedFile(isNam)==files.getFirst(),"next wraps to first");need(p.waitUntilReady(30000),"wrapped first loaded");
        previous->onClick();need(p.selectedFile(isNam)==files.getLast(),"previous wraps to last");need(p.waitUntilReady(30000),"wrapped last loaded");
        p.chooseFile(isNam,original);need(p.waitUntilReady(30000),"default file restored");
    }
    std::puts("PASS 560x370, seven main knobs, header Noise, four bound Noise sliders in Settings, real NAM/IR navigation");
    int offsetMenus=0;
    for(auto* child:editor->getChildren()){
        if(auto* combo=dynamic_cast<juce::ComboBox*>(child);combo&&combo->getName()=="Offset"){
            ++offsetMenus;need(combo->getNumItems()==5,"five exact Offset presets");
            combo->setSelectedId(4,juce::sendNotificationSync);need(p.offsetPreset()==3,"Offset attachment");
            juce::Thread::sleep(80);
            EasyRigProcessor remembered;need(remembered.offsetPreset()==3,"last Offset remembered by new instance");
            combo->setSelectedId(1,juce::sendNotificationSync);
        }
    }
    need(offsetMenus==1,"exactly one Offset menu");
    juce::Timer::callPendingTimersSynchronously();
    if(argc>1){auto shot=editor->createComponentSnapshot(editor->getLocalBounds(),true,1.5f);
        juce::File f(juce::String::fromUTF8(argv[1]));f.deleteFile();juce::FileOutputStream stream(f);juce::PNGImageFormat png;need(png.writeImageToStream(shot,stream),"screenshot");}
    // Full processor path: real input, tuner FIFO, mute and host bypass.
    p.state.getParameter("noise")->setValueNotifyingHost(1.f);
    p.state.getParameter("whisper")->setValueNotifyingHost(.68f);
    p.state.getParameter("tunerMute")->setValueNotifyingHost(1.f);
    for(int k=0;k<8;++k){b.clear();p.processBlock(b,midi);}need(b.getMagnitude(0,b.getNumSamples())==0,"tuner mute");
    for(int i=0;i<128;++i){b.setSample(0,i,.1f);b.setSample(1,i,-.2f);}p.processBlockBypassed(b,midi);
    for(int i=0;i<128;++i)need(b.getSample(0,i)==.1f&&b.getSample(1,i)==-.2f,"bypass dry");
    // Saving restores Noise; a pre-Noise state turns it off even in an already
    // noisy instance. This also protects existing 0.2.4 Live projects.
    juce::MemoryBlock noisy;p.getStateInformation(noisy);second.setStateInformation(noisy.getData(),int(noisy.getSize()));
    need(second.state.getRawParameterValue("noise")->load()==10,"Noise state recall");
    need(std::abs(second.state.getRawParameterValue("whisper")->load() - 6.8) < .002, "Whisper state recall");
    auto oldTree=p.state.copyState();
    for(int i=oldTree.getNumChildren()-1;i>=0;--i){
        const auto id = oldTree.getChild(i)["id"].toString();
        if(id=="noise" || id=="whisper")oldTree.removeChild(i,nullptr);
    }
    juce::MemoryBlock oldState;if(auto xml=oldTree.createXml())juce::AudioProcessor::copyXmlToBinary(*xml,oldState);
    second.setStateInformation(oldState.getData(),int(oldState.getSize()));need(second.state.getRawParameterValue("noise")->load()==0,"old state explicitly disables Noise");
    need(second.state.getRawParameterValue("whisper")->load()==0,"older state defaults Whisper off");
    std::puts("PASS Whisper knob position and attachment, state recall and old state defaults");
    // Exercise live ownership handoff while another thread keeps rendering.
    p.state.getParameter("tunerMute")->setValueNotifyingHost(0.f);
    std::atomic<bool> running{true},finite{true};
    std::thread render([&]{juce::AudioBuffer<float> block(2,128);juce::MidiBuffer events;
        while(running.load()){
            for(int i=0;i<128;++i){block.setSample(0,i,.02f);block.setSample(1,i,.02f);}p.processBlock(block,events);
            for(int c=0;c<2;++c)for(int i=0;i<128;++i)if(!std::isfinite(block.getSample(c,i)))finite.store(false);
        }});
    juce::String legacy=juce::String::fromUTF8(rig::defaultNAM);
    juce::String a2=legacy.replace("/Legacy/","/A2/");
    bool switches=true;
    for(int i=0;i<6;++i){p.chooseFile(true,juce::File(i%2?legacy:a2));if(!p.waitUntilReady(30000)){switches=false;break;}}
    running.store(false);render.join();need(switches&&finite.load(),"Legacy/A2 concurrent model swap");
    p.chooseFile(false,juce::File(juce::String::fromUTF8(rig::defaultIR)));need(p.waitUntilReady(30000),"IR reload");
    std::puts("PASS actual Legacy NAM/IR load; state; Gateway controls; Offset persistence; tuner mute; bypass; panel");
    std::puts("PASS six concurrent Legacy/A2 swaps; IR reload; all finite");
}
