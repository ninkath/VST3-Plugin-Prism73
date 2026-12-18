#include "StompComponents.h"

#include <cmath>

using namespace juce;

static Point<float> polar (Point<float> c, float a, float r) { return { c.x + r * std::sin (a), c.y - r * std::cos (a) }; }

void drawLed (Graphics& g, Point<float> c, float r, Colour col, bool lit)
{
    if (lit)
    {
        g.setGradientFill (ColourGradient (col.withAlpha (0.55f), c.x, c.y, col.withAlpha (0.0f), c.x + r * 3.2f, c.y, true));
        g.fillEllipse (Rectangle<float> (r * 6.4f, r * 6.4f).withCentre (c));
    }
    g.setColour (Colour (0xff1a1a1a));
    g.fillEllipse (Rectangle<float> (r * 2.6f, r * 2.6f).withCentre (c));
    g.setGradientFill (ColourGradient (lit ? col.brighter (0.9f) : col.darker (2.2f), c.x - r * 0.3f, c.y - r * 0.4f,
                                       lit ? col : col.darker (3.5f), c.x + r, c.y + r, true));
    g.fillEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));
    g.setColour (Colours::white.withAlpha (lit ? 0.7f : 0.15f));
    g.fillEllipse (Rectangle<float> (r * 0.6f, r * 0.45f).withCentre (c.translated (-r * 0.3f, -r * 0.4f)));
}

//==============================================================================
FootSwitch::FootSwitch (RangedAudioParameter& p)
    : attachment (p, [this] (float v) { on = v > 0.5f; repaint(); if (onChange) onChange(); })
{
    attachment.sendInitialUpdate();
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void FootSwitch::mouseDown (const MouseEvent&)
{
    pressed = true;
    attachment.setValueAsCompleteGesture (on ? 0.0f : 1.0f);
    repaint();
}

void FootSwitch::mouseUp (const MouseEvent&)
{
    pressed = false;
    repaint();
}

void FootSwitch::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto c = b.getCentre();
    const float R = jmin (b.getWidth(), b.getHeight()) * 0.5f - 4.0f;

    // Hex mounting nut
    Path nut;
    nut.addPolygon (c.translated (0.0f, 2.0f), 6, R, 0.0f);
    DropShadow (Colours::black.withAlpha (0.8f), 14, { 0, 5 }).drawForPath (g, nut);
    g.setGradientFill (ColourGradient (Colour (0xffd8dade), c.x - R, c.y - R, Colour (0xff4a4d53), c.x + R, c.y + R, false));
    g.fillPath (nut);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.strokePath (nut, PathStrokeType (1.0f));

    // Knurled collar
    const float collar = R * 0.8f;
    g.setGradientFill (ColourGradient (Colour (0xff9fa3aa), c.x, c.y - collar, Colour (0xff3e4146), c.x, c.y + collar, false));
    g.fillEllipse (Rectangle<float> (collar * 2.0f, collar * 2.0f).withCentre (c));
    for (int i = 0; i < 48; ++i)
    {
        const float a = MathConstants<float>::twoPi * (float) i / 48.0f;
        g.setColour (Colours::black.withAlpha (0.25f));
        g.drawLine (Line<float> (polar (c, a, collar * 0.86f), polar (c, a, collar * 0.99f)), 1.0f);
    }

    // Domed plunger (sinks a little when pressed)
    const float dome = R * 0.58f;
    const auto dc = c.translated (0.0f, pressed ? 1.5f : 0.0f);
    g.setGradientFill (ColourGradient (Colour (pressed ? 0xffc6c9ce : 0xfff4f5f7), dc.x - dome * 0.35f, dc.y - dome * 0.5f,
                                       Colour (0xff5c6066), dc.x + dome * 0.6f, dc.y + dome, true));
    g.fillEllipse (Rectangle<float> (dome * 2.0f, dome * 2.0f).withCentre (dc));
    g.setColour (Colours::black.withAlpha (0.5f));
    g.drawEllipse (Rectangle<float> (dome * 2.0f, dome * 2.0f).withCentre (dc), 1.0f);
    g.setColour (Colours::white.withAlpha (0.8f));
    g.fillEllipse (Rectangle<float> (dome * 0.55f, dome * 0.35f).withCentre (dc.translated (-dome * 0.3f, -dome * 0.45f)));
}

