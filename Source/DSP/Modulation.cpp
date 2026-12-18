#include "Modulation.h"

#include <cmath>

using namespace juce;
using Coefs = dsp::IIR::Coefficients<float>;

static void setFilter (dsp::IIR::Filter<float>& f, const Coefs::Ptr& c)
{
    f.coefficients = new Coefs (*c);
    f.reset();
}

//==============================================================================
float RotarySpeaker::Rotor::read (float d) const noexcept
{
    // 4-point Hermite interpolation for clean Doppler
    const int n = (int) line.size();
    float pos = (float) write - d;
    while (pos < 0.0f) pos += (float) n;
    const int i1 = (int) pos;
    const float f = pos - (float) i1;
    const float y0 = line[(size_t) ((i1 - 1 + n) % n)], y1 = line[(size_t) (i1 % n)];
    const float y2 = line[(size_t) ((i1 + 1) % n)],    y3 = line[(size_t) ((i1 + 2) % n)];
    const float c1 = 0.5f * (y2 - y0);
    const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * f + c2) * f + c1) * f + y1;
}

void RotarySpeaker::prepare (double sampleRate)
{
    fs = sampleRate;
    // Linkwitz-Riley 4th-order crossover (two Butterworth sections each side)
    setFilter (lp1, Coefs::makeLowPass  (fs, 800.0f, 0.7071f));
    setFilter (lp2, Coefs::makeLowPass  (fs, 800.0f, 0.7071f));
    setFilter (hp1, Coefs::makeHighPass (fs, 800.0f, 0.7071f));
    setFilter (hp2, Coefs::makeHighPass (fs, 800.0f, 0.7071f));
    setFilter (hornTone, Coefs::makeLowPass (fs, jmin (7000.0f, (float) fs * 0.45f), 0.7f));

    for (auto* r : { &horn, &drum })
        r->line.assign ((size_t) (0.02 * fs) + 8, 0.0f);

    // Horn spins up in about a second, the heavy drum takes several
    auto coeff = [this] (double seconds) { return (float) (1.0 - std::exp (-1.0 / (seconds * fs))); };
    horn.up = coeff (0.7);  horn.down = coeff (1.0);
    drum.up = coeff (3.0);  drum.down = coeff (4.5);
    reset();
}

void RotarySpeaker::reset()
{
    lp1.reset(); lp2.reset(); hp1.reset(); hp2.reset(); hornTone.reset();
    for (auto* r : { &horn, &drum })
    {
        std::fill (r->line.begin(), r->line.end(), 0.0f);
        r->write = 0;
    }
    horn.speed = targetHz;
    drum.speed = targetHz * 0.85f;
}

void RotarySpeaker::setParameters (float hornHz, float d, float balance) noexcept
{
    targetHz = hornHz;
    depth = jlimit (0.0f, 1.0f, d);
    hornGain = jlimit (0.2f, 1.7f, 1.0f + 0.7f * balance);
    drumGain = jlimit (0.2f, 1.7f, 1.0f - 0.7f * balance);
}

