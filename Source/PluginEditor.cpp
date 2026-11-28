#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
const juce::Colour bg      { 0xff0b1118 };
const juce::Colour panel   { 0xff142130 };
const juce::Colour edge    { 0xff2a3a4c };
const juce::Colour accent  { 0xff0076b6 };
const juce::Colour textCol { 0xffe8e8ee };
const juce::Colour dim     { 0xffb0b7bc };
const juce::Colour good    { 0xff4cd07d };
const juce::Colour bad     { 0xffff5c5c };

const char* kNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

juce::String noteName (int midi)
{
    if (midi < 0) return "--";
    return juce::String (kNames[((midi % 12) + 12) % 12]) + juce::String (midi / 12 - 1);
}
}

ClearEditor::ClearEditor (ClearProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    lnf.setColour (juce::Slider::rotarySliderFillColourId, accent);
    lnf.setColour (juce::Slider::rotarySliderOutlineColourId, edge);
    lnf.setColour (juce::Slider::thumbColourId, textCol);
    lnf.setColour (juce::Slider::trackColourId, accent);
    lnf.setColour (juce::Slider::backgroundColourId, edge);
    lnf.setColour (juce::Slider::textBoxTextColourId, textCol);
    lnf.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    lnf.setColour (juce::Label::textColourId, dim);
    lnf.setColour (juce::ComboBox::backgroundColourId, panel);
    lnf.setColour (juce::ComboBox::outlineColourId, edge);
    lnf.setColour (juce::ComboBox::textColourId, textCol);
    lnf.setColour (juce::ComboBox::arrowColourId, accent);
    lnf.setColour (juce::ToggleButton::textColourId, textCol);
    lnf.setColour (juce::ToggleButton::tickColourId, accent);
    lnf.setColour (juce::PopupMenu::backgroundColourId, panel);
    lnf.setColour (juce::PopupMenu::highlightedBackgroundColourId, accent);
    setLookAndFeel (&lnf);

    setupKnob (depth,    "depth",    "CLEAR AMOUNT");
    setupKnob (thresh,   "thresh",   "SENSITIVITY");
    setupKnob (focus,    "focus",    "FOCUS");
    setupKnob (attack,   "attack",   "ATTACK");
    setupKnob (release,  "release",  "RELEASE");
    setupKnob (manualHz, "manualHz", "MANUAL FREQ");
    setupKnob (duck,     "duck",     "DUCK AMOUNT");
    setupKnob (duckRel,  "duckRel",  "DUCK RELEASE");
    setupKnob (drive,    "drive",    "SATURATION");
    setupKnob (lowCut,   "lowCut",   "LOW CUT");

    setupCombo (role,  roleAttach,  "role");
    setupCombo (mode,  modeAttach,  "mode");
    setupCombo (key,   keyAttach,   "key");
    setupCombo (scale, scaleAttach, "scale");

    addAndMakeVisible (harmonic);
    harmonicAttach = std::make_unique<ButtonAttachment> (proc.apvts, "harmonic", harmonic);
    addAndMakeVisible (monoOn);
    monoOnAttach = std::make_unique<ButtonAttachment> (proc.apvts, "monoOn", monoOn);

    monoHz.setSliderStyle (juce::Slider::LinearHorizontal);
    monoHz.setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 20);
    addAndMakeVisible (monoHz);
    monoHzAttach = std::make_unique<SliderAttachment> (proc.apvts, "monoHz", monoHz);

    logo = juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);
    setSize (720, 500);
    updateRoleVisibility();
    startTimerHz (30);
}

ClearEditor::~ClearEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ClearEditor::setupKnob (Knob& k, const juce::String& paramId, const juce::String& name)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    addAndMakeVisible (k.slider);
    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    addAndMakeVisible (k.label);
    k.attach = std::make_unique<SliderAttachment> (proc.apvts, paramId, k.slider);
}

