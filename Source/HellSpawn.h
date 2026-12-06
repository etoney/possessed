// HELL SPAWN: the extra layers for a possessed-child voice (included by PossessedEngine.h, uses its building blocks).
//
// The child lead (VOICE lifted by CHILD) and the sub-harmonic demon (the LAYER voice, taken over while HELL SPAWN is on:
// an octave down with an odd formant, at the DEMON level) come from the spectral core, followed by a 45 Hz ring mod on
// a parallel bus and light tape glue (in Engine). This file adds the rest:
//
//   AIR         a whisper/air layer: the voice high-passed at ~2.5 kHz, levelled hard (it stays a fixed distance
//               under the voice, so breaths and consonants come up as much as vowels), a little breath noise riding
//               on it, and split into two short, drifting Haas delays so it wraps around the listener's head.
//
//   POLTERGEIST a reverse-reverb swell into each word. Offline you'd reverse the vocal, print a 100% wet dark hall,
//               reverse it back and line it up before the dry. Reverse -> reverb -> reverse is the same as convolving
//               the voice with the reverb's impulse response played backwards, so that's what this does, live:
//               a rising, dark, stereo-decorrelated noise "hall" run through a uniform partitioned FFT convolver.
//               Each partition has its own gain, so the swell LENGTH is just a set of gains (no IR rebuild when you
//               turn the knob).
//
//               A swell that starts BEFORE the word needs to hear the word coming. Two ways to get that:
//                 Lookahead    : the whole plugin is delayed by kLookaheadSec more and reports it to the DAW, which
//                                compensates on playback. The swell then peaks exactly as each word lands, like the
//                                printed version. This is the "real" poltergeist, for mixing.
//                 Live         : no extra delay (live-safe). The same reversed hall runs causally, so each word
//                                throws a swell that rises behind it and cuts off LENGTH later, which in connected
//                                speech swells into the next word (the classic reverse-reverb-pedal sound).
#pragma once
// (no namespace here: this is included inside namespace poss)

class HellSpawn
{
public:
    static constexpr float kLookaheadSec = 0.6f;  // extra latency while the swell is in Lookahead mode
    static constexpr float kDemonSemis = -12.0f;  // the LAYER voice while engaged: an octave below the singer...
    static constexpr float kDemonFormant = 3.0f;  // ...with the throat pushed UP, so it's unnatural rather than just deep
    static constexpr float kRingHz = 45.0f;       // ring-mod carrier for the metallic growl (30-60 Hz range)

    // light tape-style saturation: unity for quiet signals, rounds off loud ones (glues child + demon together)
    static float glue (float x) { return std::tanh (x * 1.4f + 0.05f) / 1.4f - std::tanh (0.05f) / 1.4f; }

    // samples of extra latency when lookahead is on at this sample rate
    static int lookaheadSamples (double sr) { return (int) std::lround (kLookaheadSec * sr); }

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        // ---- air
        airHP1.set (sr, 2500.0f, 0.7f); airHP2.set (sr, 2500.0f, 0.7f); airHP1.reset(); airHP2.reset();
        breathBP.set (sr, 5200.0f, 0.8f); breathBP.reset();
        airAtt = 1.0f - std::exp (-1.0f / (float) (sr * 0.002));
        airRel = 1.0f - std::exp (-1.0f / (float) (sr * 0.090));
        gainCoef = 1.0f - std::exp (-1.0f / (float) (sr * 0.030));
        envVoice = envAir = 0; airGain = 0;
        airDelL.prepare ((int) (sr * 0.03)); airDelR.prepare ((int) (sr * 0.03));
        airDriftL.setup (sr, 0.4f, 0xA11u); airDriftR.setup (sr, 0.33f, 0xB22u);

        // ---- poltergeist convolver
        B = sr > 120000.0 ? 2048 : sr > 60000.0 ? 1024 : 512;
        F = 2 * B;
        fft.init (F);
        laSamples = lookaheadSamples (sr);
        P = laSamples / B + 3;
        H[0].assign ((size_t) (P * F), {}); H[1].assign ((size_t) (P * F), {});
        X.assign ((size_t) (P * F), {});
        partE.assign ((size_t) P, 0.0f);
        gCur.assign ((size_t) P, 0.0f); gTgt.assign ((size_t) P, 0.0f);
        inBlock.assign ((size_t) F, 0.0f);
        outL.assign ((size_t) B, 0.0f); outR.assign ((size_t) B, 0.0f);
        tmp.assign ((size_t) F, {}); accL.assign ((size_t) F, {}); accR.assign ((size_t) F, {});
        pos = 0; xHead = 0;

