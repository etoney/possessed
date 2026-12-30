// POSSESSED — CASTRATO: the voice as an early-1900s gramophone record, pitched up and haunting, with a shimmering halo.
//
// Modelled on signal analysis of Alessandro Moreschi's 1904 "Ave Maria" (the only castrato ever recorded):
//   * band-limited acoustic horn: almost nothing under ~200 Hz, a broad resonance around 800 Hz (the -10 dB band
//     is about 470-1340 Hz), a steep fall above ~3 kHz and a near brick wall at ~4.5 kHz
//   * shellac surface: ~20 dB signal-to-noise, a few clicks a second, a groove tick once per revolution (78 rpm)
//   * turntable wow (slow pitch wander of roughly 10-20 cents) and a little flutter
//   * the singer's own 5-5.5 Hz vibrato, which we leave to the performer
//
// The pitch shift itself happens in the spectral voice (see Engine): this stage is the record, the doubling and the
// shimmering halo. Self-contained (no JUCE) so it can be tested offline.
#pragma once
// Included from PossessedEngine.h inside namespace poss, after the shared DSP helpers; not meant to be included on its own.

struct CastratoParams
{
    bool on = false;
    float mix = 1.0f;      // BLEND: how much of the voice is on the record
    float shift = 7.0f;    // semitones added to the voice pitch while engaged (lives in Engine)
    float halo = 0.5f;     // ethereal doubling + octave-up shimmer reverb
    float horn = 0.7f;     // how narrow and honky the gramophone horn is
    float scratch = 0.4f;  // clicks, pops and the once-per-revolution groove tick
    float hiss = 0.35f;    // shellac surface hiss
    float wow = 0.3f;      // turntable wow + flutter
};

