#include "PluginEditor.h"

#include <cmath>

using namespace juce;

namespace
{
    constexpr float pi = MathConstants<float>::pi;
    constexpr float knobStart = pi * 1.25f, knobEnd = pi * 2.75f;

    // Prism colours for the module LEDs and the accent strip
    const Colour red { 0xffff3b30 }, orange { 0xffff8a1f }, yellow { 0xffffd23a }, green { 0xff3ddc6a },
                 cyan { 0xff3fd0ff }, violet { 0xffa36bff }, silver { 0xffdfe6ff };

    // Layout, design pixels
    const Rectangle<float> topBar { 12.0f, 12.0f, 1416.0f, 56.0f };
    const Rectangle<float> compM  { 12.0f, 80.0f, 210.0f, 328.0f },  fuzzM { 234.0f, 80.0f, 300.0f, 328.0f },
                           eqM    { 546.0f, 80.0f, 250.0f, 328.0f }, modM  { 808.0f, 80.0f, 250.0f, 328.0f },
                           echoM  { 1070.0f, 80.0f, 358.0f, 328.0f };
    const Rectangle<float> ampM   { 12.0f, 430.0f, 758.0f, 348.0f }, cabM { 782.0f, 430.0f, 218.0f, 348.0f },
                           rotM   { 1012.0f, 430.0f, 208.0f, 348.0f }, eraM { 1232.0f, 430.0f, 196.0f, 348.0f };
    constexpr float row1 = 180.0f, row2 = 280.0f, footY = 372.0f, ampRow = 562.0f, bottomFootY = 722.0f;
    const Rectangle<float> grMeter { 36.0f, 262.0f, 162.0f, 14.0f };
    const Point<float> gateLed { 1398.0f, 40.0f };
    const Rectangle<float> echoText { 1160.0f, 384.0f, 256.0f, 16.0f };
    const Rectangle<float> irBox { 796.0f, 488.0f, 190.0f, 36.0f };

    Point<float> polar (Point<float> c, float a, float r) { return { c.x + r * std::sin (a), c.y - r * std::cos (a) }; }

