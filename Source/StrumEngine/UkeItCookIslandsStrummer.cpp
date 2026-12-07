#include "UkeItCookIslandsStrummer.h"
#include <algorithm>
#include <cmath>

namespace UkeIt::StrumEngine
{

void MonofilamentSnapShaper::prepare (double sampleRate, int /*maxBlockSize*/) noexcept
{
    currentSampleRate = (sampleRate > 8000.0) ? sampleRate : 44100.0;
    smoothedSnap.reset (currentSampleRate, 0.015);
    lastSnapAmount = -1.0f;
    lastUpstrokeState = false;
    reset();
}

void MonofilamentSnapShaper::reset() noexcept
{
    for (auto& ch : channels) { ch.z1 = 0.0f; ch.z2 = 0.0f; ch.envFast = 0.0f; ch.envSlow = 0.0f; }
}

void MonofilamentSnapShaper::updateFilterCoefficients (float snapAmount, bool isUpstroke) noexcept
{
    const double f0     = isUpstroke ? 4350.0 : 2850.0;
    const double q      = isUpstroke ? 1.65   : 1.15;
    const double gainDb = static_cast<double> (snapAmount) * (isUpstroke ? 10.5 : 6.0);

    const double A     = std::pow (10.0, gainDb / 40.0);
    const double omega = 2.0 * juce::MathConstants<double>::pi * f0 / currentSampleRate;
    const double sn    = std::sin (omega);
    const double cs    = std::cos (omega);
    const double alpha = sn / (2.0 * q);

    const double b0 = 1.0 + alpha * A, b1 = -2.0 * cs, b2 = 1.0 - alpha * A;
    const double a0 = 1.0 + alpha / A, a1 = -2.0 * cs, a2 = 1.0 - alpha / A;
    const float invA0 = static_cast<float> (1.0 / a0);
    for (auto& ch : channels)
    {
        ch.b0 = static_cast<float> (b0) * invA0; ch.b1 = static_cast<float> (b1) * invA0; ch.b2 = static_cast<float> (b2) * invA0;
        ch.a1 = static_cast<float> (a1) * invA0; ch.a2 = static_cast<float> (a2) * invA0;
    }
}

void MonofilamentSnapShaper::processBlock (juce::AudioBuffer<float>& buffer, float snapAmount, bool isUpstroke) noexcept
{
    const float clampedSnap = juce::jlimit (0.0f, 1.0f, snapAmount);
    if (clampedSnap <= 0.001f) return;

    smoothedSnap.setTargetValue (clampedSnap);
    if (std::abs (clampedSnap - lastSnapAmount) > 0.005f || isUpstroke != lastUpstrokeState)
    {
        updateFilterCoefficients (clampedSnap, isUpstroke);
        lastSnapAmount = clampedSnap;
        lastUpstrokeState = isUpstroke;
    }

    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int numSamples  = buffer.getNumSamples();
    const float atkFast = static_cast<float> (1.0 - std::exp (-1.0 / (0.0012 * currentSampleRate)));
    const float relFast = static_cast<float> (1.0 - std::exp (-1.0 / (0.0180 * currentSampleRate)));
    const float atkSlow = static_cast<float> (1.0 - std::exp (-1.0 / (0.0140 * currentSampleRate)));
    const float relSlow = static_cast<float> (1.0 - std::exp (-1.0 / (0.0950 * currentSampleRate)));

    for (int i = 0; i < numSamples; ++i)
    {
        const float currentSnap = smoothedSnap.getNextValue();
        for (int chIdx = 0; chIdx < numChannels; ++chIdx)
        {
            auto& st = channels[static_cast<size_t> (chIdx)];
            float* data = buffer.getWritePointer (chIdx);
            const float x = data[i];
            const float eqOut = st.b0 * x + st.z1;
            st.z1 = st.b1 * x - st.a1 * eqOut + st.z2;
            st.z2 = st.b2 * x - st.a2 * eqOut;
            const float absX = std::abs (eqOut);
            st.envFast += (absX > st.envFast ? atkFast : relFast) * (absX - st.envFast);
            st.envSlow += (absX > st.envSlow ? atkSlow : relSlow) * (absX - st.envSlow);
            const float transientDelta = juce::jmax (0.0f, st.envFast - st.envSlow);
            data[i] = eqOut * (1.0f + juce::jmin (1.25f, transientDelta * 3.8f * currentSnap));
        }
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout UkeItCookIslandsStrummer::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ParamIDs::enabled, 1 }, "Strummer Engine Enable", true));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ParamIDs::bodyType, 1 }, "Ukulele Body Type", juce::StringArray { "Koa Concert", "Kuki Tamanu 8-Str", "Resonator Banjo" }, 1));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ParamIDs::patternMode, 1 }, "Kuki Rhythm Pattern", juce::StringArray { "String-Band Gallop (Fast 'Ukarere)", "Tahitian-Kuki Bubble Cross-Strum", "Slow 'Imene / Ballad Roll", "Medley Ending Brake" }, 0));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ParamIDs::tuningMode, 1 }, "Ukulele Tuning Profile", juce::StringArray { "Standard Re-Entrant (G4-C4-E4-A4)", "Cook Islands High-Octave (G4-C5-E5-A4)" }, 1));
    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ParamIDs::highAExtension, 1 }, "High-A 5th Fret Extension", true));
    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ParamIDs::rapidRoll, 1 }, "Kuki Rapid Roll", true));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { ParamIDs::bodyResonance, 1 }, "Body Resonance", juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.74f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { ParamIDs::strumSpeedMs, 1 }, "Strum Speed", juce::NormalisableRange<float> (12.0f, 45.0f, 0.1f, 0.85f), 24.0f, juce::AudioParameterFloatAttributes().withLabel ("ms")));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { ParamIDs::swingAmount, 1 }, "Island 16th Swing", juce::NormalisableRange<float> (0.0f, 0.45f, 0.005f), 0.08f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { ParamIDs::chuckTightness, 1 }, "Chuck Palm-Mute Tightness", juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.82f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { ParamIDs::bubbleMuteDepth, 1 }, "Bubble Gate Mute", juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.75f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { ParamIDs::monofilamentSnap, 1 }, "Monofilament Snap", juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.78f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { ParamIDs::humanizeAmount, 1 }, "Wrist Micro-Humanize", juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.22f));
    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ParamIDs::endingBrakeTrigger, 1 }, "Medley Ending Brake", false));
    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ParamIDs::midiOutputMode, 1 }, "Emit MIDI + Keyswitches", true));
    return { params.begin(), params.end() };
}

