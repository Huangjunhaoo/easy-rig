// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Processor.h"
class RigSettingsPanel final:public juce::Component {
public:
    void paint(juce::Graphics&)override;
    bool showingAttackDecay=false;
};
class EasyRigEditor final:public juce::AudioProcessorEditor,private juce::LookAndFeel_V4,private juce::Timer{
public:
    explicit EasyRigEditor(EasyRigProcessor&);
    ~EasyRigEditor()override;
    void paint(juce::Graphics&)override;
    void resized()override;
private:
    void timerCallback()override;
    void choose(bool nam);
    void fileMenu(bool nam);
    void refreshBrowsers();
    void showAttackDecaySettings(bool show);
    void drawRotarySlider(juce::Graphics&,int,int,int,int,float,float,float,juce::Slider&)override;
    void drawButtonText(juce::Graphics&,juce::TextButton&,bool,bool)override;
    juce::Font getComboBoxFont(juce::ComboBox&)override;
    EasyRigProcessor& processor;
    juce::TextButton namButton,irButton;
    std::array<juce::TextButton,8> fileButtons;
    juce::TextButton settingsButton{"Settings"};
    RigSettingsPanel settingsPanel;
    juce::TextButton attackDecayPageButton{"Attack Decay"};
    juce::ToggleButton attackDecayToggle{"Swell"};
    juce::TooltipWindow tooltip{this,650};
    juce::String lastNamPath,lastIrPath;
    int browserTick=0;
    juce::ToggleButton muteButton{"Tune / Mute"};
    juce::Slider reverb;
    juce::Slider noise,whisper;
    std::array<juce::Slider,6> gatewayKnobs;
    juce::ToggleButton gateToggle{"Noise Gate"},eqToggle{"EQ"},irToggle{"IR"},calToggle{"Input calibration"};
    juce::Slider calibration,slim;
    std::array<juce::Slider, rig::noiseParameters.size()> noiseControls;
    std::array<juce::Slider, rig::attackDecayParameters.size()> attackDecayControls;
    juce::ComboBox outputMode,offsetMenu;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderLinks;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonLinks;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeLink,offsetLink;
    juce::AudioProcessorValueTreeState::SliderAttachment reverbAttachment;
    juce::AudioProcessorValueTreeState::ButtonAttachment muteAttachment;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String note=juce::String::fromUTF8("—"),frequencyText=juce::String::fromUTF8("— Hz"),centText="Play a string",tuneStatus="WAITING",status;
    float cents=0;
    float inPeak=0,outPeak=0;
};
