#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

void UkuleleStringVoice::prepare (double newSampleRate) noexcept
{
    sampleRate = (newSampleRate > 8000.0) ? newSampleRate : 44100.0;
    reset();
}

void UkuleleStringVoice::reset() noexcept
{
    delayLine.fill (0.0f);
    writeIndex = 0;
    prevSample = 0.0f;
    envelope = 0.0f;
    knockEnv = 0.0f;
}

float UkuleleStringVoice::nextNoise() noexcept
{
    uint32_t x = rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng = x;
    return (static_cast<float> (x & 0x00FFFFFFu) / static_cast<float> (0x007FFFFFu)) - 1.0f;
}

void UkuleleStringVoice::triggerPluck (int midiNote,
                                       float velocityNorm,
                                       bool isChuckMute,
                                       bool isBodyKnock,
                                       float bodyResonance,
                                       float panPosition) noexcept
{
    const float freq = 440.0f * std::pow (2.0f, static_cast<float> (midiNote - 69) / 12.0f);
    delayLength = juce::jlimit (16, kMaxDelaySamples - 2, static_cast<int> (sampleRate / juce::jmax (55.0f, freq)));
    writeIndex = 0;
    prevSample = 0.0f;

    float lp = 0.0f;
    const float brightness = isChuckMute ? 0.22f : juce::jmap (bodyResonance, 0.35f, 0.72f);
    for (int i = 0; i < delayLength; ++i)
    {
        const float raw = nextNoise() * velocityNorm * 0.65f;
        lp += brightness * (raw - lp);
        delayLine[static_cast<size_t> (i)] = lp;
    }

    envelope = velocityNorm;
    dampingCoeff = isChuckMute ? 0.72f : juce::jmap (bodyResonance, 0.986f, 0.9965f);
    envDecay = isChuckMute ? 0.994f : 0.99992f;

    const float clampedPan = juce::jlimit (-1.0f, 1.0f, panPosition);
    const float angle = (clampedPan + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
    panL = std::cos (angle);
    panR = std::sin (angle);

    if (isBodyKnock)
    {
        knockEnv = velocityNorm * 0.55f;
        knockPhase = 0.0f;
        knockPhaseInc = (2.0f * juce::MathConstants<float>::pi * 165.0f) / static_cast<float> (sampleRate);
    }
    else
    {
        knockEnv = 0.0f;
    }
}

void UkuleleStringVoice::chokeString() noexcept
{
    dampingCoeff = 0.65f;
    envDecay = 0.990f;
}

void UkuleleStringVoice::processSample (float& outL, float& outR) noexcept
{
    if (envelope <= 0.0001f && knockEnv <= 0.0001f)
        return;

    const size_t idx = static_cast<size_t> (writeIndex);
    const float current = delayLine[idx];
    const float filtered = 0.5f * (current + prevSample) * dampingCoeff;
    prevSample = current;
    delayLine[idx] = filtered;

    writeIndex = (writeIndex + 1) % delayLength;

    float mono = current * envelope;
    envelope *= envDecay;

    if (knockEnv > 0.0001f)
    {
        mono += std::sin (knockPhase) * knockEnv;
        knockPhase += knockPhaseInc;
        knockEnv *= 0.9965f;
    }

    outL += mono * panL;
    outR += mono * panR;
}

UkeItAudioProcessor::UkeItAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "UKeItState", createCombinedParameterLayout())
{
    cookIslandsStrummer.bindParameters (apvts);

    paramMasterGain  = apvts.getRawParameterValue ("ukeit_master_gain");
    paramIslandVerb  = apvts.getRawParameterValue ("ukeit_island_verb");
    paramStereoWidth = apvts.getRawParameterValue ("ukeit_stereo_width");
    paramBodyRes     = apvts.getRawParameterValue (UkeIt::StrumEngine::ParamIDs::bodyResonance);
}

juce::AudioProcessorValueTreeState::ParameterLayout UkeItAudioProcessor::createCombinedParameterLayout()
{
    auto layout = UkeIt::StrumEngine::UkeItCookIslandsStrummer::createParameterLayout();

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "ukeit_master_gain", 1 },
        "Master Output Gain",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f),
        0.85f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "ukeit_island_verb", 1 },
        "Island Reverb",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f),
        0.26f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "ukeit_stereo_width", 1 },
        "Stereo Width",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f),
        0.68f));

    return layout;
}

void UkeItAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    cookIslandsStrummer.prepare (sampleRate, samplesPerBlock);

    for (auto& voice : voices)
        voice.prepare (sampleRate);

    juce::dsp::ProcessSpec spec {};
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32> (samplesPerBlock);
    spec.numChannels = 2;
    islandReverb.prepare (spec);
    islandReverb.reset();
}

void UkeItAudioProcessor::releaseResources()
{
    cookIslandsStrummer.reset();
    for (auto& voice : voices)
        voice.reset();
    islandReverb.reset();
}