    void drawModule (Graphics& g, Rectangle<float> r, const String& title, Colour titleColour)
    {
        DropShadow (Colours::black.withAlpha (0.8f), 16, { 0, 5 }).drawForRectangle (g, r.toNearestInt());
        g.setGradientFill (ColourGradient (Colour (0xff20232d), r.getX(), r.getY(), Colour (0xff161821), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 12.0f);
        g.setColour (Colours::white.withAlpha (0.08f));
        g.drawRoundedRectangle (r.reduced (1.0f), 11.0f, 1.2f);
        g.setColour (Colours::black.withAlpha (0.8f));
        g.drawRoundedRectangle (r, 12.0f, 1.0f);
        g.setFont (Stomp::font (21.0f));
        g.setColour (titleColour);
        g.drawText (title, Rectangle<float> (r.getX() + 18.0f, r.getY() + 10.0f, r.getWidth() - 60.0f, 26.0f), Justification::centredLeft, false);
    }

    Point<float> ledFor (Rectangle<float> module) { return { module.getRight() - 24.0f, module.getY() + 23.0f }; }
}

//==============================================================================
RigPanel::RigPanel (PrismProcessor& p) : processor (p)
{
    setLookAndFeel (&lookAndFeel);

    knob ("gate", "GATE", "OFF", "", "Noise gate threshold: removes hum between notes");
    knob ("sustain", "SUSTAIN", "0", "10", "How much the compressor evens out and sustains");
    knob ("compLevel", "LEVEL", "-", "+", "Compressor output level");
    knob ("driveGain", "GAIN", "", "", "Drive / fuzz amount");
    knob ("driveTone", "TONE", "", "", "Low-pass tone sweep: dark to bright");
    knob ("driveLevel", "LEVEL", "", "", "Drive output level (5 = about unity)");
    knob ("eq100", "100 HZ", "-12", "+12", "Bass weight");
    knob ("eq400", "400 HZ", "-12", "+12", "Low mids");
    knob ("eq800", "800 HZ", "-12", "+12", "Mids: lift here for solos that cut");
    knob ("eq3k2", "3.2 KHZ", "-12", "+12", "Upper mids: cut here to tame harshness");
    knob ("modRate", "RATE", "0", "10", "Modulation speed");
    knob ("modDepth", "DEPTH", "0", "10", "Modulation intensity");
    knob ("modMix", "MIX", "DRY", "WET", "Modulation mix");
    knob ("echoTime", "TIME", "30", "450", "Time between heads in ms (off when SYNC is on)");
    knob ("echoFeedback", "FEEDBACK", "0", "10", "Number of repeats");
    knob ("echoTone", "TONE", "WARM", "BRIGHT", "Low-pass in the repeats");
    knob ("echoWow", "WOW", "0", "10", "Wow and flutter of the drum");
    knob ("echoMix", "MIX", "0", "10", "Echo level");
    knob ("echoHeads", "HEADS", "1", "12", "Head pattern 1-12");
    knob ("ampGain", "GAIN", "0", "10", "Preamp volume. Very clean, lots of headroom");
    knob ("bass", "BASS", "0", "10", "Bass");
    knob ("middle", "MIDDLE", "0", "10", "Middle");
    knob ("treble", "TREBLE", "0", "10", "Treble");
    knob ("presence", "PRESENCE", "0", "10", "Presence (power-amp top end)");
    knob ("master", "MASTER", "0", "10", "Master volume; drives the power stage near the top");
    knob ("rotaryBlend", "BLEND", "DRY", "WET", "Rotary blend: dry to full rotary");

    footswitch ("compOn", "Compressor on/off");
    footswitch ("driveOn", "Fuzz/drive on/off");
    footswitch ("eqOn", "EQ on/off");
    footswitch ("modOn", "Modulation on/off");
    footswitch ("echoOn", "Echo on/off (repeats ring out)");
    footswitch ("cabOn", "Cabinet on/off (off for your own IR plugin)");
    footswitch ("rotaryOn", "Rotary on/off");

    lever ("driveType", { "SILICON", "RAM'S HEAD", "TUBE BOOST" }, { 0, 1, 2 }, 19.0f, "Fuzz/drive type");
    lever ("driveMid", { "SCOOP", "FLAT", "BOOST" }, { 0, 1, 2 }, 19.0f, "Mid voicing");
    lever ("modType", { "VIBE", "FLANGER" }, { 0, 1 }, 20.0f, "Modulation type");
    lever ("ampChannel", { "NORMAL", "BRILLIANT" }, { 0, 1 }, 20.0f, "Amp channel: Brilliant adds sparkle");
    lever ("rotaryFast", { "SLOW", "FAST" }, { 0, 1 }, 20.0f, "Rotor speed (speeds up and slows down gradually)");

    auto& ap = processor.apvts;
    syncButton = std::make_unique<LedButton> (*ap.getParameter ("echoSync"), "SYNC", cyan);
    divisions  = std::make_unique<DivisionSelector> (*ap.getParameter ("echoDivision"), StringArray { "1/4", "1/8.", "1/8T" }, cyan, 3);
    syncButton->setTooltip ("Lock the echo to the DAW tempo");
    divisions->setTooltip ("Synced time: 1/4, dotted 1/8 or 1/8 triplet");
    addAndMakeVisible (*syncButton);
    addAndMakeVisible (*divisions);

    loadIr.setTooltip ("Load your own cabinet impulse response (.wav)");
    defaultIr.setTooltip ("Back to the built-in 4x12");
    loadIr.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> ("Load a cabinet impulse response", File(), "*.wav;*.aif;*.aiff");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f.existsAsFile())
            {
                processor.loadImpulseResponse (f);
                timerCallback();
            }
        });
    };
    defaultIr.onClick = [this] { processor.useDefaultImpulseResponse(); timerCallback(); };
    addAndMakeVisible (loadIr);
    addAndMakeVisible (defaultIr);

    eraLever.setTooltip ("Loads a complete rig setting for that era");
    eraLever.setPosition (processor.getCurrentProgram());
    eraLever.onSelect = [this] (int era) { processor.setCurrentProgram (era); };
    addAndMakeVisible (eraLever);

    for (auto* id : { "echoSync", "modType" })
        ap.addParameterListener (id, this);
    handleAsyncUpdate();
    startTimerHz (30);
}

