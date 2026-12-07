#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include <array>

class KoaStudioLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    KoaStudioLookAndFeel();

    void drawRotarySlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPosProportional,
                           float rotaryStartAngle,
                           float rotaryEndAngle,
                           juce::Slider& slider) override;
};

class UkeItAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                        private juce::Timer
{
public:
    explicit UkeItAudioProcessorEditor (UkeItAudioProcessor&);
    ~UkeItAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    UkeItAudioProcessor& audioProcessor;
    KoaStudioLookAndFeel koaLookAndFeel;

    juce::ComboBox bodyTypeBox;
    juce::ComboBox patternModeBox;
    juce::ComboBox tuningModeBox;
    juce::ToggleButton highAExtToggle { "High-A 5th Fret" };
    juce::ToggleButton rapidRollToggle { "Kuki Rapid Roll" };
    juce::TextButton endingBrakeButton { "Medley Ending Brake" };

    juce::Slider bodyResSlider;
    juce::Slider strumSpeedSlider;
    juce::Slider monofilamentSnapSlider;
    juce::Slider bubbleMuteSlider;
    juce::Slider islandVerbSlider;
    juce::Slider masterGainSlider;

    juce::Label bodyResLabel { {}, "Body Res" };
    juce::Label strumSpeedLabel { {}, "Strum Speed" };
    juce::Label monoSnapLabel { {}, "Monofilament" };
    juce::Label bubbleMuteLabel { {}, "Bubble Gate" };
    juce::Label islandVerbLabel { {}, "Island Verb" };
    juce::Label masterGainLabel { {}, "Master Out" };

    struct ChordPadSpec { const char* name; int rootMidi; bool isMajor; };
    static constexpr std::array<ChordPadSpec, 8> kChordPads {{
        { "C",  60, true  },
        { "G",  67, true  },
        { "Am", 69, false },
        { "F",  65, true  },
        { "D",  62, true  },
        { "Em", 64, false },
        { "Dm", 62, false },
        { "E7", 64, true  }
    }};
    std::array<juce::TextButton, 8> chordPadButtons;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> bodyTypeAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> patternModeAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> tuningModeAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> highAExtAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> rapidRollAtt;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bodyResAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> strumSpeedAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> monoSnapAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bubbleMuteAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> islandVerbAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> masterGainAtt;

    int activeStepDisplay = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UkeItAudioProcessorEditor)
};
