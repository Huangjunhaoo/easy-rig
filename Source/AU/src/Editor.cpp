// SPDX-License-Identifier: AGPL-3.0-only
#include "Editor.h"

namespace {
juce::Rectangle<int> noiseLabelBounds(size_t index) {
    return {16 + int(index % 2) * 256, 182 + int(index / 2) * 27, 60, 23};
}
juce::Rectangle<int> attackDecayLabelBounds(size_t index) {
    return {16, 46 + int(index) * 36, 125, 25};
}
}

void RigSettingsPanel::paint(juce::Graphics& g){
 g.setColour(juce::Colour(0xff171e1a));g.fillRoundedRectangle(getLocalBounds().toFloat(),5);g.setColour(juce::Colour(0xff8e998a));g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(.5f),5,1);
 g.setColour(juce::Colour(0xffe8e5d8));g.setFont(juce::FontOptions(16,juce::Font::bold));g.drawText(showingAttackDecay ? "Attack Decay" : "Settings",16,10,200,23,juce::Justification::left);
 if(showingAttackDecay){
     g.setFont(juce::FontOptions(13));
     for(size_t i=0;i<rig::attackDecayParameters.size();++i)
         g.drawText(rig::attackDecayParameters[i].label,attackDecayLabelBounds(i),juce::Justification::centredLeft);
     return;
 }
 g.setFont(juce::FontOptions(13));g.drawText("Output mode",16,43,140,24,juce::Justification::left);g.drawText("Slim",16,113,140,24,juce::Justification::left);
 g.setColour(juce::Colour(0xff56675a));
 g.drawHorizontalLine(147, 16.f, float(getWidth() - 16));
 g.setColour(juce::Colour(0xffe8e5d8));
 g.setFont(juce::FontOptions(14, juce::Font::bold));
 g.drawText("Noise", 16, 154, 120, 22, juce::Justification::left);
 g.setFont(juce::FontOptions(12));
 for (size_t i = 0; i < rig::noiseParameters.size(); ++i)
     g.drawText(rig::noiseParameters[i].label, noiseLabelBounds(i), juce::Justification::centredLeft);
}

