#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
SimpleFMSynthAudioProcessor::SimpleFMSynthAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Parameters", createParameterLayout())
{
    synth.addSound (new SimpleFMSound());

    // 16 voices of polyphony (Poly mode).
    for (int i = 0; i < 16; ++i)
        synth.addVoice (new SimpleFMVoice (apvts, &voiceSharedState));
}

juce::AudioProcessorValueTreeState::ParameterLayout SimpleFMSynthAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto envRange = juce::NormalisableRange<float> (0.001f, 5.0f, 0.0005f, 0.5f);
    auto sustainRange = juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f);
    auto detuneRange = juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f);
    auto percentRange = juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f);

    // ---- Carrier ----
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "carRatio", 1 }, "Carrier Ratio", ratioChoices(), 1)); // 1.0
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "carDetune", 1 }, "Carrier Detune", detuneRange, 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "cAttack", 1 }, "Carrier Attack", envRange, 0.005f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "cDecay", 1 }, "Carrier Decay", envRange, 0.30f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "cSustain", 1 }, "Carrier Sustain", sustainRange, 0.80f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "cRelease", 1 }, "Carrier Release", envRange, 0.50f));

    // ---- Modulator ----
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "modRatio", 1 }, "Modulator Ratio", ratioChoices(), 3)); // 2.0
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "modDetune", 1 }, "Modulator Detune", detuneRange, 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mAttack", 1 }, "Modulator Attack", envRange, 0.005f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mDecay", 1 }, "Modulator Decay", envRange, 0.80f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mSustain", 1 }, "Modulator Sustain", sustainRange, 0.20f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mRelease", 1 }, "Modulator Release", envRange, 0.50f));

    // ---- FM core ----
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "modLevel", 1 }, "Mod Level", percentRange, 40.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "feedback", 1 }, "Feedback", percentRange, 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "velFM", 1 }, "Velocity FM", percentRange, 0.0f));

    // ---- Master / playing helpers ----
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "masterVol", 1 }, "Master Volume",
        juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "voiceMode", 1 }, "Voice Mode",
        juce::StringArray { "Poly", "Mono" }, 0));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "portaTime", 1 }, "Portamento Time",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f, 0.5f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "portaVel", 1 }, "Portamento Velocity", percentRange, 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "velSens", 1 }, "Velocity Volume", percentRange, 100.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "lfoRate", 1 }, "LFO Rate",
        juce::NormalisableRange<float> (1.0f, 10.0f, 0.01f, 0.5f), 5.0f));

    // ---- Preset (applies the FM-core + operator values when changed) ----
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "preset", 1 }, "Preset",
        juce::StringArray { "Init", "E.Piano", "Bell", "FM Bass", "Glass Pad" }, 0));

    return { params.begin(), params.end() };
}

SimpleADSR::Parameters SimpleFMSynthAudioProcessor::getEnvParams (const char* a, const char* d,
                                                                  const char* s, const char* r) const
{
    SimpleADSR::Parameters params;
    params.attack  = *apvts.getRawParameterValue (a);
    params.decay   = *apvts.getRawParameterValue (d);
    params.sustain = *apvts.getRawParameterValue (s);
    params.release = *apvts.getRawParameterValue (r);
    return params;
}

//==============================================================================
// Presets. A preset sets the operator / FM-core values only; Master Volume,
// Voice Mode, portamento, Vel Vol and LFO Rate are left alone. Applied only
// when the Preset choice actually changes (never on state load), following
// the Simple Haas "Mode" pattern.
void SimpleFMSynthAudioProcessor::setParameterValue (const char* parameterID, float plainValue)
{
    if (auto* param = apvts.getParameter (parameterID))
        param->setValueNotifyingHost (param->convertTo0to1 (plainValue));
}

