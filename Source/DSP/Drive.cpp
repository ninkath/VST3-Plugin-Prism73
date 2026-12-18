#include "Drive.h"

#include <cmath>

using namespace juce;
using C = dsp::IIR::Coefficients<float>;

static void assign (dsp::IIR::Filter<float>& f, const C::Ptr& c)
{
    if (f.coefficients == nullptr) f.coefficients = new C (*c);
    else                           *f.coefficients = *c;
}

void DrivePedal::prepare (double sampleRate, int maxBlockSize)
{
    oversampler = std::make_unique<dsp::Oversampling<float>> (1, 2, dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    oversampler->initProcessing ((size_t) jmax (1, maxBlockSize));
    latency = (int) std::lround (oversampler->getLatencyInSamples());
    osRate = sampleRate * 4.0;

    envAttack  = (float) std::exp (-1.0 / (0.004 * osRate));
    envRelease = (float) std::exp (-1.0 / (0.120 * osRate));
    dcCoeff    = (float) std::exp (-MathConstants<double>::twoPi * 10.0 / osRate);

    drive.reset (osRate, 0.03);
    level.reset (osRate, 0.03);
    mix.reset (osRate, 0.02);

    typeNow = midNow = -1;
    toneNow = -1.0f;
    updateFilters();
    reset();
}

void DrivePedal::reset()
{
    if (oversampler) oversampler->reset();
    for (auto* f : { &coupling, &inter, &wool, &midFilter, &toneFilter })
        f->reset();
    env = dcIn = dcOut = 0.0f;
    drive.setCurrentAndTargetValue (drive.getTargetValue());
    level.setCurrentAndTargetValue (level.getTargetValue());
    mix.setCurrentAndTargetValue (mix.getTargetValue());
}

void DrivePedal::setParameters (int t, float gain, float tone, int m, float levelDb, bool on)
{
    type = jlimit (0, 2, t);
    mid = jlimit (0, 2, m);
    gain01 = jlimit (0.0f, 1.0f, gain);
    toneTarget = jlimit (0.0f, 1.0f, tone);

    // Gain range per type: fuzzes go much further than the boost
    const float lo = type == tubeBoost ? 0.0f : 8.0f, hi = type == tubeBoost ? 24.0f : (type == ramsHead ? 44.0f : 40.0f);
    drive.setTargetValue (Decibels::decibelsToGain (lo + (hi - lo) * gain01));
    level.setTargetValue (Decibels::decibelsToGain (levelDb));
    mix.setTargetValue (on ? 1.0f : 0.0f);
}

void DrivePedal::updateFilters()
{
    if (type != typeNow)
    {
        typeNow = type;
        // Input coupling and inter-stage voicing per circuit
        if (type == silicon)       { assign (coupling, C::makeFirstOrderHighPass (osRate, 90.0f));  assign (inter, C::makeFirstOrderLowPass (osRate, 9000.0f)); assign (wool, C::makeLowPass (osRate, 5200.0f, 0.65f)); }
        else if (type == ramsHead) { assign (coupling, C::makeFirstOrderHighPass (osRate, 60.0f));  assign (inter, C::makeFirstOrderLowPass (osRate, 5500.0f)); assign (wool, C::makeLowPass (osRate, 6500.0f, 0.6f)); }
        else                       { assign (coupling, C::makeFirstOrderHighPass (osRate, 120.0f)); assign (inter, C::makeFirstOrderLowPass (osRate, 12000.0f)); assign (wool, C::makeLowPass (osRate, 9000.0f, 0.6f)); }
        for (auto* f : { &coupling, &inter, &wool })
            f->reset();
    }

    if (mid != midNow)
    {
        midNow = mid;
        if (mid == boost)      assign (midFilter, C::makePeakFilter (osRate, 800.0f, 0.9f, Decibels::decibelsToGain (6.0f)));    // solos cut through
        else if (mid == scoop) assign (midFilter, C::makePeakFilter (osRate, 1000.0f, 0.55f, Decibels::decibelsToGain (-8.0f))); // classic hollow fuzz
        else                   assign (midFilter, C::makePeakFilter (osRate, 1000.0f, 0.7f, 1.0f));
    }

    const float t = toneNow < 0.0f ? toneTarget : toneNow + jlimit (-0.03f, 0.03f, toneTarget - toneNow);
    if (std::abs (t - toneNow) > 1.0e-4f)
    {
        toneNow = t;
        assign (toneFilter, C::makeLowPass (osRate, toneHz (t), 0.65f));
    }
}

static inline float diodeClip (float x) noexcept { return x / std::sqrt (1.0f + x * x); }

float DrivePedal::shape (float x) noexcept
{
    switch (typeNow)
    {
        case silicon:
        {
            x = x >= 0.0f ? std::tanh (x) : std::tanh (0.7f * x) / 0.7f;
            const float a = std::abs (x);
            env = (a > env ? envAttack : envRelease) * (env - a) + a;
            const float bias = 0.12f + 0.25f * env;
            const float v = 3.0f * x + bias;
            return v / std::pow (1.0f + std::pow (std::abs (v), 2.5f), 0.4f) - bias / std::pow (1.0f + std::pow (bias, 2.5f), 0.4f);
        }
        case ramsHead:
        {
            x = diodeClip (x);
            x = inter.processSample (x);
            return diodeClip (10.0f * x);
        }
        default:
            // One triode: grid side rounds off earlier than the cut-off side
            return x >= 0.0f ? std::tanh (x) : std::tanh (0.6f * x) / 0.6f;
    }
}

void DrivePedal::process (float* data, int numSamples)
{
    updateFilters();

    float* chans[1] = { data };
    dsp::AudioBlock<float> block (chans, 1, (size_t) numSamples);
    auto up = oversampler->processSamplesUp (block);
    float* d = up.getChannelPointer (0);

    for (size_t i = 0; i < up.getNumSamples(); ++i)
    {
        const float g = drive.getNextValue();
        const float m = mix.getNextValue();
        const float lv = level.getNextValue();
        const float dry = d[i];

        float y = shape (coupling.processSample (dry) * g);
        if (typeNow != ramsHead) y = inter.processSample (y);
        y = toneFilter.processSample (midFilter.processSample (wool.processSample (y)));

        const float out = y - dcIn + dcCoeff * dcOut;
        dcIn = y; dcOut = out;

        // Level calibrated per type so LEVEL 5 is close to unity loudness
        const float fz = gain01;
        float scale;
        const float inv = (1.0f - fz) * (1.0f - fz);
        if (typeNow == silicon)       scale = 0.088f * std::pow (10.0f, (-2.5f + 9.3f * inv) / 20.0f);
        else if (typeNow == ramsHead) scale = 0.10f  * std::pow (10.0f, (-3.8f + 3.7f * inv) / 20.0f);
        else                          scale = (1.0f + 1.5f * fz) / g * std::pow (10.0f, (1.7f - 12.6f * fz + 7.2f * fz * fz) / 20.0f);

        d[i] = dry + m * (out * scale * lv - dry);
    }

    oversampler->processSamplesDown (block);
}