RigPanel::~RigPanel()
{
    for (auto* id : { "echoSync", "modType" })
        processor.apvts.removeParameterListener (id, this);
    setLookAndFeel (nullptr);
}

RigPanel::Knob& RigPanel::knob (const char* id, const String& title, const String& minLabel, const String& maxLabel, const String& tooltip)
{
    auto k = std::make_unique<Knob>();
    k->title = title; k->minLabel = minLabel; k->maxLabel = maxLabel;
    auto& s = k->slider;
    s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (knobStart, knobEnd, true);
    s.setMouseDragSensitivity (220);
    s.setPopupDisplayEnabled (true, true, this);
    s.setTooltip (tooltip);
    s.setTitle (title);
    addAndMakeVisible (s);
    k->attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, id, s);
    if (auto* prm = processor.apvts.getParameter (id))
        s.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    auto& ref = *k;
    knobs[id] = std::move (k);
    return ref;
}

FootSwitch& RigPanel::footswitch (const char* id, const String& tooltip)
{
    auto f = std::make_unique<FootSwitch> (*processor.apvts.getParameter (id));
    f->setTooltip (tooltip);
    f->onChange = [this] { repaint(); };
    addAndMakeVisible (*f);
    auto& ref = *f;
    switches[id] = std::move (f);
    return ref;
}

ToggleLever& RigPanel::lever (const char* id, StringArray legends, Array<int> values, float gap, const String& tooltip)
{
    auto l = std::make_unique<ToggleLever> (*processor.apvts.getParameter (id), legends, values, gap);
    l->setTooltip (tooltip);
    addAndMakeVisible (*l);
    auto& ref = *l;
    levers[id] = std::move (l);
    return ref;
}

void RigPanel::place (Knob& k, float cx, float cy, float d)
{
    k.slider.setBounds (Rectangle<float> (d, d).withCentre ({ cx, cy }).toNearestInt());
}

void RigPanel::resized()
{
    auto k = [this] (const char* id) -> Knob& { return *knobs[id]; };
    auto foot = [this] (const char* id, float cx, float cy) { switches[id]->setBounds (Rectangle<int> (62, 62).withCentre (Point<float> (cx, cy).toInt())); };

    place (k ("gate"), 1340.0f, 40.0f, 42.0f);

    place (k ("sustain"), 72.0f, row1, 64.0f);   place (k ("compLevel"), 162.0f, row1, 64.0f);   foot ("compOn", 117.0f, footY);

    place (k ("driveGain"), 294.0f, row1, 64.0f); place (k ("driveTone"), 384.0f, row1, 64.0f); place (k ("driveLevel"), 474.0f, row1, 64.0f);
    levers["driveType"]->setBounds (246, 262, 140, 64);
    levers["driveMid"]->setBounds (404, 262, 120, 64);
    foot ("driveOn", 384.0f, footY);

    place (k ("eq100"), 611.0f, row1, 64.0f);  place (k ("eq400"), 731.0f, row1, 64.0f);
    place (k ("eq800"), 611.0f, row2, 64.0f);  place (k ("eq3k2"), 731.0f, row2, 64.0f);
    foot ("eqOn", 671.0f, footY);

    place (k ("modRate"), 873.0f, row1, 64.0f);  place (k ("modDepth"), 993.0f, row1, 64.0f);
    place (k ("modMix"), 873.0f, row2, 64.0f);
    levers["modType"]->setBounds (944, 272, 110, 44);
    foot ("modOn", 933.0f, footY);

    place (k ("echoTime"), 1130.0f, row1, 64.0f);  place (k ("echoFeedback"), 1249.0f, row1, 64.0f);  place (k ("echoTone"), 1368.0f, row1, 64.0f);
    place (k ("echoWow"), 1130.0f, row2, 64.0f);   place (k ("echoMix"), 1249.0f, row2, 64.0f);       place (k ("echoHeads"), 1368.0f, row2, 64.0f);
    foot ("echoOn", 1112.0f, footY);
    syncButton->setBounds (1160, 350, 72, 28);
    divisions->setBounds (1240, 350, 176, 28);

    const char* ampKnobs[] = { "ampGain", "bass", "middle", "treble", "presence", "master" };
    for (int i = 0; i < 6; ++i)
        place (k (ampKnobs[i]), 72.0f + 104.0f * (float) i, ampRow, 76.0f);
    levers["ampChannel"]->setBounds (648, 540, 118, 44);

    loadIr.setBounds (796, 534, 92, 30);
    defaultIr.setBounds (894, 534, 92, 30);
    foot ("cabOn", 891.0f, bottomFootY);

    levers["rotaryFast"]->setBounds (1060, 506, 120, 44);
    place (k ("rotaryBlend"), 1116.0f, 616.0f, 70.0f);
    foot ("rotaryOn", 1116.0f, bottomFootY);

    eraLever.setBounds (1246, 520, 176, 76);

    background = {};
}