void SimpleFMSynthAudioProcessor::applyPresetIfChanged()
{
    const int preset = (int) *apvts.getRawParameterValue ("preset");
    if (lastPreset < 0) { lastPreset = preset; return; }
    if (preset == lastPreset) return;
    lastPreset = preset;

    struct PresetValues
    {
        int carRatioIdx, modRatioIdx;
        float carDetune, modDetune;
        float cA, cD, cS, cR;
        float mA, mD, mS, mR;
        float modLevel, feedback, velFM;
    };

    // Ratio indexes: 0=0.5, 1=1, 2=1.5, 3=2, 4=2.5, 5=3, 6=3.5, 7=4, ...
    static const PresetValues presets[] = {
        // Init:      car 1, mod 2
        { 1, 3, 0.0f, 0.0f, 0.005f, 0.30f, 0.80f, 0.50f, 0.005f, 0.80f, 0.20f, 0.50f, 40.0f, 0.0f, 0.0f },
        // E.Piano:   car 1, mod 1, bright attack that settles quickly
        { 1, 1, 0.0f, 0.0f, 0.005f, 1.20f, 0.40f, 0.80f, 0.005f, 0.90f, 0.00f, 0.60f, 55.0f, 10.0f, 60.0f },
        // Bell:      car 1, mod 3.5 (inharmonic), long decays, no sustain
        { 1, 6, 0.0f, 0.0f, 0.005f, 2.50f, 0.00f, 1.50f, 0.005f, 1.80f, 0.00f, 1.20f, 70.0f, 0.0f, 30.0f },
        // FM Bass:   car 1, mod 1, short punchy modulator envelope + feedback
        { 1, 1, 0.0f, 0.0f, 0.003f, 0.40f, 0.70f, 0.30f, 0.003f, 0.25f, 0.30f, 0.30f, 65.0f, 35.0f, 40.0f },
        // Glass Pad: car 1, mod 2, slow attacks, long releases
        { 1, 3, 0.0f, 0.0f, 0.80f, 1.00f, 0.80f, 1.80f, 0.60f, 1.20f, 0.50f, 1.80f, 30.0f, 15.0f, 20.0f },
    };

    const auto& v = presets[juce::jlimit (0, 4, preset)];
    setParameterValue ("carRatio", (float) v.carRatioIdx);
    setParameterValue ("modRatio", (float) v.modRatioIdx);
    setParameterValue ("carDetune", v.carDetune);
    setParameterValue ("modDetune", v.modDetune);
    setParameterValue ("cAttack", v.cA);
    setParameterValue ("cDecay", v.cD);
    setParameterValue ("cSustain", v.cS);
    setParameterValue ("cRelease", v.cR);
    setParameterValue ("mAttack", v.mA);
    setParameterValue ("mDecay", v.mD);
    setParameterValue ("mSustain", v.mS);
    setParameterValue ("mRelease", v.mR);
    setParameterValue ("modLevel", v.modLevel);
    setParameterValue ("feedback", v.feedback);
    setParameterValue ("velFM", v.velFM);
}

//==============================================================================
void SimpleFMSynthAudioProcessor::prepareToPlay (double sampleRate, int)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);
    monoCarAdsr.setSampleRate (sampleRate);
    monoModAdsr.setSampleRate (sampleRate);
    resetMonoState();
    lastPreset = -1;
    lastMasterGain = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("masterVol")->load());
}

void SimpleFMSynthAudioProcessor::releaseResources() {}

bool SimpleFMSynthAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& output = layouts.getMainOutputChannelSet();
    return output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo();
}

void SimpleFMSynthAudioProcessor::panicAllNotesOff()
{
    for (int channel = 1; channel <= 16; ++channel)
        synth.allNotesOff (channel, false);

    // Invalidate the voices' saved envelope values, so the next note after
    // a panic starts cleanly instead of click-free-retriggering from a
    // stale value.
    voiceSharedState.stopGeneration++;

    resetMonoState();
}

//==============================================================================
// Mono mode
//==============================================================================
void SimpleFMSynthAudioProcessor::resetMonoState()
{
    monoHeldNotes.clear();
    monoCarAdsr.reset();
    monoModAdsr.reset();
    monoCarPhase = 0.0;
    monoModPhase = 0.0;
    monoFeedbackMemory = 0.0;
    monoGliding = false;
    glideTotalSamples = 0;
    glideElapsedSamples = 0;
    monoLevel = 0.0f;
    monoTargetLevel = 0.0f;
    monoSounding = false;
    monoLfoPhase = 0.0;
}

void SimpleFMSynthAudioProcessor::startGlideTo (double targetPitch, float velocity)
{
    const float portaTime = *apvts.getRawParameterValue ("portaTime");
    const float portaVel = *apvts.getRawParameterValue ("portaVel");
    const double glideSeconds = effectivePortaTime ((double) portaTime, velocity, portaVel);

    if (glideSeconds <= 0.0005 || getSampleRate() <= 0.0)
    {
        monoPitch = targetPitch;
        glideTargetPitch = targetPitch;
        monoGliding = false;
        return;
    }

    glideStartPitch = monoPitch;
    glideTargetPitch = targetPitch;
    glideTotalSamples = juce::jmax (1, (int) std::round (glideSeconds * getSampleRate()));
    glideElapsedSamples = 0;
    monoGliding = true;
}

