#include "PluginProcessor.h"
#include "PluginEditor.h"

EitiFormantProcessor::EitiFormantProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Parameters", createParameterLayout())
{
    formantParam = apvts.getRawParameterValue ("formant");
    setLatencySamples (eiti::FormantShifter::latencySamples);
}

juce::AudioProcessorValueTreeState::ParameterLayout
EitiFormantProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "formant", 1 },
        "Formant",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes()
            .withLabel ("st")
            .withStringFromValueFunction ([] (float value, int) {
                return juce::String (value, 1) + " st";
            })));
    return { params.begin(), params.end() };
}

void EitiFormantProcessor::prepareToPlay (double sampleRate, int)
{
    for (auto& shifter : shifters)
        shifter.prepare (sampleRate);
    setLatencySamples (eiti::FormantShifter::latencySamples);
}

void EitiFormantProcessor::releaseResources()
{
    for (auto& shifter : shifters)
        shifter.reset();
}

bool EitiFormantProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    return in == out
           && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void EitiFormantProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const float semitones = formantParam != nullptr ? formantParam->load() : 0.0f;
    const int numChannels = juce::jmin (buffer.getNumChannels(), 2);

    for (int ch = 0; ch < numChannels; ++ch)
    {
        shifters[static_cast<size_t> (ch)].setTargetSemitones (semitones);
        shifters[static_cast<size_t> (ch)].process (buffer.getWritePointer (ch),
                                                     buffer.getNumSamples());
    }

    // Silence any extra output channels the host may have given us.
    for (int ch = numChannels; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());
}

juce::AudioProcessorEditor* EitiFormantProcessor::createEditor()
{
    return new EitiFormantEditor (*this);
}

void EitiFormantProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void EitiFormantProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new EitiFormantProcessor();
}
