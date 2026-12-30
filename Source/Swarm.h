// SWARM: the voice made out of insects (included by PossessedEngine.h, uses its building blocks).
//
// Up to 28 insects buzz around the note you're singing, each with its own flight path, and the voice's mouth shapes
// are pressed onto the whole cloud with a 16-band vocoder, so the words are still in there.
//   DENSITY  how many insects
//   BUZZ     soft hum to harsh, rasping wings
//   SCATTER  how far they stray from the note and across the speakers, and how long they linger after a word
#pragma once
// (no namespace here: this is included inside namespace poss)

class Swarm
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        for (size_t b = 0; b < kBands; ++b)
        {
            const float hz = 150.0f * std::pow (56.0f, (float) b / (float) (kBands - 1)); // 150 Hz .. 8.4 kHz
            for (auto* f : { &ana[b], &carL[b], &carR[b] }) { f->set (sampleRate, hz, 4.0f); f->reset(); }
            bandEnv[b] = 0; bandW[b] = 1.0f + 0.9f * (float) b / (float) (kBands - 1); // open up the top so words stay clear
        }
        envAtt = coef (0.003f); levelC = coef (0.2f);
        lp1.set (sampleRate, 330.0f, 0.7f); lp2.set (sampleRate, 330.0f, 0.7f); lp1.reset(); lp2.reset();
        trk = 0; high = false; since = 0; f0 = f0Target = 150.0f; f0C = coef (0.012f); trkAtt = coef (0.002f); trkRel = coef (0.06f);
        inPow = outPow = 0; match = 0.27f; // where it settles for a typical voice, so the first word isn't a blast
        Rng seed (0x1A5EC7u);
        for (size_t i = 0; i < kInsects; ++i)
        {
            auto& n = ins[i];
            n.phase = seed.next(); n.wing = seed.next(); n.wingHz = 19.0f + 27.0f * seed.next();
            n.mult = i % 5 == 3 ? 2.0f : (i % 7 == 5 ? 0.5f : 1.0f);
            n.cents = seed.bip(); n.pan = seed.bip();
            n.tune.setup (sampleRate, 2.0f + 4.0f * seed.next(), 0x100u + (uint32_t) i * 7919u);
            n.fly.setup (sampleRate, 0.5f + 1.2f * seed.next(), 0x900u + (uint32_t) i * 104729u);
        }
    }

    inline void process (float in, float amount, float density, float buzz, float scatter, float& outL, float& outR)
    {
        outL = outR = 0.0f;
        trackPitch (in);
        if (amount <= 1e-4f) return;

        // ---- the cloud
        f0 += (f0Target - f0) * f0C;
        const float count = 3.0f + ((float) kInsects - 3.0f) * density;
        const float spread = 9.0f + 80.0f * scatter * scatter;   // cents
        float cL = 0, cR = 0, power = 0;
        for (size_t i = 0; i < kInsects; ++i)
        {
            const float enter = clampf (count - (float) i, 0.0f, 1.0f);
            if (enter <= 0.0f) break;
            auto& n = ins[i];
            const float t = n.tune.next(), fly = n.fly.next();
            const float inc = f0 * n.mult * (1.0f + 0.000577623f * spread * (n.cents + 1.3f * t)) / sr;
            n.phase += inc; if (n.phase >= 1.0f) n.phase -= 1.0f;
            n.wing += n.wingHz / sr; if (n.wing >= 1.0f) n.wing -= 1.0f;
            float saw = 2.0f * n.phase - 1.0f;                    // band-limited at the step
            if (n.phase < inc) { const float u = n.phase / inc; saw -= u + u - u * u - 1.0f; }
            else if (n.phase > 1.0f - inc) { const float u = (n.phase - 1.0f) / inc; saw -= u * u + u + u + 1.0f; }
            const float p = 2.0f * n.phase - 1.0f, hum = 4.0f * p * (1.0f - std::abs (p)); // near-sine
            const float w = 1.0f - 2.0f * std::abs (n.wing - 0.5f);                        // wing beat
            const float g = enter * (0.65f + 0.35f * fly) * (1.0f - (0.25f + 0.55f * buzz) * w);
            const float y = (hum * (1.0f - buzz) * 0.8f + saw * (0.35f + 0.65f * buzz)) * g;
            const float pan = clampf (n.pan * (0.35f + 0.65f * scatter) + 0.8f * scatter * fly, -1.0f, 1.0f);
            cL += y * (0.5f - 0.5f * pan); cR += y * (0.5f + 0.5f * pan);
            power += enter;
        }
        const float norm = 1.6f / std::sqrt (std::max (1.0f, power)), hiss = rng.bip() * (0.07f + 0.13f * buzz);
        cL = cL * norm + hiss; cR = cR * norm + hiss * 0.8f + rng.bip() * 0.03f;

        // ---- press the mouth shapes onto it
        const float relC = 1.0f / (sr * (0.022f + 0.11f * scatter));
        for (size_t b = 0; b < kBands; ++b)
        {
            const float a = std::abs (ana[b].bp (in));
            float& e = bandEnv[b];
            e += (a - e) * (a > e ? envAtt : relC);
            const float g = e * bandW[b];
            outL += carL[b].bp (cL) * g; outR += carR[b].bp (cR) * g;
        }
        // as loud as the voice that drives it (adapts only while you sing)
        inPow += (in * in - inPow) * levelC; outPow += (0.5f * (outL * outL + outR * outR) - outPow) * levelC;
        if (inPow > 1e-7f && outPow > 1e-12f)
            match += (clampf (0.9f * std::sqrt (inPow / outPow), 0.03f, 1.5f) - match) * levelC;
        outL *= match; outR *= match;
    }

private:
    float coef (float seconds) const { return 1.0f - std::exp (-1.0f / (sr * seconds)); }

    // the note being sung, from the zero crossings of the low end
    void trackPitch (float in)
    {
        const float x = lp2.lp (lp1.lp (in)), a = std::abs (x);
        trk += (a - trk) * (a > trk ? trkAtt : trkRel);
        ++since;
        const float thr = 0.12f * trk + 1.0e-5f;
        if (! high && x > thr)
        {
            high = true;
            const float hz = sr / (float) std::max (1, since);
            if (trk > 1.5e-3f && hz > 55.0f && hz < 700.0f) f0Target += (hz - f0Target) * 0.35f;
            since = 0;
        }
        else if (high && x < -thr) high = false;
    }

    static constexpr size_t kBands = 16, kInsects = 28;
    struct Insect { float phase = 0, wing = 0, wingHz = 30, mult = 1, cents = 0, pan = 0; Drift tune, fly; };
    float sr = 48000;
    std::array<Insect, kInsects> ins;
    std::array<SVF, kBands> ana, carL, carR; std::array<float, kBands> bandEnv {}, bandW {};
    SVF lp1, lp2; float trk = 0, f0 = 150, f0Target = 150, f0C = 0.001f, trkAtt = 0.01f, trkRel = 0.001f; bool high = false; int since = 0;
    float envAtt = 0.01f, levelC = 0.0001f, inPow = 0, outPow = 0, match = 1;
    Rng rng { 0xF11E5u };
};
