#include "PluginEditor.h"

KoaStudioLookAndFeel::KoaStudioLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff110906));
    setColour (juce::ComboBox::textColourId, juce::Colour (0xfffdf8f0));
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff422b1d));
    setColour (juce::ComboBox::arrowColourId, juce::Colour (0xfff7c348));

    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1e130c));
    setColour (juce::PopupMenu::textColourId, juce::Colour (0xfffdf8f0));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff47210d));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colour (0xfff7c348));

    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1e130c));
    setColour (juce::TextButton::textColourOffId, juce::Colour (0xfffdf8f0));
    setColour (juce::ToggleButton::textColourId, juce::Colour (0xfffdf8f0));
    setColour (juce::ToggleButton::tickColourId, juce::Colour (0xfff7c348));
}

void KoaStudioLookAndFeel::drawRotarySlider (juce::Graphics& g,
                                             int x, int y, int width, int height,
                                             float sliderPos,
                                             float rotaryStartAngle,
                                             float rotaryEndAngle,
                                             juce::Slider&)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (6.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    g.setColour (juce::Colour (0xff110906));
    g.fillEllipse (bounds);
    g.setColour (juce::Colour (0xff422b1d));
    g.drawEllipse (bounds, 1.5f);

    juce::Path trackArc;
    trackArc.addCentredArc (centre.x, centre.y, radius - 4.0f, radius - 4.0f,
                            0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (juce::Colour (0xff332116));
    g.strokePath (trackArc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path valueArc;
    valueArc.addCentredArc (centre.x, centre.y, radius - 4.0f, radius - 4.0f,
                            0.0f, rotaryStartAngle, angle, true);
    g.setColour (juce::Colour (0xfff7c348));
    g.strokePath (valueArc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path pointer;
    const float pointerLen = radius * 0.58f;
    pointer.addRoundedRectangle (-1.5f, -radius + 7.0f, 3.0f, pointerLen, 1.5f);
    pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
    g.setColour (juce::Colour (0xfffdf8f0));
    g.fillPath (pointer);
}

UkeItAudioProcessorEditor::UkeItAudioProcessorEditor (UkeItAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setLookAndFeel (&koaLookAndFeel);
    setSize (780, 480);

    bodyTypeBox.addItemList ({ "Koa Concert", "Kuki Tamanu 8-Str", "Resonator Banjo" }, 1);
    patternModeBox.addItemList ({
        "1. String-Band Gallop (Fast 'Ukarere)",
        "2. Tahitian-Kuki Bubble Cross-Strum",
        "3. Slow 'Imene / Ballad Roll",
        "4. Medley Ending Brake"
    }, 1);
    tuningModeBox.addItemList ({
        "Standard Re-Entrant (G4-C4-E4-A4)",
        "Cook Islands High-Octave (G4-C5-E5-A4)"
    }, 1);

    addAndMakeVisible (bodyTypeBox);
    addAndMakeVisible (patternModeBox);
    addAndMakeVisible (tuningModeBox);
    addAndMakeVisible (highAExtToggle);
    addAndMakeVisible (rapidRollToggle);

    endingBrakeButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff4c1d24));
    endingBrakeButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xfffecdd3));
    endingBrakeButton.onClick = [this] { audioProcessor.triggerUiEndingBrake(); };
    addAndMakeVisible (endingBrakeButton);

    bodyTypeAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (audioProcessor.apvts, UkeIt::StrumEngine::ParamIDs::bodyType, bodyTypeBox);
    patternModeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (audioProcessor.apvts, UkeIt::StrumEngine::ParamIDs::patternMode, patternModeBox);
    tuningModeAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (audioProcessor.apvts, UkeIt::StrumEngine::ParamIDs::tuningMode, tuningModeBox);
    highAExtAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (audioProcessor.apvts, UkeIt::StrumEngine::ParamIDs::highAExtension, highAExtToggle);
    rapidRollAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (audioProcessor.apvts, UkeIt::StrumEngine::ParamIDs::rapidRoll, rapidRollToggle);

    auto configureKnob = [this] (juce::Slider& slider, juce::Label& label)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 18);
        slider.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xfff7c348));
        slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (slider);

        label.setJustificationType (juce::Justification::centred);
        label.setFont (juce::Font (11.5f, juce::Font::bold));
        label.setColour (juce::Label::textColourId, juce::Colour (0xffd6c3b0));
        addAndMakeVisible (label);
    };

    configureKnob (bodyResSlider, bodyResLabel);
    configureKnob (strumSpeedSlider, strumSpeedLabel);
    configureKnob (monofilamentSnapSlider, monoSnapLabel);
    configureKnob (bubbleMuteSlider, bubbleMuteLabel);
    configureKnob (islandVerbSlider, islandVerbLabel);
    configureKnob (masterGainSlider, masterGainLabel);

    bodyResAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, UkeIt::StrumEngine::ParamIDs::bodyResonance, bodyResSlider);
    strumSpeedAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, UkeIt::StrumEngine::ParamIDs::strumSpeedMs, strumSpeedSlider);
    monoSnapAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, UkeIt::StrumEngine::ParamIDs::monofilamentSnap, monofilamentSnapSlider);
    bubbleMuteAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, UkeIt::StrumEngine::ParamIDs::bubbleMuteDepth, bubbleMuteSlider);
    islandVerbAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "ukeit_island_verb", islandVerbSlider);
    masterGainAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "ukeit_master_gain", masterGainSlider);

    for (size_t i = 0; i < kChordPads.size(); ++i)
    {
        auto& btn = chordPadButtons[i];
        btn.setButtonText (kChordPads[i].name);
        btn.onClick = [this, i]
        {
            audioProcessor.triggerUiChordAudition (kChordPads[i].rootMidi, kChordPads[i].isMajor, false);
        };
        addAndMakeVisible (btn);
    }

    startTimerHz (30);
}

