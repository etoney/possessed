// Offline test for WAR ZONE: behaviour checks + a demo render.
//   render_warzone out_dir [voice.f32]
// voice.f32 is optional: raw mono 32-bit float at 48 kHz (e.g. ffmpeg -i voice.mp3 -ac 1 -ar 48000 -f f32le voice.f32).
// Without it a synthetic talking voice is used.
#include "Presets.h"
#include <cstdio>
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

static std::vector<float> makeVoice (float seconds)
{
    struct V { float f1, f2; }; const V vowels[] = { { 730, 1090 }, { 530, 1840 }, { 270, 2290 }, { 570, 840 }, { 300, 870 } };
    std::vector<float> y ((size_t) (SR * seconds)); SVF a, b; float ph = 0; OnePole tilt; tilt.set (SR, 900);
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

static void applyPreset (Engine& e, const char* name)
{
    e.params = Params {};
    for (auto& pr : factoryPresets())
        if (std::string (pr.name) == name)
            for (auto& [id, v] : pr.values) setParam (e.params, id, v);
}

static double rms (const std::vector<float>& v, size_t a, size_t b)
{
    double s = 0; b = std::min (b, v.size()); for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i];
    return std::sqrt (s / (double) std::max<size_t> (1, b - a));
}

int main (int argc, char** argv)
{
    const std::string out = argc > 1 ? argv[1] : ".";
    std::vector<float> voice;
    if (argc > 2)
        if (FILE* f = std::fopen (argv[2], "rb"))
        {
            float buf[4096]; size_t n;
            while ((n = std::fread (buf, 4, 4096, f)) > 0) voice.insert (voice.end(), buf, buf + n);
            std::fclose (f);
        }
    if (voice.empty()) voice = makeVoice (5.0f);

    // two takes of the line with radio silence between, so the PTT keys twice and the battle carries on under it
    const size_t gap = (size_t) SR * 2, lead = (size_t) SR;
    std::vector<float> in (lead + voice.size() * 2 + gap + (size_t) SR * 2, 0.0f);
    std::copy (voice.begin(), voice.end(), in.begin() + (long) lead);
    std::copy (voice.begin(), voice.end(), in.begin() + (long) (lead + voice.size() + gap));

    int fails = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; };

    Engine e; applyPreset (e, "War Zone"); e.prepare (SR, BLOCK); e.snapSmoothers();
    std::vector<float> L = in, R = in;
    for (size_t b = 0; b + BLOCK <= L.size(); b += BLOCK) { e.fx.setTransport (120, 0, false); e.process (&L[b], &R[b], BLOCK); }
    writeWav (out + "/warzone.wav", L, R);

    // dry reference through the same latency (Init preset) for timing
    Engine d; applyPreset (d, "Init (Clean)"); d.prepare (SR, BLOCK); d.snapSmoothers();
    std::vector<float> DL = in, DR = in;
    for (size_t b = 0; b + BLOCK <= DL.size(); b += BLOCK) d.process (&DL[b], &DR[b], BLOCK);
    writeWav (out + "/warzone_dry.wav", DL, DR);

    bool finite = true; float peak = 0;
    for (float v : L) { finite &= std::isfinite (v); peak = std::max (peak, std::abs (v)); }
    check (finite, "output is finite");
    check (peak < 1.25f, "output peak stays under the safety ceiling");

    // first sound in the dry (latency-aligned) and in the radio
    auto firstAbove = [] (const std::vector<float>& v, float thr) { for (size_t i = 0; i < v.size(); ++i) if (std::abs (v[i]) > thr) return i; return v.size(); };
    const size_t dryOn = firstAbove (DL, 0.02f), radioOn = firstAbove (L, 0.01f);
    std::printf ("      voice starts at %.3f s, radio (PTT click) at %.3f s\n", dryOn / (double) SR, radioOn / (double) SR);
    check (radioOn < dryOn && dryOn - radioOn < (size_t) (SR * 0.06), "PTT click + noise burst land just before the first word");
    check (rms (L, 0, lead / 2) < 1e-4, "silent before the radio keys");

    // radio silence in the gap (after the squelch tail) apart from nothing at all
    const size_t gapMid = lead + voice.size() + (size_t) (SR * 1.2);
    std::printf ("      gap rms %.6f, talk rms %.4f\n", rms (L, gapMid, gapMid + SR / 2), rms (L, lead + SR, lead + 2 * (size_t) SR));
    check (rms (L, gapMid, gapMid + SR / 2) < 1e-3, "receiver mutes between transmissions");
    check (rms (L, lead + SR, lead + 2 * (size_t) SR) > 0.03, "transmission is loud and present");

    // band-limited: little energy below 200 Hz in the talk section
    {
        SVF lp1, lp2; lp1.set (SR, 150.0f, 0.5412f); lp2.set (SR, 150.0f, 1.3066f); std::vector<float> lo (L.size());
        for (size_t i = 0; i < L.size(); ++i) lo[i] = lp2.lp (lp1.lp (L[i]));
        const double ratio = rms (lo, lead + SR, lead + 3 * (size_t) SR) / rms (L, lead + SR, lead + 3 * (size_t) SR);
        std::printf ("      low (<150 Hz) / full ratio %.3f\n", ratio);
        check (ratio < 0.05, "radio band cuts the low end");
    }

    // switching off returns the voice untouched (after the crossfade)
    {
        Engine o; applyPreset (o, "War Zone"); o.prepare (SR, BLOCK); o.snapSmoothers();
        Engine ref; applyPreset (ref, "War Zone"); ref.params.warZoneOn = 0; ref.prepare (SR, BLOCK); ref.snapSmoothers();
        std::vector<float> A = in, B = in, A2 = in, B2 = in;
        for (size_t b = 0; b + BLOCK <= A.size(); b += BLOCK)
        {
            if (b == (size_t) SR * 2) o.params.warZoneOn = 0;
            o.process (&A[b], &A2[b], BLOCK); ref.process (&B[b], &B2[b], BLOCK);
        }
        double diff = 0; for (size_t i = (size_t) SR * 3; i < (size_t) SR * 5; ++i) diff = std::max (diff, (double) std::abs (A[i] - B[i]));
        check (diff < 1e-3, "switching WAR ZONE off restores the normal sound");
    }

    std::printf ("%s\n", fails ? "SOME CHECKS FAILED" : "all checks passed");
    return fails ? 1 : 0;
}