//==============================================================================
ToggleLever::ToggleLever (RangedAudioParameter& p, StringArray l, Array<int> v, float legendGap)
    : attachment (p, [this] (float value) { position = jmax (0, values.indexOf (roundToInt (value))); repaint(); if (onChange) onChange(); }),
      legends (std::move (l)), values (std::move (v)), gap (legendGap)
{
    attachment.sendInitialUpdate();
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void ToggleLever::mouseDown (const MouseEvent& e)
{
    const int n = values.size();
    int idx;
    if (e.x < 36)
        idx = n == 2 ? 1 - position : (position + 1) % n;   // click the lever: next position
    else
        idx = jlimit (0, n - 1, (int) ((float) e.y / (float) getHeight() * (float) n));
    attachment.setValueAsCompleteGesture ((float) values[idx]);
}

void drawLever (Graphics& g, Rectangle<float> b, const StringArray& legends, int position, float gap)
{
    const int n = legends.size();
    const Point<float> c { b.getX() + 17.0f, b.getCentreY() };

    Path nut;
    nut.addPolygon (c, 6, 11.0f, 0.0f);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.fillEllipse (Rectangle<float> (26.0f, 26.0f).withCentre (c.translated (0.0f, 2.0f)));
    g.setGradientFill (ColourGradient (Colour (0xffe3e5e8), c.x - 10.0f, c.y - 10.0f, Colour (0xff50535a), c.x + 10.0f, c.y + 10.0f, false));
    g.fillPath (nut);
    g.setGradientFill (ColourGradient (Colour (0xff2a2c30), c.x, c.y - 6.0f, Colour (0xffa0a4aa), c.x, c.y + 6.0f, false));
    g.fillEllipse (Rectangle<float> (12.0f, 12.0f).withCentre (c));

    // Bat: up for the first legend, down for the last, straight out (short) in the middle
    const float dir = n == 2 ? (position == 0 ? -1.0f : 1.0f) : (float) position - 1.0f;
    const float len = dir == 0.0f ? 4.0f : 20.0f;
    const auto tip = c.translated (0.0f, dir * len);
    Path bat;
    bat.startNewSubPath (c.x - 3.0f, c.y);
    bat.lineTo (tip.x - 4.0f, tip.y);
    bat.lineTo (tip.x + 4.0f, tip.y);
    bat.lineTo (c.x + 3.0f, c.y);
    bat.closeSubPath();
    g.setGradientFill (ColourGradient (Colour (0xfff6f7f9), tip.x - 4.0f, tip.y, Colour (0xff6a6e75), tip.x + 4.0f, tip.y, false));
    g.fillPath (bat);
    const float tipD = dir == 0.0f ? 9.0f : 10.0f;
    g.fillEllipse (Rectangle<float> (tipD, tipD).withCentre (tip));
    g.setColour (Colours::white.withAlpha (0.9f));
    g.fillEllipse (Rectangle<float> (3.0f, 3.0f).withCentre (tip.translated (-1.5f, -1.5f)));

    g.setFont (Stomp::font (13.0f));
    const float total = gap * (float) (n - 1);
    for (int i = 0; i < n; ++i)
    {
        const float y = b.getCentreY() - total * 0.5f + gap * (float) i;
        g.setColour (i == position ? Stomp::legend : Stomp::legendDim.withAlpha (0.8f));
        g.drawText (legends[i], Rectangle<float> (b.getX() + 40.0f, y - 8.0f, b.getWidth() - 40.0f, 16.0f), Justification::centredLeft, false);
    }
}

void ToggleLever::paint (Graphics& g)
{
    drawLever (g, getLocalBounds().toFloat(), legends, position, gap);
}

//==============================================================================
ActionLever::ActionLever (StringArray l, float legendGap) : legends (std::move (l)), gap (legendGap)
{
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void ActionLever::mouseDown (const MouseEvent& e)
{
    const int n = legends.size();
    const int idx = e.x < 36 ? (position + 1) % n : jlimit (0, n - 1, (int) ((float) e.y / (float) getHeight() * (float) n));
    position = idx;
    repaint();
    if (onSelect) onSelect (idx);
}

void ActionLever::paint (Graphics& g)
{
    drawLever (g, getLocalBounds().toFloat(), legends, position, gap);
}

//==============================================================================
void PanelButton::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (1.0f).translated (0.0f, down ? 1.0f : 0.0f);
    g.setGradientFill (ColourGradient (Colour (down ? 0xff22262e : 0xff2c313b), 0.0f, b.getY(), Colour (0xff121419), 0.0f, b.getBottom(), false));
    g.fillRoundedRectangle (b, 5.0f);
    g.setColour (Colours::black);
    g.drawRoundedRectangle (b, 5.0f, 1.2f);
    g.setColour (Colours::white.withAlpha (isMouseOver() ? 0.2f : 0.1f));
    g.drawRoundedRectangle (b.reduced (1.5f), 4.0f, 1.0f);
    g.setColour (Stomp::legend);
    g.setFont (Stomp::font (14.0f));
    g.drawText (label, b, Justification::centred, false);
}

//==============================================================================
LedButton::LedButton (RangedAudioParameter& p, const String& t, Colour c)
    : attachment (p, [this] (float v) { on = v > 0.5f; repaint(); }), text (t), led (c)
{
    attachment.sendInitialUpdate();
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void LedButton::mouseDown (const MouseEvent&)
{
    attachment.setValueAsCompleteGesture (on ? 0.0f : 1.0f);
}

void LedButton::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (1.0f);
    const float a = isEnabled() ? 1.0f : 0.4f;
    g.setGradientFill (ColourGradient (Colour (0xff2a2e37).withAlpha (a), 0.0f, b.getY(), Colour (0xff121419).withAlpha (a), 0.0f, b.getBottom(), false));
    g.fillRoundedRectangle (b, 5.0f);
    g.setColour (Colours::black.withAlpha (a));
    g.drawRoundedRectangle (b, 5.0f, 1.2f);
    g.setColour (Colours::white.withAlpha (0.12f * a));
    g.drawRoundedRectangle (b.reduced (1.5f), 4.0f, 1.0f);

    drawLed (g, { b.getX() + 14.0f, b.getCentreY() }, 4.0f, led, on && isEnabled());
    g.setColour (Stomp::legend.withAlpha (a));
    g.setFont (Stomp::font (16.0f));
    g.drawText (text, b.withTrimmedLeft (24.0f), Justification::centred, false);
}

//==============================================================================
DivisionSelector::DivisionSelector (RangedAudioParameter& p, StringArray l, Colour c, int cols)
    : attachment (p, [this] (float v) { index = roundToInt (v); repaint(); }), labels (std::move (l)), led (c), columns (jmax (1, cols))
{
    attachment.sendInitialUpdate();
    setMouseCursor (MouseCursor::PointingHandCursor);
}

Rectangle<float> DivisionSelector::cell (int i) const
{
    const auto b = getLocalBounds().toFloat();
    const int rows = (labels.size() + columns - 1) / columns;
    const float w = (b.getWidth() - 4.0f * (float) (columns - 1)) / (float) columns;
    const float h = (b.getHeight() - 4.0f * (float) (rows - 1)) / (float) rows;
    return { b.getX() + (float) (i % columns) * (w + 4.0f), b.getY() + (float) (i / columns) * (h + 4.0f), w, h };
}

void DivisionSelector::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < labels.size(); ++i)
        if (cell (i).contains (e.position))
            attachment.setValueAsCompleteGesture ((float) i);
}

void DivisionSelector::paint (Graphics& g)
{
    const float a = isEnabled() ? 1.0f : 0.35f;
    for (int i = 0; i < labels.size(); ++i)
    {
        const auto r = cell (i).reduced (0.5f);
        const bool on = i == index;
        g.setGradientFill (ColourGradient (Colour (on ? 0xff2c3a48 : 0xff23272f).withAlpha (a), 0.0f, r.getY(),
                                           Colour (0xff111318).withAlpha (a), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (on && isEnabled() ? led.withAlpha (0.8f) : Colours::black.withAlpha (a));
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
        g.setColour ((on ? (isEnabled() ? led : Stomp::legend) : Stomp::legendDim).withAlpha (a));
        g.setFont (Stomp::font (13.0f));
        g.drawText (labels[i], r, Justification::centred, false);
    }
}

