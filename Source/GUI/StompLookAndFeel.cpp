#include "StompLookAndFeel.h"

#include <cmath>

using namespace juce;

Font Stomp::font (float height, bool bold, float squeeze)
{
    return Font (FontOptions (height, bold ? Font::bold : Font::plain)).withHorizontalScale (squeeze);
}

StompLookAndFeel::StompLookAndFeel()
{
    setColour (PopupMenu::backgroundColourId, Colour (0xff15171d));
    setColour (PopupMenu::textColourId, Stomp::legend);
    setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff2a3140));
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (ComboBox::textColourId, Colours::white);
    setColour (BubbleComponent::backgroundColourId, Colour (0xee15171d));
    setColour (BubbleComponent::outlineColourId, Colour (0xff4a5160));
    setColour (TooltipWindow::textColourId, Stomp::legend);
}

const Image& StompLookAndFeel::getChromeTop (int d)
{
    if (auto it = chromeCache.find (d); it != chromeCache.end())
        return it->second;

    Image img (Image::ARGB, d, d, true);
    {
        Image::BitmapData px (img, Image::BitmapData::writeOnly);
        const float r = d * 0.5f, light = -0.8f;
        Random rng (67);
        std::vector<float> rings ((size_t) d * 2 + 2);
        for (auto& n : rings) n = (rng.nextFloat() - 0.5f) * 0.06f;

        for (int y = 0; y < d; ++y)
            for (int x = 0; x < d; ++x)
            {
                const float dx = (float) x + 0.5f - r, dy = (float) y + 0.5f - r;
                const float dist = std::sqrt (dx * dx + dy * dy);
                if (dist > r) continue;

                const float a = std::atan2 (dy, dx);
                // Brushed chrome: bright conic reflections, a dome shading, fine spun rings
                float v = 0.70f + 0.24f * std::cos (2.0f * (a - light)) + 0.06f * std::cos (4.0f * (a - light) + 0.6f);
                v *= 1.0f - 0.25f * std::pow (dist / r, 3.0f);
                v += rings[(size_t) (dist * 2.0f) % rings.size()];
                const float edge = (r - dist) / r;
                if (edge < 0.06f) v *= 0.55f + 0.45f * (edge / 0.06f);
                v = jlimit (0.0f, 1.0f, v);
                px.setPixelColour (x, y, Colour::fromFloatRGBA (v * 0.97f, v * 0.985f, v, jlimit (0.0f, 1.0f, r - dist)));
            }
    }
    return chromeCache.emplace (d, std::move (img)).first->second;
}

static Point<float> polar (Point<float> c, float a, float r) { return { c.x + r * std::sin (a), c.y - r * std::cos (a) }; }

void StompLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int width, int height,
                                         float pos, float startAngle, float endAngle, Slider& slider)
{
    const auto b = Rectangle<int> (x, y, width, height).toFloat().reduced (3.0f);
    const auto c = b.getCentre();
    const float R = jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float alpha = slider.isEnabled() ? 1.0f : 0.4f;

    // Fluted black skirt: nine soft lobes
    Path skirt;
    const int lobes = 9, steps = 180;
    for (int i = 0; i <= steps; ++i)
    {
        const float a = MathConstants<float>::twoPi * (float) i / (float) steps;
        const float r = R * (0.93f + 0.07f * std::cos ((float) lobes * a));
        const auto p = polar (c, a, r);
        if (i == 0) skirt.startNewSubPath (p); else skirt.lineTo (p);
    }
    skirt.closeSubPath();

    DropShadow (Colours::black.withAlpha (0.85f * alpha), (int) (R * 0.3f), { 0, (int) (R * 0.12f) }).drawForPath (g, skirt);
    g.setGradientFill (ColourGradient (Colour (0xff353840).withAlpha (alpha), c.x, c.y - R,
                                       Colour (0xff050507).withAlpha (alpha), c.x, c.y + R, false));
    g.fillPath (skirt);

    // Lobe highlights
    for (int i = 0; i < lobes; ++i)
    {
        const float a = MathConstants<float>::twoPi * (float) i / (float) lobes;
        const float lit = 0.5f + 0.5f * std::cos (a + 0.4f);
        g.setColour (Colours::white.withAlpha ((0.05f + 0.12f * lit) * alpha));
        g.fillEllipse (Rectangle<float> (R * 0.16f, R * 0.16f).withCentre (polar (c, a, R * 0.84f)));
    }

    // White indicator line on the skirt
    g.setColour (Colours::white.withAlpha (alpha));
    g.drawLine (Line<float> (polar (c, angle, R * 0.62f), polar (c, angle, R * 0.97f)), jmax (2.2f, R * 0.06f));

    // Chrome top
    const float capR = R * 0.6f;
    {
        const float scale = jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const auto& top = getChromeTop (jmax (8, roundToInt (capR * 2.0f * scale)));
        g.setOpacity (alpha);
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.drawImage (top, Rectangle<float> (capR * 2.0f, capR * 2.0f).withCentre (c));
        g.setOpacity (1.0f);
        g.setColour (Colours::black.withAlpha (0.6f * alpha));
        g.drawEllipse (Rectangle<float> (capR * 2.0f, capR * 2.0f).withCentre (c), 1.0f);
    }
}

void StompLookAndFeel::drawComboBox (Graphics& g, int width, int height, bool, int, int, int, int, ComboBox& box)
{
    const auto b = Rectangle<int> (0, 0, width, height).toFloat().reduced (1.0f);
    g.setColour (Colour (0xff0f1014));
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (Colours::black);
    g.drawRoundedRectangle (b, 6.0f, 1.5f);
    g.setColour (Colours::white.withAlpha (box.isMouseOver() ? 0.16f : 0.08f));
    g.drawRoundedRectangle (b.reduced (1.5f), 5.0f, 1.0f);

    g.setColour (Stomp::legendDim);
    g.setFont (getComboBoxFont (box));
    g.drawText ("PRESETS:", Rectangle<float> (14.0f, 0.0f, 90.0f, (float) height), Justification::centredLeft, false);

    Path arrow;
    const float ax = (float) width - 24.0f, ay = (float) height * 0.5f;
    arrow.addTriangle (ax - 6.0f, ay - 3.0f, ax + 6.0f, ay - 3.0f, ax, ay + 4.0f);
    g.setColour (Stomp::legend);
    g.fillPath (arrow);
}

void StompLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (92, 0, box.getWidth() - 130, box.getHeight());
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (Justification::centredLeft);
}
