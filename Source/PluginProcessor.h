#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/Rig.h"
#include "Presets.h"
#include <map>
#include <string_view>

class PrismProcessor final : public juce::AudioProcessor
{
public:
    PrismProcessor();
    ~PrismProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "PRISM 73"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    // The ERA switch settings are also the host's program list
    int getNumPrograms() override { return (int) getEraPresets().size(); }
    int getCurrentProgram() override { return currentEra; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Cabinet impulse response
    void loadImpulseResponse (const juce::File&);
    void useDefaultImpulseResponse();
    juce::String getImpulseResponseName() const;

    const PrismRig& getRig() const noexcept { return rig; }
    double getHostBpm() const noexcept { return hostBpm.load(); }

    juce::AudioProcessorValueTreeState apvts;

private:
    juce::AudioProcessorEditor* createEditor() override;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    PrismRig::Settings readSettings() const;
    float value (const char* id) const;

    PrismRig rig;
    juce::AudioBuffer<float> work;
    int maxBlock = 512;
    int currentEra = 0;
    std::atomic<double> hostBpm { 120.0 };
    std::map<std::string_view, std::atomic<float>*> raw;   // keys point at the parameters' own ID text: no allocation on lookup

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PrismProcessor)
};