void RigPanel::handleAsyncUpdate()
{
    const bool synced = param ("echoSync") > 0.5f;
    knobs["echoTime"]->slider.setEnabled (! synced);
    divisions->setEnabled (synced);
    timerCallback();
}

void RigPanel::timerCallback()
{
    const auto& rig = processor.getRig();

    // Compressor GR meter
    const float gr = jlimit (0.0f, 20.0f, rig.getCompReductionDb());
    if (std::abs (gr - grShown) > 0.25f)
    {
        grShown = gr;
        repaint (grMeter.expanded (10.0f).toNearestInt());
    }

    // Gate status
    const bool gateOpen = param ("gate") > -79.5f && rig.isGateOpen();
    if (gateOpen != gateShown)
    {
        gateShown = gateOpen;
        repaint (Rectangle<float> (40.0f, 40.0f).withCentre (gateLed).toNearestInt());
    }

    // Echo time readout
    float ms;
    if (param ("echoSync") > 0.5f)
        ms = (float) (60000.0 / jmax (20.0, processor.getHostBpm())) * PrismRig::divisionBeats (roundToInt (param ("echoDivision")));
    else
        ms = PrismRig::echoSpacingMs (param ("echoTime"));
    const auto text = String (roundToInt (ms)) + " MS" + String::fromUTF8 ("  \xc2\xb7  ") + TapeEcho::patternName (PrismRig::echoPattern (param ("echoHeads"))).toUpperCase();
    if (text != echoReadout)
    {
        echoReadout = text;
        repaint (echoText.expanded (4.0f).toNearestInt());
    }

    const auto ir = processor.getImpulseResponseName();
    if (ir != irName)
    {
        irName = ir;
        repaint (irBox.expanded (4.0f).toNearestInt());
    }

    eraLever.setPosition (processor.getCurrentProgram());
}

