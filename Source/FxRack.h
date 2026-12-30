// POSSESSED — SEQUENCER section: the tempo-synced step sequencer and Repeat (buffer stutter).
// The step sequencer runs eight lanes over the same 16 steps:
//   GATE (stutter cut), PAN (bounce between speakers), FILTER (per-step low-pass), PITCH (+-12 st),
//   SOUND (which voice character plays the step), CHANCE (probability), RATCHET (1-4 retriggers), REVERSE.
// SWING delays every second step. Self-contained (no JUCE).
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace poss
{
// Stereo circular buffer with fractional reads at absolute (wrapping) positions
struct StereoRing
{
    std::vector<float> l, r; int size = 1, w = 0;
    void prepare (int n) { size = std::max (4, n); l.assign ((size_t) size, 0.0f); r.assign ((size_t) size, 0.0f); w = 0; }
    void push (float a, float b) { l[(size_t) w] = a; r[(size_t) w] = b; if (++w >= size) w = 0; }
    int wrap (int i) const { i %= size; return i < 0 ? i + size : i; }
    void read (double pos, float& a, float& b) const
    {
        const double fl = std::floor (pos);
        const int i0 = wrap ((int) fl), i1 = wrap ((int) fl + 1);
        const float f = (float) (pos - fl);
        a = l[(size_t) i0] + (l[(size_t) i1] - l[(size_t) i0]) * f;
        b = r[(size_t) i0] + (r[(size_t) i1] - r[(size_t) i0]) * f;
    }
};

// SOUND lane values (0 = the sounds as they're set on the SOUNDS plates)
enum StepSound { kSoundAsSet = 0, kSoundDemon, kSoundLegion, kSoundCastrato, kSoundHellSpawn, kSoundWarZone, kSoundClean,
                 kSoundTongues, kSoundBanshee, kSoundSwarm, kNumStepSounds };

struct FxParams
{
    // Step sequencer (the ON switch is stutterOn; IDs kept from the original stutter so old sessions load)
    bool stutterOn = false, stutterTails = false;
    int stutterRate = 2;          // 0 1/4, 1 1/8, 2 1/16, 3 1/32, 4 1/8T, 5 1/16T
    int stutterSteps = 16;        // pattern length 1..16
    float stutterDepth = 1.0f;    // how far the volume drops on a lit GATE step
    float stutterSmooth = 3.0f;   // edge smoothing, ms (gate, pan and filter)
    float swing = 0.0f;           // 0..1: every second step starts later (1 = 3:1)
    uint16_t stutterPattern = 0b0110110001101100; // GATE lane: lit steps CUT the volume
    uint16_t reversePattern = 0;                  // REVERSE lane
    std::array<float, 16> pan    {};              // -1 (left) .. +1 (right)
    std::array<float, 16> cut    {};              // FILTER lane, 0 (dark) .. 1 (open)
    std::array<float, 16> pitch  {};              // semitones, -12 .. +12
    std::array<float, 16> chance {};              // 0 .. 1
    std::array<int, 16>   sound  {};              // StepSound
    std::array<int, 16>   ratchet {};             // 1 .. 4
    FxParams() { cut.fill (1.0f); chance.fill (1.0f); ratchet.fill (1); }
    // Repeat
    bool repeatOn = false; int repeatLength = 2; // 0 1/4, 1 1/8, 2 1/16, 3 1/32, 4 1/64
    float repeatDrop = 0.0f;      // semitones per repeat (negative = sinks, positive = rises)
};

class FxRack
{
public:
    FxParams p;
    int currentStep = -1;   // for the UI

    struct StepPos
    {
        int step = 0;           // 0..steps-1
        long long index = 0;    // absolute step count (for CHANCE: the same song position always rolls the same)
        double phase = 0;       // 0..1 through the step
        double lenSamples = 1;  // this step's length (swing makes odd and even steps differ)
        bool fires = true;      // CHANCE said yes
    };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        history.prepare ((int) (sr * 3.5));
        seqHist.prepare ((int) (sr * 6.5));
        repL.assign ((size_t) (sr * 3.1), 0.0f); repR.assign (repL.size(), 0.0f);
        gate = 1.0f; repMix = 0.0f; wasRepeat = false;
        freeBeat = 0.0;
        xfadeCoef = 1.0f - std::exp (-1.0f / (float) (sr * 0.006));
        panS = 0.0f; cutS = 1.0f; rtMix = 0.0f; filtCount = 0;
        for (auto& f : filt) f = {};
    }

    // The host shifts our output earlier by the plugin latency (delay compensation), so the step grid is
    // read 'latency' samples behind the playhead to land exactly on the song's beats.
    void setLatency (int samples) { latency = samples; }

    void setTransport (double bpmIn, double ppqIn, bool playingIn)
    {
        bpm = bpmIn > 1.0 ? bpmIn : 120.0;
        if (playingIn && ppqIn >= 0.0) { playing = true; ppq = ppqIn; }
        else { playing = false; ppq = freeBeat; }
    }

    // Where the grid is for the audio at sample i of this block, 'delay' samples behind the playhead
    // (0 = the input; the plugin latency = the output).
    StepPos stepAt (int i, int delay) const
    {
        static const double stepBeats[6] = { 1.0, 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0 };
        const double beat = ppq + (double) (i - delay) * bpm / 60.0 / sr;
        const double len = stepBeats[std::clamp (p.stutterRate, 0, 5)];
        const double s = 0.5 * (double) std::clamp (p.swing, 0.0f, 1.0f);
        const double pair = 2.0 * len, first = len * (1.0 + s);
        const long long pi = (long long) std::floor (beat / pair);
        const double inPair = beat - (double) pi * pair;
        StepPos sp;
        double lenBeats;
        if (inPair < first) { sp.index = pi * 2;     lenBeats = first;            sp.phase = inPair / first; }
        else                { sp.index = pi * 2 + 1; lenBeats = len * (1.0 - s);  sp.phase = (inPair - first) / lenBeats; }
        sp.phase = std::clamp (sp.phase, 0.0, 0.999999);
        sp.lenSamples = std::max (1.0, lenBeats * 60.0 / bpm * sr);
        const int steps = std::clamp (p.stutterSteps, 1, 16);
        sp.step = (int) (((sp.index % steps) + steps) % steps);
        const float ch = p.chance[(size_t) sp.step];
        sp.fires = ch >= 0.999f || roll (sp.index) < ch;
        return sp;
    }

    // PITCH lane, in semitones, for the input at sample i (0 while the sequencer is off or the step doesn't fire)
    float pitchAt (int i) const
    {
        if (! p.stutterOn) return 0.0f;
        const auto sp = stepAt (i, 0);
        return sp.fires ? std::clamp (p.pitch[(size_t) sp.step], -12.0f, 12.0f) : 0.0f;
    }

    // SOUND lane for audio 'delay' samples behind the playhead (kSoundAsSet while off or the step doesn't fire)
    int soundAt (int i, int delay) const
    {
        if (! p.stutterOn) return kSoundAsSet;
        const auto sp = stepAt (i, delay);
        return sp.fires ? std::clamp (p.sound[(size_t) sp.step], 0, kNumStepSounds - 1) : kSoundAsSet;
    }

    // GATE lane gain at sample i of the block (lit steps cut the volume)
    float stutterGain (int i)
    {
        const auto sp = stepAt (i, latency);
        currentStep = p.stutterOn ? sp.step : -1;
        const bool cut = p.stutterOn && sp.fires && ((p.stutterPattern >> sp.step) & 1u);
        const float target = cut ? 1.0f - std::clamp (p.stutterDepth, 0.0f, 1.0f) : 1.0f;
        const float c = 1.0f - std::exp (-1.0f / (float) (sr * std::max (0.3f, p.stutterSmooth) * 0.001));
        gate += (target - gate) * c;
        return gate;
    }

    void endBlock (int n)
    {
        freeBeat = ppq + (double) n * bpm / 60.0 / sr;
        if (playing) freeBeat = std::fmod (freeBeat, 4096.0);
    }

    // Post-mix chain for one stereo sample: Repeat -> RATCHET / REVERSE -> [GATE, if not Tails] -> FILTER -> PAN
    void processSample (float& a, float& b, int i)
    {
        history.push (a, b);

        // ---- Repeat: loop a tempo-synced slice, optionally sinking/rising in pitch each pass
        if (p.repeatOn && ! wasRepeat) captureRepeat();
        wasRepeat = p.repeatOn;
        repMix += ((p.repeatOn ? 1.0f : 0.0f) - repMix) * xfadeCoef;
        if (repMix > 1e-4f)
        {
            const float pos = repPos;
            const int i0 = std::min ((int) pos, repLen - 1); const float f = pos - (float) i0;
            const int i1 = std::min (i0 + 1, repLen - 1);
            float ra = repL[(size_t) i0] + (repL[(size_t) i1] - repL[(size_t) i0]) * f;
            float rb = repR[(size_t) i0] + (repR[(size_t) i1] - repR[(size_t) i0]) * f;
            const float edge = std::max (1.0f, (float) sr * 0.002f);
            const float fade = std::min ({ 1.0f, pos / edge, ((float) repLen - pos) / edge });
            ra *= fade; rb *= fade;
            a += (ra - a) * repMix; b += (rb - b) * repMix;
            if (p.repeatOn)
            {
                repPos += repRate;
                if (repPos >= (float) repLen)
                {
                    repPos -= (float) repLen;
                    repRate = std::clamp (repRate * std::pow (2.0f, p.repeatDrop / 12.0f), 0.125f, 4.0f);
                }
            }
        }

        const auto sp = stepAt (i, latency);
        const bool live = p.stutterOn && sp.fires;

        // ---- RATCHET / REVERSE: the step's audio retriggered 2-4 times, and/or played backwards
        seqHist.push (a, b);
        {
            const int n = live ? std::clamp (p.ratchet[(size_t) sp.step], 1, 4) : 1;
            const bool rev = live && ((p.reversePattern >> sp.step) & 1u);
            rtMix += (((n > 1 || rev) ? 1.0f : 0.0f) - rtMix) * xfadeCoef;
            if (rtMix > 1e-4f)
            {
                const double L = sp.lenSamples, pos = sp.phase * L;
                const int nn = std::max (n, 1);
                const double S = L / (double) nn;                       // one retrigger
                const int k = std::min (nn - 1, (int) (pos / S));
                const double inSub = pos - (double) k * S;
                // forwards: replay the step's first slice; backwards: the slice just before the step, reversed
                double d = rev ? pos + inSub : (double) k * S;
                d = std::clamp (d, 0.0, (double) seqHist.size - 4.0);
                float ra, rb; seqHist.read ((double) seqHist.w - 1.0 - d, ra, rb);
                const double fade = std::min ((double) sr * 0.003, S * 0.25);
                const float win = (float) std::min ({ 1.0, inSub / fade, (S - inSub) / fade });
                a += (ra * win - a) * rtMix; b += (rb * win - b) * rtMix;
            }
        }

        // ---- GATE (post position)
        if (! p.stutterTails) { const float g = stutterGain (i); a *= g; b *= g; }

        const float smoothC = 1.0f - std::exp (-1.0f / (float) (sr * std::max (2.0f, p.stutterSmooth) * 0.001));

        // ---- FILTER lane: a resonant low-pass that talks along with the steps (1 = open)
        {
            const float target = live ? std::clamp (p.cut[(size_t) sp.step], 0.0f, 1.0f) : 1.0f;
            cutS += (target - cutS) * smoothC;
            const float wet = std::clamp ((1.0f - cutS) / 0.04f, 0.0f, 1.0f);
            if (wet > 1e-4f || filt[0].active)
            {
                if (filtCount-- <= 0)
                {
                    filtCount = 7;
                    const float hz = 120.0f * std::pow (18000.0f / 120.0f, cutS);
                    for (auto& f : filt) f.set (sr, hz, 2.2f);
                }
                const float fa = filt[0].lp (a), fb = filt[1].lp (b);
                a += (fa - a) * wet; b += (fb - b) * wet;
                filt[0].active = filt[1].active = wet > 1e-4f;
                if (! filt[0].active) { filt[0].reset(); filt[1].reset(); }
            }
        }

        // ---- PAN lane: bounce the voice between the speakers (the far side folds in, so nothing is lost)
        {
            const float target = live ? std::clamp (p.pan[(size_t) sp.step], -1.0f, 1.0f) : 0.0f;
            panS += (target - panS) * smoothC;
            if (std::abs (panS) > 1e-4f)
            {
                const float r = std::max (0.0f, panS), l = std::max (0.0f, -panS);
                const float na = a * (1.0f - r) + b * l, nb = b * (1.0f - l) + a * r;
                const float g = 1.0f / (1.0f + 0.29f * std::abs (panS));
                a = na * g; b = nb * g;
            }
        }
    }

private:
    // CHANCE: a fixed roll per absolute step, so a bounce renders the same way every time
    static float roll (long long index)
    {
        uint64_t z = (uint64_t) index + 0x9E3779B97F4A7C15ull;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; z ^= z >> 31;
        return (float) (z >> 40) * (1.0f / 16777216.0f);
    }

    struct LP // TPT state-variable low-pass
    {
        float ic1 = 0, ic2 = 0, a1 = 0, a2 = 0, a3 = 0; bool active = false;
        void set (double sr, float hz, float q)
        {
            hz = std::clamp (hz, 20.0f, (float) sr * 0.45f);
            const float g = std::tan (3.14159265f * hz / (float) sr), k = 1.0f / q;
            a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
        }
        void reset() { ic1 = ic2 = 0; }
        float lp (float x)
        {
            const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
            return v2;
        }
    };

    void captureRepeat()
    {
        static const double lenBeats[5] = { 1.0, 0.5, 0.25, 0.125, 0.0625 };
        const double secs = lenBeats[std::clamp (p.repeatLength, 0, 4)] * 60.0 / bpm;
        repLen = std::clamp ((int) (secs * sr), (int) (sr * 0.01), (int) repL.size());
        for (int k = 0; k < repLen; ++k)
        {
            const int src = history.wrap (history.w - repLen + k);
            repL[(size_t) k] = history.l[(size_t) src]; repR[(size_t) k] = history.r[(size_t) src];
        }
        repPos = 0.0f; repRate = 1.0f;
    }

    double sr = 48000, bpm = 120, ppq = 0, freeBeat = 0; bool playing = false; int latency = 0;
    float gate = 1.0f, xfadeCoef = 0.01f;
    StereoRing history, seqHist;
    std::vector<float> repL, repR;
    int repLen = 1; float repPos = 0, repRate = 1, repMix = 0;
    bool wasRepeat = false;
    float panS = 0.0f, cutS = 1.0f, rtMix = 0.0f; int filtCount = 0;
    std::array<LP, 2> filt;
};
} // namespace poss