bool UkeItAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void UkeItAudioProcessor::dispatchStringTrigger (const UkeIt::StrumEngine::StringTriggerEvent& ev,
                                                 float bodyResonance,
                                                 float stereoWidth) noexcept
{
    if (ev.isNoteOff)
    {
        if (ev.articulation == UkeIt::StrumEngine::Articulation::ChuckPalmMute)
        {
            for (auto& v : voices)
                v.chokeString();
        }
        return;
    }

    auto& voice = voices[static_cast<size_t> (nextVoiceIndex)];
    nextVoiceIndex = (nextVoiceIndex + 1) % kTotalVoices;

    const float velNorm = juce::jlimit (0.05f, 1.0f, static_cast<float> (ev.velocity) / 127.0f);
    const float rawPan = (static_cast<float> (ev.stringIndex) - 1.5f) * 0.28f * stereoWidth;
    const bool isChuck = (ev.articulation == UkeIt::StrumEngine::Articulation::ChuckPalmMute);

    voice.triggerPluck (ev.midiNote, velNorm, isChuck, ev.isBodyKnock, bodyResonance, rawPan);
}

void UkeItAudioProcessor::triggerUiChordAudition (int rootMidi, bool isMajor, bool upstroke) noexcept
{
    pendingAuditionMajor.store (isMajor, std::memory_order_relaxed);
    pendingAuditionUp.store (upstroke, std::memory_order_relaxed);
    pendingAuditionRoot.store (rootMidi, std::memory_order_release);
}

void UkeItAudioProcessor::triggerUiEndingBrake() noexcept
{
    if (auto* param = apvts.getParameter (UkeIt::StrumEngine::ParamIDs::endingBrakeTrigger))
    {
        param->setValueNotifyingHost (1.0f);
        param->setValueNotifyingHost (0.0f);
    }
}

void UkeItAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                        juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    const int numSamples = buffer.getNumSamples();

    const int auditionRoot = pendingAuditionRoot.exchange (-1, std::memory_order_acquire);
    if (auditionRoot >= 0)
    {
        for (int n : activeAuditionNotes)
            if (n >= 0)
                midiMessages.addEvent (juce::MidiMessage::noteOff (1, n), 0);

        const bool isMaj = pendingAuditionMajor.load (std::memory_order_relaxed);
        activeAuditionNotes = { auditionRoot, auditionRoot + (isMaj ? 4 : 3), auditionRoot + 7 };
        for (int n : activeAuditionNotes)
            midiMessages.addEvent (juce::MidiMessage::noteOn (1, n, static_cast<uint8_t> (112)), 0);

        auditionHoldSamplesRemaining = static_cast<int> (getSampleRate() * 0.65);
    }
    else if (auditionHoldSamplesRemaining > 0)
    {
        auditionHoldSamplesRemaining -= numSamples;
        if (auditionHoldSamplesRemaining <= 0)
        {
            for (int n : activeAuditionNotes)
                if (n >= 0)
                    midiMessages.addEvent (juce::MidiMessage::noteOff (1, n), numSamples - 1);
            activeAuditionNotes = { -1, -1, -1 };
        }
    }

    cookIslandsStrummer.processBlock (buffer, midiMessages, getPlayHead());

    const float bodyRes     = (paramBodyRes != nullptr) ? paramBodyRes->load (std::memory_order_relaxed) : 0.74f;
    const float stereoWidth = (paramStereoWidth != nullptr) ? paramStereoWidth->load (std::memory_order_relaxed) : 0.68f;
    const float masterGain  = (paramMasterGain != nullptr) ? paramMasterGain->load (std::memory_order_relaxed) : 0.85f;
    const float islandVerb  = (paramIslandVerb != nullptr) ? paramIslandVerb->load (std::memory_order_relaxed) : 0.26f;

    const int numEvents = cookIslandsStrummer.getNumStringEvents();
    int eventCursor = 0;

    float* leftChannel  = buffer.getWritePointer (0);
    float* rightChannel = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : leftChannel;

    for (int sampleIdx = 0; sampleIdx < numSamples; ++sampleIdx)
    {
        while (eventCursor < numEvents && cookIslandsStrummer.getStringEvent (eventCursor).sampleOffset <= sampleIdx)
        {
            dispatchStringTrigger (cookIslandsStrummer.getStringEvent (eventCursor), bodyRes, stereoWidth);
            ++eventCursor;
        }

        float sumL = 0.0f;
        float sumR = 0.0f;
        for (auto& voice : voices)
            voice.processSample (sumL, sumR);

        leftChannel[sampleIdx]  = sumL * masterGain;
        rightChannel[sampleIdx] = sumR * masterGain;
    }

    reverbParams.roomSize   = 0.48f;
    reverbParams.damping    = 0.42f;
    reverbParams.wetLevel   = islandVerb * 0.42f;
    reverbParams.dryLevel   = 1.0f - islandVerb * 0.18f;
    reverbParams.width      = stereoWidth;
    islandReverb.setParameters (reverbParams);

    juce::dsp::AudioBlock<float> audioBlock (buffer);
    juce::dsp::ProcessContextReplacing<float> context (audioBlock);
    islandReverb.process (context);
}

void UkeItAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void UkeItAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
}

juce::AudioProcessorEditor* UkeItAudioProcessor::createEditor()
{
    return new UkeItAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new UkeItAudioProcessor();
}
