// Offline test for CASTRATO (gramophone record + ethereal pitch-up): behaviour checks + demo renders.
//   render_castrato out_dir [input.wav]
#include "Presets.h"
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>

using namespace poss;
static const int SR = 48000, BLOCK = 256;

static void writeWav (const std::string& path, const std::vector<float>& L, const std::vector<float>& R)
{
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return;
    const uint32_t n = (uint32_t) L.size(), dataBytes = n * 4, riff = 36 + dataBytes;
    const uint16_t fmt = 1, ch = 2, bits = 16, align = 4; const uint32_t rate = SR, bps = SR * 4, fmtLen = 16;
    std::fwrite ("RIFF", 1, 4, f); std::fwrite (&riff, 4, 1, f); std::fwrite ("WAVEfmt ", 1, 8, f);
    std::fwrite (&fmtLen, 4, 1, f); std::fwrite (&fmt, 2, 1, f); std::fwrite (&ch, 2, 1, f);
    std::fwrite (&rate, 4, 1, f); std::fwrite (&bps, 4, 1, f); std::fwrite (&align, 2, 1, f); std::fwrite (&bits, 2, 1, f);
    std::fwrite ("data", 1, 4, f); std::fwrite (&dataBytes, 4, 1, f);
    for (uint32_t i = 0; i < n; ++i) { int16_t s[2] = { (int16_t) (clampf (L[i], -1, 1) * 32767), (int16_t) (clampf (R[i], -1, 1) * 32767) }; std::fwrite (s, 2, 2, f); }
    std::fclose (f);
}

static bool rd (void* p, size_t n, FILE* f) { return std::fread (p, n, 1, f) == 1; }

static bool readWav (const char* path, std::vector<float>& out)   // 16-bit PCM, mono or stereo, returns mono
{
    FILE* f = std::fopen (path, "rb"); if (! f) return false;
    char id[4]; uint32_t sz = 0; uint16_t ch = 1;
    if (! rd (id, 4, f) || ! rd (&sz, 4, f) || ! rd (id, 4, f)) { std::fclose (f); return false; }
    while (rd (id, 4, f) && rd (&sz, 4, f))
    {
        if (! std::memcmp (id, "fmt ", 4)) { uint16_t fmt = 0; if (! rd (&fmt, 2, f) || ! rd (&ch, 2, f)) break; std::fseek (f, (long) sz - 4, SEEK_CUR); }
        else if (! std::memcmp (id, "data", 4))
        {
            const uint32_t frames = sz / (2u * std::max<uint16_t> (1, ch)); out.resize (frames);
            for (uint32_t i = 0; i < frames; ++i)
            {
                float acc = 0; for (int c = 0; c < ch; ++c) { int16_t s = 0; if (rd (&s, 2, f)) acc += s / 32768.0f; }
                out[i] = acc / ch;
            }
            break;
        }
        else std::fseek (f, (long) sz, SEEK_CUR);
    }
    std::fclose (f); return ! out.empty();
}

// Synthetic singing voice: sustained vowels on a little melody, 5.3 Hz vibrato (like the 1904 recording)
static std::vector<float> makeSinger (float seconds)
{
    struct V { float f1, f2, f3; };
    const V vowels[] = { { 730, 1090, 2440 }, { 570, 840, 2410 }, { 530, 1840, 2480 }, { 300, 870, 2240 } };
    const float melody[] = { 0, 2, 4, 5, 7, 5, 4, 2 };
    std::vector<float> y ((size_t) (SR * seconds), 0.0f);
    SVF f1, f2, f3; Rng rng (11); float ph = 0; OnePole tilt; tilt.set (SR, 700);
    const int note = (int) (SR * 0.75);
    for (size_t i = 0; i < y.size(); ++i)
    {
        const int s = (int) (i / (size_t) note); const float sp = (float) (i % (size_t) note) / (float) note;
        const float t = (float) i / (float) SR;
        const float f0 = 196.0f * semisToRatio (melody[s % 8]) * (1.0f + 0.02f * std::sin (kTwoPi * 5.3f * t));
        ph += f0 / (float) SR; if (ph >= 1) ph -= 1;
        float glot = ph < 0.6f ? std::sin (kPi * ph / 0.6f) * std::sin (kPi * ph / 0.6f) : 0.0f;
        glot = tilt.hp (glot) * 3.0f + 0.01f * rng.bip();
        const V& v = vowels[(size_t) s % 4];
        if (i % 64 == 0) { f1.set (SR, v.f1, 8); f2.set (SR, v.f2, 10); f3.set (SR, v.f3, 12); }
        const float voiced = f1.bp (glot) + f2.bp (glot) * 0.6f + f3.bp (glot) * 0.3f;
        const float env = std::min (1.0f, sp * 12.0f) * std::min (1.0f, (1.0f - sp) * 8.0f);
        y[i] = voiced * env * 0.18f;   // peaks around -6 dBFS, like a real vocal track
    }
    return y;
}

