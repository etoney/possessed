// REVERB rooms: convolution reverbs for the REVERB effect's TYPE menu, plus its REVERSE switch
// (included by PossessedEngine.h inside namespace poss, after HellSpawn.h; uses FFT, Rng and clampf from there).
//
// Every room is an impulse response made inside the plugin (no samples): stereo, decorrelated noise built one
// partition at a time in the frequency domain, so each slice of the tail has exactly the tone we want, plus a
// pattern of early reflections stamped in the time domain. Each room has its own tone, darkening over time,
// build-up, pre-delay and reflections. SIZE never rebuilds anything: the decay is a gain per partition, so turning
// the knob is free and click-less.
//
// The convolver is a uniform partitioned FFT convolver (overlap-save), the same engine as HELL SPAWN's poltergeist.
//
// REVERSE is a true reverse reverb: the voice convolved with the room's impulse response played BACKWARDS, so the
// reverb swells up INTO each word and stops dead as the word lands. Offline you'd reverse the vocal, print the
// reverb, reverse it back and slide it earlier. Live, the swell has to hear the word coming, so while REVERSE is
// on the plugin delays its output by kReverseLookSec more and reports it to the DAW, which lines everything back
// up on playback. The reversed responses are built separately so they get BRIGHTER toward the word, like a real
// reversed tail (a reversed tail plays its dark, late end first).
#pragma once
// (no namespace here: this is included inside namespace poss)

class ConvReverb
{
public:
    enum Type { Classic = 0, Cathedral, Crypt, IronPlate, SewerPipe, Coffin, numTypes };
    static constexpr int kNumRooms = numTypes - 1;         // Classic is the FDN in Engine, not a convolution
    static constexpr float kMaxTailSec = 4.5f;              // longest forward impulse response
    static constexpr float kReverseLookSec = 1.2f;          // extra latency while REVERSE is on
    static int reverseLookSamples (double sr) { return (int) std::lround (kReverseLookSec * sr); }

    struct Room
    {
        float rtMin, rtMax;        // decay (RT60) at SIZE 0 and SIZE 1
        float lpHz, hpHz;          // overall tone
        float darkenPerSec;        // how fast the top end dies (higher = darker tail)
        float preDelay, attack;    // seconds before the tail starts, and how long it takes to build
        float erCount, erSpread;   // early reflections: how many, over how many seconds
        float erLevel;             // their loudness against the tail
        float combHz, combDepth;   // metallic pipe resonance (0 = none)
        float boxHz, boxQ;         // a boxy resonance (0 = none)
        float level;               // loudness match against the Classic reverb
        float revLevel;            // loudness of the REVERSE swell
        float revMin, revMax;      // reverse swell length at SIZE 0 and 1 (seconds)
    };