        // Dark hall noise: band-limited (~150 Hz .. ~5 kHz, rolled off further above), independent for L and R so
        // the swell comes from all around. Each partition is built in the frequency domain (exact magnitude, random
        // phase) so every slice of the hall has the same tone: with plain filtered noise, a short slice can come out
        // much louder or quieter in the low voice range by chance. The envelope is applied per partition at run time.
        FFT fftB; fftB.init (B);
        std::vector<std::complex<float>> spec ((size_t) B);
        for (int ch = 0; ch < 2; ++ch)
        {
            Rng r (ch == 0 ? 0x5EEDu : 0xF00Du);
            for (int p = 0; p < P; ++p)
            {
                for (auto& c : spec) c = {};
                for (int k = 1; k < B / 2; ++k)
                {
                    const float f = (float) k * (float) sr / (float) B;
                    const float lp = 1.0f / std::sqrt (1.0f + std::pow (f / 4800.0f, 4.0f)) / std::sqrt (1.0f + std::pow (f / 6500.0f, 4.0f));
                    const float hp = (f / 150.0f) * (f / 150.0f) / std::sqrt (1.0f + std::pow (f / 150.0f, 4.0f));
                    spec[(size_t) k] = std::polar (lp * hp, kTwoPi * r.next());
                    spec[(size_t) (B - k)] = std::conj (spec[(size_t) k]);
                }
                fftB.run (spec.data(), true);
                for (int k = 0; k < F; ++k) tmp[(size_t) k] = {};
                double e = 0;
                for (int k = 0; k < B; ++k)
                {
                    const float v = spec[(size_t) k].real();
                    tmp[(size_t) k] = { v, 0.0f };
                    e += (double) v * v;
                }
                partE[(size_t) p] += (float) (0.5 * e);
                fft.run (tmp.data(), false);
                std::copy (tmp.begin(), tmp.end(), H[(size_t) ch].begin() + (std::ptrdiff_t) (p * F));
            }
        }
        darkLP[0].set (sr, 9000.0f); darkLP[1].set (sr, 9000.0f);
        lastLen = -1.0f; lastLook = -1;
    }

    int extraLatency (bool lookahead) const { return lookahead ? laSamples : 0; }

    // Per block: swell length (s), lookahead on/off, darkness 0..1
    void setSwell (float lengthSec, bool lookahead, float dark)
    {
        const float maxLen = (float) (laSamples - 2 * B) / (float) sr;
        const float len = clampf (lengthSec, 0.08f, maxLen);
        if (std::abs (len - lastLen) > 1e-4f || (int) lookahead != lastLook)
        {
            lastLen = len; lastLook = (int) lookahead;
            const float L = len * (float) sr;
            // where the swell peaks, as a delay behind the input: at the word (lookahead) or LENGTH after it
            const float peak = lookahead ? (float) laSamples : L + (float) B;
            double sumE = 0;
            for (int p = 0; p < P; ++p)
            {
                const float c = ((float) p + 1.5f) * (float) B; // centre of this partition's real delay (block delay included)
                const float t = peak - c;                        // how long before the peak
                float g = 0.0f;
                if (t >= -0.5f * (float) B && t <= L)
                {
                    g = std::exp (-6.9f * std::max (0.0f, t) / L);  // a reversed RT60 = LENGTH
                    if (t < 0.5f * (float) B) g *= 0.6f;           // soften the cut-off at the word
                }
                gTgt[(size_t) p] = g;
                sumE += (double) g * g * partE[(size_t) p];
            }
            norm = sumE > 1e-12 ? (float) (1.0 / std::sqrt (sumE)) : 0.0f;
        }
        const float hz = 9000.0f * std::pow (2600.0f / 9000.0f, clampf (dark, 0, 1));
        if (std::abs (hz - lastDarkHz) > 1.0f) { lastDarkHz = hz; darkLP[0].set (sr, hz); darkLP[1].set (sr, hz); }
    }

    // Air layer from the transformed voice. Returns the stereo air (already scaled by amount).
    inline void air (float voice, float amount, float& aL, float& aR)
    {
        const float hiBand = airHP2.hp (airHP1.hp (voice));
        const float av = std::abs (voice), ah = std::abs (hiBand);
        envVoice += (av - envVoice) * (av > envVoice ? airAtt : airRel);
        envAir = ah > envAir ? ah : envAir + (ah - envAir) * airRel; // peak-hold: an S or a breath is caught instantly
        // heavy levelling: hold the air band at ~ -12 dB under the voice, up to +30 dB of make-up.
        // Gain drops at once (no overshoot on a sudden consonant) and recovers slowly.
        const float target = envAir > 1e-7f ? clampf (0.25f * envVoice / envAir, 0.0f, 31.6f) : 0.0f;
        airGain = target < airGain ? target : airGain + (target - airGain) * gainCoef;
        const float levelled = hiBand * airGain;
        const float breath = breathBP.bp (rng.bip()) * envVoice * 0.35f;
        const float s = levelled + breath;
        airDelL.push (s); airDelR.push (s);
        if (amount <= 1e-4f) { aL = aR = 0.0f; return; }
        const float dl = (0.007f + 0.0006f * airDriftL.next()) * (float) sr;
        const float dr = (0.0135f + 0.0006f * airDriftR.next()) * (float) sr;
        aL = airDelL.read (dl) * amount * 3.0f;
        aR = airDelR.read (dr) * amount * 3.0f;
    }

    // Poltergeist swell: feed the voice, get the swell (stereo). Runs the convolver every B samples.
    inline void swell (float voice, float amount, float& sL, float& sR)
    {
        inBlock[(size_t) (B + pos)] = voice;
        sL = darkLP[0].lp (outL[(size_t) pos]) * amount * 0.35f;
        sR = darkLP[1].lp (outR[(size_t) pos]) * amount * 0.35f;
        if (++pos >= B) { pos = 0; block (amount > 1e-4f); }
    }

