#include "PluginEditor.h"

#include <BinaryData.h>

namespace
{
const juce::Colour lime { 0xff8dff1a };

// Recolour a copy of the artwork: saturation/brightness scaled by the
// given factors. Done once at startup; paint() crossfades between copies.
juce::Image recoloured (const juce::Image& source, float saturationScale, float brightnessScale)
{
    juce::Image copy = source.createCopy();
    juce::Image::BitmapData data (copy, juce::Image::BitmapData::readWrite);
    for (int y = 0; y < data.height; ++y)
        for (int x = 0; x < data.width; ++x)
        {
            const auto c = data.getPixelColour (x, y);
            data.setPixelColour (x, y,
                                 c.withSaturation (juce::jmin (1.0f, c.getSaturation() * saturationScale))
                                     .withBrightness (juce::jmin (1.0f, c.getBrightness() * brightnessScale)));
        }
    return copy;
}
} // namespace

EitiFormantEditor::EitiFormantEditor (EitiFormantProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    background = juce::ImageCache::getFromMemory (BinaryData::background_jpg,
                                                  BinaryData::background_jpgSize);
    backgroundGrey = recoloured (background, 0.04f, 0.92f);
    backgroundVivid = recoloured (background, 1.75f, 1.12f);
    // Two layers cut from the same artwork, like the web demo:
    // the black/green rim stays fixed, only the pink knob rotates.
    knobFixed = juce::ImageCache::getFromMemory (BinaryData::knobfixed_png,
                                                 BinaryData::knobfixed_pngSize);
    knobFixedGrey = recoloured (knobFixed, 0.04f, 0.92f);
    knobFixedVivid = recoloured (knobFixed, 1.75f, 1.12f);
    knobRotor = juce::ImageCache::getFromMemory (BinaryData::knobrotor_png,
                                                 BinaryData::knobrotor_pngSize);
    knobRotorGrey = recoloured (knobRotor, 0.04f, 0.92f);
    knobRotorVivid = recoloured (knobRotor, 1.75f, 1.12f);

    setLookAndFeel (&lookAndFeel);

    knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    knob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    knob.setDoubleClickReturnValue (true, 0.0); // double-click = back to 0
    // Knob travel: -135 degrees to +135 degrees.
    knob.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                              juce::MathConstants<float>::pi * 2.75f, true);
    addAndMakeVisible (knob);

    valueLabel.setJustificationType (juce::Justification::centred);
    valueLabel.setFont (juce::FontOptions (32.0f, juce::Font::bold));
    valueLabel.setColour (juce::Label::textColourId, lime);
    addAndMakeVisible (valueLabel);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.apvts, "formant", knob);

    knob.onValueChange = [this] {
        const double v = knob.getValue();
        valueLabel.setText ((v > 0.0 ? "+" : "") + juce::String (v, 1),
                            juce::dontSendNotification);
        repaint(); // background saturation follows the knob
    };
    knob.onValueChange();

    setSize (850, 583); // same aspect as the artwork (1606x1101)
}

EitiFormantEditor::~EitiFormantEditor()
{
    setLookAndFeel (nullptr);
}

void EitiFormantEditor::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const float value = static_cast<float> (knob.getValue());
    const float t = juce::jlimit (-1.0f, 1.0f, value / 12.0f);

    // Artwork, crossfading to grey towards -12 and to vivid towards +12.
    g.drawImage (background, bounds);
    if (t < -0.005f)
    {
        g.setOpacity (-t * 0.94f);
        g.drawImage (backgroundGrey, bounds);
        g.setOpacity (1.0f);
    }
    else if (t > 0.005f)
    {
        g.setOpacity (t * 0.88f);
        g.drawImage (backgroundVivid, bounds);
        g.setOpacity (1.0f);
    }

    // Display: the artwork's baked "+0 / SEMITONES" was erased from the
    // background asset; this paints ONE clean display inside the frame
    // and the live value label sits on top. No photo text behind.
    {
        const juce::Rectangle<float> display (324.0f, 401.0f, 204.0f, 68.0f);
        juce::ColourGradient gradient (juce::Colour (0xff0a1440), display.getTopLeft(),
                                       juce::Colour (0xff04081f), display.getBottomLeft(),
                                       false);
        g.setGradientFill (gradient);
        g.fillRoundedRectangle (display, 9.0f);
        g.setColour (lime.withAlpha (t < 0.0f ? 0.55f : 0.95f));
        g.drawRoundedRectangle (display.reduced (1.0f), 9.0f, 2.0f);

        g.setColour (juce::Colours::white.withAlpha (t < 0.0f ? 0.65f : 0.92f));
        g.setFont (juce::FontOptions (11.0f));
        g.drawText ("S E M I T O N E S",
                    juce::Rectangle<float> (display.getX(), 446.0f, display.getWidth(), 16.0f),
                    juce::Justification::centred);
    }
}

void EitiFormantEditor::paintOverChildren (juce::Graphics& g)
{
    // Two layers, like the web demo: the black/green rim around the knob
    // stays FIXED; only the pink knob inside (toothed ring + face +
    // pointer) rotates, like turning a nut.
    const float value = static_cast<float> (knob.getValue());
    const float t = juce::jlimit (-1.0f, 1.0f, value / 12.0f);
    const float rotation = value / 24.0f * juce::MathConstants<float>::pi * 1.5f;
    // Knob centre/size in the artwork, scaled to the 850x583 window
    // (demo: left 50.12%, top 44.32%, width 34.87%).
    const juce::Point<float> centre (426.0f, 258.4f);
    const auto spriteBounds = juce::Rectangle<float> (296.4f, 296.4f).withCentre (centre);

    const auto drawLayer = [&] (const juce::Image& normal,
                                const juce::Image& grey,
                                const juce::Image& vivid)
    {
        g.setOpacity (1.0f);
        g.drawImage (normal, spriteBounds);
        if (t < -0.005f)
        {
            g.setOpacity (-t * 0.94f);
            g.drawImage (grey, spriteBounds);
        }
        else if (t > 0.005f)
        {
            g.setOpacity (t * 0.88f);
            g.drawImage (vivid, spriteBounds);
        }
        g.setOpacity (1.0f);
    };

    // Fixed rim first, no rotation.
    drawLayer (knobFixed, knobFixedGrey, knobFixedVivid);

    // Pink rotor on top, rotating as one piece.
    g.saveState();
    g.addTransform (juce::AffineTransform::rotation (rotation, centre.x, centre.y));
    drawLayer (knobRotor, knobRotorGrey, knobRotorVivid);
    g.restoreState();
}

void EitiFormantEditor::resized()
{
    // Centred on the knob in the artwork (426, 258).
    knob.setBounds (246, 78, 360, 360);
    // Centred in the artwork display, above the SEMITONES caption.
    valueLabel.setBounds (324, 406, 204, 38);
}

void EitiFormantEditor::KnobLookAndFeel::drawRotarySlider (
    juce::Graphics&, int, int, int, int,
    float, float, float,
    juce::Slider&)
{
    // Nothing to draw: the knob sprite is painted in paintOverChildren.
    // No arc, ring or tick marks are drawn around the knob.
}