class CastratoStage
{
public:
    CastratoParams p;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto* s : { &sHalo, &sHorn, &sScratch, &sHiss, &sWow }) s->setup (sr, 40.0f);
        envCoef = 1.0f - std::exp (-1.0f / (float) (sr * 0.06));
        env = p.on ? p.mix : 0.0f; waitAmt = p.on ? 1.0f : 0.0f; waitCoef = 1.0f - std::exp (-1.0f / (float) (sr * 0.12)); dryA_.prepare ((int) (sr * 0.02)); dryB_.prepare ((int) (sr * 0.02));
        snap();

        dbl.prepare ((int) (sr * 0.05));
        dblDrift[0].setup (sr, 0.31f, 0xA11Eu); dblDrift[1].setup (sr, 0.43f, 0x6E1Bu);
        wowL.prepare ((int) (sr * 0.03)); wowR.prepare ((int) (sr * 0.03));
        wowDrift.setup (sr, 0.4f, 0x7A11u); flutter.setup (sr, 7.0f, 0xF1u);
        rotPhase = 0.0f; rotInc = 78.0f / 60.0f / (float) sr; // 78 rpm

        hissBP.set (sr, 2600.0f, 0.5f); hissBP.reset(); rumble.set (sr, 25.0f);
        clickLP.set (sr, 6000.0f); popLP.set (sr, 900.0f);
        click = pop = tick = 0.0f; tickDone = false;
        for (int c = 0; c < 2; ++c) { for (auto& f : hp[c]) f.reset(); for (auto& f : lp[c]) f.reset(); peak1[c].reset(); peak2[c].reset(); }
        lastHorn = -1.0f;

        // shimmer reverb: 4-line FDN with an octave-up pitch shifter in the feedback path
        static const int lens[4] = { 2903, 3517, 4111, 4789 };
        for (int i = 0; i < 4; ++i)
        {
            fdn[(size_t) i].prepare ((int) (lens[i] * sr / 48000.0) + 64);
            fdnLen[(size_t) i] = (float) lens[i] * (float) (sr / 48000.0);
            fdnDamp[(size_t) i].set (sr, 4200.0f);
            fdnGain[(size_t) i] = std::pow (10.0f, -3.0f * fdnLen[(size_t) i] / ((float) sr * 4.5f)); // RT60 ~ 4.5 s
            fdnDrift[(size_t) i].setup (sr, 0.21f + 0.09f * (float) i, 0xC0DEu + (uint32_t) i * 71u);
        }
        shimHP.set (sr, 380.0f); haloLP[0].set (sr, 6500.0f); haloLP[1].set (sr, 6500.0f); shimIn.prepare ((int) (sr * 0.2));
        shift.prepare ((int) (sr * 0.12));
        shiftWin = (float) sr * 0.07f; shiftPhase = 0.0f; shimFb = 0.0f;
        haloActive = 0;
    }

    void snap() { sHalo.reset (p.halo); sHorn.reset (p.horn); sScratch.reset (p.scratch); sHiss.reset (p.hiss); sWow.reset (p.wow); }

    // How far the voice is engaged (0..1), for the Engine's pitch offset
    float engagement() const { return env; }

    void processBlockStart()
    {
        sHalo.t = clampf (p.halo, 0, 1); sHorn.t = clampf (p.horn, 0, 1); sScratch.t = clampf (p.scratch, 0, 1);
        sHiss.t = clampf (p.hiss, 0, 1); sWow.t = clampf (p.wow, 0, 1);
        // horn filters move per block (the knob is smoothed block to block)
        const float h = sHorn.v + (sHorn.t - sHorn.v) * 0.5f;
        if (std::abs (h - lastHorn) > 1e-4f)
        {
            lastHorn = h;
            const float hpHz = 60.0f + 190.0f * h;                                   // 60 Hz .. 250 Hz
            const float lpHz = 12000.0f * std::pow (3400.0f / 12000.0f, std::pow (h, 0.7f)); // 12 kHz .. 3.4 kHz (4.5 kHz at 0.7)
            for (int c = 0; c < 2; ++c)
            {
                for (auto& f : hp[c]) f.set (sr, hpHz, 0.6f);
                lp[c][0].set (sr, lpHz, 0.52f); lp[c][1].set (sr, lpHz * 1.08f, 0.6f); lp[c][2].set (sr, lpHz * 1.12f, 0.9f); lp[c][3].set (sr, lpHz * 1.15f, 2.2f + 0.8f * h);
                peak1[c].set (sr, 820.0f, 1.3f);   // the horn's main resonance (measured peak ~800 Hz)
                peak2[c].set (sr, 2300.0f, 2.5f);  // tin soundbox diaphragm
            }
        }
    }

    inline void process (float& a, float& b)
    {
        env += ((p.on ? p.mix : 0.0f) - env) * envCoef;
        const float halo = sHalo.next(), horn = sHorn.next(), scr = sScratch.next(), hs = sHiss.next(), wow = sWow.next();
        dryA_.push (a); dryB_.push (b);   // always fed, so switching on never plays a stale moment
        if (env < 1e-4f && haloActive <= 0) return;

        // the record plays ~6.5 ms late (the turntable's wow needs room to move); at a partial blend the voice beside it
        // waits for it, so the two don't comb-filter each other
        waitAmt += ((p.on ? 1.0f : 0.0f) - waitAmt) * waitCoef;   // glides there, so it never hurries audibly
        const float wait = 1.0f + waitAmt * (0.0065f * (float) sr - 1.0f);
        const float dryA = env < 0.999f ? dryA_.read (wait) : a, dryB = env < 0.999f ? dryB_.read (wait) : b;
        float recA = a, recB = b;

        // ---- doubling: two slowly drifting copies (a few cents apart) give the voice a choir-like glow
        const float m = 0.5f * (a + b);
        dbl.push (m);
        if (halo > 1e-4f)
        {
            const float d1 = (0.017f + 0.0035f * dblDrift[0].next()) * (float) sr;
            const float d2 = (0.023f + 0.0035f * dblDrift[1].next()) * (float) sr;
            const float g = 0.42f * halo;
            recA += dbl.read (d1) * g; recB += dbl.read (d2) * g;
        }

        // ---- wow (78 rpm eccentricity + slow drift) and flutter, on the voice only
        rotPhase += rotInc; if (rotPhase >= 1.0f) { rotPhase -= 1.0f; tickDone = false; }
        wowL.push (recA); wowR.push (recB);
        {
            const float ecc = std::sin (kTwoPi * rotPhase);
            const float dev = wow * (0.0014f * ecc + 0.0022f * wowDrift.next() + 0.00006f * flutter.next());
            const float d = (0.0065f + dev) * (float) sr;
            recA = wowL.read (d); recB = wowR.read (d);
        }

        // ---- shellac surface noise, played back through the same horn
        float noise = 0.0f;
        if (hs > 1e-4f)
        {
            const float swirl = 1.0f + 0.25f * std::sin (kTwoPi * rotPhase + 1.3f);   // hiss breathes with each turn
            noise += (hissBP.bp (rng.bip()) * 0.11f + rumble.lp (rng.bip()) * 0.25f) * hs * swirl;
        }
        if (scr > 1e-4f)
        {
            const float rate = scr * (3.0f + 14.0f * scr);           // clicks per second
            if (rng.next() < rate / (float) sr)
            {
                const float u = rng.next();
                click += (rng.next() < 0.5f ? -1.0f : 1.0f) * (0.15f + 0.85f * u * u * u) * 0.9f;
            }
            if (rng.next() < scr * 0.35f / (float) sr) pop += (rng.next() < 0.5f ? -1.0f : 1.0f) * (0.5f + 0.5f * rng.next());
            if (! tickDone && rotPhase > 0.37f) { tickDone = true; tick = 0.55f; }   // same scratch, every revolution
            noise += (clickLP.lp (click) * 0.6f + popLP.lp (pop) * 1.4f + tick) * scr;
            click *= 0.55f; pop *= 0.985f; tick *= 0.6f;
        }
        recA += noise; recB += noise;

        // ---- the horn: band-limit, resonances, a little mechanical grit, collapse towards mono
        if (horn > 1e-4f)
        {
            float y[2] = { recA, recB };
            for (int c = 0; c < 2; ++c)
            {
                float v = y[c];
                v = hp[c][1].hp (hp[c][0].hp (v));
                v += peak1[c].bp (v) * 0.9f * horn + peak2[c].bp (v) * 0.5f * horn;   // horn + soundbox resonances
                const float drive = 1.0f + 1.0f * horn;                     // mechanical grit, soft-limits the resonant peaks
                v = std::tanh (v * drive) / drive * (1.0f + 0.15f * horn);  // (before the horn's wall, so it adds no fizz)
                v = lp[c][3].lp (lp[c][2].lp (lp[c][1].lp (lp[c][0].lp (v))));   // 8-pole: the steep wall the acoustic records have
                y[c] = v;
            }
            const float hornMix = clampf (horn * 3.0f, 0.0f, 1.0f);       // fade in so tiny amounts don't jump
            const float outA = recA + (y[0] - recA) * hornMix, outB = recB + (y[1] - recB) * hornMix;
            const float mid = 0.5f * (outA + outB), side = 0.5f * (outA - outB) * (1.0f - 0.8f * horn);
            recA = mid + side; recB = mid - side;
        }

        // ---- engage crossfade
        a = dryA + (recA - dryA) * env;
        b = dryB + (recB - dryB) * env;

        // ---- halo: an octave-up shimmer reverb ringing around the room the record plays in
        const bool feeding = halo > 1e-4f && env > 1e-4f;
        const float hin = feeding ? shimHP.hp (0.5f * (a + b)) * halo * env : 0.0f;
        if (feeding || haloActive > 0)
        {
            shimIn.push (hin + shimFb);
            const float x = shimIn.read ((float) sr * 0.045f); // pre-delay
            std::array<float, 4> o;
            for (int k = 0; k < 4; ++k)
            {
                const float len = fdnLen[(size_t) k] + fdnDrift[(size_t) k].next() * 9.0f;
                o[(size_t) k] = fdnDamp[(size_t) k].lp (fdn[(size_t) k].read (len)) * fdnGain[(size_t) k];
            }
            // 4x4 Hadamard
            const float h0 = o[0] + o[1], h1 = o[0] - o[1], h2 = o[2] + o[3], h3 = o[2] - o[3];
            const float mix[4] = { (h0 + h2) * 0.5f, (h1 + h3) * 0.5f, (h0 - h2) * 0.5f, (h1 - h3) * 0.5f };
            for (int k = 0; k < 4; ++k) fdn[(size_t) k].push (mix[k] + x * ((k & 1) ? 0.6f : -0.6f));
            const float wl = o[0] - o[2] * 0.6f, wr = o[1] - o[3] * 0.6f;

            // octave-up granular shifter on the tail, fed back in: each pass rises another octave and fades
            shift.push (0.5f * (wl + wr));
            shiftPhase += 1.0f / shiftWin; if (shiftPhase >= 1.0f) shiftPhase -= 1.0f;   // ratio 2: delay falls 1 sample per sample
            float sh = 0.0f;
            for (int gI = 0; gI < 2; ++gI)
            {
                float ph = shiftPhase + 0.5f * (float) gI; if (ph >= 1.0f) ph -= 1.0f;
                sh += shift.read (2.0f + (1.0f - ph) * shiftWin) * std::sin (kPi * ph);
            }
            shimFb = std::tanh (sh * 0.5f * (0.35f + 0.25f * halo));   // gentle: the shimmer fades as it climbs
            const float wet = 0.6f * std::sqrt (halo);
            a += haloLP[0].lp (wl) * wet; b += haloLP[1].lp (wr) * wet;
            haloActive = feeding ? (int) (sr * 6.0) : haloActive - 1;
        }
    }

private:
    double sr = 48000;
    Smooth sHalo, sHorn, sScratch, sHiss, sWow;
    float env = 0.0f, envCoef = 0.001f, waitAmt = 0.0f, waitCoef = 0.001f;
    Rng rng { 0x0CA57A70u };
    // doubling + wow
    DelayLine dryA_, dryB_, dbl, wowL, wowR; std::array<Drift, 2> dblDrift; Drift wowDrift, flutter;
    float rotPhase = 0.0f, rotInc = 0.0f;
    // surface noise
    SVF hissBP; OnePole rumble, clickLP, popLP; float click = 0, pop = 0, tick = 0; bool tickDone = false;
    // horn
    SVF hp[2][2], lp[2][4], peak1[2], peak2[2]; float lastHorn = -1.0f;
    // halo
    std::array<DelayLine, 4> fdn; std::array<float, 4> fdnLen {}, fdnGain {}; std::array<OnePole, 4> fdnDamp; std::array<Drift, 4> fdnDrift;
    OnePole shimHP, haloLP[2]; DelayLine shimIn, shift; float shiftWin = 3000.0f, shiftPhase = 0.0f, shimFb = 0.0f; int haloActive = 0;
};