void UkeItCookIslandsStrummer::prepare (double newSampleRate, int maxBlockSize) noexcept
{
    sampleRate = (newSampleRate > 8000.0) ? newSampleRate : 44100.0;
    monofilamentShaper.prepare (sampleRate, maxBlockSize);
    reset();
}

void UkeItCookIslandsStrummer::reset() noexcept
{
    totalSamplesProcessed = 0; standalonePpqPosition = 0.0; lastProcessedStepIndex = -1;
    wasHostPlaying = false; lastStrokeWasUp = false; lastBrakeButtonState = false;
    endingBrakeArmed = false; endingBrakeStartBar = -1;
    heldNotes.fill (false); numHeldNotes = 0; ringingStringNotes.fill (0);
    for (auto& slot : pendingQueue) slot.active = false;
    numOutputEvents = 0; activeStepAtomic.store (-1, std::memory_order_relaxed);
    monofilamentShaper.reset();
}

void UkeItCookIslandsStrummer::bindParameters (juce::AudioProcessorValueTreeState& apvts) noexcept
{
    paramEnabled            = apvts.getRawParameterValue (ParamIDs::enabled);
    paramBodyType           = apvts.getRawParameterValue (ParamIDs::bodyType);
    paramPatternMode        = apvts.getRawParameterValue (ParamIDs::patternMode);
    paramTuningMode         = apvts.getRawParameterValue (ParamIDs::tuningMode);
    paramHighAExtension     = apvts.getRawParameterValue (ParamIDs::highAExtension);
    paramRapidRoll          = apvts.getRawParameterValue (ParamIDs::rapidRoll);
    paramBodyResonance      = apvts.getRawParameterValue (ParamIDs::bodyResonance);
    paramStrumSpeedMs       = apvts.getRawParameterValue (ParamIDs::strumSpeedMs);
    paramSwingAmount        = apvts.getRawParameterValue (ParamIDs::swingAmount);
    paramChuckTightness     = apvts.getRawParameterValue (ParamIDs::chuckTightness);
    paramBubbleMuteDepth    = apvts.getRawParameterValue (ParamIDs::bubbleMuteDepth);
    paramMonofilamentSnap   = apvts.getRawParameterValue (ParamIDs::monofilamentSnap);
    paramHumanizeAmount     = apvts.getRawParameterValue (ParamIDs::humanizeAmount);
    paramEndingBrakeTrigger = apvts.getRawParameterValue (ParamIDs::endingBrakeTrigger);
    paramMidiOutputMode     = apvts.getRawParameterValue (ParamIDs::midiOutputMode);
}

float UkeItCookIslandsStrummer::nextRandomBipolar() noexcept
{
    uint32_t x = rngState;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    rngState = x;
    return (static_cast<float> (x & 0x00FFFFFFu) / static_cast<float> (0x007FFFFFu)) - 1.0f;
}

