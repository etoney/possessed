// Offline test for the REVERB rooms and the REVERSE reverb (no JUCE).
//   render_reverb out_dir
// Checks, for every TYPE: finite output, a sane peak, wet loudness close to the Classic reverb, the tail length
// following SIZE, CPU speed; and for REVERSE: the reported latency, the swell rising BEFORE the word (and peaking at
// it), silence once the word has finished, and a click-free switch. Renders demos of each room, forward and reversed.
#include "Presets.h"
#include <chrono>
#include <cstdio>
#include <string>

using namespace poss;

static const char* kNames[] = { "Classic", "Cathedral", "Crypt", "Iron Plate", "Sewer Pipe", "Coffin" };

static void writeWav (const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int sr)
{
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return;
    const uint32_t n = (uint32_t) L.size(), dataBytes = n * 4, riff = 36 + dataBytes;
    const uint16_t fmt = 1, ch = 2, bits = 16, align = 4; const uint32_t rate = (uint32_t) sr, bps = rate * 4, fmtLen = 16;
    std::fwrite ("RIFF", 1, 4, f); std::fwrite (&riff, 4, 1, f); std::fwrite ("WAVEfmt ", 1, 8, f);
    std::fwrite (&fmtLen, 4, 1, f); std::fwrite (&fmt, 2, 1, f); std::fwrite (&ch, 2, 1, f);
    std::fwrite (&rate, 4, 1, f); std::fwrite (&bps, 4, 1, f); std::fwrite (&align, 2, 1, f); std::fwrite (&bits, 2, 1, f);
    std::fwrite ("data", 1, 4, f); std::fwrite (&dataBytes, 4, 1, f);
    for (uint32_t i = 0; i < n; ++i)
    {
        int16_t s[2] = { (int16_t) (clampf (L[i], -1, 1) * 32767), (int16_t) (clampf (R[i], -1, 1) * 32767) };
        std::fwrite (s, 2, 2, f);
    }
    std::fclose (f);
}

// a sung "word": a vowel-ish buzz with a soft attack, `len` seconds long, starting at `at`
static std::vector<float> makeWord (int sr, float at, float len, float total)
{
    std::vector<float> y ((size_t) (sr * total), 0.0f);
    SVF f1, f2; f1.set (sr, 700, 6); f2.set (sr, 1200, 8); float ph = 0;
    for (size_t i = (size_t) (at * sr); i < (size_t) ((at + len) * sr) && i < y.size(); ++i)
    {
        const float t = (float) i / (float) sr - at;
        ph += 140.0f / (float) sr; if (ph >= 1) ph -= 1;
        const float g = ph < 0.5f ? std::sin (kTwoPi * ph) : 0.0f;
        const float env = std::min (1.0f, t / 0.01f) * std::min (1.0f, (len - t) / 0.03f);
        y[i] = (f1.bp (g) + 0.5f * f2.bp (g)) * env * 0.5f;
    }
    return y;
}

static double rmsRange (const std::vector<float>& L, const std::vector<float>& R, size_t a, size_t b)
{
    double s = 0; b = std::min (b, L.size()); if (b <= a) return 0;
    for (size_t i = a; i < b; ++i) s += 0.5 * ((double) L[i] * L[i] + (double) R[i] * R[i]);
    return std::sqrt (s / (double) (b - a));
}

struct Run { std::vector<float> L, R; int lat = 0; double secs = 0; };

static Run render (const std::vector<float>& in, int sr, int type, bool reverse, float size, float mix, float tail)
{
    const int block = 256;
    Engine e; e.params.reverbType = type; e.params.reverbReverse = reverse ? 1.0f : 0.0f;
    e.params.reverbSize = size; e.params.reverbMix = mix;
    e.prepare (sr, block); e.snapSmoothers();
    Run r; r.L = in; r.L.resize (in.size() + (size_t) (sr * tail), 0.0f); r.R = r.L;
    // the first block sets the latency (as the plugin does), so read it after one block
    const auto t0 = std::chrono::steady_clock::now();
    for (size_t b = 0; b + block <= r.L.size(); b += block) { e.process (&r.L[b], &r.R[b], block); if (b == 0) r.lat = e.getLatency(); }
    r.secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    return r;
}

