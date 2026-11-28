#pragma once

#include "PluginProcessor.h"

class ClearEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ClearEditor (ClearProcessor&);
    ~ClearEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void timerCallback() override;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAttachment> attach;
        void setVisible (bool v) { slider.setVisible (v); label.setVisible (v); }
    };
    void setupKnob (Knob&, const juce::String& paramId, const juce::String& name);
    void setupCombo (juce::ComboBox&, std::unique_ptr<ComboAttachment>&, const juce::String& paramId);
    void updateRoleVisibility();
    int currentRole() const;

    ClearProcessor& proc;
    juce::LookAndFeel_V4 lnf;

    // Bass role
    Knob depth, thresh, focus, attack, release, manualHz;
    juce::ComboBox mode;
    juce::ToggleButton harmonic { "Also clear 2nd harmonic" };
    // 808 role
    Knob duck, duckRel, drive;
    // Other role
    Knob lowCut;
    // all roles
    juce::ComboBox role, key, scale;
    juce::ToggleButton monoOn { "Mono lows below" };
    juce::Slider monoHz;

    std::unique_ptr<ComboAttachment> modeAttach, roleAttach, keyAttach, scaleAttach;
    std::unique_ptr<ButtonAttachment> harmonicAttach, monoOnAttach;
    std::unique_ptr<SliderAttachment> monoHzAttach;

    juce::Image logo;
    juce::Rectangle<int> display;
    int shownRole = -1;
    float shownHz = 0.0f, shownAmount = 0.0f, shownLevel = -100.0f;
    bool shownSc = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClearEditor)
};