void UkeItCookIslandsStrummer::handleIncomingMidi (const juce::MidiBuffer& midiIn, juce::MidiBuffer& passthroughMidi) noexcept
{
    for (const auto metadata : midiIn)
    {
        const auto msg = metadata.getMessage();
        const int note = msg.getNoteNumber();
        if (msg.isNoteOn() && msg.getVelocity() > 0)
        {
            if (note >= 0 && note < 128 && ! heldNotes[static_cast<size_t> (note)]) { heldNotes[static_cast<size_t> (note)] = true; ++numHeldNotes; }
        }
        else if (msg.isNoteOff() || (msg.isNoteOn() && msg.getVelocity() == 0))
        {
            if (note >= 0 && note < 128 && heldNotes[static_cast<size_t> (note)]) { heldNotes[static_cast<size_t> (note)] = false; numHeldNotes = juce::jmax (0, numHeldNotes - 1); }
        }
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) { heldNotes.fill (false); numHeldNotes = 0; }
        else { passthroughMidi.addEvent (msg, metadata.samplePosition); }
    }
}

void UkeItCookIslandsStrummer::recognizeChordAndBuildVoicing (TuningMode tuning, bool useHighAExt) noexcept
{
    if (numHeldNotes <= 0) { currentVoicing.valid = false; return; }
    uint16_t pcMask = 0; int lowestNote = 128;
    for (int n = 0; n < 128; ++n)
    {
        if (heldNotes[static_cast<size_t> (n)]) { pcMask |= static_cast<uint16_t> (1u << (n % 12)); if (n < lowestNote) lowestNote = n; }
    }

    int bestRoot = lowestNote % 12; ChordQuality bestQuality = ChordQuality::Major; int bestScore = -1;
    constexpr uint16_t maskMaj  = (1u << 0) | (1u << 4) | (1u << 7);
    constexpr uint16_t maskMin  = (1u << 0) | (1u << 3) | (1u << 7);
    constexpr uint16_t maskDom7 = (1u << 0) | (1u << 4) | (1u << 7) | (1u << 10);
    constexpr uint16_t maskMaj7 = (1u << 0) | (1u << 4) | (1u << 7) | (1u << 11);
    constexpr uint16_t maskDim  = (1u << 0) | (1u << 3) | (1u << 6);
    constexpr uint16_t maskSus4 = (1u << 0) | (1u << 5) | (1u << 7);

    auto rotate12 = [] (uint16_t mask, int shift) noexcept -> uint16_t {
        const int s = ((shift % 12) + 12) % 12;
        return static_cast<uint16_t> (((mask >> s) | (mask << (12 - s))) & 0x0FFFu);
    };

    for (int root = 0; root < 12; ++root)
    {
        const uint16_t rel = rotate12 (pcMask, root);
        const int bassBonus = (root == (lowestNote % 12)) ? 2 : 0;
        auto evaluate = [&] (uint16_t tmpl, ChordQuality q, int bonus) noexcept {
            const int matched = juce::countNumberOfBits (static_cast<juce::uint32> (rel & tmpl));
            const int expected = juce::countNumberOfBits (static_cast<juce::uint32> (tmpl));
            if (matched == expected)
            {
                const int score = matched * 10 + bonus + bassBonus;
                if (score > bestScore) { bestScore = score; bestRoot = root; bestQuality = q; }
            }
        };
        evaluate (maskDom7, ChordQuality::Dominant7, 4);
        evaluate (maskMaj7, ChordQuality::Major7,    4);
        evaluate (maskSus4, ChordQuality::Sus4,      2);
        evaluate (maskDim,  ChordQuality::Diminished,2);
        evaluate (maskMin,  ChordQuality::Minor,     1);
        evaluate (maskMaj,  ChordQuality::Major,     1);
    }

    const std::array<int, 4> openBaseMidi = (tuning == TuningMode::CookIslandsHighOct)
        ? std::array<int, 4> { 67, 72, 76, 69 } : std::array<int, 4> { 67, 60, 64, 69 };

    std::array<int8_t, 4> frets { 0, 0, 0, 3 };
    bool foundOpenShape = false;
    if (bestQuality == ChordQuality::Major) {
        switch (bestRoot) {
            case 0: frets = { 0, 0, 0, 3 }; foundOpenShape = true; break;
            case 2: frets = { 2, 2, 2, 0 }; foundOpenShape = true; break;
            case 4: frets = { 4, 4, 4, 2 }; foundOpenShape = true; break;
            case 5: frets = { 2, 0, 1, 0 }; foundOpenShape = true; break;
            case 7: frets = { 0, 2, 3, 2 }; foundOpenShape = true; break;
            case 9: frets = { 2, 1, 0, 0 }; foundOpenShape = true; break;
            default: break;
        }
    } else if (bestQuality == ChordQuality::Minor) {
        switch (bestRoot) {
            case 0: frets = { 0, 3, 3, 3 }; foundOpenShape = true; break;
            case 2: frets = { 2, 2, 1, 0 }; foundOpenShape = true; break;
            case 4: frets = { 0, 4, 3, 2 }; foundOpenShape = true; break;
            case 5: frets = { 1, 0, 1, 3 }; foundOpenShape = true; break;
            case 7: frets = { 0, 2, 3, 1 }; foundOpenShape = true; break;
            case 9: frets = { 2, 0, 0, 0 }; foundOpenShape = true; break;
            default: break;
        }
    } else if (bestQuality == ChordQuality::Dominant7) {
        switch (bestRoot) {
            case 0: frets = { 0, 0, 0, 1 }; foundOpenShape = true; break;
            case 2: frets = { 2, 2, 2, 3 }; foundOpenShape = true; break;
            case 4: frets = { 1, 2, 0, 2 }; foundOpenShape = true; break;
            case 5: frets = { 2, 3, 1, 0 }; foundOpenShape = true; break;
            case 7: frets = { 0, 2, 1, 2 }; foundOpenShape = true; break;
            case 9: frets = { 0, 1, 0, 0 }; foundOpenShape = true; break;
            default: break;
        }
    }

    if (! foundOpenShape) {
        const int shiftFromC = bestRoot, shiftFromA = (bestRoot + 3) % 12;
        switch (bestQuality) {
            case ChordQuality::Major:     frets = { static_cast<int8_t>(shiftFromC%12), static_cast<int8_t>(shiftFromC%12), static_cast<int8_t>(shiftFromC%12), static_cast<int8_t>((shiftFromC+3)%12) }; break;
            case ChordQuality::Minor:     frets = { static_cast<int8_t>((shiftFromA+2)%12), static_cast<int8_t>(shiftFromA%12), static_cast<int8_t>(shiftFromA%12), static_cast<int8_t>(shiftFromA%12) }; break;
            case ChordQuality::Dominant7: frets = { static_cast<int8_t>(shiftFromC%12), static_cast<int8_t>(shiftFromC%12), static_cast<int8_t>(shiftFromC%12), static_cast<int8_t>((shiftFromC+1)%12) }; break;
            case ChordQuality::Major7:    frets = { static_cast<int8_t>(shiftFromC%12), static_cast<int8_t>(shiftFromC%12), static_cast<int8_t>(shiftFromC%12), static_cast<int8_t>((shiftFromC+2)%12) }; break;
            case ChordQuality::Diminished:frets = { static_cast<int8_t>((shiftFromC+2)%12), static_cast<int8_t>((shiftFromC+3)%12), static_cast<int8_t>((shiftFromC+2)%12), static_cast<int8_t>((shiftFromC+3)%12) }; break;
            case ChordQuality::Sus4:      frets = { static_cast<int8_t>(shiftFromC%12), static_cast<int8_t>(shiftFromC%12), static_cast<int8_t>((shiftFromC+1)%12), static_cast<int8_t>((shiftFromC+3)%12) }; break;
        }
    }

    if (useHighAExt && (frets[3] == 0 || frets[3] == 3)
        && (bestQuality == ChordQuality::Major || bestQuality == ChordQuality::Minor || bestQuality == ChordQuality::Sus4))
        frets[3] = 5;

    currentVoicing.rootPitchClass = bestRoot;
    currentVoicing.quality = bestQuality;
    currentVoicing.frets = frets;
    for (int s = 0; s < kNumStrings; ++s)
        currentVoicing.midiNotes[static_cast<size_t> (s)] = static_cast<uint8_t> (juce::jlimit (0, 127, openBaseMidi[static_cast<size_t> (s)] + frets[static_cast<size_t> (s)]));
    currentVoicing.valid = true;

    recognizedRootAtomic.store (bestRoot, std::memory_order_relaxed);
    recognizedQualityAtomic.store (static_cast<int> (bestQuality), std::memory_order_relaxed);
}

