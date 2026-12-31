// POSSESSED: DEMON > SPIRITS
// A swarm of whispering, muttering ghosts that rise out of the demon voice.
//
// Modelled on a reference recording of a demon spirit voice with ghost whispers and muttering.
// Signal analysis of that reference (it was not listened to) showed:
//   * almost no stable pitch: breathy, whispered, many voices smearing over each other
//   * energy mostly between 500 Hz and 8 kHz (centre ~3 kHz, formant cluster ~0.85-1.1 kHz and ~1.5-1.8 kHz),
//     with a quieter rumble around 90-130 Hz underneath
//   * slow swells (loudness moves at ~1 Hz) rather than crisp syllables, with sibilant whisper bursts
//   * wide stereo where left and right carry different voices (L/R correlation ~0.4 below 2 kHz)
//   * a long tail that fades over several seconds
// So: a noise vocoder turns the voice into a whisper that still says the words, and that whisper is
// scattered across six muttering spirits, each at its own distance, drifting in and out and panned wide,
// with a dark feedback path so the murmur lingers after you stop.
// 2.0.1: on real vocals that was heard as static: pure noise, matched to the voice's full level (which sits in the
// lows) but placed where the ear is most sensitive, and still hissing between words. Now the spirits mutter with the
// voice itself, bent out of tune, and the breath is only the edge on it: matched to the voice's own upper range,
// quicker to follow the syllables, darker on top, and shut when nobody speaks.
#pragma once
// Included inside namespace poss in PossessedEngine.h, after its building blocks (SVF, OnePole, DelayLine, Drift, Rng).

