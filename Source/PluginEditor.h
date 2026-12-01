#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

//==============================================================================
class SimpleFMSynthAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit SimpleFMSynthAudioProcessorEditor (SimpleFMSynthAudioProcessor& processor);
    ~SimpleFMSynthAudioProcessorEditor() override = default;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    struct SliderWithLabel
    {
        juce::Slider slider;
        juce::Label label;
    };

    struct ComboWithLabel
    {
        juce::ComboBox box;
        juce::Label label;
    };

    void setupVerticalSlider (SliderWithLabel& item, const juce::String& name);
    void setupKnob (SliderWithLabel& item, const juce::String& name, const juce::String& suffix);
    void setupCombo (ComboWithLabel& item, const juce::String& name, const juce::StringArray& items);

    SimpleFMSynthAudioProcessor& audioProcessor;

    juce::Label titleLabel, carrierLabel, modulatorLabel, bottomLabel, versionLabel;
    ComboWithLabel presetCombo, voiceModeCombo, carRatioCombo, modRatioCombo;

    SliderWithLabel cAttack, cDecay, cSustain, cRelease;
    SliderWithLabel mAttack, mDecay, mSustain, mRelease;
    SliderWithLabel carDetuneKnob, modDetuneKnob;
    SliderWithLabel modLevelKnob, feedbackKnob, velFMKnob, velSensKnob;
    SliderWithLabel portaTimeKnob, portaVelKnob, lfoRateKnob, masterVolKnob;

    juce::TextButton panicButton { "PANIC - All Notes Off" };

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    std::unique_ptr<ComboBoxAttachment> presetAttachment, voiceModeAttachment;
    std::unique_ptr<ComboBoxAttachment> carRatioAttachment, modRatioAttachment;
    std::unique_ptr<SliderAttachment> cAttackAttachment, cDecayAttachment, cSustainAttachment, cReleaseAttachment;
    std::unique_ptr<SliderAttachment> mAttackAttachment, mDecayAttachment, mSustainAttachment, mReleaseAttachment;
    std::unique_ptr<SliderAttachment> carDetuneAttachment, modDetuneAttachment;
    std::unique_ptr<SliderAttachment> modLevelAttachment, feedbackAttachment, velFMAttachment, velSensAttachment;
    std::unique_ptr<SliderAttachment> portaTimeAttachment, portaVelAttachment, lfoRateAttachment, masterVolAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimpleFMSynthAudioProcessorEditor)
};