UkeItCookIslandsStrummer::StepDefinition UkeItCookIslandsStrummer::getStepDefinition (PatternMode mode, int stepInBar16, bool brakeActive) const noexcept
{
    const int s = ((stepInBar16 % 16) + 16) % 16;
    if (brakeActive || mode == PatternMode::MedleyEndingBrake) {
        if (s < 8) return { Articulation::Downstroke, 0.72f + 0.03f * static_cast<float> (s), true };
        if (s == 8 || s == 12) return { Articulation::BubbleFretMute, 1.00f, false };
        return { Articulation::GhostSwing, 0.0f, false };
    }
    switch (mode) {
        case PatternMode::StringBandGallop: {
            const int half = s % 8; const bool isBeat1Or3 = (s == 0 || s == 8);
            switch (half) {
                case 0: return { Articulation::Downstroke,    isBeat1Or3 ? 1.00f : 0.92f, false };
                case 2: return { Articulation::Downstroke,    0.84f, false };
                case 3: return { Articulation::Upstroke,      0.78f, false };
                case 4: return { Articulation::ChuckPalmMute, 0.96f, false };
                case 5: return { Articulation::Upstroke,      0.76f, false };
                case 6: return { Articulation::Downstroke,    0.86f, false };
                case 7: return { Articulation::Upstroke,      0.80f, false };
                default: return { Articulation::GhostSwing,   0.0f,  false };
            }
        }
        case PatternMode::TahitianBubble: {
            const bool isDown = (s % 2 == 0), isDownbeat = (s % 4 == 0);
            return { Articulation::BubbleFretMute, isDownbeat ? 0.96f : (isDown ? 0.84f : 0.76f), false };
        }
        case PatternMode::SlowImeneRoll: {
            if (s < 8) {
                switch (s % 4) {
                    case 0: return { Articulation::Downstroke, s == 0 ? 0.94f : 0.86f, false };
                    case 2: return { Articulation::Downstroke, 0.80f, false };
                    case 3: return { Articulation::Upstroke,   0.74f, false };
                    default: return { Articulation::GhostSwing, 0.0f, false };
                }
            }
            return { (s % 2 == 0) ? Articulation::Downstroke : Articulation::Upstroke, juce::jmin (0.98f, 0.72f + 0.03f * static_cast<float> (s - 8)), false };
        }
        default: return { Articulation::GhostSwing, 0.0f, false };
    }
}

