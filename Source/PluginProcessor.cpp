#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout PrismProcessor::createParameterLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto knob = [&layout] (const char* id, const char* name, float def)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def,
                        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1); })));
    };
    auto db = [&layout] (const char* id, const char* name, float lo, float hi, float def)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.1f), def,
                        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int)
                        { return std::abs (v) < 0.05f ? String ("0.0 dB") : (v > 0 ? "+" : "") + String (v, 1) + " dB"; })));
    };
    auto onOff = [&layout] (const char* id, const char* name, bool def)
    {
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    };
    auto choice = [&layout] (const char* id, const char* name, StringArray items, int def)
    {
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def));
    };

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "gate", 1 }, "Gate", NormalisableRange<float> (-80.0f, -30.0f, 0.1f), -80.0f,
                    AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v <= -79.5f ? String ("Off") : String (v, 0) + " dB"; })));

    onOff ("compOn", "Comp On", true);      knob ("sustain", "Sustain", 5.0f);     knob ("compLevel", "Comp Level", 5.0f);

    onOff ("driveOn", "Drive On", false);
    choice ("driveType", "Drive Type", { "Silicon Fuzz", "Ram's Head", "Tube Boost" }, 0);
    knob ("driveGain", "Drive Gain", 6.0f);  knob ("driveTone", "Drive Tone", 6.0f); knob ("driveLevel", "Drive Level", 5.0f);
    choice ("driveMid", "Drive Mid", { "Scoop", "Flat", "Boost" }, 1);

    onOff ("eqOn", "EQ On", false);
    db ("eq100", "EQ 100 Hz", -12.0f, 12.0f, 0.0f);  db ("eq400", "EQ 400 Hz", -12.0f, 12.0f, 0.0f);
    db ("eq800", "EQ 800 Hz", -12.0f, 12.0f, 0.0f);  db ("eq3k2", "EQ 3.2 kHz", -12.0f, 12.0f, 0.0f);

    onOff ("modOn", "Mod On", false);
    choice ("modType", "Mod Type", { "Vibe", "Flanger" }, 0);
    knob ("modRate", "Mod Rate", 4.0f);  knob ("modDepth", "Mod Depth", 5.0f);  knob ("modMix", "Mod Mix", 5.0f);

    choice ("ampChannel", "Amp Channel", { "Normal", "Brilliant" }, 0);
    knob ("ampGain", "Amp Gain", 5.0f);  knob ("bass", "Bass", 5.0f);  knob ("middle", "Middle", 5.0f);
    knob ("treble", "Treble", 5.0f);     knob ("presence", "Presence", 5.0f);  knob ("master", "Master", 5.0f);
    onOff ("cabOn", "Cab On", true);

    onOff ("echoOn", "Echo On", false);
    knob ("echoTime", "Echo Time", 5.0f);
    onOff ("echoSync", "Echo Sync", false);
    choice ("echoDivision", "Echo Division", { "1/4", "1/8 Dotted", "1/8 Triplet" }, 1);
    knob ("echoFeedback", "Echo Feedback", 3.0f);  knob ("echoTone", "Echo Tone", 5.0f);  knob ("echoWow", "Echo Wow", 3.0f);
    knob ("echoMix", "Echo Mix", 3.0f);            knob ("echoHeads", "Echo Heads", 0.0f);

    onOff ("rotaryOn", "Rotary On", false);
    choice ("rotaryFast", "Rotary Speed", { "Slow", "Fast" }, 0);
    knob ("rotaryBlend", "Rotary Blend", 7.0f);
    return layout;
}

PrismProcessor::PrismProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PRISM73", createParameterLayout())
{
    for (auto* p : getParameters())
        if (auto* withId = dynamic_cast<AudioProcessorParameterWithID*> (p))
            raw[std::string_view (withId->paramID.toRawUTF8())] = apvts.getRawParameterValue (withId->paramID);
    setCurrentProgram (0);   // open on the 1973 setting
}

float PrismProcessor::value (const char* id) const
{
    const auto it = raw.find (std::string_view (id));
    jassert (it != raw.end());
    return it != raw.end() ? it->second->load() : 0.0f;
}

bool PrismProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    const auto mono = AudioChannelSet::mono(), stereo = AudioChannelSet::stereo();
    return (in == mono && (out == stereo || out == mono)) || (in == stereo && out == stereo);
}