EasyRigEditor::EasyRigEditor(EasyRigProcessor& p):AudioProcessorEditor(p),processor(p),
 reverbAttachment(p.state,"reverb",reverb),muteAttachment(p.state,"tunerMute",muteButton){
    namButton.onClick=[this]{fileMenu(true);};irButton.onClick=[this]{fileMenu(false);};
    const char* navigationNames[]={"Open NAM","Previous NAM","Next NAM","Clear NAM","Open IR","Previous IR","Next IR","Clear IR"};
    for(int i=0;i<8;++i){auto& b=fileButtons[size_t(i)];b.setName(navigationNames[i]);b.setButtonText(navigationNames[i]);b.setLookAndFeel(this);b.setColour(juce::TextButton::buttonColourId,juce::Colour(0xff101513));b.setColour(juce::TextButton::textColourOffId,juce::Colour(0xffe8e5d8));b.setTooltip(navigationNames[i]);addAndMakeVisible(b);}
    fileButtons[0].onClick=[this]{choose(true);};fileButtons[4].onClick=[this]{choose(false);};
    for(int i:{1,2,5,6})fileButtons[size_t(i)].onClick=[this,i]{processor.stepFile(i<4,(i==1||i==5)?-1:1);refreshBrowsers();};
    fileButtons[3].onClick=[this]{processor.chooseFile(true,{});refreshBrowsers();};fileButtons[7].onClick=[this]{processor.chooseFile(false,{});refreshBrowsers();};
    settingsButton.setName("Settings");settingsButton.setLookAndFeel(this);settingsButton.setColour(juce::TextButton::buttonColourId,juce::Colour(0xff202b23));settingsButton.setColour(juce::TextButton::textColourOffId,juce::Colour(0xffe8e5d8));
    settingsButton.onClick=[this]{bool show=!settingsPanel.isVisible();settingsPanel.setVisible(show);if(show)settingsPanel.toFront(false);settingsButton.setButtonText(show?"Close":"Settings");};addAndMakeVisible(settingsButton);settingsPanel.setName("Advanced settings");addChildComponent(settingsPanel);
    attackDecayPageButton.setComponentID("attackDecayPage");
    attackDecayPageButton.setColour(juce::TextButton::buttonColourId,juce::Colour(0xff202b23));
    attackDecayPageButton.setColour(juce::TextButton::textColourOffId,juce::Colour(0xffe8e5d8));
    attackDecayPageButton.onClick=[this]{showAttackDecaySettings(!settingsPanel.showingAttackDecay);};
    settingsPanel.addAndMakeVisible(attackDecayPageButton);
    attackDecayToggle.setComponentID("attackDecayOn");
    attackDecayToggle.setColour(juce::ToggleButton::textColourId,juce::Colour(0xffe8e5d8));
    attackDecayToggle.setTooltip("Attack Decay envelope. Adjust it in Settings.");
    addAndMakeVisible(attackDecayToggle);
    buttonLinks.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,"attackDecayOn",attackDecayToggle));
    namButton.setName("Load NAM model");irButton.setName("Load cabinet IR");
    for(auto* button:{&namButton,&irButton}){
        button->setColour(juce::TextButton::buttonColourId,juce::Colour(0xff101513));
        button->setColour(juce::TextButton::textColourOffId,juce::Colour(0xffe8e5d8));button->setLookAndFeel(this);addAndMakeVisible(button);}
    muteButton.setColour(juce::ToggleButton::textColourId,juce::Colour(0xffe8e5d8));addAndMakeVisible(muteButton);
    reverb.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);reverb.setTextBoxStyle(juce::Slider::TextBoxBelow,false,68,18);
    reverb.setColour(juce::Slider::textBoxTextColourId,juce::Colour(0xffe8e5d8));reverb.setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);reverb.setNumDecimalPlacesToDisplay(1);
    reverb.setRotaryParameters(juce::MathConstants<float>::pi*1.22f,juce::MathConstants<float>::pi*2.78f,true);
    reverb.setDoubleClickReturnValue(true,3);reverb.setMouseDragSensitivity(230);reverb.setName("Reverb");
    reverb.setLookAndFeel(this);addAndMakeVisible(reverb);
    const auto miniKnob = [&](juce::Slider& knob, const char* id, const char* name, const char* tooltipText) {
        knob.setName(name);
        knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        knob.setRotaryParameters(juce::MathConstants<float>::pi * 1.22f, juce::MathConstants<float>::pi * 2.78f, true);
        knob.setDoubleClickReturnValue(true, 0);
        knob.setMouseDragSensitivity(230);
        knob.setNumDecimalPlacesToDisplay(1);
        knob.setLookAndFeel(this);
        knob.setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xffe8e5d8));
        knob.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        knob.setTooltip(tooltipText);
        knob.setPopupDisplayEnabled(true, true, this);
        knob.setPopupMenuEnabled(true);
        addAndMakeVisible(knob);
        sliderLinks.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state, id, knob));
    };
    miniKnob(noise, "noise", "Noise", "Noise amount. Shape the sound in Settings. 0 = off.");
    miniKnob(whisper, "whisper", "Whisper", "Sparse, indistinct whispers. 0 = off.");
    const char* ids[]={"input","gateThreshold","bass","middle","treble","output"};
    const char* labels[]={"Input","Threshold","Bass","Middle","Treble","Output"};
    for(size_t i=0;i<gatewayKnobs.size();++i){auto& k=gatewayKnobs[i];
        k.setName(labels[i]);k.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);k.setTextBoxStyle(juce::Slider::TextBoxBelow,false,68,18);
        k.setRotaryParameters(juce::MathConstants<float>::pi*1.22f,juce::MathConstants<float>::pi*2.78f,true);
        k.setDoubleClickReturnValue(true,i==1?-80.:(i>=2&&i<=4?5.:0.));
        if(i==0||i==1||i==5)k.setTextValueSuffix(" dB");
        k.setLookAndFeel(this);k.setColour(juce::Slider::textBoxTextColourId,juce::Colour(0xffe8e5d8));k.setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);
        addAndMakeVisible(k);sliderLinks.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,ids[i],k));
    }
    juce::ToggleButton* buttons[]={&gateToggle,&eqToggle,&irToggle,&calToggle};const char* toggles[]={"gateOn","eqOn","irOn","calibrateInput"};
    for(int i=0;i<4;++i){buttons[i]->setColour(juce::ToggleButton::textColourId,juce::Colour(0xffe8e5d8));if(i==3)settingsPanel.addAndMakeVisible(buttons[i]);else addAndMakeVisible(buttons[i]);buttonLinks.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,toggles[i],*buttons[i]));}
    for(auto* k:{&calibration,&slim}){k->setSliderStyle(juce::Slider::LinearHorizontal);k->setTextBoxStyle(juce::Slider::TextBoxRight,false,55,20);k->setColour(juce::Slider::textBoxTextColourId,juce::Colour(0xffe8e5d8));k->setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);k->setColour(juce::Slider::thumbColourId,juce::Colour(0xffd0d4bd));k->setColour(juce::Slider::trackColourId,juce::Colour(0xff819475));settingsPanel.addAndMakeVisible(k);}
    calibration.setName("Input calibration level");calibration.setTextValueSuffix(" dBu");slim.setName("Slim");
    sliderLinks.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,"inputCalibration",calibration));
    sliderLinks.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,"slim",slim));
    for (size_t i = 0; i < noiseControls.size(); ++i) {
        auto& slider = noiseControls[i];
        const auto& spec = rig::noiseParameters[i];
        slider.setName("Noise " + juce::String(spec.label));
        slider.setComponentID(spec.id);
        slider.setTooltip(spec.tooltip);
        slider.setSliderStyle(juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 59, 21);
        if (*spec.unit != '\0') slider.setTextValueSuffix(" " + juce::String(spec.unit));
        slider.setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xffe8e5d8));
        slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        slider.setColour(juce::Slider::thumbColourId, juce::Colour(0xffd0d4bd));
        slider.setColour(juce::Slider::trackColourId, juce::Colour(0xff819475));
        settingsPanel.addAndMakeVisible(slider);
        sliderLinks.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state, spec.id, slider));
    }
    for(size_t i=0;i<attackDecayControls.size();++i){
        auto& slider=attackDecayControls[i];
        const auto& spec=rig::attackDecayParameters[i];
        slider.setName("Attack Decay " + juce::String(spec.label));
        slider.setComponentID(spec.id);
        slider.setSliderStyle(juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle(juce::Slider::TextBoxRight,false,64,22);
        slider.setColour(juce::Slider::textBoxTextColourId,juce::Colour(0xffe8e5d8));
        slider.setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);
        slider.setColour(juce::Slider::thumbColourId,juce::Colour(0xffd0d4bd));
        slider.setColour(juce::Slider::trackColourId,juce::Colour(0xff819475));
        settingsPanel.addChildComponent(slider);
        sliderLinks.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,spec.id,slider));
    }
    outputMode.setName("Output mode");outputMode.addItemList({"Raw","Normalized","Calibrated"},1);
    offsetMenu.setName("Offset");for(int i=0;i<5;++i)offsetMenu.addItem(juce::String::fromUTF8(rig::offsetNames[size_t(i)]),i+1);
    for(auto* box:{&outputMode,&offsetMenu}){box->setColour(juce::ComboBox::backgroundColourId,juce::Colour(0xff101513));box->setColour(juce::ComboBox::textColourId,juce::Colour(0xffe8e5d8));box->setColour(juce::ComboBox::outlineColourId,juce::Colour(0xff626e62));box->setLookAndFeel(this);if(box==&outputMode)settingsPanel.addAndMakeVisible(box);else addAndMakeVisible(box);}
    modeLink=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.state,"outputMode",outputMode);
    offsetLink=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.state,"tunerOffset",offsetMenu);
    reverb.textFromValueFunction=[](double value){return juce::String(value,1);};reverb.updateText();
    setSize(560,370);setResizable(false,false);
    timerCallback();startTimerHz(20);
}
EasyRigEditor::~EasyRigEditor(){stopTimer();reverb.setLookAndFeel(nullptr);noise.setLookAndFeel(nullptr);whisper.setLookAndFeel(nullptr);for(auto& k:gatewayKnobs)k.setLookAndFeel(nullptr);for(auto& b:fileButtons)b.setLookAndFeel(nullptr);namButton.setLookAndFeel(nullptr);irButton.setLookAndFeel(nullptr);settingsButton.setLookAndFeel(nullptr);offsetMenu.setLookAndFeel(nullptr);outputMode.setLookAndFeel(nullptr);}
void EasyRigEditor::resized(){
    settingsButton.setBounds(480,11,62,23);
    namButton.setBounds(112,46,405,26);irButton.setBounds(112,78,405,26);
    for(int row=0;row<2;++row){const int y=46+row*32;fileButtons[size_t(row*4)].setBounds(48,y,22,26);fileButtons[size_t(row*4+1)].setBounds(71,y,19,26);fileButtons[size_t(row*4+2)].setBounds(91,y,19,26);fileButtons[size_t(row*4+3)].setBounds(520,y,25,26);}
    for(int i=0;i<6;++i)gatewayKnobs[size_t(i)].setBounds(8+i*78,129,76,85);
    noise.setBounds(229,8,30,30);reverb.setBounds(476,129,76,85);
    whisper.setBounds(318,8,30,30);
    attackDecayToggle.setBounds(12,219,70,22);
    gateToggle.setBounds(89,219,112,22);eqToggle.setBounds(256,219,62,22);irToggle.setBounds(10,81,38,22);
    offsetMenu.setBounds(388,282,144,23);muteButton.setBounds(387,311,148,23);
    settingsPanel.setBounds(20,106,520,252);
    attackDecayPageButton.setBounds(389,10,112,23);
    outputMode.setBounds(153,43,348,24);calToggle.setBounds(12,77,141,25);calibration.setBounds(153,77,348,25);slim.setBounds(153,112,348,25);
    for (size_t i = 0; i < noiseControls.size(); ++i) {
        auto label = noiseLabelBounds(i);
        noiseControls[i].setBounds(label.getRight(), label.getY(), 171, label.getHeight());
    }
    for(size_t i=0;i<attackDecayControls.size();++i){
        const auto label=attackDecayLabelBounds(i);
        attackDecayControls[i].setBounds(label.getRight(),label.getY(),360,label.getHeight());
    }
}

