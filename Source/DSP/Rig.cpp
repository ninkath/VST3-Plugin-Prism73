#include "Rig.h"

#include <cmath>

using namespace juce;
using C = dsp::IIR::Coefficients<float>;

static void assign (dsp::IIR::Filter<float>& f, const C::Ptr& c)
{
    if (f.coefficients == nullptr) { f.coefficients = new C (*c); f.reset(); }
    else                           *f.coefficients = *c;
}

static float coeffFor (double seconds, double fs) { return (float) std::exp (-1.0 / (seconds * fs)); }

const char* PrismRig::divisionName (int i)
{
    static const char* names[numDivisions] = { "1/4", "1/8 Dotted", "1/8 Triplet" };
    return names[jlimit (0, numDivisions - 1, i)];
}

float PrismRig::divisionBeats (int i)
{
    static const float beats[numDivisions] = { 1.0f, 0.75f, 1.0f / 3.0f };
    return beats[jlimit (0, numDivisions - 1, i)];
}

AudioBuffer<float> PrismRig::makeDefaultIR() const
{
    // A closed-back 4x12 with smooth, British-voiced speakers, built from filters:
    // low resonance, gentle low-mid dip, presence peak, steep top roll-off, and four
    // slightly different path lengths (one per speaker) for a touch of comb texture.
    const int len = (int) (0.06 * fs);
    AudioBuffer<float> ir (1, len);
    ir.clear();
    const double delaysMs[4] = { 0.0, 0.11, 0.19, 0.33 };
    const float gains[4] = { 1.0f, 0.55f, 0.45f, 0.3f };
    for (int k = 0; k < 4; ++k)
        ir.addSample (0, (int) std::round (delaysMs[k] * 0.001 * fs), gains[k]);

    const double ny = fs * 0.45;
    const C::Ptr stages[] = {
        C::makeHighPass (fs, 70.0f, 0.9f),
        C::makePeakFilter (fs, 105.0f, 1.2f, Decibels::decibelsToGain (3.5f)),
        C::makePeakFilter (fs, 400.0f, 1.0f, Decibels::decibelsToGain (-2.5f)),
        C::makePeakFilter (fs, (float) jmin (1600.0, ny), 1.5f, Decibels::decibelsToGain (1.5f)),
        C::makePeakFilter (fs, (float) jmin (2900.0, ny), 1.3f, Decibels::decibelsToGain (4.0f)),
        C::makeLowPass (fs, (float) jmin (5000.0, ny), 0.9f),
        C::makeLowPass (fs, (float) jmin (6500.0, ny), 0.6f) };

    for (const auto& c : stages)
    {
        Filter f; f.coefficients = c; f.reset();
        float* d = ir.getWritePointer (0);
        for (int i = 0; i < len; ++i) d[i] = f.processSample (d[i]);
    }

    // Short fade at the end of the IR
    const int fade = len / 6;
    for (int i = 0; i < fade; ++i)
        ir.setSample (0, len - fade + i, ir.getSample (0, len - fade + i) * (1.0f - (float) i / (float) fade));
    return ir;
}

void PrismRig::requestIRFile (const File& f)
{
    {
        const SpinLock::ScopedLockType lock (fileLock);
        pendingFile = f;
    }
    pendingIR.store (2);
}

void PrismRig::loadPendingIR()
{
    const int what = pendingIR.exchange (0);
    if (what == 1)
        cab.loadImpulseResponse (makeDefaultIR(), fs, dsp::Convolution::Stereo::no, dsp::Convolution::Trim::no, dsp::Convolution::Normalise::yes);
    else if (what == 2)
    {
        File f;
        {
            const SpinLock::ScopedTryLockType lock (fileLock);
            if (! lock.isLocked()) { pendingIR.store (2); return; }   // try again next block
            f = pendingFile;
        }
        if (f.existsAsFile())
            cab.loadImpulseResponse (f, dsp::Convolution::Stereo::no, dsp::Convolution::Trim::yes, 0, dsp::Convolution::Normalise::yes);
    }
}