void RotarySpeaker::process (float inL, float inR, float& outL, float& outR) noexcept
{
    const float x = 0.5f * (inL + inR);   // the cabinet has one input

    const float lo = lp2.processSample (lp1.processSample (x));
    const float hi = hornTone.processSample (hp2.processSample (hp1.processSample (x)));
    horn.push (hi);
    drum.push (lo);

    // Inertia: speed glides towards the target, faster when speeding up
    const float drumTarget = targetHz * 0.85f;
    horn.speed += (targetHz > horn.speed ? horn.up : horn.down) * (targetHz - horn.speed);
    drum.speed += (drumTarget > drum.speed ? drum.up : drum.down) * (drumTarget - drum.speed);
    horn.angle += MathConstants<double>::twoPi * horn.speed / fs;
    drum.angle += MathConstants<double>::twoPi * drum.speed / fs;
    if (horn.angle > MathConstants<double>::twoPi) horn.angle -= MathConstants<double>::twoPi;
    if (drum.angle > MathConstants<double>::twoPi) drum.angle -= MathConstants<double>::twoPi;

    // Two microphones on opposite-ish sides of the cabinet
    constexpr double micOffset[2] = { 0.0, 2.3 };
    const float ms = (float) fs * 0.001f;
    float out[2];
    for (int m = 0; m < 2; ++m)
    {
        const float ha = (float) std::cos (horn.angle + micOffset[m]);
        const float da = (float) std::cos (drum.angle + micOffset[m]);

        // Doppler from the moving source, and level dips when the horn/drum points away
        const float hornSig = horn.read (ms * (2.5f + 0.35f * depth * ha)) * (1.0f - 0.38f * depth * (1.0f - ha));
        const float drumSig = drum.read (ms * (1.5f + 0.12f * depth * da)) * (1.0f - 0.28f * depth * (1.0f - da));
        out[m] = hornGain * hornSig + drumGain * drumSig;
    }
    constexpr float makeup = 1.33f;   // +2.5 dB, so the cabinet sits at the input level
    outL = out[0] * makeup;
    outR = out[1] * makeup;
}

//==============================================================================
void PhotoVibe::prepare (double sampleRate)
{
    fs = sampleRate;
    ldrAttack  = (float) (1.0 - std::exp (-1.0 / (0.006 * fs)));   // cells react quickly to light
    ldrRelease = (float) (1.0 - std::exp (-1.0 / (0.045 * fs)));   // and recover slowly in the dark
    reset();
}

void PhotoVibe::reset()
{
    for (auto* c : { &left, &right })
    {
        c->phase = 0.0; c->ldr = 0.0f;
        c->state.fill (0.0f);
    }
}

void PhotoVibe::setParameters (float rateHz, float d) noexcept
{
    rate = rateHz;
    depth = jlimit (0.0f, 1.0f, d);
}

float PhotoVibe::processCell (Cell& c, float x, double offset) noexcept
{
    // Lamp brightness: a skewed sine, so it spends longer dim than bright
    const double ph = c.phase + offset;
    const float lfo = 0.5f + 0.5f * (float) std::sin (ph);
    const float lamp = std::pow (lfo, 1.7f);
    c.ldr += (lamp > c.ldr ? ldrAttack : ldrRelease) * (lamp - c.ldr);

    // Staggered stages; light lowers the cell resistance and raises each corner frequency
    constexpr float base[4] = { 40.0f, 180.0f, 800.0f, 2600.0f };
    const float sweep = 1.0f + 10.0f * depth * c.ldr;
    float y = x;
    for (int s = 0; s < 4; ++s)
    {
        const float fc = jmin (base[s] * sweep, (float) fs * 0.45f);
        const float t = std::tan (MathConstants<float>::pi * fc / (float) fs);
        const float a = (t - 1.0f) / (t + 1.0f);
        const float out = a * y + c.state[(size_t) s];
        c.state[(size_t) s] = y - a * out;
        y = out;
    }

    // Chorus mix with a touch of lamp throb in the level
    return (0.5f * (x + y)) * 1.5f * (1.0f - 0.12f * depth * c.ldr);
}

void PhotoVibe::process (float& l, float& r) noexcept
{
    const double inc = MathConstants<double>::twoPi * rate / fs;
    left.phase += inc;  right.phase += inc;
    if (left.phase > MathConstants<double>::twoPi)  left.phase -= MathConstants<double>::twoPi;
    if (right.phase > MathConstants<double>::twoPi) right.phase -= MathConstants<double>::twoPi;

    l = processCell (left, l, 0.0);
    r = processCell (right, r, 0.45);   // slight lamp offset between sides for width
}

