#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "StrumEngine/UkeItCookIslandsStrummer.h"

#include <array>
#include <atomic>

class UkuleleStringVoice
{
public:
    static constexpr int kMaxDelaySamples = 4096;

    void prepare (double newSampleRate) noexcept;
    void reset() noexcept;

    void triggerPluck (int midiNote,
                       float velocityNorm,
                       bool isChuckMute,
                       bool isBodyKnock,
                       float bodyResonance,
                       float panPosition) noexcept;

    void chokeString() noexcept;
    void processSample (float& outL, float& outR) noexcept;

private:
    double sampleRate = 44100.0;
    std::array<float, kMaxDelaySamples> delayLine {};
    int delayLength = 160;
    int writeIndex = 0;

    float prevSample = 0.0f;
    float dampingCoeff = 0.992f;
    float envelope = 0.0f;
    float envDecay = 0.9999f;
    float panL = 0.707f;
    float panR = 0.707f;

    float knockPhase = 0.0f;
    float knockPhaseInc = 0.0f;
    float knockEnv = 0.0f;

    uint32_t rng = 0x12345678u;
    float nextNoise() noexcept;
};

class UkeItAudioProcessor final : public juce::AudioProcessor
{
public:
    static constexpr int kTotalVoices = 12;

    UkeItAudioProcessor();
    ~UkeItAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "String-Band Gallop"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    UkeIt::StrumEngine::UkeItCookIslandsStrummer cookIslandsStrummer;

    void triggerUiChordAudition (int rootMidi, bool isMajor, bool upstroke) noexcept;
    void triggerUiEndingBrake() noexcept;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createCombinedParameterLayout();

    std::array<UkuleleStringVoice, kTotalVoices> voices {};
    int nextVoiceIndex = 0;

    juce::dsp::Reverb islandReverb;
    juce::dsp::Reverb::Parameters reverbParams {};

    std::atomic<float>* paramMasterGain  = nullptr;
    std::atomic<float>* paramIslandVerb  = nullptr;
    std::atomic<float>* paramStereoWidth = nullptr;
    std::atomic<float>* paramBodyRes     = nullptr;

    std::atomic<int> pendingAuditionRoot { -1 };
    std::atomic<bool> pendingAuditionMajor { true };
    std::atomic<bool> pendingAuditionUp { false };
    int auditionHoldSamplesRemaining = 0;
    std::array<int, 3> activeAuditionNotes { -1, -1, -1 };

    void dispatchStringTrigger (const UkeIt::StrumEngine::StringTriggerEvent& ev,
                                float bodyResonance,
                                float stereoWidth) noexcept;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UkeItAudioProcessor)
};
