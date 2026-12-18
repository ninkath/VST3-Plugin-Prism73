// Offline measurements of the PRISM 73 rig.
#include <juce_dsp/juce_dsp.h>
#include "../Source/DSP/Rig.h"
#include "../Source/Presets.h"
#include <cstdio>
#include <cmath>
#include <map>

using namespace juce;
using Signal = std::vector<float>;
using S = PrismRig::Settings;

static constexpr double fs = 48000.0;
static constexpr int block = 256;

static Signal sine (double f, float dbfs, double seconds)
{
    Signal s ((size_t) (fs * seconds));
    const float a = Decibels::decibelsToGain (dbfs);
    for (size_t i = 0; i < s.size(); ++i) s[i] = a * (float) std::sin (MathConstants<double>::twoPi * f * (double) i / fs);
    return s;
}

static Signal plucks (float peakDb, double seconds)
{
    const double notes[] = { 164.8, 196.0, 220.0, 293.7, 246.9, 329.6 };
    const int n = (int) (fs * seconds), step = (int) (fs * 0.6);
    Signal out ((size_t) n, 0.0f);
    Random rng (5);
    for (int k = 0; k * step < n; ++k)
    {
        const int d = (int) std::round (fs / notes[k % 6]);
        std::vector<float> line ((size_t) d);
        for (auto& v : line) v = rng.nextFloat() * 2 - 1;
        int idx = 0;
        for (int i = k * step; i < n; ++i)
        {
            const int nx = (idx + 1) % d;
            const float v = line[(size_t) idx];
            line[(size_t) idx] = 0.997f * 0.5f * (v + line[(size_t) nx]);
            out[(size_t) i] += v;
            idx = nx;
        }
    }
    float pk = 0; for (auto v : out) pk = jmax (pk, std::abs (v));
    for (auto& v : out) v *= Decibels::decibelsToGain (peakDb) / pk;
    return out;
}

struct Stereo { Signal l, r; std::vector<float> gr; };

// Fresh rig; waits for the cabinet IR to load before feeding the signal
static Stereo run (const Signal& in, S s)
{
    PrismRig rig; rig.setSettings (s); rig.prepare (fs, block);
    AudioBuffer<float> buf (2, block);
    for (int k = 0; k < 20; ++k) { buf.clear(); rig.process (buf, block); Thread::sleep (10); }
    rig.reset();
    Stereo out;
    for (size_t pos = 0; pos < in.size(); pos += block)
    {
        const int n = (int) jmin ((size_t) block, in.size() - pos);
        for (int i = 0; i < n; ++i) { buf.setSample (0, i, in[pos + (size_t) i]); buf.setSample (1, i, in[pos + (size_t) i]); }
        rig.setSettings (s); rig.process (buf, n);
        for (int i = 0; i < n; ++i) { out.l.push_back (buf.getSample (0, i)); out.r.push_back (buf.getSample (1, i)); }
        out.gr.push_back (rig.getCompReductionDb());
    }
    return out;
}

static double amp (const Signal& x, size_t from, double f)
{
    double re = 0, im = 0;
    for (size_t i = from; i < x.size(); ++i)
    {
        const double ph = MathConstants<double>::twoPi * f * (double) i / fs;
        re += x[i] * std::cos (ph); im += x[i] * std::sin (ph);
    }
    return 2.0 * std::sqrt (re * re + im * im) / (double) (x.size() - from);
}
static double db (double v) { return Decibels::gainToDecibels (v, -200.0); }
static double rmsDb (const Signal& x, size_t from = 0, size_t to = 0)
{
    if (to == 0) to = x.size();
    double s = 0; for (size_t i = from; i < to; ++i) s += x[i] * x[i];
    return db (std::sqrt (s / (double) (to - from)));
}
static double thd (const Signal& y, double f0)
{
    double h = 0; for (int k = 2; k <= 10; ++k) h += std::pow (amp (y, y.size() / 2, f0 * k), 2);
    return 100.0 * std::sqrt (h) / amp (y, y.size() / 2, f0);
}