void RigPanel::renderStatic()
{
    const float s = 2.0f;
    background = Image (Image::ARGB, designWidth * 2, designHeight * 2, true);
    Graphics g (background);
    g.addTransform (AffineTransform::scale (s));
    const auto b = getLocalBounds().toFloat();

    // Deep black chassis
    g.setColour (Stomp::enclosure);
    g.fillRoundedRectangle (b, 22.0f);
    {
        Random rng (73);
        for (int i = 0; i < 12000; ++i)
        {
            g.setColour ((rng.nextBool() ? Colours::white : Colours::black).withAlpha (0.03f));
            g.fillRect (rng.nextFloat() * b.getWidth(), rng.nextFloat() * b.getHeight(), 1.0f, 1.0f);
        }
        // A sprinkle of faint stars
        for (int i = 0; i < 140; ++i)
        {
            g.setColour (Colours::white.withAlpha (0.08f + 0.2f * rng.nextFloat()));
            const float r = 0.5f + rng.nextFloat();
            g.fillEllipse (rng.nextFloat() * b.getWidth(), rng.nextFloat() * b.getHeight(), r, r);
        }
    }
    g.setColour (Colours::white.withAlpha (0.1f));
    g.drawRoundedRectangle (b.reduced (2.0f), 20.0f, 2.0f);

    // Top bar
    g.setGradientFill (ColourGradient (Colour (0xff1b1d25), 0.0f, topBar.getY(), Colour (0xff111318), 0.0f, topBar.getBottom(), false));
    g.fillRoundedRectangle (topBar, 10.0f);
    g.setColour (Colours::white.withAlpha (0.08f));
    g.drawRoundedRectangle (topBar.reduced (1.0f), 9.0f, 1.0f);
    g.setFont (Stomp::font (40.0f, true, 0.85f));
    g.setColour (Colour (0xffeeeae2));
    g.drawText ("PRISM 73", Rectangle<float> (34.0f, 14.0f, 220.0f, 52.0f), Justification::centredLeft, false);
    g.setFont (Stomp::font (15.0f, false));
    g.setColour (Stomp::legendDim);
    g.drawText ("GILMOUR-STYLE GUITAR RIG", Rectangle<float> (206.0f, 14.0f, 300.0f, 52.0f), Justification::centredLeft, false);
    g.setFont (Stomp::font (15.0f));
    g.setColour (Stomp::legend);
    g.drawText ("GATE", Rectangle<float> (60.0f, 20.0f).withCentre ({ 1290.0f, 40.0f }), Justification::centredRight, false);

    // Modules
    drawModule (g, compM, "COMP", red);
    drawModule (g, fuzzM, "FUZZ / DRIVE", orange);
    drawModule (g, eqM, "EQ", yellow);
    drawModule (g, modM, "MODULATION", green);
    drawModule (g, echoM, "DRUM ECHO", cyan);
    drawModule (g, ampM, "BRITISH CLEAN 100", Colour (0xffeeeae2));
    drawModule (g, cabM, "4x12 CAB", silver);
    drawModule (g, rotM, "ROTARY", violet);
    drawModule (g, eraM, "ERA", Colour (0xffeeeae2));

    // Prism accent strip between the two rows
    {
        const auto strip = Rectangle<float> (24.0f, 416.0f, b.getWidth() - 48.0f, 4.0f);
        ColourGradient rainbow (red, strip.getX(), 0.0f, violet, strip.getRight(), 0.0f, false);
        rainbow.addColour (0.2, orange);  rainbow.addColour (0.4, yellow);  rainbow.addColour (0.6, green);  rainbow.addColour (0.8, cyan);
        for (int k = 3; k >= 1; --k)
        {
            auto glow = rainbow;
            g.setGradientFill (glow);
            g.setOpacity (0.12f * (float) (4 - k));
            g.fillRoundedRectangle (strip.expanded (0.0f, (float) k * 2.5f), 4.0f);
        }
        g.setOpacity (1.0f);
        g.setGradientFill (rainbow);
        g.fillRoundedRectangle (strip, 2.0f);
    }

    // Knob scales and titles
    for (auto& [id, kp] : knobs)
    {
        const auto& k = *kp;
        const auto kb = k.slider.getBounds().toFloat();
        const auto c = kb.getCentre();
        const float R = kb.getWidth() * 0.5f;
        const bool small = R < 25.0f;
        for (int i = 0; i <= 10; ++i)
        {
            const float a = knobStart + (knobEnd - knobStart) * (float) i / 10.0f;
            g.setColour (Colours::white.withAlpha (i == 0 || i == 10 ? 0.9f : 0.55f));
            g.drawLine (Line<float> (polar (c, a, R + 2.0f), polar (c, a, R + (small ? 5.0f : 8.0f))), small ? 1.0f : 1.4f);
        }
        if (! small)
        {
            g.setColour (Stomp::legend);
            g.setFont (Stomp::font (R > 34.0f ? 16.0f : 14.5f));
            g.drawText (k.title, Rectangle<float> (120.0f, 18.0f).withCentre ({ c.x, c.y + R + 16.0f }), Justification::centred, false);
        }
        g.setColour (Stomp::legendDim);
        g.setFont (Stomp::font (10.5f));
        g.drawText (k.minLabel, Rectangle<float> (44.0f, 12.0f).withCentre (polar (c, knobStart, R + 14.0f).translated (-6.0f, 4.0f)), Justification::centred, false);
        g.drawText (k.maxLabel, Rectangle<float> (44.0f, 12.0f).withCentre (polar (c, knobEnd, R + 14.0f).translated (6.0f, 4.0f)), Justification::centred, false);
    }

    // Lever captions
    g.setColour (Stomp::legend);
    g.setFont (Stomp::font (14.5f));
    auto caption = [&g] (const String& t, float cx, float cy) { g.drawText (t, Rectangle<float> (140.0f, 18.0f).withCentre ({ cx, cy }), Justification::centred, false); };
    caption ("TYPE", 300.0f, 252.0f);
    caption ("MID", 446.0f, 252.0f);
    caption ("TYPE", 992.0f, 262.0f);
    caption ("CHANNEL", 700.0f, 524.0f);
    caption ("SPEED", 1112.0f, 492.0f);

    g.setFont (Stomp::font (12.0f));
    g.setColour (Stomp::legendDim);
    g.drawText ("GAIN REDUCTION", grMeter.translated (0.0f, -18.0f), Justification::centredLeft, false);

    // Amp: input jacks and nameplate
    {
        const char* jackLabels[] = { "NORMAL", "BRILLIANT" };
        for (int ch = 0; ch < 2; ++ch)
        {
            g.setColour (Stomp::legendDim);
            g.setFont (Stomp::font (12.0f));
            g.drawText (jackLabels[ch], Rectangle<float> (120.0f, 14.0f).withCentre ({ 100.0f + 170.0f * (float) ch, 676.0f }), Justification::centred, false);
            for (int j = 0; j < 2; ++j)
            {
                const Point<float> c { 72.0f + 170.0f * (float) ch + 56.0f * (float) j, 712.0f };
                g.setGradientFill (ColourGradient (Colour (0xffe8e8e8), c.x - 8.0f, c.y - 10.0f, Colour (0xff4c4c4c), c.x + 8.0f, c.y + 10.0f, false));
                g.fillEllipse (Rectangle<float> (26.0f, 26.0f).withCentre (c));
                g.setColour (Colour (0xff050505));
                g.fillEllipse (Rectangle<float> (12.0f, 12.0f).withCentre (c));
            }
        }
        const auto plate = Rectangle<float> (470.0f, 692.0f, 270.0f, 40.0f);
        g.setGradientFill (ColourGradient (Colour (0xffd3d6dc), plate.getX(), plate.getY(), Colour (0xff8a8e95), plate.getX(), plate.getBottom(), false));
        g.fillRoundedRectangle (plate, 4.0f);
        g.setColour (Colour (0xff15171c));
        g.setFont (Stomp::font (19.0f));
        g.drawText (String::fromUTF8 ("PRISM 73  \xc2\xb7  100 W"), plate, Justification::centred, false);
        drawLed (g, { 444.0f, 712.0f }, 7.0f, red, true);   // amp pilot lamp
    }

    // Cabinet: speaker grille motif
    for (int i = 0; i < 4; ++i)
    {
        const Point<float> c { 852.0f + 78.0f * (float) (i % 2), 610.0f + 52.0f * (float) (i / 2) - 4.0f };
        g.setGradientFill (ColourGradient (Colour (0xff2a2e38), c.x, c.y - 20.0f, Colour (0xff0d0e12), c.x, c.y + 20.0f, false));
        g.fillEllipse (Rectangle<float> (44.0f, 44.0f).withCentre (c));
        g.setColour (Colours::white.withAlpha (0.08f));
        g.drawEllipse (Rectangle<float> (44.0f, 44.0f).withCentre (c), 1.0f);
        g.drawEllipse (Rectangle<float> (16.0f, 16.0f).withCentre (c), 1.0f);
    }

    g.setFont (Stomp::font (12.5f, false));
    g.setColour (Stomp::legendDim);
    g.drawText ("Loads a complete rig", Rectangle<float> (eraM.getX(), 620.0f, eraM.getWidth(), 16.0f), Justification::centred, false);
    g.drawText ("for each era", Rectangle<float> (eraM.getX(), 636.0f, eraM.getWidth(), 16.0f), Justification::centred, false);

}