class DemonSpirits
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        // noise vocoder bands, log spaced 400 Hz .. 7.5 kHz (the reference has little below 500 Hz)
        for (int b = 0; b < kBands; ++b)
        {
            const float hz = 400.0f * std::pow (18.75f, (float) b / (float) (kBands - 1));
            ana[(size_t) b].set (sr, hz, 3.0f); ana[(size_t) b].reset();
            car[(size_t) b].set (sr, hz, 3.0f); car[(size_t) b].reset();
            bandEnv[(size_t) b] = 0;
            // a little more weight in the 0.8-2 kHz "mutter" region the reference sits in
            const float o = std::log2 (hz / 1200.0f);
            bandW[(size_t) b] = 1.0f + 0.6f * std::exp (-o * o);
        }
        envAtt = 1.0f - std::exp (-1.0f / (float) (sr * 0.003));
        envRel = 1.0f - std::exp (-1.0f / (float) (sr * 0.014));
        gateAtt = 1.0f - std::exp (-1.0f / (float) (sr * 0.004)); gateRel = 1.0f - std::exp (-1.0f / (float) (sr * 0.05));
        gateEnv = 0; voHP.set (sr, 300.0f, 0.7f); voHP.reset(); refHP.set (sr, 400.0f, 0.7f); refHP.reset();
        airLP.set (sr, 4200.0f); airLP.z = 0;
        levelCoef = 1.0f - std::exp (-1.0f / (float) (sr * 0.25));
        inPow = outPow = 0; matchGain = 1.0f; idle = 1 << 30;

        crowd.prepare ((int) (sr * 1.4));
        static const float baseSec[kSpirits] = { 0.071f, 0.163f, 0.297f, 0.443f, 0.618f, 0.861f };
        static const float pans[kSpirits]    = { -0.85f, 0.7f, -0.35f, 0.95f, -1.0f, 0.4f };
        for (int s = 0; s < kSpirits; ++s)
        {
            base[(size_t) s] = baseSec[s] * (float) sr;
            const float pa = (pans[s] + 1.0f) * 0.25f * kPi; // equal power
            panL[(size_t) s] = std::cos (pa); panR[(size_t) s] = std::sin (pa);
            wander[(size_t) s].setup (sr, 0.21f + 0.09f * (float) s, 0x5EA1u + (uint32_t) s * 7919u);
            tremble[(size_t) s].setup (sr, 4.5f + 0.8f * (float) s, 0x0DDu + (uint32_t) s * 104729u);
            swell[(size_t) s].setup (sr, 0.75f + 0.17f * (float) s, 0xB00u + (uint32_t) s * 15485863u);
            tone[(size_t) s].set (sr, (s & 1) ? 2000.0f : 4200.0f); // odd spirits mutter darker
            tone[(size_t) s].z = 0;
        }
        fbHP.set (sr, 260.0f); fbLP.set (sr, 4200.0f); fbHP.z = fbLP.z = 0; fb = 0;
        outHP.set (sr, 220.0f, 0.7f); outHP.reset();
    }

    // in: the demon voice (mono, after Growl/Rasp). amount: SPIRITS knob, 0..1.
    // Writes the spirits' stereo output (to be added to the voice).
    inline void process (float in, float amount, float& outL, float& outR)
    {
        if (amount <= 1e-4f && idle > crowd.size()) { outL = outR = 0.0f; return; } // off and fully drained
        idle = amount <= 1e-4f ? idle + 1 : 0;

        // --- whisper: noise carriers shaped by the voice's own band envelopes (keeps the words)
        const float noise = rng.bip();
        float wh = 0.0f;
        for (int b = 0; b < kBands; ++b)
        {
            const float a = std::abs (ana[(size_t) b].bp (in));
            float& e = bandEnv[(size_t) b];
            e += (a - e) * (a > e ? envAtt : envRel);
            wh += car[(size_t) b].bp (noise) * e * bandW[(size_t) b];
        }

        // --- keep the whisper about as loud as the voice that drives it (only adapts while you sing)
        const float ref = refHP.hp (in);
        inPow += (ref * ref - inPow) * levelCoef;
        outPow += (wh * wh - outPow) * levelCoef;
        if (inPow > 1e-7f && outPow > 1e-12f)
            matchGain += (clampf (std::sqrt (inPow / outPow), 0.05f, 40.0f) - matchGain) * levelCoef * 0.25f;
        wh = airLP.lp (wh * matchGain);

        // --- shut the breath when the voice stops (an expander against the voice's own recent loudness)
        {
            const float a = std::abs (ref);
            gateEnv += (a - gateEnv) * (a > gateEnv ? gateAtt : gateRel);
            const float x = gateEnv / (0.35f * std::sqrt (inPow) + 1.0e-4f);
            wh *= x < 1.0f ? x * x : 1.0f;
        }
        // --- what the spirits say: the voice without its chest, with breath around it
        const float mutter = voHP.hp (in) * kMutter + wh * kBreath;

        if (amount <= 1e-4f)
        {
            // knob off: drain the crowd silently so turning it back up doesn't replay stale whispers
            crowd.push (0.0f); fb = 0.0f;
            outL = outR = 0.0f; return;
        }

        // --- the crowd: six spirits at different distances, drifting in and out, panned wide
        crowd.push (mutter + fb);
        float cL = 0.0f, cR = 0.0f, fbSum = 0.0f;
        for (int s = 0; s < kSpirits; ++s)
        {
            const float d = base[(size_t) s] + wander[(size_t) s].next() * 0.030f * (float) sr
                                             + tremble[(size_t) s].next() * 0.0016f * (float) sr;
            float v = tone[(size_t) s].lp (crowd.read (std::max (2.0f, d)));
            const float g = clampf (0.5f + 1.1f * swell[(size_t) s].next(), 0.0f, 1.0f);
            v *= g * g * (1.0f - 0.07f * (float) s);
            cL += v * panL[(size_t) s]; cR += v * panR[(size_t) s];
            if (s == 2 || s == 5) fbSum += v;
        }
        // dark, band-limited feedback: the murmur keeps circling for a few seconds after the voice stops
        fb = std::tanh (fbLP.lp (fbHP.hp (fbSum)) * 0.5f * amount * 1.4f) / 1.4f;

        const float near = outHP.hp (wh) * 0.3f;          // one whisper right at your ear
        const float a = amount * 1.4f;
        outL = (near + cL * 0.7f) * a;
        outR = (near + cR * 0.7f) * a;
    }

private:
    static constexpr int kBands = 12, kSpirits = 6;
    double sr = 48000;
    Rng rng { 0x60057u };
    std::array<SVF, kBands> ana, car;
    std::array<float, kBands> bandEnv {}, bandW {};
    float envAtt = 0.01f, envRel = 0.001f, levelCoef = 0.0001f, inPow = 0, outPow = 0, matchGain = 1;
    DelayLine crowd;
    std::array<float, kSpirits> base {}, panL {}, panR {};
    std::array<Drift, kSpirits> wander, tremble, swell;
    std::array<OnePole, kSpirits> tone;
    static constexpr float kMutter = 1.0f, kBreath = 0.45f;
    float gateEnv = 0, gateAtt = 0.01f, gateRel = 0.001f; SVF voHP, refHP; OnePole airLP;
    OnePole fbHP, fbLP; SVF outHP; float fb = 0; int idle = 1 << 30;
};