PrismRig::Settings PrismProcessor::readSettings() const
{
    PrismRig::Settings s;
    auto on = [this] (const char* id) { return value (id) > 0.5f; };
    auto idx = [this] (const char* id) { return roundToInt (value (id)); };

    s.gateDb = value ("gate");
    s.compOn = on ("compOn");    s.sustain = value ("sustain");   s.compLevel = value ("compLevel");
    s.driveOn = on ("driveOn");  s.driveType = idx ("driveType"); s.driveGain = value ("driveGain");
    s.driveTone = value ("driveTone"); s.driveLevel = value ("driveLevel"); s.driveMid = idx ("driveMid");
    s.eqOn = on ("eqOn");  s.eq100 = value ("eq100");  s.eq400 = value ("eq400");  s.eq800 = value ("eq800");  s.eq3k2 = value ("eq3k2");
    s.modOn = on ("modOn");  s.modType = idx ("modType");  s.modRate = value ("modRate");  s.modDepth = value ("modDepth");  s.modMix = value ("modMix");
    s.ampChannel = idx ("ampChannel");  s.ampGain = value ("ampGain");  s.bass = value ("bass");  s.middle = value ("middle");
    s.treble = value ("treble");  s.presence = value ("presence");  s.master = value ("master");
    s.cabOn = on ("cabOn");
    s.echoOn = on ("echoOn");  s.echoTime = value ("echoTime");  s.echoSync = on ("echoSync");  s.echoDivision = idx ("echoDivision");
    s.echoFeedback = value ("echoFeedback");  s.echoTone = value ("echoTone");  s.echoWow = value ("echoWow");
    s.echoMix = value ("echoMix");  s.echoHeads = value ("echoHeads");
    s.rotaryOn = on ("rotaryOn");  s.rotaryFast = idx ("rotaryFast") == 1;  s.rotaryBlend = value ("rotaryBlend");
    s.bpm = hostBpm.load();
    return s;
}

void PrismProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    maxBlock = jmax (32, samplesPerBlock);
    work.setSize (2, maxBlock);

    // Re-request the cabinet IR so it is rebuilt or reloaded for this sample rate
    const File ir (apvts.state.getProperty ("irPath").toString());
    if (ir.existsAsFile()) rig.requestIRFile (ir); else rig.requestDefaultIR();

    rig.setSettings (readSettings());
    rig.prepare (sampleRate, maxBlock);
    setLatencySamples (rig.getLatencySamples());
}

void PrismProcessor::reset()
{
    rig.reset();
}

void PrismProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
                hostBpm = *bpm;
    rig.setSettings (readSettings());

    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    const int total = buffer.getNumSamples();
    for (int start = 0; start < total; start += maxBlock)
    {
        const int n = jmin (maxBlock, total - start);
        work.copyFrom (0, 0, buffer, 0, start, n);
        work.copyFrom (1, 0, buffer, numIn > 1 ? 1 : 0, start, n);
        rig.process (work, n);
        if (numOut > 1)
        {
            buffer.copyFrom (0, start, work, 0, 0, n);
            buffer.copyFrom (1, start, work, 1, 0, n);
        }
        else
        {
            buffer.clear (0, start, n);
            buffer.addFrom (0, start, work, 0, 0, n, 0.5f);
            buffer.addFrom (0, start, work, 1, 0, n, 0.5f);
        }
    }
}

void PrismProcessor::setCurrentProgram (int index)
{
    const auto& eras = getEraPresets();
    currentEra = jlimit (0, (int) eras.size() - 1, index);
    for (auto [id, v] : eras[(size_t) currentEra].values)
        if (auto* p = apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
            p->endChangeGesture();
        }
    apvts.state.setProperty ("era", currentEra, nullptr);
}

const String PrismProcessor::getProgramName (int index)
{
    const auto& eras = getEraPresets();
    return isPositiveAndBelow (index, (int) eras.size()) ? String (eras[(size_t) index].name) : String();
}

void PrismProcessor::loadImpulseResponse (const File& f)
{
    apvts.state.setProperty ("irPath", f.getFullPathName(), nullptr);
    rig.requestIRFile (f);
}

void PrismProcessor::useDefaultImpulseResponse()
{
    apvts.state.setProperty ("irPath", String(), nullptr);
    rig.requestDefaultIR();
}

String PrismProcessor::getImpulseResponseName() const
{
    const File ir (apvts.state.getProperty ("irPath").toString());
    return ir.existsAsFile() ? ir.getFileNameWithoutExtension() : String ("Built-in 4x12");
}

void PrismProcessor::getStateInformation (MemoryBlock& destData)
{
    apvts.state.setProperty ("era", currentEra, nullptr);
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PrismProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (ValueTree::fromXml (*xml));
            currentEra = jlimit (0, getNumPrograms() - 1, (int) apvts.state.getProperty ("era", 0));
            const File ir (apvts.state.getProperty ("irPath").toString());
            if (ir.existsAsFile()) rig.requestIRFile (ir); else rig.requestDefaultIR();
        }
}

AudioProcessorEditor* PrismProcessor::createEditor()
{
    return new PrismEditor (*this);
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PrismProcessor();
}