void RigPanel::paint (Graphics& g)
{
    if (background.isNull())
        renderStatic();
    g.drawImage (background, getLocalBounds().toFloat());

    // Module LEDs in prism colours
    auto on = [this] (const char* id) { return switches[id]->isOn(); };
    drawLed (g, ledFor (compM), 7.0f, red, on ("compOn"));
    drawLed (g, ledFor (fuzzM), 7.0f, orange, on ("driveOn"));
    drawLed (g, ledFor (eqM), 7.0f, yellow, on ("eqOn"));
    drawLed (g, ledFor (modM), 7.0f, green, on ("modOn"));
    drawLed (g, ledFor (echoM), 7.0f, cyan, on ("echoOn"));
    drawLed (g, ledFor (cabM), 7.0f, silver, on ("cabOn"));
    drawLed (g, ledFor (rotM), 7.0f, violet, on ("rotaryOn"));
    drawLed (g, gateLed, 6.0f, green, gateShown);

    // Gain reduction bar: 10 segments, 2 dB each
    for (int i = 0; i < 10; ++i)
    {
        const float w = grMeter.getWidth() / 10.0f;
        const auto seg = Rectangle<float> (grMeter.getX() + w * (float) i + 1.0f, grMeter.getY(), w - 3.0f, grMeter.getHeight());
        const bool lit = grShown > 2.0f * (float) i + 0.5f;
        g.setColour (lit ? (i < 6 ? red.withAlpha (0.9f) : Colour (0xffff7060)) : Colour (0xff2a1a1a));
        g.fillRoundedRectangle (seg, 2.0f);
    }

    // Echo readout and IR name
    g.setColour (cyan.withAlpha (0.85f));
    g.setFont (Stomp::font (13.0f));
    g.drawText (echoReadout, echoText, Justification::centredLeft, false);

    g.setColour (Colour (0xff0b0c10));
    g.fillRoundedRectangle (irBox, 5.0f);
    g.setColour (Colours::black);
    g.drawRoundedRectangle (irBox, 5.0f, 1.2f);
    g.setColour (silver);
    g.setFont (Stomp::font (14.0f));
    g.drawText ("IR: " + irName, irBox.reduced (8.0f, 0.0f), Justification::centredLeft, true);
}

//==============================================================================
PrismEditor::PrismEditor (PrismProcessor& p)
    : AudioProcessorEditor (p), panel (p)
{
    addAndMakeVisible (panel);
    panel.setBounds (0, 0, RigPanel::designWidth, RigPanel::designHeight);

    setResizable (true, false);
    setResizeLimits (RigPanel::designWidth / 2, RigPanel::designHeight / 2, RigPanel::designWidth * 2, RigPanel::designHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) RigPanel::designWidth / (double) RigPanel::designHeight);
    setSize (RigPanel::designWidth * 3 / 4, RigPanel::designHeight * 3 / 4);
}

void PrismEditor::paint (Graphics& g)
{
    g.fillAll (Colours::black);
}

void PrismEditor::resized()
{
    panel.setTransform (AffineTransform::scale ((float) getWidth() / (float) RigPanel::designWidth));
}
