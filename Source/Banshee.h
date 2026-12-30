// BANSHEE: a shriek that climbs out of your loud notes and hangs in the air after them
// (included by PossessedEngine.h, uses its building blocks).
//
// It listens for notes that are loud compared with the rest of the performance, so a quiet singer can set it off too.
// The shriek is the voice itself, pitched up and driven hard, sliding higher for as long as the note is held.
//   WAIL     how far the pitch climbs (up to two octaves above the voice)
//   SHRIEK   how torn and piercing it is
//   TREMBLE  shaking pitch and volume
#pragma once
// (no namespace here: this is included inside namespace poss)

class Banshee
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        line.prepare ((int) (sr * 0.12f)); win = sr * 0.045f; phase = 0;
        att = coef (0.005f); rel = coef (0.12f); pkDecay = std::exp (-1.0f / (sr * 4.0f));
        liftUp = coef (0.24f); liftDown = coef (0.7f); gUp = coef (0.035f); gDown = coef (0.3f);
        env = pk = lift = gate = 0; lfo = 0; idle = 1 << 30;
        lfoDrift.setup (sampleRate, 1.7f, 0xBA25u);
        inHP.set (sampleRate, 260.0f); outHP.set (sampleRate, 420.0f); outLP.set (sampleRate, 9500.0f);
        res1.set (sampleRate, 2700.0f, 3.0f); res2.set (sampleRate, 4100.0f, 4.0f); noiseBP.set (sampleRate, 5200.0f, 1.0f);
        res1.reset(); res2.reset(); noiseBP.reset(); inHP.z = outHP.z = outLP.z = 0;
        static const int lens[4] = { 2539, 3301, 4127, 4973 };
        for (size_t i = 0; i < 4; ++i)
        {
            const float len = (float) lens[i] * sr / 48000.0f;
            fdn[i].prepare ((int) len + 64); fdnDrift[i].setup (sampleRate, 0.6f + 0.23f * (float) i, 0x7A1u + (uint32_t) i * 977u); fdnLen[i] = len;
            fdnGain[i] = std::pow (10.0f, -3.0f * len / (sr * 2.0f)); // rings for about 2 s
            damp[i].set (sampleRate, 5200.0f); damp[i].z = 0;
        }
    }

    inline void process (float in, float amount, float wail, float shriek, float tremble, float& outL, float& outR)
    {
        outL = outR = 0.0f;
        line.push (inHP.hp (in));
        const float a = std::abs (in);
        env += (a - env) * (a > env ? att : rel);
        pk = std::max (env, pk * pkDecay);
        if (amount <= 1e-4f) { if (idle > (int) (sr * 3.0f)) return; ++idle; } else idle = 0;

        // how loud is this note compared with the loudest recent one?
        const float x = pk > 2.0e-3f ? clampf ((env / pk - 0.42f) / 0.33f, 0.0f, 1.0f) : 0.0f;
        const float trig = amount > 1e-4f ? x * x * (3.0f - 2.0f * x) : 0.0f;
        lift += (trig - lift) * (trig > lift ? liftUp : liftDown);
        gate += (trig - gate) * (trig > gate ? gUp : gDown);

        lfo += kTwoPi * (8.2f + 1.6f * lfoDrift.next()) / sr; if (lfo > kTwoPi) lfo -= kTwoPi;
        const float shake = std::sin (lfo) * tremble;
        if (--ratioCount <= 0) { ratioCount = 16; ratio = semisToRatio (7.0f + 17.0f * wail * lift + 1.3f * shake); }
        phase += (ratio - 1.0f) / win; phase -= std::floor (phase);
        float v = 0.0f;
        for (int k = 0; k < 2; ++k)
        {
            float ph = phase + 0.5f * (float) k; if (ph >= 1.0f) ph -= 1.0f;
            v += line.read (2.0f + (1.0f - ph) * win) * (0.5f - 0.5f * std::cos (kTwoPi * ph));
        }
        // drive it from its own level, so quiet and loud singers shriek equally hard
        float y = std::tanh (v / (env * 1.3f + 0.004f) * (0.9f + 7.0f * shriek * shriek));
        y = y * (1.0f - 0.35f * shriek) + (res1.bp (y) * 0.55f + res2.bp (y) * 0.45f) * shriek + noiseBP.bp (rng.bip()) * 0.5f * shriek;
        y *= gate * pk * 0.8f * (1.0f - 0.45f * tremble * (0.5f + 0.5f * std::sin (lfo + 0.9f)));
        y = outLP.lp (outHP.hp (y));

        // the tail: a small bright stone room
        std::array<float, 4> o;
        for (size_t k = 0; k < 4; ++k) o[k] = damp[k].lp (fdn[k].read (fdnLen[k] + 14.0f * fdnDrift[k].next())) * fdnGain[k];
        const float h0 = o[0] + o[1], h1 = o[0] - o[1], h2 = o[2] + o[3], h3 = o[2] - o[3];
        const float m[4] = { (h0 + h2) * 0.5f, (h1 + h3) * 0.5f, (h0 - h2) * 0.5f, (h1 - h3) * 0.5f };
        for (size_t k = 0; k < 4; ++k) fdn[k].push (m[k] + y * ((k & 1) ? 0.5f : -0.5f));
        outL = y * 0.8f + (o[0] - o[2]) * 0.6f;
        outR = y * 0.8f + (o[1] - o[3]) * 0.6f;
    }

private:
    float coef (float seconds) const { return 1.0f - std::exp (-1.0f / (sr * seconds)); }
    float sr = 48000;
    DelayLine line; float win = 2000, phase = 0, ratio = 1.5f; int ratioCount = 0, idle = 1 << 30;
    float env = 0, pk = 0, lift = 0, gate = 0, lfo = 0;
    float att = 0.01f, rel = 0.001f, pkDecay = 0.99999f, liftUp = 0.001f, liftDown = 0.001f, gUp = 0.001f, gDown = 0.001f;
    Drift lfoDrift; Rng rng { 0x5C4EA3u };
    OnePole inHP, outHP, outLP; SVF res1, res2, noiseBP;
    std::array<DelayLine, 4> fdn; std::array<float, 4> fdnLen {}, fdnGain {}; std::array<OnePole, 4> damp; std::array<Drift, 4> fdnDrift;
};
