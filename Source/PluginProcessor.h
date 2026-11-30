#pragma once

#include <JuceHeader.h>

//==============================================================================
// SimpleADSR: a small linear ADSR that is safe to retune while a note sounds.
// (Same design as TrialSynth v1.1+, where it replaced juce::ADSR.)
//
// juce::ADSR derives its release rate from the *sustain* level, so lowering
// sustain while a note sounds can stretch the release tail almost forever.
// This class instead:
//  - derives the release rate from the envelope value at note-off, never
//    from sustain, so the tail is always bounded by the release time;
//  - recomputes that rate from the *current* envelope value if the release
//    time is changed mid-release;
//  - computes attack/decay steps per sample from the live parameters.
class SimpleADSR
{
public:
    struct Parameters
    {
        float attack = 0.05f, decay = 0.20f, sustain = 0.80f, release = 0.30f;
    };

    void setSampleRate (double newSampleRate) noexcept { sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0; }
    double getSampleRate() const noexcept { return sampleRate; }

    void setParameters (const Parameters& newParameters) noexcept
    {
        parameters = newParameters;
        if (state == State::release)
            releaseRate = computeReleaseRate();
    }

    const Parameters& getParameters() const noexcept { return parameters; }
    bool isActive() const noexcept { return state != State::idle; }
    float getCurrentValue() const noexcept { return envelopeVal; }
    void setCurrentValue (float value) noexcept { envelopeVal = juce::jlimit (0.0f, 1.0f, value); }

    void reset() noexcept
    {
        envelopeVal = 0.0f;
        releaseRate = 0.0f;
        state = State::idle;
    }

    void noteOn() noexcept
    {
        if (parameters.attack > 0.0f && envelopeVal < 1.0f)
        {
            state = State::attack;
        }
        else if (parameters.decay > 0.0f && parameters.sustain < 1.0f)
        {
            envelopeVal = 1.0f;
            state = State::decay;
        }
        else
        {
            envelopeVal = parameters.sustain;
            state = State::sustain;
        }
    }

    void noteOff() noexcept
    {
        if (state == State::idle)
            return;

        if (parameters.release > 0.0f && envelopeVal > 0.0f)
        {
            releaseRate = computeReleaseRate();
            state = State::release;
        }
        else
        {
            reset();
        }
    }

    float getNextSample() noexcept
    {
        switch (state)
        {
            case State::idle:
                return 0.0f;

            case State::attack:
            {
                envelopeVal += (float) (1.0 / (juce::jmax (0.001f, parameters.attack) * sampleRate));
                if (envelopeVal >= 1.0f)
                {
                    envelopeVal = 1.0f;
                    state = (parameters.decay > 0.0f && parameters.sustain < 1.0f) ? State::decay : State::sustain;
                }
                break;
            }

            case State::decay:
            {
                if (parameters.sustain >= 1.0f || parameters.decay <= 0.0f)
                {
                    envelopeVal = parameters.sustain;
                    state = State::sustain;
                    break;
                }
                envelopeVal -= (float) ((1.0f - parameters.sustain) / (parameters.decay * sampleRate));
                if (envelopeVal <= parameters.sustain)
                {
                    envelopeVal = parameters.sustain;
                    state = State::sustain;
                }
                break;
            }

            case State::sustain:
                envelopeVal = parameters.sustain;
                break;

            case State::release:
            {
                envelopeVal -= releaseRate;
                if (envelopeVal <= 0.0f)
                {
                    reset();
                    return 0.0f;
                }
                break;
            }
        }
        return envelopeVal;
    }

private:
    float computeReleaseRate() const noexcept
    {
        if (parameters.release <= 0.0f || envelopeVal <= 0.0f)
            return 0.0f;
        return (float) (envelopeVal / (parameters.release * sampleRate));
    }

    enum class State { idle, attack, decay, sustain, release };

    State state = State::idle;
    Parameters parameters;
    double sampleRate = 44100.0;
    float envelopeVal = 0.0f, releaseRate = 0.0f;
};

//==============================================================================
// Operator frequency ratios. The choice index maps into this table.
// Non-integer ratios (1.5, 2.5, 3.5) are included on purpose: they give
// the inharmonic, metallic / bell-like spectra FM is known for.
inline const std::vector<double>& ratioTable()
{
    static const std::vector<double> table { 0.5, 1.0, 1.5, 2.0, 2.5, 3.0, 3.5, 4.0,
                                             5.0, 6.0, 7.0, 8.0, 10.0, 12.0, 14.0, 16.0 };
    return table;
}