    static const Room& room (int type)
    {
        static const Room rooms[kNumRooms] = {
            // Cathedral: huge, dark stone; sparse distant reflections, a slow bloom, a long fading tail
            { 1.6f, 4.4f,  4200.0f, 110.0f, 0.55f, 0.035f, 0.09f,  9, 0.16f, 0.30f,   0.0f, 0.0f,    0.0f, 0.0f,   1.45f, 1.00f, 0.45f, 1.10f },
            // Crypt: a small stone vault; dense, hard reflections close around you and a short, grey tail
            { 0.35f, 1.5f, 6500.0f, 160.0f, 1.10f, 0.004f, 0.012f, 26, 0.045f, 0.55f,  0.0f, 0.0f,    0.0f, 0.0f,   1.75f, 1.15f, 0.30f, 0.80f },
            // Iron Plate: a rusted steel plate; no reflections, an instant, dense, bright, ringing wash
            { 0.9f, 3.6f,  9500.0f, 220.0f, 0.35f, 0.0f,   0.002f,  0, 0.0f,   0.0f,   0.0f, 0.0f,    0.0f, 0.0f,   2.00f, 1.60f, 0.40f, 1.10f },
            // Sewer Pipe: a long iron tunnel; flutter echoes up and down the pipe and a hollow metallic ring
            { 0.7f, 3.0f,  5200.0f, 140.0f, 0.70f, 0.012f, 0.01f,  18, 0.20f, 0.45f,  118.0f, 0.75f,  0.0f, 0.0f,   2.10f, 1.35f, 0.35f, 1.00f },
            // Coffin: a voice shut in a wooden box; tiny, boxy and close, the lid right in your face
            { 0.10f, 0.45f, 3600.0f, 180.0f, 2.50f, 0.0f,  0.002f, 14, 0.012f, 0.70f,   0.0f, 0.0f,  420.0f, 2.2f,   0.85f, 0.60f, 0.20f, 0.50f },
        };
        return rooms[juce_clampRoom (type) - 1];
    }

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        B = sr > 120000.0 ? 2048 : sr > 60000.0 ? 1024 : 512;
        F = 2 * B; half = F / 2;
        fft.init (F);
        Pf = (int) std::ceil (kMaxTailSec * sr / B) + 1;
        look = reverseLookSamples (sr);
        Pr = look / B + 3;
        const int bins = half + 1;
        for (int t = 0; t < kNumRooms; ++t)
            for (int ch = 0; ch < 2; ++ch)
            {
                Hf[(size_t) t][(size_t) ch].assign ((size_t) (Pf * bins), {});
                Hr[(size_t) t][(size_t) ch].assign ((size_t) (Pr * bins), {});
            }
        Ef.assign ((size_t) (kNumRooms * Pf), 0.0f);
        Er.assign ((size_t) (kNumRooms * Pr), 0.0f);
        P = std::max (Pf, Pr);
        X.assign ((size_t) (P * bins), {});
        gCur.assign ((size_t) P, 0.0f); gTgt.assign ((size_t) P, 0.0f);
        inBlock.assign ((size_t) F, 0.0f);
        outL.assign ((size_t) B, 0.0f); outR.assign ((size_t) B, 0.0f);
        tmp.assign ((size_t) F, {}); accL.assign ((size_t) F, {}); accR.assign ((size_t) F, {});
        for (int t = 1; t <= kNumRooms; ++t) { build (t, false); build (t, true); }
        pos = 0; xHead = 0; tailLeft = 0;
        curType = -1; curRev = -1; lastSize = -1.0f;
    }

    int reverseLatency() const { return look; }

    // Per block. type: 1..5 (a room); reverse: swell into each word; size 0..1. Returns true if anything changed.
    void setup (int type, bool reverse, float size)
    {
        type = juce_clampRoom (type);
        size = clampf (size, 0, 1);
        if (type == curType && (int) reverse == curRev && std::abs (size - lastSize) < 1e-4f) return;
        const bool flip = (int) reverse != curRev || type != curType;
        curType = type; curRev = (int) reverse; lastSize = size;
        const auto& rm = room (type);
        const int n = reverse ? Pr : Pf;
        const float* E = reverse ? Er.data() + (size_t) ((type - 1) * Pr) : Ef.data() + (size_t) ((type - 1) * Pf);
        double sumE = 0;
        if (! reverse)
        {
            const float rt = rm.rtMin * std::pow (rm.rtMax / rm.rtMin, size);
            for (int p = 0; p < P; ++p)
            {
                float g = 0.0f;
                if (p < n)
                {
                    const float t = (float) p * (float) B / (float) sr;
                    g = std::exp (-6.9f * t / rt);
                    const float endFade = clampf (((float) n - (float) p) / 6.0f, 0, 1); // never cut the tail off hard
                    g *= endFade;
                }
                gTgt[(size_t) p] = g;
                if (p < n) sumE += (double) g * g * E[p];
            }
        }
        else
        {
            // the swell: a reversed decay of `len` seconds that peaks exactly `look` samples behind the input
            const float len = (rm.revMin + (rm.revMax - rm.revMin) * size) * (float) sr;
            const float peak = (float) look;
            for (int p = 0; p < P; ++p)
            {
                float g = 0.0f;
                if (p < n)
                {
                    const float c = ((float) p + 1.5f) * (float) B;   // centre of this partition's real delay
                    const float t = peak - c;                          // how long before the word
                    if (t >= -0.5f * (float) B && t <= len)
                    {
                        g = std::exp (-6.9f * std::max (0.0f, t) / len);
                        if (t < 0.5f * (float) B) g *= 0.6f;           // soften the stop at the word
                    }
                }
                gTgt[(size_t) p] = g;
                if (p < n) sumE += (double) g * g * E[p];
            }
        }
        norm = sumE > 1e-12 ? (reverse ? rm.revLevel * 0.55f : rm.level * 0.42f) / (float) std::sqrt (sumE) : 0.0f;
        if (flip) { std::fill (gCur.begin(), gCur.end(), 0.0f); clearHistory(); }  // a different response: start clean
    }

    // feed one (mono) sample, get the stereo wet signal. Runs the convolver every B samples.
    inline void process (float in, float& wL, float& wR, bool active)
    {
        inBlock[(size_t) (B + pos)] = in;
        wL = outL[(size_t) pos]; wR = outR[(size_t) pos];
        if (++pos >= B) { pos = 0; block (active); }
    }

    bool ringing() const { return tailLeft > 0; }

    void clearHistory()
    {
        std::fill (X.begin(), X.end(), std::complex<float> {});
        std::fill (inBlock.begin(), inBlock.end(), 0.0f);
        std::fill (outL.begin(), outL.end(), 0.0f); std::fill (outR.begin(), outR.end(), 0.0f);
        tailLeft = 0;
    }

