#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <map>

namespace Stomp
{
    const juce::Colour enclosure { 0xff0b0c10 };
    const juce::Colour subPanel  { 0xff13151c };
    const juce::Colour subPanelHi{ 0xff222936 };
    const juce::Colour legend    { 0xffd9dbe0 };
    const juce::Colour legendDim { 0xff7d828c };
    const juce::Colour cyan      { 0xff62d6ff };
    const juce::Colour amber     { 0xfff2a645 };
    const juce::Colour amberLed  { 0xffff6a2a };

    /** Bold font squeezed horizontally, for the condensed boutique lettering. */
    juce::Font font (float height, bool bold = true, float squeeze = 0.86f);
}

/** Fluted black knobs with chrome tops, and the dark preset menu. */
class StompLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    StompLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return Stomp::font (19.0f, false, 0.92f); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override { return Stomp::font (17.0f, false, 0.92f); }
    juce::Font getSliderPopupFont (juce::Slider&) override { return Stomp::font (15.0f); }

private:
    const juce::Image& getChromeTop (int diameterPx);
    std::map<int, juce::Image> chromeCache;
};