inline juce::StringArray ratioChoices()
{
    juce::StringArray names;
    for (auto r : ratioTable())
        names.add (juce::String (r, (r == (double) (int) r) ? 0 : 1));
    return names;
}

inline double ratioFromIndex (int index)
{
    const auto& table = ratioTable();
    return table[(size_t) juce::jlimit (0, (int) table.size() - 1, index)];
}

// Velocity -> volume level (Vel Vol knob): 0 % = fixed, 100 % = full.
inline double velocityToLevel (float velocity, float velSensPercent)
{
    const double amount = juce::jlimit (0.0, 1.0, (double) velSensPercent / 100.0);
    return (1.0 - amount) + amount * (double) velocity;
}

// Velocity -> FM index factor (Vel FM knob): 0 % = factor 1 always,
// 100 % = factor equals the velocity (soft hits sound darker).
inline double velocityToFMFactor (float velocity, float velFMPercent)
{
    const double amount = juce::jlimit (0.0, 1.0, (double) velFMPercent / 100.0);
    return (1.0 - amount) + amount * (double) velocity;
}

// Portamento time modulated by velocity (Porta Vel knob, as in TrialSynth):
// 0 % = as-is; at 100 % velocity 127 -> x0, 64 -> x1, 1 -> x2.
inline double effectivePortaTime (double baseSeconds, float velocity, float portaVelPercent)
{
    const double amount = juce::jlimit (0.0, 1.0, (double) portaVelPercent / 100.0);
    const double factor = (1.0 - amount) + amount * 2.0 * (1.0 - (double) velocity);
    return juce::jmax (0.0, baseSeconds * factor);
}

// Pitch bend for this synth: +/-2 semitones (the FM-synth standard range).
inline double pitchBendSemitones (int wheelValue)
{
    return ((double) wheelValue - 8192.0) / 8192.0 * 2.0;
}

// Mod wheel (CC1) vibrato depth at full wheel: +/-50 cents.
constexpr double modWheelMaxDepthSemitones = 0.5;

// Mod Level 100 % maps to this FM index (radians of carrier phase deviation
// at modulator-envelope peak 1.0). 10 gives the full bright-to-noisy FM span.
constexpr double maxFMIndex = 10.0;

// Feedback 100 % maps to this self-modulation depth for the modulator.
// Kept below pi so the feedback stays musical instead of collapsing to noise.
constexpr double maxFeedback = 3.0;

//==============================================================================
class SimpleFMSound final : public juce::SynthesiserSound
{
public:
    bool appliesToNote (int) override { return true; }
    bool appliesToChannel (int) override { return true; }
};

//==============================================================================
// Shared with the voices so a panic can be told apart from a voice steal
// (see TrialSynth): panicAllNotesOff() bumps stopGeneration after stopping.
struct FMVoiceSharedState
{
    std::atomic<int> stopGeneration { 0 };
};

//==============================================================================
// One FM voice: modulator (sine, own ADSR + feedback) -> carrier (sine,
// own ADSR) -> out. Used in Poly mode via juce::Synthesiser.
class SimpleFMVoice final : public juce::SynthesiserVoice
{
public:
    SimpleFMVoice (juce::AudioProcessorValueTreeState& stateToUse,
                   FMVoiceSharedState* sharedStateToUse)
        : apvts (stateToUse), sharedState (sharedStateToUse)
    {
    }

    bool canPlaySound (juce::SynthesiserSound* sound) override
    {
        return dynamic_cast<SimpleFMSound*> (sound) != nullptr;
    }