//==============================================================================
float HermiteDelay::read (float d) const noexcept
{
    const int n = (int) buf.size();
    float pos = (float) write - d;
    while (pos < 0.0f) pos += (float) n;
    const int i1 = (int) pos;
    const float f = pos - (float) i1;
    const float y0 = buf[(size_t) ((i1 - 1 + n) % n)], y1 = buf[(size_t) (i1 % n)];
    const float y2 = buf[(size_t) ((i1 + 1) % n)],    y3 = buf[(size_t) ((i1 + 2) % n)];
    const float c1 = 0.5f * (y2 - y0);
    const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * f + c2) * f + c1) * f + y1;
}

//==============================================================================
void Flanger::prepare (double sampleRate)
{
    fs = sampleRate;
    for (auto& l : lines) l.setMaxSamples ((int) (0.012 * fs));
    reset();
}

void Flanger::reset()
{
    for (auto& l : lines) l.clear();
    fb = {};
    phase = 0.0;
}

void Flanger::setParameters (float r, float d) noexcept
{
    rate = r;
    depth = jlimit (0.0f, 1.0f, d);
}

void Flanger::process (float inL, float inR, float& outL, float& outR) noexcept
{
    phase += rate / fs;
    if (phase >= 1.0) phase -= 1.0;

    const float in[2] = { inL, inR };
    float out[2];
    for (int c = 0; c < 2; ++c)
    {
        // Triangle LFO, right side a quarter cycle later for width
        double p = phase + (c == 1 ? 0.25 : 0.0);
        if (p >= 1.0) p -= 1.0;
        const float tri = (float) (p < 0.5 ? 4.0 * p - 1.0 : 3.0 - 4.0 * p);

        const float ms = 0.35f + (0.35f + 5.5f * depth) * (0.5f + 0.5f * tri);
        const float delayed = lines[(size_t) c].read (ms * 0.001f * (float) fs);

        lines[(size_t) c].push (in[c] + 0.62f * fb[(size_t) c]);
        fb[(size_t) c] = std::tanh (delayed);   // keeps the jet ring tame at extreme settings
        out[c] = 0.72f * (in[c] + delayed);
    }
    outL = out[0];
    outR = out[1];
}

//==============================================================================
void Phaser::prepare (double sampleRate)
{
    fs = sampleRate;
    reset();
}

void Phaser::reset()
{
    for (auto& s : state) s.fill (0.0f);
    last = {};
    phase = 0.0;
}

void Phaser::setParameters (float r, float d) noexcept
{
    rate = r;
    depth = jlimit (0.0f, 1.0f, d);
}

float Phaser::processChannel (int ch, float x, double offset) noexcept
{
    const float lfo = 0.5f + 0.5f * (float) std::sin (MathConstants<double>::twoPi * (phase + offset));
    // Sweep from 180 Hz up to about 180 * 14^depth Hz, exponentially like a real phaser
    const float fc = jmin (180.0f * std::pow (1.0f + 13.0f * depth, lfo), (float) fs * 0.45f);
    const float t = std::tan (MathConstants<float>::pi * fc / (float) fs);
    const float a = (t - 1.0f) / (t + 1.0f);

    auto& st = state[(size_t) ch];
    float y = x + 0.4f * last[(size_t) ch];   // a little regeneration for a vocal sweep
    for (int s = 0; s < 4; ++s)
    {
        const float o = a * y + st[(size_t) s];
        st[(size_t) s] = y - a * o;
        y = o;
    }
    last[(size_t) ch] = y;
    return 0.75f * (x + y);
}

void Phaser::process (float& l, float& r) noexcept
{
    phase += rate / fs;
    if (phase >= 1.0) phase -= 1.0;
    l = processChannel (0, l, 0.0);
    r = processChannel (1, r, 0.12);
}

//==============================================================================
int TapeEcho::headMask (int p) noexcept
{
    //                                1  2  3  4  5     6     7     8     9     10       11       12
    static const int masks[numPatterns] = { 1, 2, 4, 8, 1|2, 2|4, 4|8, 1|4, 2|8, 1|2|4, 2|4|8, 1|2|4|8 };
    return masks[jlimit (0, numPatterns - 1, p)];
}

