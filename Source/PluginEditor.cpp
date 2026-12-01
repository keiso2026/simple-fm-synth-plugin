#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
SimpleFMSynthAudioProcessorEditor::SimpleFMSynthAudioProcessorEditor (SimpleFMSynthAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    // GUI title is the plugin name only (no developer name, per user
    // request 2026-11-30; manufacturer metadata is unchanged).
    titleLabel.setText ("Simple FM Synth", juce::dontSendNotification);
    titleLabel.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    titleLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (titleLabel);

    setupCombo (presetCombo, "Preset",
                { "Init", "E.Piano", "Bell", "FM Bass", "Glass Pad" });
    presetAttachment = std::make_unique<ComboBoxAttachment> (audioProcessor.apvts, "preset", presetCombo.box);

    setupCombo (voiceModeCombo, "Voice Mode", { "Poly", "Mono" });
    voiceModeAttachment = std::make_unique<ComboBoxAttachment> (audioProcessor.apvts, "voiceMode", voiceModeCombo.box);

    panicButton.setColour (juce::TextButton::buttonColourId, juce::Colours::darkred);
    panicButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    panicButton.onClick = [this] { audioProcessor.requestPanic(); };
    addAndMakeVisible (panicButton);

    // ---- Carrier ----
    carrierLabel.setText ("Carrier (sound source)", juce::dontSendNotification);
    carrierLabel.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    addAndMakeVisible (carrierLabel);

    setupCombo (carRatioCombo, "Ratio", ratioChoices());
    carRatioAttachment = std::make_unique<ComboBoxAttachment> (audioProcessor.apvts, "carRatio", carRatioCombo.box);

    setupKnob (carDetuneKnob, "Detune", " ct");
    carDetuneAttachment = std::make_unique<SliderAttachment> (audioProcessor.apvts, "carDetune", carDetuneKnob.slider);

    setupVerticalSlider (cAttack, "Attack");
    setupVerticalSlider (cDecay, "Decay");
    setupVerticalSlider (cSustain, "Sustain");
    setupVerticalSlider (cRelease, "Release");
    cAttackAttachment = std::make_unique<SliderAttachment> (audioProcessor.apvts, "cAttack", cAttack.slider);
    cDecayAttachment = std::make_unique<SliderAttachment> (audioProcessor.apvts, "cDecay", cDecay.slider);
    cSustainAttachment = std::make_unique<SliderAttachment> (audioProcessor.apvts, "cSustain", cSustain.slider);
    cReleaseAttachment = std::make_unique<SliderAttachment> (audioProcessor.apvts, "cRelease", cRelease.slider);

    // ---- Modulator ----
    modulatorLabel.setText ("Modulator (timbre)", juce::dontSendNotification);
    modulatorLabel.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    addAndMakeVisible (modulatorLabel);

    setupCombo (modRatioCombo, "Ratio", ratioChoices());
    modRatioAttachment = std::make_unique<ComboBoxAttachment> (audioProcessor.apvts, "modRatio", modRatioCombo.box);

    setupKnob (modDetuneKnob, "Detune", " ct");
    modDetuneAttachment = std::make_unique<SliderAttachment> (audioProcessor.apvts, "modDetune", modDetuneKnob.slider);

    setupVerticalSlider (mAttack, "Attack");
    setupVerticalSlider (mDecay, "Decay");
    setupVerticalSlider (mSustain, "Sustain");
    setupVerticalSlider (mRelease, "Release");
    mAttackAttachment = std::make_unique<SliderAttachment> (audioProcessor.apvts, "mAttack", mAttack.slider);
    mDecayAttachment = std::make_unique<SliderAttachment> (audioProcessor.apvts, "mDecay", mDecay.slider);
    mSustainAttachment = std::make_unique<SliderAttachment> (audioProcessor.apvts, "mSustain", mSustain.slider);
    mReleaseAttachment = std::make_unique<SliderAttachment> (audioProcessor.apvts, "mRelease", mRelease.slider);

    // ---- Bottom knobs ----
    bottomLabel.setText ("FM / Playing / Master", juce::dontSendNotification);
    bottomLabel.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    addAndMakeVisible (bottomLabel);

    setupKnob (modLevelKnob, "Mod Level", " %");
    modLevelAttachment = std::make_unique<SliderAttachment> (audioProcessor.apvts, "modLevel", modLevelKnob.slider);

    setupKnob (feedbackKnob, "Feedback", " %");
    feedbackAttachment = std::make_unique<SliderAttachment> (audioProcessor.apvts, "feedback", feedbackKnob.slider);

    setupKnob (velFMKnob, "Vel FM", " %");
    velFMAttachment = std::make_unique<SliderAttachment> (audioProcessor.apvts, "velFM", velFMKnob.slider);

    setupKnob (velSensKnob, "Vel Vol", " %");
    velSensAttachment = std::make_unique<SliderAttachment> (audioProcessor.apvts, "velSens", velSensKnob.slider);

    setupKnob (portaTimeKnob, "Porta Time", " s");
    portaTimeAttachment = std::make_unique<SliderAttachment> (audioProcessor.apvts, "portaTime", portaTimeKnob.slider);

    setupKnob (portaVelKnob, "Porta Vel", " %");
    portaVelAttachment = std::make_unique<SliderAttachment> (audioProcessor.apvts, "portaVel", portaVelKnob.slider);

    setupKnob (lfoRateKnob, "LFO Rate", " Hz");
    lfoRateAttachment = std::make_unique<SliderAttachment> (audioProcessor.apvts, "lfoRate", lfoRateKnob.slider);

    setupKnob (masterVolKnob, "Master Vol", " dB");
    masterVolAttachment = std::make_unique<SliderAttachment> (audioProcessor.apvts, "masterVol", masterVolKnob.slider);

    versionLabel.setText ("v" + juce::String (ProjectInfo::versionString), juce::dontSendNotification);
    versionLabel.setFont (juce::FontOptions (11.0f));
    versionLabel.setJustificationType (juce::Justification::bottomRight);
    versionLabel.setColour (juce::Label::textColourId, juce::Colours::grey);
    addAndMakeVisible (versionLabel);

    setSize (800, 724);
}