void PrismRig::prepare (double sampleRate, int maxBlockSize)
{
    fs = sampleRate;
    maxBlock = jmax (32, maxBlockSize);
    mono.setSize (1, maxBlock);
    cabDry.setSize (1, maxBlock);

    // Gate
    gateAtt = coeffFor (0.0005, fs);  gateRel = coeffFor (0.03, fs);
    gainOpen = coeffFor (0.001, fs);  gainClose = coeffFor (0.08, fs);

    // Compressor: optical-style, slow to let go after long notes
    rmsCoeff = coeffFor (0.01, fs);  compAttack = coeffFor (0.008, fs);
    compFast = coeffFor (0.08, fs);  compSlow = coeffFor (0.8, fs);  sustainCoeff = coeffFor (1.5, fs);

    drive.prepare (fs, maxBlock);
    vibe.prepare (fs);
    flanger.prepare (fs);
    echo.prepare (fs);
    rotary.prepare (fs);

    assign (ampHp, C::makeFirstOrderHighPass (fs, 30.0f));
    assign (bright, C::makeHighShelf (fs, 2200.0f, 0.7f, Decibels::decibelsToGain (6.0f)));
    preCurve.set (1.0, 0.08);   // a clean, high-headroom preamp valve
    powerCurve.set (1.0);
    dcCoeff = (float) std::exp (-MathConstants<double>::twoPi * 8.0 / fs);

    eqNow.fill (-99.0f);
    toneNow.fill (-1.0f);

    cab.prepare ({ fs, (uint32) maxBlock, 1 });
    if (pendingIR.load() == 0) pendingIR.store (1);
    loadPendingIR();

    for (auto* s : { &compMix, &eqMix, &modMix, &modType, &brightMix, &cabMix, &echoIn, &echoWet, &rotaryMix })
        s->reset (fs, 0.03);
    for (auto* s : { &compOut, &preGain, &powerDrive })
        s->reset (fs, 0.03);

    setSettings (settings);
    reset();
}

void PrismRig::reset()
{
    gateEnv = gateGain = gateHold = 0.0f;
    gateOpen = false;
    compMs = compGr = compSustained = 0.0f;
    drive.reset(); vibe.reset(); flanger.reset(); echo.reset(); rotary.reset();
    for (auto& f : eq) f.reset();
    for (auto* f : { &ampHp, &bright, &bassF, &midF, &trebleF, &presenceF }) f->reset();
    preStage.reset(); powerStage.reset();
    preDcIn = preDcOut = 0.0f;
    cab.reset();

    for (auto* s : { &compMix, &eqMix, &modMix, &modType, &brightMix, &cabMix, &echoIn, &echoWet, &rotaryMix })
        s->setCurrentAndTargetValue (s->getTargetValue());
    for (auto* s : { &compOut, &preGain, &powerDrive })
        s->setCurrentAndTargetValue (s->getTargetValue());
}

void PrismRig::setSettings (const Settings& s)
{
    settings = s;
    compMix.setTargetValue (s.compOn ? 1.0f : 0.0f);
    compOut.setTargetValue (Decibels::decibelsToGain (levelDb (s.compLevel)));
    drive.setParameters (s.driveType, s.driveGain / 10.0f, s.driveTone / 10.0f, s.driveMid, levelDb (s.driveLevel), s.driveOn);
    eqMix.setTargetValue (s.eqOn ? 1.0f : 0.0f);
    modMix.setTargetValue (s.modOn ? jlimit (0.0f, 1.0f, s.modMix / 10.0f) : 0.0f);
    modType.setTargetValue (s.modType == 0 ? 0.0f : 1.0f);
    brightMix.setTargetValue (s.ampChannel == 1 ? 1.0f : 0.0f);
    preGain.setTargetValue (Decibels::decibelsToGain (-12.0f + 2.4f * s.ampGain));   // GAIN 5 = unity into the valve
    powerDrive.setTargetValue (Decibels::decibelsToGain (1.8f * (s.master - 5.0f)));
    cabMix.setTargetValue (s.cabOn ? 1.0f : 0.0f);
    echoIn.setTargetValue (s.echoOn ? 1.0f : 0.0f);
    echoWet.setTargetValue (1.2f * s.echoMix / 10.0f);
    rotaryMix.setTargetValue (s.rotaryOn ? jlimit (0.0f, 1.0f, s.rotaryBlend / 10.0f) : 0.0f);
}

