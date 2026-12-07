#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include <array>
#include <atomic>
#include <cstdint>

namespace UkeIt::StrumEngine
{

namespace ParamIDs
{
    inline constexpr const char* enabled            = "ukeit_strum_enabled";
    inline constexpr const char* bodyType           = "ukeit_strum_body_type";
    inline constexpr const char* patternMode        = "ukeit_strum_pattern_mode";
    inline constexpr const char* tuningMode         = "ukeit_strum_tuning_mode";
    inline constexpr const char* highAExtension     = "ukeit_strum_high_a_ext";
    inline constexpr const char* rapidRoll          = "ukeit_strum_rapid_roll";
    inline constexpr const char* bodyResonance      = "ukeit_strum_body_res";
    inline constexpr const char* strumSpeedMs       = "ukeit_strum_speed_ms";
    inline constexpr const char* swingAmount        = "ukeit_strum_swing";
    inline constexpr const char* chuckTightness     = "ukeit_strum_chuck_tightness";
    inline constexpr const char* bubbleMuteDepth    = "ukeit_strum_bubble_mute_depth";
    inline constexpr const char* monofilamentSnap   = "ukeit_strum_monofilament_snap";
    inline constexpr const char* humanizeAmount     = "ukeit_strum_humanize_amount";
    inline constexpr const char* endingBrakeTrigger = "ukeit_strum_ending_brake";
    inline constexpr const char* midiOutputMode     = "ukeit_strum_midi_out_mode";
}

enum class BodyType : int { KoaConcert = 0, KukiTamanu8 = 1, ResonatorBanjo = 2 };
enum class PatternMode : int { StringBandGallop = 0, TahitianBubble = 1, SlowImeneRoll = 2, MedleyEndingBrake = 3 };
enum class TuningMode : int { StandardReentrant = 0, CookIslandsHighOct = 1 };
enum class Articulation : uint8_t { GhostSwing = 0, Downstroke = 1, Upstroke = 2, ChuckPalmMute = 3, BubbleFretMute = 4 };
enum class ChordQuality : uint8_t { Major = 0, Minor, Dominant7, Major7, Diminished, Sus4 };

struct ChordVoicing
{
    int rootPitchClass = 0;
    ChordQuality quality = ChordQuality::Major;
    std::array<int8_t, 4> frets { 0, 0, 0, 3 };
    std::array<uint8_t, 4> midiNotes { 67, 72, 76, 69 };
    bool valid = false;
};

struct StringTriggerEvent
{
    int sampleOffset = 0;
    uint8_t stringIndex = 0;
    uint8_t midiNote = 60;
    uint8_t velocity = 100;
    int gateLengthSamples = 0;
    Articulation articulation = Articulation::Downstroke;
    bool isNoteOff = false;
    bool isBodyKnock = false;
    bool isCompanionCourse = false;
};

class MonofilamentSnapShaper
{
public:
    void prepare (double sampleRate, int maxBlockSize) noexcept;
    void reset() noexcept;
    void processBlock (juce::AudioBuffer<float>& buffer, float snapAmount, bool isUpstroke = false) noexcept;

private:
    double currentSampleRate = 44100.0;
    float lastSnapAmount = -1.0f;
    bool lastUpstrokeState = false;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedSnap;

    struct BiquadState
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f;
        float z1 = 0.0f, z2 = 0.0f;
        float envFast = 0.0f, envSlow = 0.0f;
    };
    std::array<BiquadState, 2> channels {};
    void updateFilterCoefficients (float snapAmount, bool isUpstroke) noexcept;
};

class UkeItCookIslandsStrummer
{
public:
    static constexpr int kMaxScheduledEvents = 256;
    static constexpr int kNumStrings = 4;
    static constexpr uint8_t kKeyswitchDown   = 12;
    static constexpr uint8_t kKeyswitchUp     = 14;
    static constexpr uint8_t kKeyswitchChuck  = 16;
    static constexpr uint8_t kKeyswitchBubble = 17;

    UkeItCookIslandsStrummer() = default;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void prepare (double sampleRate, int maxBlockSize) noexcept;
    void reset() noexcept;
    void bindParameters (juce::AudioProcessorValueTreeState& apvts) noexcept;
    void processBlock (juce::AudioBuffer<float>& audioBuffer,
                       juce::MidiBuffer& midiMessages,
                       juce::AudioPlayHead* playHead) noexcept;