private:
    static int juce_clampRoom (int t) { return t < 1 ? 1 : (t > kNumRooms ? kNumRooms : t); }

    // Build one room's forward or reversed response, partition by partition.
    void build (int type, bool reverse)
    {
        const auto& rm = room (type);
        const int n = reverse ? Pr : Pf;
        const int bins = half + 1;
        FFT fftB; fftB.init (B);
        std::vector<std::complex<float>> spec ((size_t) B);
        std::vector<float> slice ((size_t) B);
        const float maxRevSec = rm.revMax;                  // the reversed response maps delay -> "time in the tail"
        for (int ch = 0; ch < 2; ++ch)
        {
            Rng r ((uint32_t) (0x51A7u + 977u * (uint32_t) type + (ch ? 0x3C0FFEEu : 0u) + (reverse ? 0x777u : 0u)));
            Rng er ((uint32_t) (0xE4u + 31u * (uint32_t) type + (ch ? 0x99u : 0u)));
            // early reflection times/gains for this channel
            std::vector<std::pair<float, float>> refl;
            for (int i = 0; i < (int) rm.erCount; ++i)
            {
                float t = rm.preDelay * 0.35f + rm.erSpread * std::pow (er.next(), 1.4f);
                if (rm.combHz > 0.0f) t = rm.preDelay * 0.3f + (float) (i + 1) / rm.combHz * 1.0f; // flutter: evenly spaced
                const float g = rm.erLevel * (0.4f + 0.6f * er.next()) * (er.next() < 0.5f ? -1.0f : 1.0f)
                                * std::exp (-2.5f * (t / std::max (1e-3f, rm.erSpread)));
                refl.push_back ({ t, g });
            }
            for (int p = 0; p < n; ++p)
            {
                // the time inside the room's tail that this partition plays
                const float tDelay = (float) p * (float) B / (float) sr;
                float tTail = tDelay;
                if (reverse) tTail = std::max (0.0f, ((float) look - ((float) p + 1.5f) * (float) B) / (float) sr);
                tTail = std::min (tTail, reverse ? maxRevSec : kMaxTailSec);
                const float lpNow = std::max (700.0f, rm.lpHz * std::exp (-rm.darkenPerSec * tTail));
                for (auto& c : spec) c = {};
                for (int k = 1; k < B / 2; ++k)
                {
                    const float f = (float) k * (float) sr / (float) B;
                    float mag = 1.0f / std::sqrt (1.0f + std::pow (f / lpNow, 4.0f));
                    const float hq = f / rm.hpHz;
                    mag *= hq * hq / std::sqrt (1.0f + hq * hq * hq * hq);
                    if (rm.combHz > 0.0f)   // hollow pipe: peaks at the pipe's harmonics
                        mag *= 1.0f - rm.combDepth * 0.5f * (1.0f - std::cos (kTwoPi * f / rm.combHz));
                    if (rm.boxHz > 0.0f)    // wooden box: one fat resonance
                    {
                        const float x = (f - rm.boxHz) / (rm.boxHz / rm.boxQ);
                        mag *= 0.45f + 1.6f / (1.0f + x * x);
                    }
                    spec[(size_t) k] = std::polar (mag, kTwoPi * r.next());
                    spec[(size_t) (B - k)] = std::conj (spec[(size_t) k]);
                }
                fftB.run (spec.data(), true);
                const float sc = 1.0f / std::sqrt ((float) B);
                for (int k = 0; k < B; ++k) slice[(size_t) k] = spec[(size_t) k].real() * sc;
                if (! reverse)
                {
                    // pre-delay + build-up, then stamp the early reflections into the first partitions
                    for (int k = 0; k < B; ++k)
                    {
                        const float t = tDelay + (float) k / (float) sr;
                        float env = t < rm.preDelay ? 0.0f : 1.0f;
                        if (rm.attack > 1e-4f && t >= rm.preDelay) env = 1.0f - std::exp (-(t - rm.preDelay) / rm.attack);
                        slice[(size_t) k] *= env;
                    }
                    for (auto& [t, g] : refl)
                    {
                        const int idx = (int) std::lround (t * sr) - p * B;
                        if (idx >= 0 && idx < B) slice[(size_t) idx] += g * 3.0f;
                    }
                }
                double e = 0;
                for (int k = 0; k < F; ++k) tmp[(size_t) k] = {};
                for (int k = 0; k < B; ++k) { tmp[(size_t) k] = { slice[(size_t) k], 0.0f }; e += (double) slice[(size_t) k] * slice[(size_t) k]; }
                (reverse ? Er : Ef)[(size_t) ((type - 1) * n + p)] += (float) (0.5 * e);
                fft.run (tmp.data(), false);
                auto& H = (reverse ? Hr : Hf)[(size_t) (type - 1)][(size_t) ch];
                std::copy (tmp.begin(), tmp.begin() + bins, H.begin() + (std::ptrdiff_t) (p * bins));
            }
        }
    }

    void block (bool active)
    {
        const int bins = half + 1;
        for (int k = 0; k < F; ++k) tmp[(size_t) k] = { inBlock[(size_t) k], 0.0f };
        std::move (inBlock.begin() + B, inBlock.end(), inBlock.begin());
        xHead = (xHead + 1) % P;
        auto* xs = X.data() + (size_t) (xHead * bins);
        if (active || tailLeft > 0)
        {
            fft.run (tmp.data(), false);
            std::copy (tmp.begin(), tmp.begin() + bins, xs);
        }
        else std::fill (xs, xs + bins, std::complex<float> {});

        if ((! active && tailLeft <= 0) || curType < 1)
        {
            std::fill (outL.begin(), outL.end(), 0.0f); std::fill (outR.begin(), outR.end(), 0.0f); return;
        }
        const int n = curRev ? Pr : Pf;
        tailLeft = active ? n + 1 : tailLeft - 1;

        std::fill (accL.begin(), accL.end(), std::complex<float> {});
        std::fill (accR.begin(), accR.end(), std::complex<float> {});
        const auto& HL = (curRev ? Hr : Hf)[(size_t) (curType - 1)][0];
        const auto& HR = (curRev ? Hr : Hf)[(size_t) (curType - 1)][1];
        for (int p = 0; p < n; ++p)
        {
            gCur[(size_t) p] += (gTgt[(size_t) p] - gCur[(size_t) p]) * 0.35f;
            const float g = gCur[(size_t) p] * norm;
            if (g < 1e-7f) continue;
            const auto* x = X.data() + (size_t) (((xHead - p + P) % P) * bins);
            const auto* hl = HL.data() + (size_t) (p * bins);
            const auto* hr = HR.data() + (size_t) (p * bins);
            for (int k = 0; k < bins; ++k)
            {
                const auto xg = x[k] * g;
                accL[(size_t) k] += xg * hl[k];
                accR[(size_t) k] += xg * hr[k];
            }
        }
        for (int k = 1; k < half; ++k) { accL[(size_t) (F - k)] = std::conj (accL[(size_t) k]); accR[(size_t) (F - k)] = std::conj (accR[(size_t) k]); }
        fft.run (accL.data(), true); fft.run (accR.data(), true);
        const float inv = 1.0f / (float) F;
        for (int k = 0; k < B; ++k)
        {
            outL[(size_t) k] = accL[(size_t) (B + k)].real() * inv;
            outR[(size_t) k] = accR[(size_t) (B + k)].real() * inv;
        }
    }

    double sr = 48000;
    FFT fft; int B = 512, F = 1024, half = 512, Pf = 1, Pr = 1, P = 1, look = 57600, pos = 0, xHead = 0, tailLeft = 0;
    std::array<std::array<std::vector<std::complex<float>>, 2>, kNumRooms> Hf, Hr;
    std::vector<float> Ef, Er;
    std::vector<std::complex<float>> X, tmp, accL, accR;
    std::vector<float> gCur, gTgt, inBlock, outL, outR;
    float norm = 0, lastSize = -1; int curType = -1, curRev = -1;
};