float PrismRig::echoTimeMs() const
{
    if (settings.echoSync)
        return (float) (60000.0 / jmax (20.0, settings.bpm)) * divisionBeats (settings.echoDivision);
    return echoSpacingMs (settings.echoTime);
}

void PrismRig::updateFilters()
{
    const float eqGains[4] = { settings.eq100, settings.eq400, settings.eq800, settings.eq3k2 };
    const float eqFreqs[4] = { 100.0f, 400.0f, 800.0f, 3200.0f };
    for (int b = 0; b < 4; ++b)
        if (std::abs (eqGains[b] - eqNow[(size_t) b]) > 0.01f)
        {
            eqNow[(size_t) b] = eqGains[b];
            assign (eq[(size_t) b], C::makePeakFilter (fs, eqFreqs[b], 0.9f, Decibels::decibelsToGain (jlimit (-12.0f, 12.0f, eqGains[b]))));
        }

    const float tone[4] = { settings.bass, settings.middle, settings.treble, settings.presence };
    if (tone[0] != toneNow[0]) assign (bassF,     C::makeLowShelf  (fs, 120.0f,  0.7f, Decibels::decibelsToGain ((tone[0] - 5.0f) * 2.4f)));
    if (tone[1] != toneNow[1]) assign (midF,      C::makePeakFilter (fs, 550.0f, 0.8f, Decibels::decibelsToGain ((tone[1] - 5.0f) * 2.2f)));
    if (tone[2] != toneNow[2]) assign (trebleF,   C::makeHighShelf (fs, 2800.0f, 0.7f, Decibels::decibelsToGain ((tone[2] - 5.0f) * 2.4f)));
    if (tone[3] != toneNow[3]) assign (presenceF, C::makeHighShelf (fs, (float) jmin (3500.0, fs * 0.4), 0.8f, Decibels::decibelsToGain ((tone[3] - 5.0f) * 1.8f)));
    for (int i = 0; i < 4; ++i) toneNow[(size_t) i] = tone[i];
}

