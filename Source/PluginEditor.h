#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"

// One giant knob over the EITI graffiti artwork (embedded background image).
class EitiFormantEditor final : public juce::AudioProcessorEditor
{
public:
    explicit EitiFormantEditor (EitiFormantProcessor&);
    ~EitiFormantEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

private:
    class KnobLookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                               float sliderPosProportional, float rotaryStartAngle,
                               float rotaryEndAngle, juce::Slider&) override;
    };

    EitiFormantProcessor& processor;
    KnobLookAndFeel lookAndFeel;
    juce::Slider knob;
    juce::Label valueLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    juce::Image background;      // artwork as-is (value = 0)
    juce::Image backgroundGrey;  // desaturated copy (value -> -12)
    juce::Image backgroundVivid; // saturated/bright copy (value -> +12)
    juce::Image knobFixed;       // black/green rim around the knob; NEVER rotates
    juce::Image knobFixedGrey;
    juce::Image knobFixedVivid;
    juce::Image knobRotor;       // pink knob + pointer; the only part that rotates
    juce::Image knobRotorGrey;
    juce::Image knobRotorVivid;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EitiFormantEditor)
};
