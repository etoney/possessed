// Offline test for the FX rack: behaviour checks + click measurement + demo renders.
//   render_fx out_dir
#include "Presets.h"
#include <cstdio>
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

// talking-ish synthetic voice (same idea as render_presets)
static std::vector<float> makeVoice (float seconds)
{
    struct V { float f1, f2; }; const V vowels[] = { { 730, 1090 }, { 530, 1840 }, { 270, 2290 }, { 570, 840 }, { 300, 870 } };
    std::vector<float> y ((size_t) (SR * seconds)); SVF a, b; Rng rng (7); float ph = 0; OnePole tilt; tilt.set (SR, 900);
    const int syl = (int) (SR * 0.22);
    for (size_t i = 0; i < y.size(); ++i)
    {
        const int s = (int) (i / (size_t) syl); const float sp = (float) (i % (size_t) syl) / (float) syl, t = (float) i / SR;
        const float f0 = 125.0f * (1.0f + 0.12f * std::sin (t * 1.3f));
        ph += f0 / SR; if (ph >= 1) ph -= 1;
        float g = ph < 0.6f ? std::pow (std::sin (kPi * ph / 0.6f), 2.0f) : 0.0f; g = tilt.hp (g) * 3.0f;
        const V& v = vowels[(size_t) (s * 3 + s / 2) % 5];
        if (i % 64 == 0) { a.set (SR, v.f1, 8); b.set (SR, v.f2, 10); }
        y[i] = (s % 7 == 6) ? 0.0f : (a.bp (g) + 0.6f * b.bp (g)) * std::sqrt (std::sin (kPi * sp)) * 0.35f;
    }
    return y;
}

// run audio through an engine; 'control' is called before each block with the block's start time (s)
static void run (Engine& e, std::vector<float>& L, std::vector<float>& R, const std::function<void (double)>& control, double bpm = 120.0)
{
    for (size_t b = 0; b + BLOCK <= L.size(); b += BLOCK)
    {
        const double t = (double) b / SR;
        control (t);
        e.fx.setTransport (bpm, t * bpm / 60.0, true);
        e.process (&L[b], &R[b], BLOCK);
    }
}