void PrismRig::process (AudioBuffer<float>& buf, int n)
{
    if (n <= 0) return;
    loadPendingIR();
    updateFilters();

    float* L = buf.getWritePointer (0);
    float* R = buf.getWritePointer (1);
    float* m = mono.getWritePointer (0);

    // ---- Gate and compressor (per sample)
    const bool gateEnabled = settings.gateDb > -79.5f;
    const float thrOpen = Decibels::decibelsToGain (settings.gateDb), thrClose = thrOpen * 0.5f;
    const int holdSamples = (int) (0.06 * fs);
    const float sus = jlimit (0.0f, 1.0f, settings.sustain / 10.0f);
    const float thr = -16.0f - 20.0f * sus, slope = 1.0f / (2.0f + 6.0f * sus) - 1.0f, knee = 8.0f;

    for (int i = 0; i < n; ++i)
    {
        float x = 0.5f * (L[i] + R[i]);

        if (gateEnabled)
        {
            const float a = std::abs (x);
            gateEnv = (a > gateEnv ? gateAtt : gateRel) * (gateEnv - a) + a;
            if (gateEnv > thrOpen)       { gateOpen = true; gateHold = (float) holdSamples; }
            else if (gateEnv < thrClose) { if (gateHold > 0.0f) gateHold -= 1.0f; else gateOpen = false; }
            const float target = gateOpen ? 1.0f : 0.0f;
            gateGain = (target > gateGain ? gainOpen : gainClose) * (gateGain - target) + target;
            x *= gateGain;
        }
        else
            gateOpen = true;

        // Optical-style sustainer
        compMs = rmsCoeff * compMs + (1.0f - rmsCoeff) * x * x;
        const float lev = compMs > 1.0e-12f ? 10.0f * std::log10 (compMs) + 3.0f : -120.0f;
        const float over = lev - thr;
        float target = 0.0f;
        if (2.0f * over > knee)       target = slope * over;
        else if (2.0f * over > -knee) target = slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);
        if (target < compGr) compGr = compAttack * compGr + (1.0f - compAttack) * target;
        else
        {
            const float held = jlimit (0.0f, 1.0f, -compSustained / 6.0f);
            const float rc = compFast + (compSlow - compFast) * held;
            compGr = rc * compGr + (1.0f - rc) * target;
        }
        compSustained = sustainCoeff * compSustained + (1.0f - sustainCoeff) * compGr;

        const float cm = compMix.getNextValue();
        // Automatic make-up follows the average reduction slowly, so SUSTAIN adds sustain, not volume changes
        const float cg = std::pow (10.0f, (compGr - 1.3f * compSustained) * 0.05f) * compOut.getNextValue();
        m[i] = x + cm * (x * cg - x);
    }

    // ---- Drive pedal (oversampled block)
    drive.process (m, n);

    // ---- EQ, modulation, amp (per sample)
    vibe.setParameters (modRateHz (0, settings.modRate), settings.modDepth / 10.0f);
    flanger.setParameters (modRateHz (1, settings.modRate), settings.modDepth / 10.0f);

    for (int i = 0; i < n; ++i)
    {
        float x = m[i];

        float e = x;
        for (auto& f : eq) e = f.processSample (e);
        x += eqMix.getNextValue() * (e - x);

        // Run both modulators so switching type crossfades smoothly
        float vl = x, vr = x;
        vibe.process (vl, vr);
        float fl = x, fr = x;
        flanger.process (x, x, fl, fr);
        const float mt = modType.getNextValue();
        const float wet = vl + mt * (fl - vl);
        x += modMix.getNextValue() * (wet - x);

        // Clean amp: preamp valve, tone stack, power stage, presence
        float a = ampHp.processSample (x);
        a += brightMix.getNextValue() * (bright.processSample (a) - a);
        const float pg = preGain.getNextValue();
        a *= pg;
        float r = (float) preStage.process (preCurve, a);
        const float rDc = r - preDcIn + dcCoeff * preDcOut;
        preDcIn = r; preDcOut = rDc;
        a = (a + rDc) / std::sqrt (pg);   // gain still adds level, but less than it adds drive

        a = trebleF.processSample (midF.processSample (bassF.processSample (a)));
        a *= powerDrive.getNextValue();
        a += (float) powerStage.process (powerCurve, a);
        m[i] = presenceF.processSample (a) * 1.04f;
    }

    // ---- Cabinet
    cabDry.copyFrom (0, 0, mono, 0, 0, n);
    {
        float* chans[1] = { m };
        dsp::AudioBlock<float> block (chans, 1, (size_t) n);
        cab.process (dsp::ProcessContextReplacing<float> (block));
    }
    const float* dryCab = cabDry.getReadPointer (0);

    // ---- Echo and rotary (stereo)
    echo.setParameters (echoTimeMs(), 0.95f * settings.echoFeedback / 10.0f, echoPattern (settings.echoHeads));
    echo.setToneAndWow (echoToneHz (settings.echoTone), settings.echoWow / 10.0f);
    rotary.setParameters (settings.rotaryFast ? 6.7f : 0.8f, 0.75f, 0.0f);

    for (int i = 0; i < n; ++i)
    {
        const float cm = cabMix.getNextValue();
        const float x = dryCab[i] + cm * (m[i] * 3.1f - dryCab[i]);   // cab on/off at about the same loudness

        float wl = 0.0f, wr = 0.0f;
        echo.process (x * echoIn.getNextValue(), wl, wr);
        const float ew = echoWet.getNextValue();
        float l = x + ew * wl, r = x + ew * wr;

        float rl, rr;
        rotary.process (l, r, rl, rr);
        const float rm = rotaryMix.getNextValue();
        L[i] = l + rm * (rl - l);
        R[i] = r + rm * (rr - r);
    }

    gateOpenFlag.store (gateOpen, std::memory_order_relaxed);
    compGrMeter.store (settings.compOn ? -compGr : 0.0f, std::memory_order_relaxed);
}