private:
    void block (bool active)
    {
        // overlap-save: transform [previous B, current B]
        for (int k = 0; k < F; ++k) tmp[(size_t) k] = { inBlock[(size_t) k], 0.0f };
        std::move (inBlock.begin() + B, inBlock.end(), inBlock.begin());
        xHead = (xHead + 1) % P;
        auto* xs = X.data() + (size_t) (xHead * F);
        if (active || tailLeft > 0)
        {
            fft.run (tmp.data(), false);
            std::copy (tmp.begin(), tmp.end(), xs);
        }
        else std::fill (xs, xs + F, std::complex<float> {});

        if (! active && tailLeft <= 0) { std::fill (outL.begin(), outL.end(), 0.0f); std::fill (outR.begin(), outR.end(), 0.0f); return; }
        tailLeft = active ? P + 1 : tailLeft - 1;

        std::fill (accL.begin(), accL.end(), std::complex<float> {});
        std::fill (accR.begin(), accR.end(), std::complex<float> {});
        const int half = F / 2;
        for (int p = 0; p < P; ++p)
        {
            gCur[(size_t) p] += (gTgt[(size_t) p] - gCur[(size_t) p]) * 0.35f;
            const float g = gCur[(size_t) p] * norm;
            if (g < 1e-6f) continue;
            const auto* x = X.data() + (size_t) (((xHead - p + P) % P) * F);
            const auto* hl = H[0].data() + (size_t) (p * F);
            const auto* hr = H[1].data() + (size_t) (p * F);
            for (int k = 0; k <= half; ++k) // real signals: the upper half is the mirror, rebuilt below
            {
                accL[(size_t) k] += x[k] * hl[k] * g;
                accR[(size_t) k] += x[k] * hr[k] * g;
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
    // air
    SVF airHP1, airHP2, breathBP;
    float airAtt = 0.01f, airRel = 0.001f, gainCoef = 0.01f, envVoice = 0, envAir = 0, airGain = 0;
    DelayLine airDelL, airDelR; Drift airDriftL, airDriftR; Rng rng { 0x4E11u };
    // poltergeist
    FFT fft; int B = 512, F = 1024, P = 60, pos = 0, xHead = 0, laSamples = 28800, tailLeft = 0;
    std::array<std::vector<std::complex<float>>, 2> H;
    std::vector<std::complex<float>> X, tmp, accL, accR;
    std::vector<float> partE, gCur, gTgt, inBlock, outL, outR;
    float norm = 0, lastLen = -1, lastDarkHz = -1; int lastLook = -1;
    OnePole darkLP[2];
};