static void run (Engine& e, std::vector<float>& L, std::vector<float>& R, const std::function<void (size_t)>& perBlock = {})
{
    for (size_t b = 0; b + BLOCK <= L.size(); b += BLOCK) { if (perBlock) perBlock (b); e.process (&L[b], &R[b], BLOCK); }
}

static double rms (const std::vector<float>& v, size_t a = 0, size_t z = 0)
{
    if (z == 0 || z > v.size()) z = v.size();
    double s = 0; for (size_t i = a; i < z; ++i) s += v[i] * (double) v[i]; return std::sqrt (s / std::max<size_t> (1, z - a));
}
static double db (double x) { return 20.0 * std::log10 (x + 1e-12); }

static float zcFreq (const std::vector<float>& v, size_t from, size_t to)
{
    int c = 0; size_t first = 0, last = 0;
    for (size_t i = from + 1; i < to; ++i) if (v[i - 1] < 0 && v[i] >= 0) { if (! c) first = i; last = i; ++c; }
    return c > 1 ? (float) (c - 1) * (float) SR / (float) (last - first) : 0.0f;
}

// energy in a band via a crude DFT-free method: SVF band split of a copy
static double bandRms (const std::vector<float>& v, float lo, float hi, size_t from)
{
    SVF a, b, c, d; a.set (SR, lo, 0.7f); b.set (SR, lo, 0.7f); c.set (SR, hi, 0.7f); d.set (SR, hi, 0.7f);
    double s = 0; size_t n = 0;
    for (size_t i = 0; i < v.size(); ++i)
    {
        float x = v[i];
        if (lo > 0) x = b.hp (a.hp (x));
        if (hi > 0) x = d.lp (c.lp (x));
        if (i >= from) { s += x * (double) x; ++n; }
    }
    return std::sqrt (s / std::max<size_t> (1, n));
}

static void castrato (Engine& e, float shift, float halo, float horn, float scratch, float hiss, float wow)
{
    auto& p = e.params; p.castratoOn = 1; p.castratoShift = shift; p.castratoHalo = halo; p.castratoHorn = horn;
    p.castratoScratch = scratch; p.castratoHiss = hiss; p.castratoWow = wow;
}

