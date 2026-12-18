#pragma once

#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include "Adaa.h"
#include "Drive.h"
#include "Modulation.h"

/*  PRISM 73 rig. Mono from the input through the cabinet, stereo from the echo on.

    gate -> COMP -> FUZZ/DRIVE -> 4-band EQ -> MOD (vibe or flanger) -> clean amp
    -> 4x12 cabinet (convolution) -> drum echo -> rotary speaker

    All knob values are 0..10 unless noted. Only the drive pedal is oversampled; the amp
    uses ADAA, the cabinet zero-latency convolution, so total latency is a few samples.
*/
class PrismRig
{
public:
    struct Settings
    {
        float gateDb = -80.0f;                       // -80 = off
        bool  compOn = true;   float sustain = 5.0f, compLevel = 5.0f;
        bool  driveOn = false; int driveType = 0;    float driveGain = 6.0f, driveTone = 6.0f, driveLevel = 5.0f; int driveMid = 1;
        bool  eqOn = false;    float eq100 = 0.0f, eq400 = 0.0f, eq800 = 0.0f, eq3k2 = 0.0f;   // dB, -12..12
        bool  modOn = false;   int modType = 0;      float modRate = 4.0f, modDepth = 5.0f, modMix = 5.0f;
        int   ampChannel = 0;  float ampGain = 5.0f, bass = 5.0f, middle = 5.0f, treble = 5.0f, presence = 5.0f, master = 5.0f;
        bool  cabOn = true;
        bool  echoOn = false;  float echoTime = 5.0f; bool echoSync = false; int echoDivision = 1;
        float echoFeedback = 3.0f, echoTone = 5.0f, echoWow = 3.0f, echoMix = 3.0f, echoHeads = 0.0f;
        bool  rotaryOn = false, rotaryFast = false;  float rotaryBlend = 7.0f;
        double bpm = 120.0;
    };

    static constexpr int numDivisions = 3;
    static const char* divisionName (int i);
    static float divisionBeats (int i);
    static float echoSpacingMs (float t)        { return 30.0f * std::pow (15.0f, t / 10.0f); }   // 30..450 ms between heads
    static int   echoPattern (float heads)      { return juce::jlimit (0, TapeEcho::numPatterns - 1, juce::roundToInt (heads / 10.0f * (TapeEcho::numPatterns - 1))); }
    static float echoToneHz (float t)           { return 1500.0f * std::pow (6.0f, t / 10.0f); }
    static float modRateHz (int type, float r)  { return type == 0 ? 0.4f * std::pow (25.0f, r / 10.0f) : 0.05f * std::pow (80.0f, r / 10.0f); }
    static float levelDb (float v)              { return (v - 5.0f) * 2.4f; }

    void prepare (double sampleRate, int maxBlockSize);
    void reset();
    void setSettings (const Settings&);
    void process (juce::AudioBuffer<float>& stereo, int numSamples);
    int getLatencySamples() const noexcept { return drive.getLatencySamples(); }

    /** Cabinet IR: call from any thread; the audio thread picks it up at the next block. */
    void requestDefaultIR() noexcept         { pendingIR.store (1); }
    void requestIRFile (const juce::File&);

    float echoTimeMs() const;
    bool  isGateOpen() const noexcept        { return gateOpenFlag.load (std::memory_order_relaxed); }
    float getCompReductionDb() const noexcept { return compGrMeter.load (std::memory_order_relaxed); }

private:
    void updateFilters();
    void loadPendingIR();
    juce::AudioBuffer<float> makeDefaultIR() const;

    double fs = 44100.0;
    int maxBlock = 512;
    Settings settings;

    // Gate
    float gateEnv = 0.0f, gateGain = 0.0f, gateHold = 0.0f, gateAtt = 0.0f, gateRel = 0.0f, gainOpen = 0.0f, gainClose = 0.0f;
    bool gateOpen = false;

    // Compressor
    float compMs = 0.0f, compGr = 0.0f, compSustained = 0.0f, rmsCoeff = 0.0f, compAttack = 0.0f, compFast = 0.0f, compSlow = 0.0f, sustainCoeff = 0.0f;

    DrivePedal drive;

    using Filter = juce::dsp::IIR::Filter<float>;
    std::array<Filter, 4> eq;
    std::array<float, 4> eqNow { -99.0f, -99.0f, -99.0f, -99.0f };

    PhotoVibe vibe;
    Flanger flanger;

    // Amp
    Filter ampHp, bright, bassF, midF, trebleF, presenceF;
    adaa::Triode preCurve;
    adaa::Tape powerCurve;
    adaa::ResidualADAA<adaa::Triode> preStage;
    adaa::ResidualADAA<adaa::Tape> powerStage;
    float preDcIn = 0.0f, preDcOut = 0.0f, dcCoeff = 0.0f;
    std::array<float, 4> toneNow { -1.0f, -1.0f, -1.0f, -1.0f };

    juce::dsp::Convolution cab;
    std::atomic<int> pendingIR { 1 };   // 1 = default, 2 = file
    juce::File pendingFile;
    juce::SpinLock fileLock;

    TapeEcho echo;
    RotarySpeaker rotary;

    juce::AudioBuffer<float> mono, cabDry;

    juce::SmoothedValue<float> compMix { 1.0f }, eqMix { 0.0f }, modMix { 0.0f }, modType { 0.0f }, brightMix { 0.0f },
                               cabMix { 1.0f }, echoIn { 0.0f }, echoWet { 0.3f }, rotaryMix { 0.0f };
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> compOut { 1.0f }, preGain { 1.0f }, powerDrive { 1.0f };

    std::atomic<bool> gateOpenFlag { false };
    std::atomic<float> compGrMeter { 0.0f };
};
