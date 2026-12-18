#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "GUI/StompLookAndFeel.h"
#include "GUI/StompComponents.h"

class RigPanel final : public juce::Component, private juce::AudioProcessorValueTreeState::Listener,
                       private juce::AsyncUpdater, private juce::Timer
{
public:
    static constexpr int designWidth  = 1440;
    static constexpr int designHeight = 790;

    explicit RigPanel (PrismProcessor&);
    ~RigPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        juce::String title, minLabel, maxLabel;
    };

    Knob& knob (const char* paramID, const juce::String& title, const juce::String& minLabel, const juce::String& maxLabel, const juce::String& tooltip);
    FootSwitch& footswitch (const char* paramID, const juce::String& tooltip);
    ToggleLever& lever (const char* paramID, juce::StringArray legends, juce::Array<int> values, float gap, const juce::String& tooltip);
    void place (Knob&, float cx, float cy, float diameter);

    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override;
    void timerCallback() override;
    void renderStatic();
    float param (const char* id) const { return processor.apvts.getRawParameterValue (id)->load(); }

    PrismProcessor& processor;
    StompLookAndFeel lookAndFeel;

    std::map<juce::String, std::unique_ptr<Knob>> knobs;
    std::map<juce::String, std::unique_ptr<FootSwitch>> switches;
    std::map<juce::String, std::unique_ptr<ToggleLever>> levers;
    std::unique_ptr<LedButton> syncButton;
    std::unique_ptr<DivisionSelector> divisions;
    PanelButton loadIr { "LOAD IR" }, defaultIr { "DEFAULT" };
    ActionLever eraLever { { "1973 DARK SIDE", "1975 WYWH", "1979 THE WALL" }, 24.0f };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TooltipWindow tooltips { this, 700 };

    juce::Image background;
    juce::String echoReadout, irName;
    float grShown = -1.0f;
    bool gateShown = false;
};

class PrismEditor final : public juce::AudioProcessorEditor
{
public:
    explicit PrismEditor (PrismProcessor&);
    ~PrismEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    RigPanel panel;
};