UkeItAudioProcessorEditor::~UkeItAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void UkeItAudioProcessorEditor::timerCallback()
{
    const int step = audioProcessor.cookIslandsStrummer.getCurrentStep16();
    if (step != activeStepDisplay)
    {
        activeStepDisplay = step;
        repaint();
    }
}

void UkeItAudioProcessorEditor::paint (juce::Graphics& g)
{
    juce::ColourGradient bgGrad (juce::Colour (0xff28180f), 0.0f, 0.0f,
                                 juce::Colour (0xff130b07), 0.0f, static_cast<float> (getHeight()), false);
    g.setGradientFill (bgGrad);
    g.fillAll();

    auto faceplate = getLocalBounds().reduced (12).toFloat();
    g.setColour (juce::Colour (0xff1e130c));
    g.fillRoundedRectangle (faceplate, 14.0f);
    g.setColour (juce::Colour (0xff422b1d));
    g.drawRoundedRectangle (faceplate, 14.0f, 1.5f);

    g.setColour (juce::Colour (0xfffdf8f0));
    g.setFont (juce::Font (22.0f, juce::Font::bold));
    g.drawText ("UKe-It", 28, 22, 95, 28, juce::Justification::left);

    g.setColour (juce::Colour (0xff2dd4bf));
    g.setFont (juce::Font (11.5f, juce::Font::bold));
    g.drawText ("KUKI AIRANI STRUM ENGINE  |  TAMANU & KOA VST3", 120, 26, 380, 22, juce::Justification::left);

    auto stepArea = juce::Rectangle<float> (28.0f, 168.0f, static_cast<float> (getWidth() - 56), 28.0f);
    g.setColour (juce::Colour (0xff110906));
    g.fillRoundedRectangle (stepArea, 8.0f);

    const float cellW = (stepArea.getWidth() - 34.0f) / 16.0f;
    for (int s = 0; s < 16; ++s)
    {
        auto cell = juce::Rectangle<float> (stepArea.getX() + 10.0f + s * (cellW + 1.0f),
                                            stepArea.getY() + 5.0f, cellW - 2.0f, 18.0f);
        const bool isCurrent = (s == activeStepDisplay);
        const bool isBeat = (s % 4 == 0);
        g.setColour (isCurrent ? juce::Colour (0xfff7c348)
                               : (isBeat ? juce::Colour (0xff47210d) : juce::Colour (0xff26170f)));
        g.fillRoundedRectangle (cell, 4.0f);
    }

    g.setColour (juce::Colour (0xff9e8772));
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    g.drawText ("CLICK CHORD PADS TO AUDITION STRUM ENGINE (OR SEND MIDI CHORDS FROM DAW):",
                28, 355, getWidth() - 56, 18, juce::Justification::left);
}

void UkeItAudioProcessorEditor::resized()
{
    patternModeBox.setBounds (28, 64, 275, 30);
    bodyTypeBox.setBounds (313, 64, 175, 30);
    tuningModeBox.setBounds (498, 64, 254, 30);

    highAExtToggle.setBounds (28, 108, 165, 28);
    rapidRollToggle.setBounds (203, 108, 165, 28);
    endingBrakeButton.setBounds (562, 108, 190, 28);

    const int knobY = 232;
    const int knobW = 108;
    const int knobH = 98;
    const int startX = 28;
    const int gap = 14;

    juce::Slider* sliders[] = { &bodyResSlider, &strumSpeedSlider, &monofilamentSnapSlider, &bubbleMuteSlider, &islandVerbSlider, &masterGainSlider };
    juce::Label* labels[]   = { &bodyResLabel,  &strumSpeedLabel,  &monoSnapLabel,          &bubbleMuteLabel,  &islandVerbLabel,  &masterGainLabel };

    for (int i = 0; i < 6; ++i)
    {
        const int x = startX + i * (knobW + gap);
        labels[i]->setBounds (x, knobY - 20, knobW, 18);
        sliders[i]->setBounds (x, knobY, knobW, knobH);
    }

    const int padY = 380;
    const int padW = 82;
    const int padH = 54;
    for (int i = 0; i < 8; ++i)
    {
        chordPadButtons[static_cast<size_t> (i)].setBounds (28 + i * (padW + 10), padY, padW, padH);
    }
}