    [[nodiscard]] int getNumStringEvents() const noexcept { return numOutputEvents; }
    [[nodiscard]] const StringTriggerEvent& getStringEvent (int index) const noexcept
    {
        return outputEvents[static_cast<size_t> (juce::jlimit (0, kMaxScheduledEvents - 1, index))];
    }

    [[nodiscard]] int getCurrentStep16() const noexcept { return activeStepAtomic.load (std::memory_order_relaxed); }
    [[nodiscard]] int getRecognizedRoot() const noexcept { return recognizedRootAtomic.load (std::memory_order_relaxed); }
    [[nodiscard]] int getRecognizedQuality() const noexcept { return recognizedQualityAtomic.load (std::memory_order_relaxed); }

private:
    struct StepDefinition { Articulation articulation = Articulation::GhostSwing; float velocityScale = 0.0f; bool isRoll32nd = false; };
    struct PendingDelayedEvent { bool active = false; int64_t triggerSamplePos = 0; StringTriggerEvent event {}; };

    std::atomic<float>* paramEnabled = nullptr;
    std::atomic<float>* paramBodyType = nullptr;
    std::atomic<float>* paramPatternMode = nullptr;
    std::atomic<float>* paramTuningMode = nullptr;
    std::atomic<float>* paramHighAExtension = nullptr;
    std::atomic<float>* paramRapidRoll = nullptr;
    std::atomic<float>* paramBodyResonance = nullptr;
    std::atomic<float>* paramStrumSpeedMs = nullptr;
    std::atomic<float>* paramSwingAmount = nullptr;
    std::atomic<float>* paramChuckTightness = nullptr;
    std::atomic<float>* paramBubbleMuteDepth = nullptr;
    std::atomic<float>* paramMonofilamentSnap = nullptr;
    std::atomic<float>* paramHumanizeAmount = nullptr;
    std::atomic<float>* paramEndingBrakeTrigger = nullptr;
    std::atomic<float>* paramMidiOutputMode = nullptr;

    double sampleRate = 44100.0;
    int64_t totalSamplesProcessed = 0;
    double standalonePpqPosition = 0.0;
    int64_t lastProcessedStepIndex = -1;
    bool wasHostPlaying = false;
    bool lastStrokeWasUp = false;
    bool lastBrakeButtonState = false;
    bool endingBrakeArmed = false;
    int endingBrakeStartBar = -1;

    std::array<bool, 128> heldNotes {};
    int numHeldNotes = 0;
    ChordVoicing currentVoicing {};
    std::array<uint8_t, kNumStrings> ringingStringNotes { 0, 0, 0, 0 };
    std::array<PendingDelayedEvent, kMaxScheduledEvents> pendingQueue {};
    std::array<StringTriggerEvent, kMaxScheduledEvents> outputEvents {};
    int numOutputEvents = 0;
    uint32_t rngState = 0x5A17C0DEu;
    MonofilamentSnapShaper monofilamentShaper;

    std::atomic<int> activeStepAtomic { -1 };
    std::atomic<int> recognizedRootAtomic { 0 };
    std::atomic<int> recognizedQualityAtomic { 0 };

    float nextRandomBipolar() noexcept;
    void handleIncomingMidi (const juce::MidiBuffer& midiIn, juce::MidiBuffer& passthroughMidi) noexcept;
    void recognizeChordAndBuildVoicing (TuningMode tuning, bool useHighAExt) noexcept;
    StepDefinition getStepDefinition (PatternMode mode, int stepInBar16, bool brakeActive) const noexcept;
    void scheduleStrumStroke (int64_t strokeSamplePos, const StepDefinition& stepDef, BodyType body, bool rapidRoll,
                              double bpm, float baseStrumMs, float chuckTightness, float bubbleDepth, float humanize) noexcept;
    void enqueuePendingEvent (int64_t triggerSamplePos, const StringTriggerEvent& ev) noexcept;
    void flushDueEventsForBlock (int blockNumSamples, juce::MidiBuffer& midiOut, bool emitMidiAndKeyswitches) noexcept;
};

} // namespace UkeIt::StrumEngine