int main (int argc, char** argv)
{
    const std::string out = argc > 1 ? argv[1] : ".";
    bool allOk = true;
    auto check = [&] (bool ok, const char* what, const char* fmt, double a, double b = 0)
    {
        std::printf ("%-34s ", what); std::printf (fmt, a, b); std::printf ("  %s\n", ok ? "ok" : "FAIL"); allOk &= ok;
    };

    // 1) Off = untouched: changing Castrato knobs while it's off must not change a single sample
    {
        auto voice = makeSinger (3.0f);
        Engine a, b; b.params.castratoHalo = 1; b.params.castratoHorn = 1; b.params.castratoScratch = 1; b.params.castratoHiss = 1;
        b.params.castratoWow = 1; b.params.castratoShift = 12;
        for (auto* e : { &a, &b }) { e->prepare (SR, BLOCK); e->snapSmoothers(); }
        auto L1 = voice, R1 = voice, L2 = voice, R2 = voice;
        run (a, L1, R1); run (b, L2, R2);
        double maxd = 0; for (size_t i = 0; i < L1.size(); ++i) maxd = std::max (maxd, (double) std::abs (L1[i] - L2[i]) + std::abs (R1[i] - R2[i]));
        check (maxd == 0.0, "off is bit-identical", "max diff %.2g%.0s", maxd);
    }

    // 2) Pitch: +7 st on a 220 Hz sine -> 329.6 Hz (no noise, no wow, no halo)
    for (float shift : { 7.0f, 12.0f })
    {
        Engine e; castrato (e, shift, 0, 0.7f, 0, 0, 0); e.prepare (SR, BLOCK); e.snapSmoothers();
        std::vector<float> L (SR * 2); for (size_t i = 0; i < L.size(); ++i) L[i] = 0.3f * std::sin (kTwoPi * 220.0f * (float) i / (float) SR);
        auto R = L; run (e, L, R);
        const float f = zcFreq (L, SR / 2, L.size()), want = 220.0f * semisToRatio (shift);
        char w[64]; std::snprintf (w, sizeof w, "pitch +%.0f st", shift);
        check (std::abs (f / want - 1.0f) < 0.02f, w, "got %.1f Hz, want %.1f Hz", f, want);
    }

    // 3) Horn: white noise in, full horn -> lows and highs gone, mids kept (Moreschi: brick wall near 4.5 kHz)
    {
        Engine e; castrato (e, 0, 0, 1.0f, 0, 0, 0); e.prepare (SR, BLOCK); e.snapSmoothers();
        Rng rng (5); std::vector<float> L (SR * 3); for (auto& x : L) x = 0.1f * rng.bip();
        auto dry = L; auto R = L; run (e, L, R);
        const size_t from = SR;
        const double mid = bandRms (L, 500, 1500, from) / bandRms (dry, 500, 1500, from);
        const double hi  = bandRms (L, 6000, 0, from) / bandRms (dry, 6000, 0, from);
        const double low = bandRms (L, 0, 100, from) / bandRms (dry, 0, 100, from);
        check (db (hi) - db (mid) < -25.0, "horn: >6 kHz vs 0.5-1.5 kHz", "%.1f dB (want < -25)%.0s", db (hi) - db (mid));
        check (db (low) - db (mid) < -15.0, "horn: <100 Hz vs 0.5-1.5 kHz", "%.1f dB (want < -15)%.0s", db (low) - db (mid));
    }

    // 4) Surface noise on silence: audible but well under the music (the 1904 record sits ~20 dB under the voice)
    {
        Engine e; castrato (e, 7, 0, 0.7f, 0.4f, 0.35f, 0.3f); e.prepare (SR, BLOCK); e.snapSmoothers();
        std::vector<float> L (SR * 4, 0.0f), R = L; run (e, L, R);
        const double n = rms (L, SR);
        int clicks = 0; for (size_t i = SR + 1; i < L.size(); ++i) if (std::abs (L[i] - L[i - 1]) > 0.02f && std::abs (L[i - 1] - L[i - 2]) <= 0.02f) ++clicks;
        float peak = 0; for (auto x : L) peak = std::max (peak, std::abs (x));
        check (db (n) > -50 && db (n) < -28, "surface noise level", "%.1f dBFS rms%.0s", db (n));
        check (peak < 0.5f, "surface noise peak", "%.3f%.0s", peak);
        std::printf ("%-34s %.1f per second\n", "  clicks (info)", clicks / 3.0);
    }

    // 5) Wow: 1 kHz sine, full wow -> slow pitch wander of tens of cents, not more
    {
        Engine e; castrato (e, 0, 0, 0, 0, 0, 1.0f); e.prepare (SR, BLOCK); e.snapSmoothers();
        std::vector<float> L (SR * 6); for (size_t i = 0; i < L.size(); ++i) L[i] = 0.3f * std::sin (kTwoPi * 1000.0f * (float) i / (float) SR);
        auto R = L; run (e, L, R);
        double lo = 1e9, hi = 0; const size_t win = SR / 10;
        for (size_t a = SR; a + win < L.size(); a += win / 2)
        {
            const double f = zcFreq (L, a, a + win); if (f <= 0) continue;
            lo = std::min (lo, f); hi = std::max (hi, f);
        }
        const double cents = 1200.0 * std::log2 (hi / lo) * 0.5;
        check (cents > 8 && cents < 60, "wow depth", "+/- %.1f cents%.0s", cents);
    }

    // 6) Engage / disengage mid-note: no clicks (largest step vs the sine's own largest step)
    {
        Engine e; castrato (e, 7, 0.5f, 0.7f, 0, 0, 0.3f); e.params.castratoOn = 0; e.prepare (SR, BLOCK); e.snapSmoothers();
        std::vector<float> L (SR * 4); for (size_t i = 0; i < L.size(); ++i) L[i] = 0.3f * std::sin (kTwoPi * 330.0f * (float) i / (float) SR);
        auto R = L;
        run (e, L, R, [&] (size_t b) { e.params.castratoOn = (b >= (size_t) SR && b < (size_t) SR * 3) ? 1.0f : 0.0f; });
        // compare the switch moments with the steady state on either side (the horn and shift change the waveform)
        auto maxStep = [&] (size_t a, size_t z) { double m = 0; for (size_t i = a; i < z; ++i) m = std::max (m, (double) std::abs (L[i] - L[i - 1])); return m; };
        const double steady = std::max (maxStep (SR / 2, SR - 2000), maxStep (SR + SR / 2, 3 * SR - 2000));
        const double sw = std::max (maxStep (SR - 2000, SR + SR / 2), maxStep (3 * SR - 2000, 3 * SR + SR / 2));
        bool bad = false; for (auto x : L) bad |= ! std::isfinite (x);
        check (! bad && sw < steady * 1.3, "switching clicks", "max step at switch %.4f (steady %.4f)", sw, steady);
    }

    // 7) Presets: level-matched, finite, below clipping; render demos
    std::vector<float> voice; const bool user = argc > 2 && readWav (argv[2], voice);
    if (! user) voice = makeSinger (6.0f);
    writeWav (out + "/castrato_00_dry.wav", voice, voice);
    for (const char* name : { "Castrato", "Gramophone Seraph" })
    {
        const Preset* pr = nullptr; for (auto& p : factoryPresets()) if (std::strcmp (p.name, name) == 0) pr = &p;
        if (! pr) { check (false, name, "missing preset%.0s%.0s", 0); continue; }
        Engine e; for (auto& [id, v] : pr->values) setParam (e.params, id, v);
        e.prepare (SR, BLOCK); e.snapSmoothers();
        auto L = voice; L.resize (voice.size() + SR * 3, 0.0f); auto R = L;
        run (e, L, R);
        bool bad = false; float peak = 0;
        for (size_t i = 0; i < L.size(); ++i) { bad |= ! std::isfinite (L[i]) || ! std::isfinite (R[i]); peak = std::max ({ peak, std::abs (L[i]), std::abs (R[i]) }); }
        std::vector<float> mono (voice.size()); for (size_t i = 0; i < mono.size(); ++i) mono[i] = 0.5f * (L[i] + R[i]);
        const double lvl = db (rms (mono, SR)) - db (rms (voice, SR));
        char w[64]; std::snprintf (w, sizeof w, "preset %s", name);
        check (! bad && peak < 1.25f && std::abs (lvl) < 4.0, w, "level %+.1f dB vs dry, peak %.2f", lvl, peak);
        std::string fn = out + "/castrato_" + name + ".wav"; for (auto& c : fn) if (c == ' ') c = '_';
        writeWav (fn, L, R);
    }
    {   // the record surface on its own
        Engine e; castrato (e, 7, 0.5f, 0.7f, 0.4f, 0.35f, 0.3f); e.prepare (SR, BLOCK); e.snapSmoothers();
        std::vector<float> L (SR * 4, 0.0f), R = L; run (e, L, R);
        writeWav (out + "/castrato_surface_only.wav", L, R);
    }

    std::printf ("\n%s\n", allOk ? "ALL OK" : "SOME CHECKS FAILED");
    return allOk ? 0 : 1;
}