void UkeItCookIslandsStrummer::enqueuePendingEvent (int64_t triggerSamplePos, const StringTriggerEvent& ev) noexcept
{
    for (auto& slot : pendingQueue)
        if (! slot.active) { slot.active = true; slot.triggerSamplePos = triggerSamplePos; slot.event = ev; return; }
}

void UkeItCookIslandsStrummer::scheduleStrumStroke (int64_t strokeSamplePos, const StepDefinition& stepDef, BodyType body, bool rapidRoll,
                                                    double bpm, float baseStrumMs, float chuckTightness, float bubbleDepth, float humanize) noexcept
{
    if (! currentVoicing.valid || stepDef.articulation == Articulation::GhostSwing || stepDef.velocityScale <= 0.001f) return;

    const double sixteenthSec = (60.0 / juce::jmax (40.0, bpm)) * 0.25;
    const int sixteenthSamples = static_cast<int> (sixteenthSec * sampleRate);
    const int numSubStrokes = stepDef.isRoll32nd ? 2 : 1;
    const bool isDoubleCourse8Str = (body == BodyType::KukiTamanu8);

    for (int sub = 0; sub < numSubStrokes; ++sub)
    {
        const int64_t subStartSample = strokeSamplePos + (sub * (sixteenthSamples / 2));
        const Articulation effectiveArt = (sub == 1) ? Articulation::Upstroke : stepDef.articulation;
        bool isUpstroke = (effectiveArt == Articulation::Upstroke);
        if (effectiveArt == Articulation::BubbleFretMute && sub == 0)
            isUpstroke = ((lastProcessedStepIndex & 1) == 1);
        lastStrokeWasUp = isUpstroke;

        const double rapidScale     = rapidRoll ? 0.78 : 1.0;
        const double directionScale = isUpstroke ? 0.72 : 1.12;
        const double tempoScale     = juce::jlimit (0.65, 1.35, 130.0 / juce::jmax (50.0, bpm));
        const double sweepMs        = juce::jlimit (8.0, 48.0, static_cast<double> (baseStrumMs) * tempoScale * rapidScale * directionScale);
        const double perStringDelaySamples = ((sweepMs * 0.001) * sampleRate) / 3.0;

        if (effectiveArt == Articulation::ChuckPalmMute)
        {
            const int chokeSamples = static_cast<int> (juce::jlimit (0.003, 0.012, 0.012 - 0.006 * chuckTightness) * sampleRate);
            for (int s = 0; s < kNumStrings; ++s)
            {
                if (ringingStringNotes[static_cast<size_t> (s)] > 0)
                {
                    StringTriggerEvent chokeEv {}; chokeEv.stringIndex = static_cast<uint8_t> (s);
                    chokeEv.midiNote = ringingStringNotes[static_cast<size_t> (s)]; chokeEv.velocity = 0;
                    chokeEv.articulation = Articulation::ChuckPalmMute; chokeEv.isNoteOff = true;
                    enqueuePendingEvent (subStartSample + chokeSamples, chokeEv);
                    ringingStringNotes[static_cast<size_t> (s)] = 0;
                }
                StringTriggerEvent thumpEv {}; thumpEv.stringIndex = static_cast<uint8_t> (s);
                thumpEv.midiNote = currentVoicing.midiNotes[static_cast<size_t> (s)];
                thumpEv.velocity = static_cast<uint8_t> (juce::jlimit (25, 115, static_cast<int> (70.0f * stepDef.velocityScale * (1.0f - 0.45f * chuckTightness))));
                thumpEv.gateLengthSamples = chokeSamples; thumpEv.articulation = Articulation::ChuckPalmMute; thumpEv.isBodyKnock = (s == 1);
                enqueuePendingEvent (subStartSample + static_cast<int64_t> (s * (perStringDelaySamples * 0.35)), thumpEv);
                StringTriggerEvent thumpOff = thumpEv; thumpOff.velocity = 0; thumpOff.isNoteOff = true;
                enqueuePendingEvent (subStartSample + chokeSamples + 16, thumpOff);
            }
            continue;
        }

        int gateSamples = sixteenthSamples * 2;
        if (effectiveArt == Articulation::BubbleFretMute)
            gateSamples = juce::jmax (static_cast<int> (0.014 * sampleRate), static_cast<int> (static_cast<float> (sixteenthSamples) * juce::jmap (bubbleDepth, 0.65f, 0.35f)));

        static constexpr std::array<float, 4> kDownVelCurve { 1.05f, 0.98f, 0.92f, 0.86f };
        static constexpr std::array<float, 4> kUpVelCurve   { 1.06f, 0.96f, 0.76f, 0.56f };

        for (int orderIdx = 0; orderIdx < kNumStrings; ++orderIdx)
        {
            const int strIdx = isUpstroke ? (kNumStrings - 1 - orderIdx) : orderIdx;
            const uint8_t note = currentVoicing.midiNotes[static_cast<size_t> (strIdx)];
            if (ringingStringNotes[static_cast<size_t> (strIdx)] > 0)
            {
                StringTriggerEvent retriggerOff {}; retriggerOff.stringIndex = static_cast<uint8_t> (strIdx);
                retriggerOff.midiNote = ringingStringNotes[static_cast<size_t> (strIdx)]; retriggerOff.velocity = 0;
                retriggerOff.articulation = effectiveArt; retriggerOff.isNoteOff = true;
                enqueuePendingEvent (subStartSample, retriggerOff);
            }

            const float jitterSamples = nextRandomBipolar() * humanize * static_cast<float> (0.0022 * sampleRate);
            const float jitterVel     = nextRandomBipolar() * humanize * 10.0f;
            const int64_t stringStart = subStartSample + static_cast<int64_t> (juce::jmax (0.0, (static_cast<double> (orderIdx) * perStringDelaySamples) + static_cast<double> (jitterSamples)));
            const float courseTaper   = isUpstroke ? kUpVelCurve[static_cast<size_t> (orderIdx)] : kDownVelCurve[static_cast<size_t> (orderIdx)];
            const int rawVel          = static_cast<int> ((118.0f * stepDef.velocityScale * courseTaper) + jitterVel);

            StringTriggerEvent noteOnEv {};
            noteOnEv.stringIndex = static_cast<uint8_t> (strIdx); noteOnEv.midiNote = note;
            noteOnEv.velocity = static_cast<uint8_t> (juce::jlimit (18, 127, rawVel));
            noteOnEv.gateLengthSamples = gateSamples; noteOnEv.articulation = effectiveArt;
            enqueuePendingEvent (stringStart, noteOnEv);
            ringingStringNotes[static_cast<size_t> (strIdx)] = note;

            if (isDoubleCourse8Str)
            {
                StringTriggerEvent compEv = noteOnEv; compEv.isCompanionCourse = true;
                compEv.velocity = static_cast<uint8_t> (juce::jmax (14, static_cast<int> (noteOnEv.velocity * 0.48f)));
                if (strIdx == 1 && note >= 12) compEv.midiNote = static_cast<uint8_t> (note - 12);
                enqueuePendingEvent (stringStart + static_cast<int64_t> (0.0015 * sampleRate), compEv);
            }

            if (effectiveArt == Articulation::BubbleFretMute)
            {
                StringTriggerEvent gateOffEv = noteOnEv; gateOffEv.velocity = 0; gateOffEv.isNoteOff = true;
                enqueuePendingEvent (stringStart + gateSamples, gateOffEv);
            }
        }
    }
}