void SimpleFMSynthAudioProcessor::monoNoteOn (int midiNoteNumber, float velocity)
{
    const bool wasHeld = ! monoHeldNotes.empty();

    monoHeldNotes.erase (std::remove_if (monoHeldNotes.begin(), monoHeldNotes.end(),
                                         [midiNoteNumber] (const HeldNote& held) { return held.note == midiNoteNumber; }),
                         monoHeldNotes.end());
    monoHeldNotes.push_back ({ midiNoteNumber, velocity });

    if (! wasHeld)
    {
        monoPitch = (double) midiNoteNumber;
        glideTargetPitch = monoPitch;
        monoGliding = false;
        monoTargetLevel = (float) velocityToLevel (velocity, *apvts.getRawParameterValue ("velSens"));
        monoFMVelFactor = (float) velocityToFMFactor (velocity, *apvts.getRawParameterValue ("velFM"));

        monoCarAdsr.setSampleRate (getSampleRate());
        monoModAdsr.setSampleRate (getSampleRate());
        monoCarAdsr.setParameters (getEnvParams ("cAttack", "cDecay", "cSustain", "cRelease"));
        monoModAdsr.setParameters (getEnvParams ("mAttack", "mDecay", "mSustain", "mRelease"));

        if (monoCarAdsr.isActive())
        {
            // Release tail still sounding: attack again from the current
            // envelope values with phases kept running (no click).
            monoCarAdsr.noteOn();
            monoModAdsr.noteOn();
        }
        else
        {
            monoCarPhase = 0.0;
            monoModPhase = 0.0;
            monoFeedbackMemory = 0.0;
            monoLfoPhase = 0.0;
            monoLevel = monoTargetLevel;
            monoCarAdsr.reset();
            monoModAdsr.reset();
            monoCarAdsr.noteOn();
            monoModAdsr.noteOn();
        }

        monoSounding = true;
    }
    else
    {
        // Legato: glide only; envelopes are not retriggered.
        startGlideTo ((double) midiNoteNumber, velocity);
        monoSounding = true;
    }
}

void SimpleFMSynthAudioProcessor::monoNoteOff (int midiNoteNumber)
{
    const bool wasSounding = ! monoHeldNotes.empty() && monoHeldNotes.back().note == midiNoteNumber;

    monoHeldNotes.erase (std::remove_if (monoHeldNotes.begin(), monoHeldNotes.end(),
                                         [midiNoteNumber] (const HeldNote& held) { return held.note == midiNoteNumber; }),
                         monoHeldNotes.end());

    if (! wasSounding)
        return;

    if (! monoHeldNotes.empty())
    {
        const auto back = monoHeldNotes.back();
        startGlideTo ((double) back.note, back.velocity);
    }
    else
    {
        monoCarAdsr.noteOff();
        monoModAdsr.noteOff();
    }
}