    void startNote (int midiNoteNumber, float velocity,
                    juce::SynthesiserSound*, int currentPitchWheelPosition) override
    {
        noteNumber = midiNoteNumber;
        pitchWheel = currentPitchWheelPosition;
        rawVelocity = velocity;
        level = velocityToLevel (velocity, *apvts.getRawParameterValue ("velSens"));
        fmVelFactor = velocityToFMFactor (velocity, *apvts.getRawParameterValue ("velFM"));
        tailOff = false;

        carAdsr.setSampleRate (getSampleRate());
        modAdsr.setSampleRate (getSampleRate());
        carAdsr.setParameters (getEnvParams ("cAttack", "cDecay", "cSustain", "cRelease"));
        modAdsr.setParameters (getEnvParams ("mAttack", "mDecay", "mSustain", "mRelease"));

        // Click-free stealing (TrialSynth v1.3 behaviour): if this voice
        // was stopped to be stolen while still audible, resume both
        // envelopes from their current values and keep both phases and
        // the feedback memory running, so there is no step in the output.
        const bool softRetrigger = hasEnvAtStop
            && sharedState != nullptr
            && generationAtStop == sharedState->stopGeneration.load()
            && carEnvAtStop > 0.003f;

        if (softRetrigger)
        {
            carAdsr.setCurrentValue (carEnvAtStop);
            modAdsr.setCurrentValue (modEnvAtStop);
            carAdsr.noteOn();
            modAdsr.noteOn();
        }
        else
        {
            carPhase = 0.0;
            modPhase = 0.0;
            feedbackMemory = 0.0;
            lfoPhase = 0.0;
            smoothedLevel = level;
            carAdsr.reset();
            modAdsr.reset();
            carAdsr.noteOn();
            modAdsr.noteOn();
        }

        hasEnvAtStop = false;
    }

    void stopNote (float, bool allowTailOff) override
    {
        if (allowTailOff)
        {
            carAdsr.noteOff();
            modAdsr.noteOff();
            tailOff = true;
        }
        else
        {
            carEnvAtStop = carAdsr.getCurrentValue();
            modEnvAtStop = modAdsr.getCurrentValue();
            generationAtStop = sharedState != nullptr ? sharedState->stopGeneration.load() : -1;
            hasEnvAtStop = true;

            carAdsr.reset();
            modAdsr.reset();
            clearCurrentNote();
        }
    }

    void pitchWheelMoved (int newPitchWheelValue) override { pitchWheel = newPitchWheelValue; }

    void controllerMoved (int controllerNumber, int controllerValue) override
    {
        if (controllerNumber == 1)
            modWheel = (float) controllerValue / 127.0f;
    }

    void renderNextBlock (juce::AudioBuffer<float>& outputBuffer,
                          int startSample, int numSamples) override
    {
        if (! isVoiceActive())
            return;

        carAdsr.setParameters (getEnvParams ("cAttack", "cDecay", "cSustain", "cRelease"));
        modAdsr.setParameters (getEnvParams ("mAttack", "mDecay", "mSustain", "mRelease"));

        const double sampleRate = getSampleRate();
        const double baseFreq = juce::MidiMessage::getMidiNoteInHertz (noteNumber);
        const double carRatio = ratioFromIndex ((int) *apvts.getRawParameterValue ("carRatio"));
        const double modRatio = ratioFromIndex ((int) *apvts.getRawParameterValue ("modRatio"));
        const double carDetune = std::exp2 ((double) *apvts.getRawParameterValue ("carDetune") / 1200.0);
        const double modDetune = std::exp2 ((double) *apvts.getRawParameterValue ("modDetune") / 1200.0);
        const double modFreqBase = baseFreq * modRatio * modDetune;
        const double carFreqBase = baseFreq * carRatio * carDetune;

        const double indexPeak = ((double) *apvts.getRawParameterValue ("modLevel") / 100.0)
                                 * maxFMIndex * fmVelFactor;
        const double feedbackAmount = ((double) *apvts.getRawParameterValue ("feedback") / 100.0) * maxFeedback;

        const double bendSemitones = pitchBendSemitones (pitchWheel);
        const double lfoRate = (double) *apvts.getRawParameterValue ("lfoRate");
        const double lfoPhaseDelta = juce::MathConstants<double>::twoPi * lfoRate / sampleRate;
        const bool lfoActive = modWheel > 0.0f;
        const double levelAlpha = 1.0 - std::exp (-1.0 / (0.004 * sampleRate));

        for (int i = 0; i < numSamples; ++i)
        {
            const float carEnv = carAdsr.getNextSample();
            const float modEnv = modAdsr.getNextSample();

            smoothedLevel += (level - smoothedLevel) * levelAlpha;

            double pitchOffset = bendSemitones;
            if (lfoActive)
                pitchOffset += std::sin (lfoPhase) * (double) modWheel * modWheelMaxDepthSemitones;
            lfoPhase += lfoPhaseDelta;
            if (lfoPhase >= juce::MathConstants<double>::twoPi)
                lfoPhase -= juce::MathConstants<double>::twoPi;

            const double pitchFactor = std::exp2 (pitchOffset / 12.0);

            // Modulator with self-feedback, then FM into the carrier.
            const double modWave = std::sin (modPhase + feedbackAmount * feedbackMemory);
            feedbackMemory = modWave;
            const double sample = std::sin (carPhase + modWave * indexPeak * (double) modEnv)
                                  * (double) carEnv * smoothedLevel * 0.8;

            for (int channel = 0; channel < outputBuffer.getNumChannels(); ++channel)
                outputBuffer.addSample (channel, startSample + i, (float) sample);

            modPhase += juce::MathConstants<double>::twoPi * modFreqBase * pitchFactor / sampleRate;
            if (modPhase >= juce::MathConstants<double>::twoPi)
                modPhase -= juce::MathConstants<double>::twoPi;

            carPhase += juce::MathConstants<double>::twoPi * carFreqBase * pitchFactor / sampleRate;
            if (carPhase >= juce::MathConstants<double>::twoPi)
                carPhase -= juce::MathConstants<double>::twoPi;

            if (tailOff && ! carAdsr.isActive())
            {
                clearCurrentNote();
                break;
            }
        }

        if (! carAdsr.isActive())
            clearCurrentNote();
    }

private:
    SimpleADSR::Parameters getEnvParams (const char* a, const char* d, const char* s, const char* r) const
    {
        SimpleADSR::Parameters params;
        params.attack  = *apvts.getRawParameterValue (a);
        params.decay   = *apvts.getRawParameterValue (d);
        params.sustain = *apvts.getRawParameterValue (s);
        params.release = *apvts.getRawParameterValue (r);
        return params;
    }