void UkeItCookIslandsStrummer::flushDueEventsForBlock (int blockNumSamples, juce::MidiBuffer& midiOut, bool emitMidiAndKeyswitches) noexcept
{
    const int64_t blockStart = totalSamplesProcessed, blockEnd = totalSamplesProcessed + blockNumSamples;
    for (auto& slot : pendingQueue)
    {
        if (! slot.active || slot.triggerSamplePos >= blockEnd) continue;
        const int offset = static_cast<int> (juce::jlimit<int64_t> (0, blockNumSamples - 1, slot.triggerSamplePos - blockStart));
        slot.event.sampleOffset = offset;
        if (numOutputEvents < kMaxScheduledEvents) outputEvents[static_cast<size_t> (numOutputEvents++)] = slot.event;

        if (emitMidiAndKeyswitches && ! slot.event.isCompanionCourse)
        {
            if (! slot.event.isNoteOff && (slot.event.stringIndex == 0 || slot.event.stringIndex == 3))
            {
                uint8_t ksNote = kKeyswitchDown;
                if (slot.event.articulation == Articulation::Upstroke) ksNote = kKeyswitchUp;
                else if (slot.event.articulation == Articulation::ChuckPalmMute) ksNote = kKeyswitchChuck;
                else if (slot.event.articulation == Articulation::BubbleFretMute) ksNote = kKeyswitchBubble;
                midiOut.addEvent (juce::MidiMessage::noteOn (1, ksNote, static_cast<uint8_t> (100)), offset);
                midiOut.addEvent (juce::MidiMessage::noteOff (1, ksNote), juce::jmin (blockNumSamples - 1, offset + 4));
            }
            if (slot.event.isNoteOff) {
                midiOut.addEvent (juce::MidiMessage::noteOff (1, slot.event.midiNote), offset);
                if (ringingStringNotes[slot.event.stringIndex] == slot.event.midiNote) ringingStringNotes[slot.event.stringIndex] = 0;
            } else {
                midiOut.addEvent (juce::MidiMessage::noteOn (1, slot.event.midiNote, slot.event.velocity), offset);
            }
        }
        slot.active = false;
    }
}