// Bare rig: amp flat and clean, cabinet off, everything else off
static S bare()
{
    S s; s.compOn = false; s.cabOn = false; s.ampGain = 2.0f; return s;
}

int main()
{
    { PrismRig r; r.prepare (fs, block); std::printf ("Latency: %d samples\n", r.getLatencySamples()); }
    const auto guitar = plucks (-8.0f, 4.0);
    const double inRms = rmsDb (guitar);
    std::printf ("Test guitar: plucked notes, peak -8 dBFS, RMS %.1f dBFS\n\n", inRms);

    // Overall level with the default settings (comp on, amp, cab)
    std::printf ("Defaults (comp + amp + cab): out RMS %.1f dBFS (in %.1f)\n", rmsDb (run (guitar, S()).l, 4800), inRms);
    std::printf ("Amp + cab only:              out RMS %.1f dBFS\n", rmsDb (run (guitar, [] { S s; s.compOn = false; return s; }()).l, 4800));

    // Compressor
    std::printf ("\nCOMP: SUSTAIN -> average GR, out RMS (LEVEL 5)\n");
    for (float sus : { 0.0f, 3.0f, 5.0f, 8.0f, 10.0f })
    {
        S s = bare(); s.compOn = true; s.sustain = sus;
        auto y = run (guitar, s);
        double g = 0; for (auto v : y.gr) g += v; g /= (double) y.gr.size();
        std::printf ("  %4.1f: GR %4.1f dB, out %6.1f dBFS\n", sus, g, rmsDb (y.l, 4800));
    }
    { auto y = run (guitar, bare()); std::printf ("  (bypassed: out %6.1f dBFS)\n", rmsDb (y.l, 4800)); }

    // Drive
    std::printf ("\nFUZZ/DRIVE at LEVEL 5 (out RMS re bypassed, THD on a -12 dBFS 196 Hz tone):\n");
    const double ref = rmsDb (run (guitar, bare()).l, 4800);
    const char* names[] = { "SILICON", "RAM'S HEAD", "TUBE BOOST" };
    for (int t = 0; t < 3; ++t)
    {
        std::printf ("  %-10s", names[t]);
        for (float g : { 0.0f, 5.0f, 10.0f })
        {
            S s = bare(); s.driveOn = true; s.driveType = t; s.driveGain = g;
            std::printf ("  gain %2.0f: %+5.1f dB, THD %5.1f%%", g, rmsDb (run (guitar, s).l, 4800) - ref, thd (run (sine (196, -12, 0.5), s).l, 196));
        }
        std::printf ("\n");
    }

    // EQ bands
    std::printf ("\nEQ at +12 dB, response at each centre (re EQ off, -40 dBFS probes):");
    const double freqs[] = { 100, 400, 800, 3200 };
    for (int b = 0; b < 4; ++b)
    {
        S s = bare(); s.eqOn = true;
        float* g[] = { &s.eq100, &s.eq400, &s.eq800, &s.eq3k2 };
        *g[b] = 12.0f;
        const auto p = sine (freqs[b], -40, 0.5);
        std::printf ("  %.0f Hz %+.1f", freqs[b], db (amp (run (p, s).l, 12000, freqs[b]) / amp (run (p, bare()).l, 12000, freqs[b])));
    }

    // Amp
    std::printf ("\n\nAMP headroom (cab off), THD on a 196 Hz tone:\n");
    for (auto [lvl, g, mst] : { std::tuple<float, float, float> { -12, 5, 5 }, { -12, 8, 5 }, { -12, 10, 10 }, { -3, 10, 10 } })
    {
        S s = bare(); s.ampGain = g; s.master = mst;
        std::printf ("  input %.0f dBFS, GAIN %.0f, MASTER %.0f: THD %5.2f%%\n", lvl, g, mst, thd (run (sine (196, lvl, 0.5), s).l, 196));
    }
    std::printf ("Tone controls (re all at 5, -40 dBFS):");
    for (auto [name, f, field] : { std::tuple<const char*, double, int> { "BASS 10 @100", 100, 0 }, { "MIDDLE 10 @550", 550, 1 }, { "TREBLE 10 @5k", 5000, 2 },
                                    { "PRESENCE 10 @6k", 6000, 3 }, { "BRILLIANT @3k", 3000, 4 } })
    {
        S s = bare();
        if (field == 0) s.bass = 10; else if (field == 1) s.middle = 10; else if (field == 2) s.treble = 10; else if (field == 3) s.presence = 10; else s.ampChannel = 1;
        const auto p = sine (f, -40, 0.5);
        std::printf ("  %s %+.1f", name, db (amp (run (p, s).l, 12000, f) / amp (run (p, bare()).l, 12000, f)));
    }

    // Cabinet
    std::printf ("\n\nCAB (built-in 4x12), response re cab off:");
    for (double f : { 60.0, 105.0, 250.0, 400.0, 1000.0, 2900.0, 5000.0, 8000.0 })
    {
        S on = bare(); on.cabOn = true;
        const auto p = sine (f, -40, 0.5);
        std::printf ("  %.0f:%+.1f", f, db (amp (run (p, on).l, 12000, f) / amp (run (p, bare()).l, 12000, f)));
    }

    // Echo
    {
        Signal imp ((size_t) (fs * 2.0), 0.0f); imp[100] = 0.5f;
        S s = bare(); s.echoOn = true; s.echoSync = true; s.echoDivision = 1; s.bpm = 120; s.echoFeedback = 5; s.echoMix = 10; s.echoHeads = 0;
        auto y = run (imp, s);
        std::printf ("\n\nECHO synced dotted 1/8 @120 BPM, first repeats at (ms):");
        const int guard = (int) (0.05 * fs);
        int found = 0;
        for (size_t i = (size_t) guard; i < y.l.size() && found < 4; ++i)
            if (std::abs (y.l[i]) > 0.01f)
            {
                size_t at = i; float pk = 0;
                for (size_t k = i; k < jmin (y.l.size(), i + (size_t) guard); ++k) if (std::abs (y.l[k]) > pk) { pk = std::abs (y.l[k]); at = k; }
                std::printf ("  %.1f (%.1f dB)", (double) (at - 100) / fs * 1000.0, db (pk / 0.5));
                i = at + (size_t) guard; ++found;
            }
    }

    // Rotary
    {
        S s = bare(); s.rotaryOn = true; s.rotaryBlend = 10;
        auto y = run (sine (1000, -18, 4.0), s);
        double c = 0, ll = 0, rr = 0;
        for (size_t i = (size_t) fs; i < y.l.size(); ++i) { c += y.l[i] * y.r[i]; ll += y.l[i] * y.l[i]; rr += y.r[i] * y.r[i]; }
        std::printf ("\nROTARY slow, blend 10: L %.1f / R %.1f dBFS, L/R correlation %.2f\n", rmsDb (y.l, (size_t) fs), rmsDb (y.r, (size_t) fs), c / std::sqrt (ll * rr));
    }

    // Gate
    {
        Random r (3);
        Signal hum = guitar;
        for (size_t i = 0; i < hum.size(); ++i) hum[i] = hum[i] * (i < (size_t) (2 * fs) ? 1.0f : 0.0f) + 0.001f * (float) std::sin (6.2831853 * 60.0 * (double) i / fs) + 0.0005f * (r.nextFloat() * 2 - 1);
        S s = bare(); s.gateDb = -50;
        auto y = run (hum, s), n = run (hum, bare());
        std::printf ("GATE -50 dB: noise-only section %.1f dBFS (gate off %.1f), playing section %.1f (gate off %.1f)\n",
                     rmsDb (y.l, (size_t) (3 * fs)), rmsDb (n.l, (size_t) (3 * fs)), rmsDb (y.l, 4800, (size_t) (1.8 * fs)), rmsDb (n.l, 4800, (size_t) (1.8 * fs)));
    }

    // Eras
    std::printf ("\nEra presets on the guitar (in RMS %.1f):\n", inRms);
    for (const auto& era : getEraPresets())
    {
        S s;
        std::map<std::string, float*> f { { "sustain", &s.sustain }, { "compLevel", &s.compLevel }, { "driveGain", &s.driveGain }, { "driveTone", &s.driveTone },
            { "driveLevel", &s.driveLevel }, { "eq100", &s.eq100 }, { "eq400", &s.eq400 }, { "eq800", &s.eq800 }, { "eq3k2", &s.eq3k2 },
            { "modRate", &s.modRate }, { "modDepth", &s.modDepth }, { "modMix", &s.modMix }, { "ampGain", &s.ampGain }, { "bass", &s.bass },
            { "middle", &s.middle }, { "treble", &s.treble }, { "presence", &s.presence }, { "master", &s.master }, { "echoTime", &s.echoTime },
            { "echoFeedback", &s.echoFeedback }, { "echoTone", &s.echoTone }, { "echoWow", &s.echoWow }, { "echoMix", &s.echoMix },
            { "echoHeads", &s.echoHeads }, { "rotaryBlend", &s.rotaryBlend } };
        std::map<std::string, bool*> b { { "compOn", &s.compOn }, { "driveOn", &s.driveOn }, { "eqOn", &s.eqOn }, { "modOn", &s.modOn }, { "cabOn", &s.cabOn },
            { "echoOn", &s.echoOn }, { "echoSync", &s.echoSync }, { "rotaryOn", &s.rotaryOn }, { "rotaryFast", &s.rotaryFast } };
        std::map<std::string, int*> c { { "driveType", &s.driveType }, { "driveMid", &s.driveMid }, { "modType", &s.modType }, { "ampChannel", &s.ampChannel }, { "echoDivision", &s.echoDivision } };
        for (auto [id, v] : era.values)
        {
            if (f.count (id)) *f[id] = v; else if (b.count (id)) *b[id] = v > 0.5f; else if (c.count (id)) *c[id] = (int) v;
            else std::printf ("  unknown id %s\n", id);
        }
        auto y = run (guitar, s);
        float pk = 0; for (size_t i = 4800; i < y.l.size(); ++i) pk = jmax (pk, jmax (std::abs (y.l[i]), std::abs (y.r[i])));
        std::printf ("  %-14s RMS L %6.1f R %6.1f  peak %6.1f dBFS\n", era.name, rmsDb (y.l, 4800), rmsDb (y.r, 4800), db (pk));
    }

    // Stress and speed
    {
        PrismRig rig; S s; s.driveOn = s.eqOn = s.modOn = s.echoOn = s.rotaryOn = true; s.driveGain = 10; s.ampGain = 10; s.master = 10;
        s.echoFeedback = 10; s.echoMix = 10; s.sustain = 10; s.eq800 = 12;
        rig.setSettings (s); rig.prepare (fs, block);
        AudioBuffer<float> buf (2, block); Random r (9); bool finite = true; float peak = 0;
        const double t0 = Time::getMillisecondCounterHiRes();
        for (int b = 0; b < (int) (10 * fs / block); ++b)
        {
            if (b % 200 == 0) { s.driveType = (s.driveType + 1) % 3; s.modType = 1 - s.modType; s.rotaryFast = ! s.rotaryFast; s.ampChannel = 1 - s.ampChannel; s.echoSync = ! s.echoSync; }
            for (int c = 0; c < 2; ++c) for (int i = 0; i < block; ++i) buf.setSample (c, i, (r.nextFloat() * 2 - 1) * 0.5f);
            rig.setSettings (s); rig.process (buf, block);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < block; ++i) { const float v = buf.getSample (c, i); finite &= std::isfinite (v); peak = jmax (peak, std::abs (v)); }
        }
        const double ms = Time::getMillisecondCounterHiRes() - t0;
        std::printf ("\nStress (everything on and maxed, switching): finite=%s, peak %.1f dBFS\nSpeed: 10 s stereo in %.0f ms (%.1f%% of one core)\n",
                     finite ? "yes" : "NO", db (peak), ms, ms / 100.0);
    }
    return 0;
}
