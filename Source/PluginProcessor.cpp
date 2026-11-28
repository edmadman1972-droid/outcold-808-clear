#include "PluginProcessor.h"
#include "PluginEditor.h"

ClearProcessor::ClearProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",           juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output",          juce::AudioChannelSet::stereo(), true)
                          .withInput  ("Sidechain (808)", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    depth    = apvts.getRawParameterValue ("depth");
    thresh   = apvts.getRawParameterValue ("thresh");
    focus    = apvts.getRawParameterValue ("focus");
    attack   = apvts.getRawParameterValue ("attack");
    release  = apvts.getRawParameterValue ("release");
    mode     = apvts.getRawParameterValue ("mode");
    manualHz = apvts.getRawParameterValue ("manualHz");
    harmonic = apvts.getRawParameterValue ("harmonic");
    role     = apvts.getRawParameterValue ("role");
    duck     = apvts.getRawParameterValue ("duck");
    duckRel  = apvts.getRawParameterValue ("duckRel");
    drive    = apvts.getRawParameterValue ("drive");
    lowCut   = apvts.getRawParameterValue ("lowCut");
    monoOn   = apvts.getRawParameterValue ("monoOn");
    monoHz   = apvts.getRawParameterValue ("monoHz");
}

juce::AudioProcessorValueTreeState::ParameterLayout ClearProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    auto db = AudioParameterFloatAttributes().withLabel ("dB");
    auto ms = AudioParameterFloatAttributes().withLabel ("ms");
    auto hz = AudioParameterFloatAttributes().withLabel ("Hz");

    auto pct = AudioParameterFloatAttributes().withLabel ("%");

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "role", 1 }, "Role",
                                                   StringArray { "Bass (clear for 808)", "808 (duck for kick)", "Other (low cut)" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "depth", 1 },  "Clear Amount", NormalisableRange<float> (0.0f, 24.0f, 0.1f), 9.0f, db));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "thresh", 1 }, "Sensitivity",  NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -30.0f, db));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "focus", 1 },  "Focus",        NormalisableRange<float> (0.5f, 8.0f, 0.01f, 0.5f), 2.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "attack", 1 }, "Attack",       NormalisableRange<float> (0.5f, 50.0f, 0.1f, 0.4f), 3.0f, ms));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "release", 1 },"Release",      NormalisableRange<float> (20.0f, 800.0f, 1.0f, 0.4f), 150.0f, ms));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 },  "Frequency Mode", StringArray { "Auto (follow 808)", "Manual" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "manualHz", 1 }, "Manual Freq", NormalisableRange<float> (25.0f, 250.0f, 0.1f, 0.5f), 55.0f, hz));
    l.add (std::make_unique<AudioParameterBool>  (ParameterID { "harmonic", 1 }, "Clear 2nd Harmonic", true));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "duck", 1 },    "Duck Amount",  NormalisableRange<float> (0.0f, 24.0f, 0.1f), 6.0f, db));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "duckRel", 1 }, "Duck Release", NormalisableRange<float> (10.0f, 500.0f, 1.0f, 0.4f), 90.0f, ms));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "drive", 1 },   "Saturation",   NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "lowCut", 1 },  "Low Cut",      NormalisableRange<float> (20.0f, 400.0f, 0.1f, 0.4f), 100.0f, hz));
    l.add (std::make_unique<AudioParameterBool>  (ParameterID { "monoOn", 1 },  "Mono Lows", true));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "monoHz", 1 },  "Mono Below",   NormalisableRange<float> (40.0f, 250.0f, 1.0f, 0.5f), 120.0f, hz));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 },    "Song Key",
                                                   StringArray { "Key: off", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 },  "Scale", StringArray { "Minor", "Major" }, 0));
    return l;
}

void ClearProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
}

bool ClearProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.getMainInputChannelSet() != out)
        return false;

    if (layouts.inputBuses.size() > 1)
    {
        const auto& sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void ClearProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();

    auto mainBuf = getBusBuffer (buffer, true, 0);
    for (int ch = getMainBusNumInputChannels(); ch < getMainBusNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, n);

    const float* scPtrs[2] = { nullptr, nullptr };
    int numSc = 0;
    if (getBusCount (true) > 1)
        if (auto* bus = getBus (true, 1); bus != nullptr && bus->isEnabled())
        {
            auto scBuf = getBusBuffer (buffer, true, 1);
            numSc = juce::jmin (2, scBuf.getNumChannels());
            for (int c = 0; c < numSc; ++c)
                scPtrs[c] = scBuf.getReadPointer (c);
        }
    sidechainOn.store (numSc > 0);

    float* mainPtrs[2] = { nullptr, nullptr };
    const int numMain = juce::jmin (2, mainBuf.getNumChannels());
    for (int c = 0; c < numMain; ++c)
        mainPtrs[c] = mainBuf.getWritePointer (c);

    clear::Params p;
    p.depthDb   = depth->load();
    p.threshDb  = thresh->load();
    p.q         = focus->load();
    p.attackMs  = attack->load();
    p.releaseMs = release->load();
    p.autoFreq  = mode->load() < 0.5f;
    p.manualHz  = manualHz->load();
    p.harmonic  = harmonic->load() > 0.5f;
    p.role      = (clear::Role) juce::jlimit (0, 2, (int) std::lround (role->load()));
    p.duckDb    = duck->load();
    p.duckRelMs = duckRel->load();
    p.drive     = drive->load() * 0.01f;
    p.lowCutHz  = lowCut->load();
    p.monoOn    = monoOn->load() > 0.5f;
    p.monoHz    = monoHz->load();

    engine.process (mainPtrs, numMain, scPtrs, numSc, n, p);
}

juce::AudioProcessorEditor* ClearProcessor::createEditor() { return new ClearEditor (*this); }

void ClearProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void ClearProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ClearProcessor(); }