    juce::AudioProcessorValueTreeState& apvts;
    FMVoiceSharedState* sharedState;
    SimpleADSR carAdsr, modAdsr;
    double carPhase = 0.0, modPhase = 0.0, feedbackMemory = 0.0;
    int noteNumber = 69;
    double level = 0.0, smoothedLevel = 0.0, fmVelFactor = 1.0;
    float rawVelocity = 0.0f;
    bool tailOff = false;

    int pitchWheel = 8192;
    float modWheel = 0.0f;
    double lfoPhase = 0.0;

    float carEnvAtStop = 0.0f, modEnvAtStop = 0.0f;
    int generationAtStop = -1;
    bool hasEnvAtStop = false;
};

//==============================================================================
class SimpleFMSynthAudioProcessor final : public juce::AudioProcessor
{
public:
    SimpleFMSynthAudioProcessor();
    ~SimpleFMSynthAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    void requestPanic() { panicRequested.store (true); }
    void panicAllNotesOff();

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    void setParameterValue (const char* parameterID, float plainValue);
    void applyPresetIfChanged();
    int lastPreset = -1;

    // ---- Mono mode engine (single voice, last-note priority) ----
    struct HeldNote { int note; float velocity; };

    void resetMonoState();
    void monoNoteOn (int midiNoteNumber, float velocity);
    void monoNoteOff (int midiNoteNumber);
    void startGlideTo (double targetPitch, float velocity);
    void renderMonoBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages);

    SimpleADSR::Parameters getEnvParams (const char* a, const char* d, const char* s, const char* r) const;

    juce::Synthesiser synth;
    FMVoiceSharedState voiceSharedState;
    std::atomic<bool> panicRequested { false };

    bool lastMonoMode = false;
    bool monoModeInitialised = false;
    float lastMasterGain = 1.0f;

    // Mono state (audio thread only)
    std::vector<HeldNote> monoHeldNotes;
    int monoPitchWheel = 8192;
    float monoModWheel = 0.0f;
    double monoLfoPhase = 0.0;
    SimpleADSR monoCarAdsr, monoModAdsr;
    double monoCarPhase = 0.0, monoModPhase = 0.0, monoFeedbackMemory = 0.0;
    double monoPitch = 69.0;
    double glideStartPitch = 69.0, glideTargetPitch = 69.0;
    int glideTotalSamples = 0, glideElapsedSamples = 0;
    bool monoGliding = false;
    float monoLevel = 0.0f, monoTargetLevel = 0.0f, monoFMVelFactor = 1.0f;
    bool monoSounding = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimpleFMSynthAudioProcessor)
};