// largest sample-to-sample jump relative to the typical jump (high = clicks)
static double stepCrest (const std::vector<float>& v, size_t a, size_t b)
{
    double mx = 0, s = 0; for (size_t i = a + 1; i < b; ++i) { const double d = std::abs (v[i] - v[i - 1]); mx = std::max (mx, d); s += d * d; }
    return mx / std::sqrt (s / (double) (b - a) + 1e-20);
}
static double rmsOf (const std::vector<float>& v, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += v[i] * (double) v[i]; return std::sqrt (s / (double) (b - a)); }
static float zcFreq (const std::vector<float>& v, size_t a, size_t b) { int c = 0; for (size_t i = a + 1; i < b; ++i) if (v[i - 1] < 0 && v[i] >= 0) ++c; return (float) c * SR / (float) (b - a); }

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : ".";
    bool ok = true;
    auto check = [&] (bool c, const char* what) { std::printf ("  %-58s %s\n", what, c ? "ok" : "FAIL"); ok &= c; };
    std::vector<float> sine ((size_t) SR * 4);
    for (size_t i = 0; i < sine.size(); ++i) sine[i] = 0.3f * std::sin (kTwoPi * 220.0f * (float) i / SR);

    // ---- Stutter: 1/16 at 120 bpm = 125 ms steps; pattern cuts every other step
    {
        std::printf ("STUTTER\n");
        Engine e; e.prepare (SR, BLOCK); e.snapSmoothers();
        e.fx.p.stutterOn = true; e.fx.p.stutterRate = 2; e.fx.p.stutterSteps = 16; e.fx.p.stutterPattern = 0xAAAA; e.fx.p.stutterSmooth = 3.0f;
        auto L = sine, R = sine; run (e, L, R, [] (double) {});
        const int lat = e.getLatency(); const size_t step = SR / 8;
        // step k spans [k*step, (k+1)*step) in host time; output is delayed by 'lat'
        double onR = 0, offR = 0;
        for (int k = 4; k < 24; ++k)
        {
            const size_t a = (size_t) k * step + (size_t) lat + 600, b = a + step - 1200;
            (k % 2 ? offR : onR) += rmsOf (L, a, b);
        }
        std::printf ("  open-step rms %.3f, cut-step rms %.4f\n", onR / 10, offR / 10);
        check (offR / 10 < 0.01 * onR / 10, "lit steps cut the volume (>40 dB)");
        check (stepCrest (L, SR, L.size()) < 12.0, "no clicks at step edges");
    }

    // ---- Repeat: 1/8 at 120 bpm = 250 ms slice, dropping 2 semitones per repeat
    {
        std::printf ("REPEAT\n");
        Engine e; e.prepare (SR, BLOCK); e.snapSmoothers(); e.fx.p.repeatLength = 1; e.fx.p.repeatDrop = 0.0f;
        std::vector<float> L ((size_t) SR * 3), R; Rng rr (3); for (auto& x : L) x = rr.bip() * 0.2f; R = L; // noise so every slice is unique
        run (e, L, R, [&] (double t) { e.fx.p.repeatOn = t >= 1.0; });
        // once engaged, output should repeat every 250 ms
        const size_t a = (size_t) (SR * 1.6), P = SR / 4; double c = 0, n1 = 0, n2 = 0;
        for (size_t i = a; i < a + P - 400; ++i) { c += L[i] * L[i + P]; n1 += L[i] * L[i]; n2 += L[i + P] * L[i + P]; }
        const double corr = c / std::sqrt (n1 * n2);
        std::printf ("  correlation between consecutive repeats %.3f\n", corr);
        check (corr > 0.98, "slice loops exactly at the tempo-synced length");
        check (stepCrest (L, SR / 2, L.size()) < 12.0, "no clicks on engage / loop points");
    }

    // ---- the step lanes. Reference: the same engine with the sequencer off (dry only, so the core can't blur it)
    auto noise = [] (float secs) { std::vector<float> v ((size_t) (SR * secs)); Rng rr (5); for (auto& x : v) x = rr.bip() * 0.2f; return v; };
    auto render = [&] (const std::vector<float>& in, const std::function<void (Engine&)>& setup, float mix, std::vector<float>& L, std::vector<float>& R)
    {
        Engine e; e.params.mix = mix; e.prepare (SR, BLOCK); e.snapSmoothers();
        e.fx.p.stutterPattern = 0; e.fx.p.stutterRate = 1; // 1/8 = 250 ms at 120 bpm
        setup (e);
        L = in; R = in; run (e, L, R, [] (double) {});
        return e.getLatency();
    };
    auto corrAt = [] (const std::vector<float>& a, size_t ia, const std::vector<float>& b, size_t ib, size_t n, int dir)
    {
        double c = 0, n1 = 0, n2 = 0;
        for (size_t j = 0; j < n; ++j) { const double x = a[ia + j], y = b[dir > 0 ? ib + j : ib - j]; c += x * y; n1 += x * x; n2 += y * y; }
        return c / std::sqrt (n1 * n2 + 1e-20);
    };
    const size_t S8 = SR / 4; // one 1/8 step

    {
        std::printf ("PAN lane\n");
        std::vector<float> L, R;
        const int lat = render (sine, [] (Engine& e) { e.fx.p.stutterOn = true; for (int i = 0; i < 16; ++i) e.fx.p.pan[(size_t) i] = (i % 2) ? 1.0f : -1.0f; }, 1.0f, L, R);
        double worst = 0;
        for (int k = 4; k < 14; ++k)
        {
            const size_t a = (size_t) k * S8 + (size_t) lat + 1500, b = a + S8 - 3000;
            const double near = rmsOf (k % 2 ? R : L, a, b), far = rmsOf (k % 2 ? L : R, a, b);
            worst = std::max (worst, far / near);
        }
        std::printf ("  far speaker / near speaker, worst %.4f\n", worst);
        check (worst < 0.02, "steps bounce hard left / hard right");
        check (stepCrest (L, SR, L.size()) < 12.0 && stepCrest (R, SR, R.size()) < 12.0, "no clicks as it bounces");
    }
    {
        std::printf ("PITCH lane\n");
        std::vector<float> L, R;
        render (sine, [] (Engine& e) { e.fx.p.stutterOn = true; e.fx.p.pitch.fill (-12.0f); }, 1.0f, L, R);
        const float f = zcFreq (L, (size_t) (SR * 2.0), (size_t) (SR * 3.5));
        std::printf ("  %.1f Hz (want 110)\n", f);
        check (std::abs (f - 110.0f) < 4.0f, "-12 on every step lands an octave down");
    }
    {
        std::printf ("FILTER lane\n");
        std::vector<float> L, R, L0, R0; const auto n = noise (4.0f);
        render (n, [] (Engine& e) { e.fx.p.stutterOn = true; }, 0.0f, L0, R0);
        render (n, [] (Engine& e) { e.fx.p.stutterOn = true; e.fx.p.cut.fill (0.0f); }, 0.0f, L, R);
        const double open = rmsOf (L0, SR * 2, SR * 3), closed = rmsOf (L, SR * 2, SR * 3);
        std::printf ("  open %.3f, closed %.4f\n", open, closed);
        check (closed < 0.25 * open, "a closed step darkens the noise");
    }
    {
        std::printf ("RATCHET + REVERSE lanes\n");
        std::vector<float> L0, R0, L, R; const auto n = noise (4.0f);
        const int lat = render (n, [] (Engine&) {}, 0.0f, L0, R0);
        render (n, [] (Engine& e) { e.fx.p.stutterOn = true; e.fx.p.ratchet.fill (4); }, 0.0f, L, R);
        const size_t s = (size_t) (8 * S8 + lat), sub = S8 / 4, m = 400;
        const double c1 = corrAt (L, s + sub + m, L0, s + m, sub - 2 * m, 1), c3 = corrAt (L, s + 3 * sub + m, L0, s + m, sub - 2 * m, 1);
        std::printf ("  ratchet x4: 2nd and 4th hits vs the step's first slice: %.3f %.3f\n", c1, c3);
        check (c1 > 0.98 && c3 > 0.98, "RATCHET retriggers the first slice of the step");
            render (n, [] (Engine& e) { e.fx.p.stutterOn = true; e.fx.p.reversePattern = 0xFFFF; }, 0.0f, L, R);
        const double cr = corrAt (L, s + m, L0, s - m, S8 - 2 * m, -1);
        std::printf ("  reverse vs the moment before the step, backwards: %.3f\n", cr);
        check (cr > 0.98, "REVERSE plays the moment before the step backwards");
    }
    {
        std::printf ("CHANCE lane + SWING\n");
        std::vector<float> L, R;
        render (sine, [] (Engine& e) { e.fx.p.stutterOn = true; e.fx.p.stutterPattern = 0xFFFF; e.fx.p.chance.fill (0.5f); }, 1.0f, L, R);
        int cut = 0, total = 0;
        for (int k = 4; k < 15; ++k) { ++total; if (rmsOf (L, (size_t) k * S8 + 4000, (size_t) (k + 1) * S8 - 1000) < 0.02) ++cut; }
        std::printf ("  %d of %d steps fired\n", cut, total);
        check (cut > 1 && cut < total - 1, "about half the steps fire at 50%");
        std::vector<float> L2, R2;
        const int lat = render (sine, [] (Engine& e) { e.fx.p.stutterOn = true; e.fx.p.stutterPattern = 0xAAAA; e.fx.p.swing = 1.0f; }, 1.0f, L2, R2);
        // full swing: the even (open) step lasts 3/4 of the pair, the odd (cut) one 1/4
        const size_t pair = 2 * S8, a = 4 * pair + (size_t) lat;
        const double inLong = rmsOf (L2, a + pair * 6 / 10, a + pair * 7 / 10), inShort = rmsOf (L2, a + pair * 8 / 10, a + pair * 9 / 10);
        std::printf ("  swung pair: 60-70%% rms %.3f, 80-90%% rms %.4f\n", inLong, inShort);
        check (inLong > 0.1 && inShort < 0.01, "SWING stretches the first step of each pair");
    }

    // ---- Torture: every effect toggled at random times, extreme settings
    {
        std::printf ("TORTURE\n");
        Engine e; e.prepare (SR, BLOCK); e.snapSmoothers(); Rng rr (11);
        e.fx.p.stutterSmooth = 0.3f; e.fx.p.repeatLength = 4; e.fx.p.repeatDrop = -12;
        auto v = makeVoice (8.0f); auto L = v, R = v; float peak = 0; bool bad = false;
        run (e, L, R, [&] (double) {
            if (rr.next() < 0.05f) e.fx.p.stutterOn = ! e.fx.p.stutterOn;
            if (rr.next() < 0.05f) e.fx.p.stutterTails = ! e.fx.p.stutterTails;
            if (rr.next() < 0.05f) e.fx.p.repeatOn = ! e.fx.p.repeatOn;
            if (rr.next() < 0.1f)   // scramble a lane step: pan, filter, pitch, sound, chance, ratchet, reverse
            {
                const size_t i = (size_t) (rr.next() * 16.0f) & 15;
                e.fx.p.pan[i] = rr.bip(); e.fx.p.cut[i] = rr.next(); e.fx.p.pitch[i] = std::round (rr.bip() * 12.0f);
                e.fx.p.sound[i] = (int) (rr.next() * 7.0f) % 7; e.fx.p.chance[i] = rr.next(); e.fx.p.ratchet[i] = 1 + (int) (rr.next() * 4.0f) % 4;
                e.fx.p.reversePattern ^= (uint16_t) (1u << i); e.fx.p.swing = rr.next();
            }
        }, 200.0);
        for (size_t i = 0; i < L.size(); ++i) { bad |= ! std::isfinite (L[i]) || ! std::isfinite (R[i]); peak = std::max (peak, std::abs (L[i])); }
        check (! bad && peak < 1.25f, "random switching: no NaN, no blow-ups");
    }

    // ---- Demo renders on the synthetic voice
    auto demo = [&] (const char* name, const std::function<void (Engine&, double)>& ctl, const char* preset = nullptr)
    {
        Engine e;
        if (preset) for (auto& pr : factoryPresets()) if (std::string (pr.name) == preset) for (auto& [id, val] : pr.values) setParam (e.params, id, val);
        e.prepare (SR, BLOCK); e.snapSmoothers();
        auto v = makeVoice (8.0f); auto L = v, R = v;
        run (e, L, R, [&] (double t) { ctl (e, t); }, 100.0);
        writeWav (dir + "/" + name + ".wav", L, R);
    };
    demo ("fx_stutter", [] (Engine& e, double t) { e.fx.p.stutterPattern = 0b0101101001011010; e.fx.p.stutterOn = t > 2.0; });
    demo ("fx_stutter_tails_haunting", [] (Engine& e, double t) { e.fx.p.stutterPattern = 0b1110111011101110; e.fx.p.stutterTails = true; e.fx.p.stutterOn = t > 2.0; }, "The Haunting");
    demo ("fx_repeat_sinking", [] (Engine& e, double t) { e.fx.p.repeatLength = 2; e.fx.p.repeatDrop = -1.5f; e.fx.p.repeatOn = (t > 2.0 && t < 4.0) || (t > 5.5 && t < 7.0); });
    demo ("seq_pan_bounce", [] (Engine& e, double t) { e.fx.p.stutterPattern = 0; for (int i = 0; i < 16; ++i) e.fx.p.pan[(size_t) i] = (i % 2) ? 1.0f : -1.0f; e.fx.p.stutterOn = t > 2.0; }, "Demon");
    demo ("seq_talking_filter", [] (Engine& e, double t) { e.fx.p.stutterPattern = 0; for (int i = 0; i < 16; ++i) e.fx.p.cut[(size_t) i] = 0.25f + 0.75f * (float) ((i * 5) % 8) / 7.0f; e.fx.p.stutterOn = t > 2.0; });
    demo ("seq_pitch_melody", [] (Engine& e, double t) { e.fx.p.stutterPattern = 0; const float m[16] = { 0, 0, 3, 0, 7, 5, 3, 0, -5, -5, -2, 0, 12, 7, 3, -12 }; for (int i = 0; i < 16; ++i) e.fx.p.pitch[(size_t) i] = m[i]; e.fx.p.stutterOn = t > 2.0; }, "Possessed");
    demo ("seq_sound_flicker", [] (Engine& e, double t) { e.fx.p.stutterPattern = 0; const int s[16] = { 1, 1, 2, 2, 1, 1, 4, 4, 1, 1, 2, 2, 3, 3, 5, 5 }; for (int i = 0; i < 16; ++i) e.fx.p.sound[(size_t) i] = s[i]; e.fx.p.stutterOn = t > 2.0; });
    demo ("seq_ratchet_reverse_swing", [] (Engine& e, double t) { e.fx.p.stutterPattern = 0b0100000001000000; e.fx.p.ratchet[3] = 3; e.fx.p.ratchet[11] = 4; e.fx.p.reversePattern = 0b0010000000100000; e.fx.p.swing = 0.6f; e.fx.p.chance[7] = 0.5f; e.fx.p.chance[15] = 0.5f; e.fx.p.stutterOn = t > 2.0; }, "Legion");

    std::printf ("\n%s\n", ok ? "ALL OK" : "SOME CHECKS FAILED");
    return ok ? 0 : 1;
}