void UkeItCookIslandsStrummer::processBlock (juce::AudioBuffer<float>& audioBuffer, juce::MidiBuffer& midiMessages, juce::AudioPlayHead* playHead) noexcept
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = audioBuffer.getNumSamples();
    numOutputEvents = 0;

    const bool isEnabled = (paramEnabled != nullptr) ? (paramEnabled->load (std::memory_order_relaxed) >= 0.5f) : true;
    const float snapAmount = (paramMonofilamentSnap != nullptr) ? paramMonofilamentSnap->load (std::memory_order_relaxed) : 0.78f;
    if (! isEnabled) { monofilamentShaper.processBlock (audioBuffer, snapAmount, lastStrokeWasUp); totalSamplesProcessed += numSamples; return; }

    const auto bodyType      = static_cast<BodyType> (paramBodyType != nullptr ? static_cast<int> (paramBodyType->load (std::memory_order_relaxed)) : 1);
    const auto patternMode   = static_cast<PatternMode> (paramPatternMode != nullptr ? static_cast<int> (paramPatternMode->load (std::memory_order_relaxed)) : 0);
    const auto tuningMode    = static_cast<TuningMode> (paramTuningMode != nullptr ? static_cast<int> (paramTuningMode->load (std::memory_order_relaxed)) : 1);
    const bool useHighAExt   = (paramHighAExtension != nullptr) ? (paramHighAExtension->load (std::memory_order_relaxed) >= 0.5f) : true;
    const bool rapidRoll     = (paramRapidRoll != nullptr) ? (paramRapidRoll->load (std::memory_order_relaxed) >= 0.5f) : true;
    const float baseStrumMs  = (paramStrumSpeedMs != nullptr) ? paramStrumSpeedMs->load (std::memory_order_relaxed) : 24.0f;
    const float swingAmt     = (paramSwingAmount != nullptr) ? paramSwingAmount->load (std::memory_order_relaxed) : 0.08f;
    const float chuckTight   = (paramChuckTightness != nullptr) ? paramChuckTightness->load (std::memory_order_relaxed) : 0.82f;
    const float bubbleDepth  = (paramBubbleMuteDepth != nullptr) ? paramBubbleMuteDepth->load (std::memory_order_relaxed) : 0.75f;
    const float humanizeAmt  = (paramHumanizeAmount != nullptr) ? paramHumanizeAmount->load (std::memory_order_relaxed) : 0.22f;
    const bool brakeBtn      = (paramEndingBrakeTrigger != nullptr) ? (paramEndingBrakeTrigger->load (std::memory_order_relaxed) >= 0.5f) : false;
    const bool emitMidiOut   = (paramMidiOutputMode != nullptr) ? (paramMidiOutputMode->load (std::memory_order_relaxed) >= 0.5f) : true;

    if (brakeBtn && ! lastBrakeButtonState) { endingBrakeArmed = true; endingBrakeStartBar = -1; }
    lastBrakeButtonState = brakeBtn;

    juce::MidiBuffer processedMidi;
    handleIncomingMidi (midiMessages, processedMidi);
    recognizeChordAndBuildVoicing (tuningMode, useHighAExt);

    double bpm = 158.0, blockStartPpq = standalonePpqPosition;
    bool isPlaying = (numHeldNotes > 0);
    if (playHead != nullptr) {
        if (const auto pos = playHead->getPosition()) {
            if (const auto hostBpm = pos->getBpm()) bpm = juce::jlimit (40.0, 260.0, *hostBpm);
            if (pos->getIsPlaying()) { isPlaying = true; if (const auto ppq = pos->getPpqPosition()) blockStartPpq = *ppq; }
        }
    }

    if (! isPlaying || ! currentVoicing.valid) {
        if (wasHostPlaying) {
            for (int s = 0; s < kNumStrings; ++s) {
                if (ringingStringNotes[static_cast<size_t> (s)] > 0) {
                    StringTriggerEvent offEv {}; offEv.stringIndex = static_cast<uint8_t> (s);
                    offEv.midiNote = ringingStringNotes[static_cast<size_t> (s)]; offEv.isNoteOff = true;
                    enqueuePendingEvent (totalSamplesProcessed, offEv); ringingStringNotes[static_cast<size_t> (s)] = 0;
                }
            }
            lastProcessedStepIndex = -1; activeStepAtomic.store (-1, std::memory_order_relaxed);
        }
        wasHostPlaying = false;
    } else {
        wasHostPlaying = true;
        const double beatsPerSample = (bpm / 60.0) / sampleRate;
        const double blockEndPpq = blockStartPpq + (static_cast<double> (numSamples) * beatsPerSample);
        const int64_t firstStepIdx = static_cast<int64_t> (std::floor (blockStartPpq * 4.0));
        const int64_t lastStepIdx  = static_cast<int64_t> (std::floor (blockEndPpq * 4.0));

        for (int64_t stepIdx = firstStepIdx; stepIdx <= lastStepIdx; ++stepIdx) {
            if (stepIdx <= lastProcessedStepIndex) continue;
            const double swingOffsetSteps = ((stepIdx & 1) != 0) ? static_cast<double> (swingAmt) : 0.0;
            const double exactStepPpq = (static_cast<double> (stepIdx) + swingOffsetSteps) * 0.25;
            if (exactStepPpq >= blockStartPpq && exactStepPpq < blockEndPpq) {
                const int sampleOffsetInBlock = static_cast<int> ((exactStepPpq - blockStartPpq) / beatsPerSample);
                const int64_t absoluteTriggerSample = totalSamplesProcessed + juce::jlimit (0, numSamples - 1, sampleOffsetInBlock);
                const int stepInBar16 = static_cast<int> (((stepIdx % 16) + 16) % 16);
                const int currentBar  = static_cast<int> (stepIdx / 16);
                if (endingBrakeArmed && endingBrakeStartBar < 0 && stepInBar16 == 0) endingBrakeStartBar = currentBar;
                const bool brakeThisBar = (endingBrakeArmed && endingBrakeStartBar == currentBar);
                if (endingBrakeArmed && endingBrakeStartBar >= 0 && currentBar > endingBrakeStartBar) { endingBrakeArmed = false; endingBrakeStartBar = -1; }
                lastProcessedStepIndex = stepIdx;
                activeStepAtomic.store (stepInBar16, std::memory_order_relaxed);
                scheduleStrumStroke (absoluteTriggerSample, getStepDefinition (patternMode, stepInBar16, brakeThisBar),
                                     bodyType, rapidRoll, bpm, baseStrumMs, chuckTight, bubbleDepth, humanizeAmt);
            }
        }
        standalonePpqPosition = blockEndPpq;
    }

    flushDueEventsForBlock (numSamples, processedMidi, emitMidiOut);
    if (emitMidiOut) midiMessages.swapWith (processedMidi);
    monofilamentShaper.processBlock (audioBuffer, snapAmount, lastStrokeWasUp);
    totalSamplesProcessed += numSamples;
}

} // namespace UkeIt::StrumEngine