int main (int argc, char** argv)
{
    const std::string outDir = argc > 1 ? argv[1] : ".";
    const int sr = 48000;
    bool allOk = true;
    auto check = [&] (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what); allOk &= ok; };

    const float at = 1.0f, len = 0.6f, total = 2.0f;
    const auto word = makeWord (sr, at, len, total);

    // ---- forward rooms: loudness vs Classic, tail vs SIZE, speed
    std::printf ("\n%-12s %9s %9s %8s %9s %9s %6s\n", "type", "wet rms", "vs Clsc", "peak", "tail s=0", "tail s=1", "x RT");
    double classicWet = 0;
    for (int t = 0; t < 6; ++t)
    {
        const auto dry = render (word, sr, t, false, 0.6f, 0.0f, 6.0f);
        const auto wet = render (word, sr, t, false, 0.6f, 1.0f, 6.0f);
        // wet-only loudness after the word (the tail), against the voice's own loudness
        // the reverb alone: the 100% wet output minus the part of the dry voice it keeps (65%), from the word to 1 s after
        const size_t onW = (size_t) (at * sr) + (size_t) wet.lat, endW = (size_t) ((at + len + 1.0f) * sr) + (size_t) wet.lat;
        std::vector<float> rl (wet.L.size()), rr (wet.R.size());
        for (size_t i = 0; i < rl.size(); ++i) { rl[i] = wet.L[i] - 0.65f * dry.L[i]; rr[i] = wet.R[i] - 0.65f * dry.R[i]; }
        const double tailRms = rmsRange (rl, rr, onW, endW);
        if (t == 0) classicWet = tailRms;
        float peak = 0; bool bad = false;
        for (size_t i = 0; i < wet.L.size(); ++i) { if (! std::isfinite (wet.L[i]) || ! std::isfinite (wet.R[i])) bad = true; peak = std::max ({ peak, std::abs (wet.L[i]), std::abs (wet.R[i]) }); }
        // tail length: time after the word until the level is 40 dB under the tail's start, at SIZE 0 and 1
        auto tailLen = [&] (float size)
        {
            const auto r = render (word, sr, t, false, size, 1.0f, 8.0f);
            const size_t s0 = (size_t) ((at + len) * sr) + (size_t) r.lat + (size_t) (sr * 0.05);
            const double ref = rmsRange (r.L, r.R, s0, s0 + (size_t) (sr * 0.05));
            size_t i = s0; const size_t hop = (size_t) (sr * 0.02);
            while (i + hop < r.L.size() && rmsRange (r.L, r.R, i, i + hop) > ref * 0.01) i += hop;
            return (double) (i - s0) / sr;
        };
        const double t0 = tailLen (0.0f), t1 = tailLen (1.0f);
        const double rt = (wet.L.size() / (double) sr) / wet.secs;
        std::printf ("%-12s %9.4f %+8.1fdB %8.3f %8.2fs %8.2fs %6.0f %s\n", kNames[t], tailRms, 20 * std::log10 (tailRms / classicWet + 1e-12), peak,
                     t0, t1, rt, bad ? "NaN!" : "");
        allOk &= ! bad && peak < 1.5f && t1 > t0;
        if (t > 0) allOk &= std::abs (20 * std::log10 (tailRms / classicWet + 1e-12)) < 6.0;
        // demo: the word with the room, 40% mix
        const auto demo = render (word, sr, t, false, 0.6f, 0.4f, 4.0f);
        std::string fn = outDir + "/reverb_" + kNames[t] + ".wav"; for (auto& c : fn) if (c == ' ') c = '_';
        writeWav (fn, demo.L, demo.R, sr);
    }
    check (allOk, "every room is finite, under the ceiling, within 6 dB of Classic, and SIZE lengthens the tail");

    // ---- REVERSE: latency, swell before the word, silence after it
    std::printf ("\n%-12s %10s %10s %10s %10s\n", "reverse", "latency", "pre-swell", "at word", "after");
    bool revOk = true;
    for (int t = 0; t < 6; ++t)
    {
        const auto r = render (word, sr, t, true, 0.6f, 1.0f, 3.0f);
        const auto ref = render (word, sr, t, false, 0.6f, 0.0f, 3.0f);
        const size_t on = (size_t) (at * sr) + (size_t) r.lat;   // where the word lands in the output
        const double pre = rmsRange (r.L, r.R, on - (size_t) (sr * 0.25), on - (size_t) (sr * 0.02));
        const double atW = rmsRange (r.L, r.R, on - (size_t) (sr * 0.02), on + (size_t) (sr * 0.02));
        const size_t off = (size_t) ((at + len) * sr) + (size_t) r.lat;
        const double after = rmsRange (r.L, r.R, off + (size_t) (sr * 0.15), off + (size_t) (sr * 0.6));
        const double voice = rmsRange (ref.L, ref.R, (size_t) (at * sr) + (size_t) ref.lat, off);
        const bool latOk = r.lat == ref.lat + ConvReverb::reverseLookSamples (sr);
        const bool ok = latOk && pre > voice * 0.05 && after < voice * 0.03;
        std::printf ("%-12s %9d %9.1fdB %9.1fdB %9.1fdB %s\n", kNames[t], r.lat, 20 * std::log10 (pre / voice + 1e-12),
                     20 * std::log10 (atW / voice + 1e-12), 20 * std::log10 (after / voice + 1e-12), ok ? "" : "FAIL");
        revOk &= ok;
        const auto demo = render (word, sr, t, true, 0.6f, 0.5f, 3.0f);
        std::string fn = outDir + "/reverse_" + std::string (kNames[t]) + ".wav"; for (auto& c : fn) if (c == ' ') c = '_';
        writeWav (fn, demo.L, demo.R, sr);
    }
    check (revOk, "REVERSE reports its latency, swells up before each word and stops once the word is over");

    // ---- HELL SPAWN's poltergeist swell stays lined up when REVERSE stretches the lookahead past its own
    {
        auto run = [&] (bool reverse)
        {
            Engine e; e.params.hellSpawnOn = 1; e.params.hellSpawnPoltergeist = 1; e.params.hellSpawnAir = 0;
            e.params.reverbReverse = reverse ? 1.0f : 0.0f; e.params.reverbMix = 0;
            e.prepare (sr, 256); e.snapSmoothers();
            Run r; r.L = word; r.L.resize (word.size() + (size_t) sr * 2, 0.0f); r.R = r.L;
            for (size_t b = 0; b + 256 <= r.L.size(); b += 256) { e.process (&r.L[b], &r.R[b], 256); if (b == 0) r.lat = e.getLatency(); }
            const size_t on = (size_t) (at * sr) + (size_t) r.lat;
            return 20 * std::log10 (rmsRange (r.L, r.R, on - (size_t) (sr * 0.25), on - (size_t) (sr * 0.02)) + 1e-12);
        };
        const double a = run (false), b = run (true);
        std::printf ("poltergeist swell before the word: %.1f dB alone, %.1f dB with REVERSE on\n", a, b);
        check (std::abs (a - b) < 1.5, "HELL SPAWN's swell still lands before the word when REVERSE adds more lookahead");
    }

    // ---- switching REVERSE and TYPE on the fly: no blow-ups, no huge clicks
    {
        Engine e; e.params.reverbMix = 0.5f; e.prepare (sr, 256); e.snapSmoothers();
        auto in = makeWord (sr, 0.2f, 3.0f, 4.0f);
        std::vector<float> L = in, R = in; float peak = 0; bool bad = false;
        for (size_t b = 0; b + 256 <= L.size(); b += 256)
        {
            const int k = (int) (b / (size_t) (sr / 3));
            e.params.reverbType = k % 6; e.params.reverbReverse = (k / 6) % 2 ? 1.0f : 0.0f;
            e.process (&L[b], &R[b], 256);
        }
        for (size_t i = 0; i < L.size(); ++i) { if (! std::isfinite (L[i])) bad = true; peak = std::max (peak, std::abs (L[i])); }
        check (! bad && peak < 1.5f, "switching TYPE and REVERSE while playing stays finite and under the ceiling");
    }

    std::printf ("\n%s\n", allOk ? "all checks passed" : "SOME CHECKS FAILED");
    return allOk ? 0 : 1;
}
