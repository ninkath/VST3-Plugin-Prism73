#pragma once

#include <juce_dsp/juce_dsp.h>

/*  FUZZ / DRIVE pedal, mono, 4x oversampled.

    SILICON     two silicon transistors, asymmetric, the bias moves with playing level (warm 70s fuzz)
    RAM'S HEAD  four-stage transistor fuzz: two diode-clipped gain stages, long violin-like sustain
    TUBE BOOST  one triode stage, soft asymmetric overdrive

    then MID (scoop / flat / boost) -> TONE (low-pass sweep) -> LEVEL.
    The bypass crossfade runs inside the oversampled block, so latency never changes.
*/
class DrivePedal
{
public:
    enum Type { silicon = 0, ramsHead = 1, tubeBoost = 2 };
    enum Mid  { scoop = 0, flat = 1, boost = 2 };

    void prepare (double sampleRate, int maxBlockSize);
    void reset();
    /** gain, tone: 0..1. */
    void setParameters (int type, float gain, float tone, int mid, float levelDb, bool on);
    void process (float* mono, int numSamples);
    int getLatencySamples() const noexcept { return latency; }

    static float toneHz (float tone01) noexcept { return 700.0f * std::pow (20.0f, tone01); }   // 700 Hz .. 14 kHz

private:
    void updateFilters();
    float shape (float x) noexcept;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    double osRate = 176400.0;
    int latency = 0;

    juce::dsp::IIR::Filter<float> coupling, inter, wool, midFilter, toneFilter;
    float env = 0.0f, envAttack = 0.0f, envRelease = 0.0f, dcIn = 0.0f, dcOut = 0.0f, dcCoeff = 0.0f;

    int type = silicon, typeNow = -1, mid = flat, midNow = -1;
    float toneTarget = 0.6f, toneNow = -1.0f, gain01 = 0.5f;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> drive { 1.0f }, level { 1.0f };
    juce::SmoothedValue<float> mix { 0.0f };
};