String TapeEcho::patternName (int p)
{
    String s ("Heads ");
    const int m = headMask (p);
    bool first = true;
    for (int k = 0; k < 4; ++k)
        if (m & (1 << k)) { s << (first ? "" : "+") << (k + 1); first = false; }
    return s;
}

void TapeEcho::prepare (double sampleRate)
{
    fs = sampleRate;
    tape.setMaxSamples ((int) (6.5 * fs));   // four heads at up to 1.5 s spacing (slow tempos)
    glide   = (float) (1.0 - std::exp (-1.0 / (0.25 * fs)));   // time changes glide like a tape motor
    lpCoeff = (float) std::exp (-MathConstants<double>::twoPi * 3200.0 / fs);   // repeats lose top end
    hpCoeff = (float) std::exp (-MathConstants<double>::twoPi * 110.0 / fs);    // and some bottom
    inCoeff = (float) std::exp (-MathConstants<double>::twoPi * 6500.0 / fs);   // warm record head
    reset();
}

void TapeEcho::reset()
{
    tape.clear();
    spacing = targetSpacing;
    loopLp = loopHp = loopHpIn = inLp = 0.0f;
    wowPhase = flutterPhase = 0.0;
}

void TapeEcho::setParameters (float spacingMs, float fbAmount, int pattern) noexcept
{
    const float maxSpacing = ((float) tape.size() - 16.0f) / 4.2f;
    targetSpacing = jlimit (1.0f, maxSpacing, spacingMs * 0.001f * (float) fs);
    if (spacing <= 0.0f) spacing = targetSpacing;
    mask = headMask (pattern);
    heads = 0;
    for (int k = 0; k < 4; ++k) heads += (mask >> k) & 1;
    feedback = jlimit (0.0f, 0.97f, fbAmount) / std::sqrt ((float) heads);
}

void TapeEcho::setToneAndWow (float hz, float w) noexcept
{
    wow = jlimit (0.0f, 1.0f, w);
    if (std::abs (hz - toneHz) > 1.0f)
    {
        toneHz = hz;
        lpCoeff = (float) std::exp (-MathConstants<double>::twoPi * jmin ((double) hz, fs * 0.45) / fs);
    }
}

void TapeEcho::process (float in, float& outL, float& outR) noexcept
{
    spacing += glide * (targetSpacing - spacing);

    // Wow and flutter move all heads together
    wowPhase += 0.7 / fs;       if (wowPhase >= 1.0) wowPhase -= 1.0;
    flutterPhase += 5.5 / fs;   if (flutterPhase >= 1.0) flutterPhase -= 1.0;
    const float wobble = (float) fs * wow * 2.5f * (0.0005f * (float) std::sin (MathConstants<double>::twoPi * wowPhase)
                                                   + 0.00012f * (float) std::sin (MathConstants<double>::twoPi * flutterPhase));

    // Heads spread left/right
    constexpr float pans[4] = { -0.55f, 0.55f, -0.25f, 0.25f };
    float sum = 0.0f, l = 0.0f, r = 0.0f;
    for (int k = 0; k < 4; ++k)
    {
        if (! (mask & (1 << k))) continue;
        const float h = tape.read (spacing * (float) (k + 1) + wobble + 2.0f);
        sum += h;
        const float p = (pans[k] + 1.0f) * 0.25f * MathConstants<float>::pi;
        l += h * std::cos (p) * MathConstants<float>::sqrt2;
        r += h * std::sin (p) * MathConstants<float>::sqrt2;
    }

    // Feedback through the darkening, saturating tape loop
    float f = sum * feedback;
    loopLp = lpCoeff * loopLp + (1.0f - lpCoeff) * f;
    const float hp = loopLp - loopHpIn + hpCoeff * loopHp;
    loopHpIn = loopLp; loopHp = hp;
    f = std::tanh (hp * 1.2f) / 1.2f;

    inLp = inCoeff * inLp + (1.0f - inCoeff) * in;
    tape.push (inLp + f);

    const float norm = 1.0f / std::sqrt ((float) heads);
    outL += l * norm;
    outR += r * norm;
}
