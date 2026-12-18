#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "StompLookAndFeel.h"

/** Heavy chrome footswitch for an on/off parameter. */
class FootSwitch final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit FootSwitch (juce::RangedAudioParameter&);
    bool isOn() const noexcept { return on; }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    std::function<void()> onChange;

private:
    juce::ParameterAttachment attachment;
    bool on = true, pressed = false;
};

/*  Metal bat toggle with its legends listed to the right, top to bottom.
    2 or 3 positions; legend i sets parameter value values[i]. Click a legend or the lever. */
class ToggleLever final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ToggleLever (juce::RangedAudioParameter&, juce::StringArray legends, juce::Array<int> values, float legendGap = 20.0f);
    int getPosition() const noexcept { return position; }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    std::function<void()> onChange;

private:
    juce::ParameterAttachment attachment;
    juce::StringArray legends;
    juce::Array<int> values;
    float gap;
    int position = 0;
};

/** Small rectangular latching button with an LED, for DAW SYNC. */
class LedButton final : public juce::Component, public juce::SettableTooltipClient
{
public:
    LedButton (juce::RangedAudioParameter&, const juce::String& text, juce::Colour ledColour);
    bool isOn() const noexcept { return on; }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void enablementChanged() override { repaint(); }

private:
    juce::ParameterAttachment attachment;
    juce::String text;
    juce::Colour led;
    bool on = false;
};

/** Small latching buttons in a grid for a choice parameter (delay division). */
class DivisionSelector final : public juce::Component, public juce::SettableTooltipClient
{
public:
    DivisionSelector (juce::RangedAudioParameter&, juce::StringArray labels, juce::Colour ledColour, int columns = 2);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void enablementChanged() override { repaint(); }

private:
    juce::Rectangle<float> cell (int i) const;
    juce::ParameterAttachment attachment;
    juce::StringArray labels;
    juce::Colour led;
    int columns = 2, index = 0;
};

/** Plain momentary panel button. */
class PanelButton final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PanelButton (const juce::String& text) : label (text) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override { down = false; repaint(); if (contains (e.getPosition()) && onClick) onClick(); }
    std::function<void()> onClick;

private:
    juce::String label;
    bool down = false;
};

/** Lever that is not tied to a parameter: shows a position and reports clicks (ERA switch). */
class ActionLever final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ActionLever (juce::StringArray legends, float legendGap = 20.0f);
    void setPosition (int p) { if (p != position) { position = p; repaint(); } }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    std::function<void (int)> onSelect;

private:
    juce::StringArray legends;
    float gap;
    int position = 0;
};

/** Draws a metal bat lever with legends (shared by ToggleLever and ActionLever). */
void drawLever (juce::Graphics&, juce::Rectangle<float> bounds, const juce::StringArray& legends, int position, float gap);

/** Glowing jewel LED. */
void drawLed (juce::Graphics&, juce::Point<float> centre, float radius, juce::Colour, bool lit);