void SimpleFMSynthAudioProcessor::renderMonoBlock (juce::AudioBuffer<float>& buffer,
                                                   juce::MidiBuffer& midiMessages)
{
    const int numSamples = buffer.getNumSamples();
    const double sampleRate = getSampleRate();

    monoCarAdsr.setSampleRate (sampleRate);
    monoModAdsr.setSampleRate (sampleRate);
    monoCarAdsr.setParameters (getEnvParams ("cAttack", "cDecay", "cSustain", "cRelease"));
    monoModAdsr.setParameters (getEnvParams ("mAttack", "mDecay", "mSustain", "mRelease"));

    const double carRatio = ratioFromIndex ((int) *apvts.getRawParameterValue ("carRatio"));
    const double modRatio = ratioFromIndex ((int) *apvts.getRawParameterValue ("modRatio"));
    const double carDetune = std::exp2 ((double) *apvts.getRawParameterValue ("carDetune") / 1200.0);
    const double modDetune = std::exp2 ((double) *apvts.getRawParameterValue ("modDetune") / 1200.0);
    const double indexPeak = ((double) *apvts.getRawParameterValue ("modLevel") / 100.0)
                             * maxFMIndex * (double) monoFMVelFactor;
    const double feedbackAmount = ((double) *apvts.getRawParameterValue ("feedback") / 100.0) * maxFeedback;
    const double levelAlpha = 1.0 - std::exp (-1.0 / (0.004 * sampleRate));

    int currentSample = 0;

    auto renderSegment = [&] (int fromSample, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            if (monoGliding)
            {
                ++glideElapsedSamples;
                if (glideElapsedSamples >= glideTotalSamples)
                {
                    monoPitch = glideTargetPitch;
                    monoGliding = false;
                }
                else
                {
                    const double t = (double) glideElapsedSamples / (double) glideTotalSamples;
                    monoPitch = glideStartPitch + (glideTargetPitch - glideStartPitch) * t;
                }
            }

            const float carEnv = monoSounding ? monoCarAdsr.getNextSample() : 0.0f;
            const float modEnv = monoSounding ? monoModAdsr.getNextSample() : 0.0f;

            if (! monoCarAdsr.isActive())
                monoSounding = false;

            monoLevel += (float) (((double) monoTargetLevel - (double) monoLevel) * levelAlpha);

            double pitchOffset = pitchBendSemitones (monoPitchWheel);
            if (monoModWheel > 0.0f)
                pitchOffset += std::sin (monoLfoPhase) * (double) monoModWheel * modWheelMaxDepthSemitones;

            monoLfoPhase += juce::MathConstants<double>::twoPi
                            * (double) *apvts.getRawParameterValue ("lfoRate") / sampleRate;
            if (monoLfoPhase >= juce::MathConstants<double>::twoPi)
                monoLfoPhase -= juce::MathConstants<double>::twoPi;

            const double baseFreq = 440.0 * std::pow (2.0, (monoPitch + pitchOffset - 69.0) / 12.0);
            const double modFreq = baseFreq * modRatio * modDetune;
            const double carFreq = baseFreq * carRatio * carDetune;

            const double modWave = std::sin (monoModPhase + feedbackAmount * monoFeedbackMemory);
            monoFeedbackMemory = modWave;
            const float sample = (float) (std::sin (monoCarPhase + modWave * indexPeak * (double) modEnv)
                                          * (double) carEnv * (double) monoLevel * 0.8);

            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                buffer.addSample (channel, fromSample + i, sample);

            monoModPhase += juce::MathConstants<double>::twoPi * modFreq / sampleRate;
            if (monoModPhase >= juce::MathConstants<double>::twoPi)
                monoModPhase -= juce::MathConstants<double>::twoPi;

            monoCarPhase += juce::MathConstants<double>::twoPi * carFreq / sampleRate;
            if (monoCarPhase >= juce::MathConstants<double>::twoPi)
                monoCarPhase -= juce::MathConstants<double>::twoPi;
        }
    };

    for (const auto metadata : midiMessages)
    {
        const auto message = metadata.getMessage();
        const int eventSample = juce::jlimit (0, numSamples, metadata.samplePosition);

        if (eventSample > currentSample)
        {
            renderSegment (currentSample, eventSample - currentSample);
            currentSample = eventSample;
        }

        if (message.isNoteOn())
            monoNoteOn (message.getNoteNumber(), message.getFloatVelocity());
        else if (message.isNoteOff())
            monoNoteOff (message.getNoteNumber());
        else if (message.isPitchWheel())
            monoPitchWheel = message.getPitchWheelValue();
        else if (message.isController() && message.getControllerNumber() == 1)
            monoModWheel = (float) message.getControllerValue() / 127.0f;
        else if (message.isAllNotesOff() || message.isAllSoundOff())
            resetMonoState();
    }

    if (currentSample < numSamples)
        renderSegment (currentSample, numSamples - currentSample);
}

//==============================================================================
void SimpleFMSynthAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                                juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    applyPresetIfChanged();

    const bool monoMode = (int) *apvts.getRawParameterValue ("voiceMode") == 1;

    if (! monoModeInitialised || monoMode != lastMonoMode)
    {
        panicAllNotesOff();
        monoModeInitialised = true;
        lastMonoMode = monoMode;
    }

    if (panicRequested.exchange (false))
        panicAllNotesOff();

    for (const auto metadata : midiMessages)
    {
        const auto message = metadata.getMessage();
        if (message.isController()
            && (message.getControllerNumber() == 120 || message.getControllerNumber() == 123))
        {
            panicAllNotesOff();
        }
    }

    buffer.clear();

    if (monoMode)
        renderMonoBlock (buffer, midiMessages);
    else
        synth.renderNextBlock (buffer, midiMessages, 0, buffer.getNumSamples());

    // Master volume, ramped over the block so knob moves do not click.
    const float targetGain = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("masterVol")->load());
    buffer.applyGainRamp (0, buffer.getNumSamples(), lastMasterGain, targetGain);
    lastMasterGain = targetGain;
}

//==============================================================================
juce::AudioProcessorEditor* SimpleFMSynthAudioProcessor::createEditor()
{
    return new SimpleFMSynthAudioProcessorEditor (*this);
}

void SimpleFMSynthAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto state = apvts.copyState().createXml())
        copyXmlToBinary (*state, destData);
}

void SimpleFMSynthAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));

    // A loaded state must not be overwritten by its own Preset value.
    lastPreset = -1;
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SimpleFMSynthAudioProcessor();
}