void ClearEditor::setupCombo (juce::ComboBox& box, std::unique_ptr<ComboAttachment>& att, const juce::String& paramId)
{
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        box.addItemList (choice->choices, 1);
    addAndMakeVisible (box);
    att = std::make_unique<ComboAttachment> (proc.apvts, paramId, box);
}

int ClearEditor::currentRole() const
{
    return juce::jlimit (0, 2, (int) std::lround (proc.apvts.getRawParameterValue ("role")->load()));
}

void ClearEditor::updateRoleVisibility()
{
    const int r = currentRole();
    if (r == shownRole) return;
    shownRole = r;

    for (auto* k : { &depth, &thresh, &focus, &attack, &release, &manualHz, &duck, &duckRel, &drive, &lowCut })
        k->setVisible (false);

    const bool bass = r == 0, eight = r == 1, other = r == 2;
    for (auto* k : { &depth, &focus, &release, &manualHz }) k->setVisible (bass);
    thresh.setVisible (bass || eight);
    attack.setVisible (bass || eight);
    for (auto* k : { &duck, &duckRel, &drive }) k->setVisible (eight);
    lowCut.setVisible (other);
    mode.setVisible (bass);
    harmonic.setVisible (bass);

    resized();
    repaint();
}

void ClearEditor::timerCallback()
{
    updateRoleVisibility();
    shownHz     = proc.engine.detected.load();
    shownAmount = proc.engine.amountDb.load();
    shownLevel  = proc.engine.level.load();
    shownSc     = proc.sidechainOn.load();
    manualHz.slider.setEnabled (mode.getSelectedItemIndex() == 1);
    repaint (display);
}

void ClearEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    const int r = currentRole();

    // header
    g.setFont (juce::FontOptions (24.0f, juce::Font::bold));
    g.setColour (dim);
    if (logo.isValid())
        g.drawImage (logo, juce::Rectangle<float> (16.0f, 20.0f, 72.0f, 72.0f), juce::RectanglePlacement::centred);
    g.drawText ("OUTCOLD", 100, 41, 120, 30, juce::Justification::left);
    g.setColour (textCol);
    g.drawText ("808", 218, 41, 60, 30, juce::Justification::left);
    g.setColour (accent);
    g.drawText ("CLEAR", 268, 41, 120, 30, juce::Justification::left);
    g.setColour (dim);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("ROLE", role.getX() - 44, role.getY(), 40, role.getHeight(), juce::Justification::right);

    // display panel
    g.setColour (panel);
    g.fillRoundedRectangle (display.toFloat(), 10.0f);
    auto inner = display.reduced (18, 12);
    auto left = inner.removeFromLeft (inner.getWidth() / 2);

    if (r == 2) // Other: low cut
    {
        const float lc = proc.apvts.getRawParameterValue ("lowCut")->load();
        g.setColour (dim);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText ("LOW CUT", left.removeFromTop (16), juce::Justification::left);
        g.setColour (textCol);
        g.setFont (juce::FontOptions (40.0f, juce::Font::bold));
        g.drawText (juce::String (juce::roundToInt (lc)) + " Hz", left.removeFromTop (46), juce::Justification::left);
        g.setColour (dim);
        g.setFont (juce::FontOptions (13.0f));
        g.drawFittedText ("Put this on pads, vocals, synths and FX so they\nstay out of the 808 and bass.", inner, juce::Justification::topLeft, 3);
        return;
    }

    // 808 note + key check (Bass and 808 roles)
    const auto note = clear::noteFromHz (shownHz);
    g.setColour (dim);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("808 NOTE", left.removeFromTop (16), juce::Justification::left);
    g.setColour (textCol);
    g.setFont (juce::FontOptions (40.0f, juce::Font::bold));
    g.drawText (noteName (note.midi), left.removeFromTop (46), juce::Justification::left);

    g.setFont (juce::FontOptions (13.0f));
    if (note.midi < 0)
    {
        g.setColour (dim);
        g.drawText ("listening...", left.removeFromTop (18), juce::Justification::left);
    }
    else
    {
        g.setColour (dim);
        juce::String tune = juce::String (shownHz, 1) + " Hz";
        const int cents = juce::roundToInt (note.cents);
        if (std::abs (cents) > 15)
        {
            g.setColour (bad);
            tune << "  " << (cents > 0 ? "+" : "") << cents << " cents out of tune";
        }
        g.drawText (tune, left.removeFromTop (18), juce::Justification::left);

        const int keyIdx = key.getSelectedItemIndex();
        if (keyIdx > 0)
        {
            const bool minor = scale.getSelectedItemIndex() == 0;
            const bool in = clear::noteInKey (note.midi, keyIdx - 1, minor);
            g.setColour (in ? good : bad);
            g.drawText (in ? "In key" : juce::String ("Not in ") + kNames[keyIdx - 1] + (minor ? " minor" : " major"),
                        left.removeFromTop (18), juce::Justification::left);
        }
        else
        {
            g.setColour (dim);
            g.drawText ("Pick your song's key below to check it", left.removeFromTop (18), juce::Justification::left);
        }
    }

    // meter
    g.setColour (dim);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText (r == 0 ? "CLEARING BASS" : "DUCKING FOR KICK", inner.removeFromTop (16), juce::Justification::left);
    auto bar = inner.removeFromTop (22).toFloat();
    g.setColour (juce::Colour (0xff1d2d3f));
    g.fillRoundedRectangle (bar, 5.0f);
    g.setColour (accent);
    g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, shownAmount / 24.0f)), 5.0f);
    inner.removeFromTop (4);
    g.setColour (textCol);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText ("-" + juce::String (shownAmount, 1) + " dB", inner.removeFromTop (18), juce::Justification::left);

    // sidechain status
    const juce::String what = r == 0 ? "808" : "kick";
    juce::String status; juce::Colour c = good;
    if (! shownSc)                { status = "Sidechain not connected - route your " + what + " to it"; c = bad; }
    else if (shownLevel < -80.0f) { status = "Waiting for " + what + " on sidechain"; c = dim; }
    else                          { status = what + " detected on sidechain"; }
    g.setColour (c);
    g.setFont (juce::FontOptions (12.0f));
    g.drawFittedText (status, inner.removeFromTop (34), juce::Justification::topLeft, 2);
}

void ClearEditor::resized()
{
    auto r = getLocalBounds().reduced (20);
    auto header = r.removeFromTop (72);
    role.setBounds (header.removeFromRight (220).withSizeKeepingCentre (220, 28));
    r.removeFromTop (6);

    display = r.removeFromTop (140);
    r.removeFromTop (14);

    // knobs: lay out whichever are visible for this role, 6 slots wide
    auto row = r.removeFromTop (130);
    const int w = row.getWidth() / 6;
    for (auto* k : { &depth, &duck, &thresh, &focus, &attack, &release, &duckRel, &drive, &manualHz, &lowCut })
    {
        if (! k->slider.isVisible()) continue;
        auto cell = row.removeFromLeft (w);
        k->label.setBounds (cell.removeFromTop (18));
        k->slider.setBounds (cell.reduced (4, 0));
    }

    r.removeFromTop (12);
    auto roleRow = r.removeFromTop (28);
    mode.setBounds (roleRow.removeFromLeft (200));
    roleRow.removeFromLeft (20);
    harmonic.setBounds (roleRow.removeFromLeft (240));

    r.removeFromTop (12);
    auto global = r.removeFromTop (28);
    monoOn.setBounds (global.removeFromLeft (150));
    monoHz.setBounds (global.removeFromLeft (230));
    global.removeFromLeft (20);
    key.setBounds (global.removeFromLeft (120));
    global.removeFromLeft (10);
    scale.setBounds (global.removeFromLeft (110));
}
