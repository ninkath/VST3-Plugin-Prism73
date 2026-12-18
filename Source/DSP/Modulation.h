#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>

/*  Rotary speaker: crossover at 800 Hz, rotating horn and drum, each with Doppler (moving
    delay line) and amplitude modulation, picked up by two microphones for stereo. Horn and
    drum speed up and slow down with their own inertia, as on the real cabinet. */
class RotarySpeaker
{
public:
    void prepare (double sampleRate);
    void reset();
    /** hornHz target speed, depth 0..1, balance -1 (drum) .. +1 (horn). */
    void setParameters (float hornHz, float depth, float balance) noexcept;
    void process (float inL, float inR, float& outL, float& outR) noexcept;

private:
    struct Rotor
    {
        std::vector<float> line;
        int write = 0;
        double angle = 0.0;
        float speed = 0.0f;           // Hz, follows the target with inertia
        float up = 0.0f, down = 0.0f; // acceleration coefficients
        float read (float delaySamples) const noexcept;
        void push (float x) noexcept { line[(size_t) write] = x; write = (write + 1) % (int) line.size(); }
    };

    double fs = 44100.0;
    juce::dsp::IIR::Filter<float> lp1, lp2, hp1, hp2, hornTone;
    Rotor horn, drum;
    float targetHz = 0.8f, depth = 0.6f, hornGain = 1.0f, drumGain = 1.0f;
};

/*  Photocell vibe: a lamp driven by the LFO shines on light-dependent resistors that sweep
    four staggered all-pass stages. The lamp's glow and the cells' slow recovery give the
    lopsided "throb". Chorus mode: dry and shifted signals mixed. */
class PhotoVibe
{
public:
    void prepare (double sampleRate);
    void reset();
    void setParameters (float rateHz, float depth) noexcept;
    void process (float& l, float& r) noexcept;

private:
    struct Cell
    {
        double phase = 0.0;
        float ldr = 0.0f;
        std::array<float, 4> state {};
    };
    float processCell (Cell&, float x, double phaseOffset) noexcept;

    double fs = 44100.0;
    Cell left, right;
    float rate = 2.0f, depth = 0.6f, ldrAttack = 0.0f, ldrRelease = 0.0f;
};

/** Delay line with 4-point Hermite interpolation. */
class HermiteDelay
{
public:
    void setMaxSamples (int n) { buf.assign ((size_t) juce::jmax (8, n + 4), 0.0f); write = 0; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
    void push (float x) noexcept { buf[(size_t) write] = x; write = (write + 1) % (int) buf.size(); }
    float read (float delaySamples) const noexcept;
    int size() const noexcept { return (int) buf.size(); }

private:
    std::vector<float> buf;
    int write = 0;
};

/*  Flanger in the Electric Mistress spirit: a short delay
    swept by a slow triangle LFO, strong feedback for the metallic "jet" ring. */
class Flanger
{
public:
    void prepare (double sampleRate);
    void reset();
    void setParameters (float rateHz, float depth) noexcept;
    void process (float inL, float inR, float& outL, float& outR) noexcept;

private:
    double fs = 44100.0, phase = 0.0;
    float rate = 0.3f, depth = 0.6f;
    std::array<HermiteDelay, 2> lines;
    std::array<float, 2> fb {};
};

/*  Four-stage phaser: four swept all-pass stages with feedback, mixed with the dry signal. */
class Phaser
{
public:
    void prepare (double sampleRate);
    void reset();
    void setParameters (float rateHz, float depth) noexcept;
    void process (float& l, float& r) noexcept;

private:
    float processChannel (int ch, float x, double phaseOffset) noexcept;
    double fs = 44100.0, phase = 0.0;
    float rate = 0.5f, depth = 0.6f;
    std::array<std::array<float, 4>, 2> state {};
    std::array<float, 2> last {};
};

/*  Multi-head tape echo in the Echorec tradition: one tape loop, four playback heads at
    1, 2, 3 and 4 times the head spacing. Twelve head patterns pick which heads play.
    The repeats are darkened and saturated on every pass, the tape has gentle wow and
    flutter, and the heads are spread across the stereo field. */
class TapeEcho
{
public:
    static constexpr int numPatterns = 12;
    static int headMask (int pattern) noexcept;          // bit k = head k+1
    static juce::String patternName (int pattern);

    void prepare (double sampleRate);
    void reset();
    /** spacingMs: time between heads; feedback 0..~0.95; pattern 0..11. */
    void setParameters (float spacingMs, float feedback, int pattern) noexcept;
    /** Low-pass in the repeat loop (warmth), and wow/flutter amount 0..1. */
    void setToneAndWow (float toneHz, float wowAmount) noexcept;
    /** in: mono input to record (0 to let the tails ring out). Adds the echoes to outL/outR. */
    void process (float in, float& outL, float& outR) noexcept;

private:
    double fs = 44100.0, wowPhase = 0.0, flutterPhase = 0.0;
    HermiteDelay tape;
    float spacing = 0.0f, targetSpacing = 0.0f, glide = 0.0f;
    float feedback = 0.3f;
    int mask = 1, heads = 1;
    float loopLp = 0.0f, loopHp = 0.0f, loopHpIn = 0.0f, inLp = 0.0f;
    float lpCoeff = 0.0f, hpCoeff = 0.0f, inCoeff = 0.0f, wow = 0.4f, toneHz = -1.0f;
};