void SimpleFMSynthAudioProcessorEditor::setupVerticalSlider (SliderWithLabel& item, const juce::String& name)
{
    item.slider.setSliderStyle (juce::Slider::LinearVertical);
    item.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 16);
    addAndMakeVisible (item.slider);

    item.label.setText (name, juce::dontSendNotification);
    item.label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (item.label);
}

void SimpleFMSynthAudioProcessorEditor::setupKnob (SliderWithLabel& item, const juce::String& name,
                                                   const juce::String& suffix)
{
    item.label.setText (name, juce::dontSendNotification);
    item.label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (item.label);

    item.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    item.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 16);
    item.slider.setTextValueSuffix (suffix);
    addAndMakeVisible (item.slider);
}

void SimpleFMSynthAudioProcessorEditor::setupCombo (ComboWithLabel& item, const juce::String& name,
                                                    const juce::StringArray& items)
{
    item.label.setText (name, juce::dontSendNotification);
    item.label.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (item.label);

    for (int i = 0; i < items.size(); ++i)
        item.box.addItem (items[i], i + 1);
    addAndMakeVisible (item.box);
}

//==============================================================================
void SimpleFMSynthAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
}

void SimpleFMSynthAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (16);

    titleLabel.setBounds (area.removeFromTop (28));
    area.removeFromTop (6);

    // Top row: Preset | Voice Mode | Panic
    auto topRow = area.removeFromTop (26);
    presetCombo.label.setBounds (topRow.removeFromLeft (55));
    presetCombo.box.setBounds (topRow.removeFromLeft (150));
    topRow.removeFromLeft (20);
    voiceModeCombo.label.setBounds (topRow.removeFromLeft (85));
    voiceModeCombo.box.setBounds (topRow.removeFromLeft (110));
    panicButton.setBounds (topRow.removeFromRight (190).withSizeKeepingCentre (190, 26));
    area.removeFromTop (12);

    // Operator sections: header + ratio/detune row, then the ADSR sliders.
    auto layoutOperator = [&] (juce::Label& header, ComboWithLabel& ratio, SliderWithLabel& detune,
                               SliderWithLabel& a, SliderWithLabel& d, SliderWithLabel& s, SliderWithLabel& r)
    {
        header.setBounds (area.removeFromTop (20));
        area.removeFromTop (4);

        auto row = area.removeFromTop (78);
        auto ratioArea = row.removeFromLeft (300);
        ratio.label.setBounds (ratioArea.removeFromTop (20));
        ratio.label.setJustificationType (juce::Justification::centred);
        ratio.box.setBounds (ratioArea.removeFromTop (26).withSizeKeepingCentre (140, 26));

        auto detuneArea = row.removeFromLeft (110);
        detune.label.setBounds (detuneArea.removeFromTop (20));
        detune.slider.setBounds (detuneArea.withSizeKeepingCentre (84, 58));

        auto adsr = area.removeFromTop (128);
        const int columnWidth = adsr.getWidth() / 4;
        for (auto* item : { &a, &d, &s, &r })
        {
            auto column = adsr.removeFromLeft (columnWidth);
            item->label.setBounds (column.removeFromTop (20));
            item->slider.setBounds (column.withSizeKeepingCentre (64, column.getHeight()));
        }
        area.removeFromTop (10);
    };

    layoutOperator (carrierLabel, carRatioCombo, carDetuneKnob, cAttack, cDecay, cSustain, cRelease);
    layoutOperator (modulatorLabel, modRatioCombo, modDetuneKnob, mAttack, mDecay, mSustain, mRelease);

    // Bottom section header + knob row (8 knobs, all labels visible).
    bottomLabel.setBounds (area.removeFromTop (18));
    area.removeFromTop (4);

    auto knobRow = area.removeFromTop (96);
    const int knobWidth = knobRow.getWidth() / 8;
    for (auto* item : { &modLevelKnob, &feedbackKnob, &velFMKnob, &velSensKnob,
                        &portaTimeKnob, &portaVelKnob, &lfoRateKnob, &masterVolKnob })
    {
        auto column = knobRow.removeFromLeft (knobWidth);
        item->label.setBounds (column.removeFromTop (18));
        item->slider.setBounds (column.withSizeKeepingCentre (80, 78));
    }

    versionLabel.setBounds (getLocalBounds().removeFromBottom (20).removeFromRight (84).reduced (4, 2));
}