void EasyRigEditor::showAttackDecaySettings(bool show){
    settingsPanel.showingAttackDecay=show;
    attackDecayPageButton.setButtonText(show ? "General" : "Attack Decay");
    outputMode.setVisible(!show);
    calToggle.setVisible(!show);
    calibration.setVisible(!show);
    slim.setVisible(!show);
    for(auto& control:noiseControls)control.setVisible(!show);
    for(auto& control:attackDecayControls)control.setVisible(show);
    settingsPanel.repaint();
}
void EasyRigEditor::choose(bool nam){
    chooser=std::make_unique<juce::FileChooser>(nam?"Choose NAM model":"Choose cabinet IR",processor.selectedFile(nam),nam?"*.nam":"*.wav");
    juce::Component::SafePointer<EasyRigEditor> self(this);
    chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[self,nam](const auto& c){
        if(self&&c.getResult().existsAsFile())self->processor.chooseFile(nam,c.getResult());
    });
}
void EasyRigEditor::fileMenu(bool nam){
    const auto files=processor.siblingFiles(nam);if(files.isEmpty()){choose(nam);return;}
    juce::PopupMenu menu;const auto selected=processor.selectedFile(nam);
    for(int i=0;i<files.size();++i)menu.addItem(i+1,files[i].getFileName(),true,files[i]==selected);
    juce::Component::SafePointer<EasyRigEditor> self(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(nam?&namButton:&irButton),[self,files,nam](int result){if(self&&result>0&&result<=files.size()){self->processor.chooseFile(nam,files[result-1]);self->refreshBrowsers();}});
}
void EasyRigEditor::refreshBrowsers(){
    for(int row=0;row<2;++row){const bool nam=row==0;auto file=processor.selectedFile(nam);auto& label=nam?namButton:irButton;auto text=file.getFileName();
        const bool rejected=status==(nam?"NAM":"IR");
        if(rejected)text=juce::String("Load failed  |  ")+(text.isEmpty()?"Choose file":text);
        else if(status=="Relink" && !text.isEmpty() && !file.existsAsFile())text="Relink  |  "+text;
        label.setTooltip(text);if(text.length()>48)text=text.substring(0,23)+"..."+text.substring(text.length()-22);
        label.setButtonText(text.isEmpty()?(nam?"Select model...":"Select IR..."):text);
        const bool canStep=processor.siblingFiles(nam).size()>1;fileButtons[size_t(row*4+1)].setEnabled(canStep);fileButtons[size_t(row*4+2)].setEnabled(canStep);fileButtons[size_t(row*4+3)].setEnabled(file!=juce::File{});
    }
    lastNamPath=processor.selectedFile(true).getFullPathName();lastIrPath=processor.selectedFile(false).getFullPathName();
}
void EasyRigEditor::timerCallback(){
    const auto previous=status; status=processor.statusText();
    if(previous!=status||browserTick++%20==0||lastNamPath!=processor.selectedFile(true).getFullPathName()||lastIrPath!=processor.selectedFile(false).getFullPathName())refreshBrowsers();
    calToggle.setEnabled(processor.modelHasInputCalibration.load());calibration.setEnabled(processor.modelHasInputCalibration.load());
    outputMode.setItemEnabled(3,processor.modelHasOutputCalibration.load());slim.setEnabled(processor.modelHasSlim.load());
    inPeak=std::max(processor.inputMeter.load(),inPeak*.8f);outPeak=std::max(processor.outputMeter.load(),outPeak*.8f);
    const float hz=processor.tuner.frequency.load(),confidence=processor.tuner.confidence.load();
    if(hz>30&&confidence>.8){
        const auto target=rig::nearestTarget(hz,processor.offsetPreset());const int nearest=target.midi;
        static const char* names[]={"C","C♯","D","D♯","E","F","F♯","G","G♯","A","A♯","B"};
        note=juce::String::fromUTF8(names[(nearest%12+12)%12])+juce::String(nearest/12-1);
        cents=float(target.cents);
        frequencyText=juce::String(hz,1)+" Hz";
        centText=(cents>=0?"+":"")+juce::String(cents,1)+" cents";
        tuneStatus=std::abs(cents)<3?"IN TUNE":(cents<0?"FLAT":"SHARP");
    }else{note=juce::String::fromUTF8("—");cents=0;frequencyText=juce::String::fromUTF8("— Hz");centText="Play a string";tuneStatus="WAITING";}
    repaint();
}
void EasyRigEditor::paint(juce::Graphics& g){
    const bool active=note!=juce::String::fromUTF8("—");const bool inTune=active&&std::abs(cents)<3;
    const auto accent=inTune?juce::Colour(0xffb9f2aa):juce::Colour(0xffffd18a);
    g.fillAll(juce::Colour(0xff383a39));g.setColour(juce::Colour(0xffb9b9ad));g.drawRoundedRectangle(3,3,554,364,6,1.6f);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff202323),0,8,juce::Colour(0xff101313),0,362,false));g.fillRoundedRectangle(7,7,546,356,3);
    g.setColour(juce::Colour(0xffefede3));g.setFont(juce::FontOptions("Helvetica Neue",24,juce::Font::italic));g.drawText(processor.getName(),17,8,185,30,juce::Justification::left);
    g.setColour(juce::Colour(0xff687168));g.drawLine(17,40,543,40,.65f);g.drawLine(17,246,543,246,.65f);
    g.setFont(juce::FontOptions(12,juce::Font::bold));g.setColour(juce::Colour(0xffeeece3));g.drawText("NAM",13,46,34,26,juce::Justification::left);
    g.setFont(juce::FontOptions(10));g.setColour(juce::Colour(0xffd7d9ce));g.drawText("Noise",191,12,37,20,juce::Justification::right);
    g.drawText("Whisper", 267, 12, 49, 20, juce::Justification::right);
    const char* labels[]={"Input","Threshold","Bass","Middle","Treble","Output","Reverb"};
    g.setFont(juce::FontOptions(12,juce::Font::bold));g.setColour(juce::Colour(0xffeeece3));
    for(int i=0;i<7;++i)g.drawText(labels[i],8+i*78,111,76,19,juce::Justification::centred);
    for(int i=0;i<2;++i){const float peak=i==0?inPeak:outPeak;const float level=juce::jlimit(0.f,1.f,(20*std::log10(std::max(peak,1e-6f))+60)/60);const float x=i==0?17.f:407.f;
        g.setColour(juce::Colour(0xff070b08));g.fillRoundedRectangle(x,216,59,3,1.5f);g.setColour(peak>1?juce::Colour(0xffeb8b6d):juce::Colour(0xffb9d7a3));g.fillRoundedRectangle(x,216,59*level,3,1.5f);}
    // Tuner: one large note, a separate cent readout, and a high-contrast needle.
    g.setColour(juce::Colour(0xff070d09));g.fillRoundedRectangle(18,254,524,104,5);
    g.setColour(juce::Colour(0xff5b6b5c));g.drawRoundedRectangle(18.5f,254.5f,523,103,5,1);
    g.setColour(active?(inTune?juce::Colour(0xffc1f4b2):juce::Colour(0xfff0efe4)):juce::Colour(0xffa9b3aa));
    g.setFont(juce::FontOptions(50,juce::Font::bold));g.drawText(note,26,258,113,61,juce::Justification::centred);
    g.setColour(juce::Colour(0xffd7e2d5));g.setFont(juce::FontOptions(13));g.drawText(frequencyText,27,322,112,22,juce::Justification::centred);
    g.setColour(active?accent:juce::Colour(0xffabb6ac));g.setFont(juce::FontOptions(active?23.f:14.f,juce::Font::bold));g.drawText(centText,139,260,235,31,juce::Justification::centred);
    constexpr float zero=257.5f,scale=1.95f;
    g.setColour(juce::Colour(0xff9ee6a0).withAlpha(.18f));g.fillRoundedRectangle(zero-3*scale,294,6*scale,29,2);
    g.setColour(juce::Colour(0xffb5bfb3));g.drawLine(160,309,355,309,1.2f);
    for(int tick=-50;tick<=50;tick+=5){const float x=zero+tick*scale;const float h=tick%25==0?13.f:(tick%10==0?8.f:4.f);g.setColour(tick==0?juce::Colour(0xffe1f9d9):juce::Colour(0xff81917f));g.drawLine(x,309-h*.5f,x,309+h*.5f,tick==0?1.8f:1.f);}
    const char* values[]={"-50","-25","0","+25","+50"};g.setFont(juce::FontOptions(9.5f));g.setColour(juce::Colour(0xffc1cbbf));
    for(int i=0;i<5;++i)g.drawText(values[i],int(145+i*48.75f),322,30,16,juce::Justification::centred);
    if(active){const float x=zero+std::clamp(cents,-50.f,50.f)*scale;
        g.setColour(accent);juce::Path needle;needle.addTriangle(x-5,294,x+5,294,x,303);g.fillPath(needle);g.drawLine(x,302,x,316,2.4f);}
    g.setColour(active?accent:juce::Colour(0xff859185));g.setFont(juce::FontOptions(10,juce::Font::bold));g.drawText(tuneStatus,143,340,229,15,juce::Justification::centred);
    g.setColour(juce::Colour(0xffb9c6b8));g.drawLine(379,264,379,347,.6f);
    g.setColour(juce::Colour(0xffe3e9df));g.setFont(juce::FontOptions(10));g.drawText("Offset",389,262,143,18,juce::Justification::left);
    g.setColour(juce::Colour(0xffb3bfb0));g.drawText("A4 = 440 Hz",389,337,143,16,juce::Justification::left);
}
juce::Font EasyRigEditor::getComboBoxFont(juce::ComboBox&){return juce::Font(juce::FontOptions(12.5f));}
void EasyRigEditor::drawButtonText(juce::Graphics& g,juce::TextButton& b,bool,bool){
    const auto name=b.getName();g.setColour(b.findColour(juce::TextButton::textColourOffId).withMultipliedAlpha(b.isEnabled()?1.f:.3f));
    const float cx=b.getWidth()*.5f,cy=b.getHeight()*.5f;juce::Path p;
    if(name.startsWith("Previous")||name.startsWith("Next")){float sign=name.startsWith("Previous")?-1.f:1.f;p.startNewSubPath(cx-sign*2.5f,cy-5);p.lineTo(cx+sign*2.5f,cy);p.lineTo(cx-sign*2.5f,cy+5);g.strokePath(p,juce::PathStrokeType(1.5f));}
    else if(name.startsWith("Open")){p.startNewSubPath(cx-7,cy+5);p.lineTo(cx-7,cy-5);p.lineTo(cx-2,cy-5);p.lineTo(cx,cy-2);p.lineTo(cx+7,cy-2);p.lineTo(cx+7,cy+5);p.closeSubPath();g.strokePath(p,juce::PathStrokeType(1.3f));}
    else if(name.startsWith("Clear")){g.drawLine(cx-4,cy-4,cx+4,cy+4,1.4f);g.drawLine(cx-4,cy+4,cx+4,cy-4,1.4f);}
    else{g.setFont(juce::FontOptions(12));g.drawText(b.getButtonText(),b.getLocalBounds().reduced(4,0),juce::Justification::centred);}
}
void EasyRigEditor::drawRotarySlider(juce::Graphics& g,int x,int y,int w,int h,float pos,float start,float end,juce::Slider& slider){
    const float cx=float(x)+float(w)*.5f,cy=float(y)+float(h)*.5f,r=float(std::min(w,h))*.42f;
    const float sweep=end-start,rotation=(pos-.5f)*sweep;
    g.setColour(juce::Colours::black.withAlpha(.8f));g.fillEllipse(cx-r+1,cy-r+2.5f,2*r,2*r);
    // Original vector artwork: black numbered skirt, fluted grip, silver cap.
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff313331),cx,cy-r,juce::Colour(0xff060706),cx,cy+r,false));g.fillEllipse(cx-r,cy-r,2*r,2*r);
    g.setColour(juce::Colour(0xff70766f));g.drawEllipse(cx-r,cy-r,2*r,2*r,.75f);
    g.setColour(juce::Colour(0xff0b0c0b));g.drawEllipse(cx-r*.93f,cy-r*.93f,1.86f*r,1.86f*r,.7f);
    const bool smallKnob = &slider == &noise || &slider == &whisper;
    for(int n=0;n<=10&&!smallKnob;++n){const float a=(.5f-float(n)/10.f)*sweep+rotation;
        juce::Graphics::ScopedSaveState save(g);g.addTransform(juce::AffineTransform::rotation(a,cx,cy));
        g.setColour(juce::Colour(0xffeeeae1));g.setFont(juce::FontOptions(7.9f,juce::Font::bold));
        g.drawText(juce::String(n),juce::Rectangle<float>(cx-6,cy-r*.84f-4,12,8),juce::Justification::centred);
    }
    juce::Path grip;
    for(int i=0;i<144;++i){const float a=float(i)*juce::MathConstants<float>::twoPi/144+rotation;
        const float radius=r*(i%4<2?.64f:.68f),px=cx+std::sin(a)*radius,py=cy-std::cos(a)*radius;
        if(i==0)grip.startNewSubPath(px,py);else grip.lineTo(px,py);
    }grip.closeSubPath();
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff454943),cx-r*.5f,cy-r*.6f,juce::Colour(0xff0b0d0b),cx+r*.6f,cy+r*.7f,false));g.fillPath(grip);
    g.setColour(juce::Colour(0xff737a70).withAlpha(.65f));g.strokePath(grip,juce::PathStrokeType(.65f));
    const float cap=r*.43f;
    g.setColour(juce::Colour(0xff020302));g.fillEllipse(cx-cap-1,cy-cap-1,cap*2+2,cap*2+2);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff0f0ea),cx-cap*.6f,cy-cap,juce::Colour(0xff7b827d),cx+cap*.7f,cy+cap,false));g.fillEllipse(cx-cap,cy-cap,cap*2,cap*2);
    for(int i=1;i<8;++i){const float cr=cap*float(i)/8;g.setColour(juce::Colour(0xff5c625e).withAlpha(.13f));g.drawEllipse(cx-cr,cy-cr,cr*2,cr*2,.45f);}
    g.setColour(juce::Colour(0xfff4f4eb).withAlpha(.7f));g.drawEllipse(cx-cap+.4f,cy-cap+.4f,cap*2-.8f,cap*2-.8f,.6f);
    g.setColour(juce::Colour(0xffece8dc));
    if(smallKnob){
        const float angle=start+pos*sweep;
        g.drawLine(cx+std::sin(angle)*r*.53f,cy-std::cos(angle)*r*.53f,cx+std::sin(angle)*r*.87f,cy-std::cos(angle)*r*.87f,1.6f);
    }else{juce::Path pointer;pointer.addTriangle(cx-2,cy-r-5,cx+2,cy-r-5,cx,cy-r-1.5f);g.fillPath(pointer);}
}
