#pragma once

#include <JuceHeader.h>
#include "Core.h"

class ClearProcessor : public juce::AudioProcessor
{
public:
    ClearProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "OutCold 808 Clear"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;
    clear::Engine engine;
    std::atomic<bool> sidechainOn { false };

private:
    std::atomic<float>* depth = nullptr;
    std::atomic<float>* thresh = nullptr;
    std::atomic<float>* focus = nullptr;
    std::atomic<float>* attack = nullptr;
    std::atomic<float>* release = nullptr;
    std::atomic<float>* mode = nullptr;
    std::atomic<float>* manualHz = nullptr;
    std::atomic<float>* harmonic = nullptr;
    std::atomic<float>* role = nullptr;
    std::atomic<float>* duck = nullptr;
    std::atomic<float>* duckRel = nullptr;
    std::atomic<float>* drive = nullptr;
    std::atomic<float>* lowCut = nullptr;
    std::atomic<float>* monoOn = nullptr;
    std::atomic<float>* monoHz = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClearProcessor)
};
