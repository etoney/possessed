// POSSESSED — WAR ZONE: the voice over a battlefield field radio.
//
// Signal chain (in this order, as a radio-voice engineer would build it):
//   1. Combat ambience (distant explosions, muffled gunfire, helicopter rotors, wind) is mixed in UNDER the voice
//      before anything else, so it gets crushed through the same radio as the voice: the mic "hears" the battle
//   2. Aggressive compression, 10:1 with a fast attack: breaths and shouts hit the transmitter at the same level
//   3. Band-pass: 24 dB/oct high-pass ~450 Hz and 24 dB/oct low-pass ~3 kHz, plus a narrow +8 dB bell near 2 kHz
//   4. Saturation + hard clipping (an overloaded handheld transceiver), then a tiny speaker
//   5. Squelch gate with a high threshold: the voice cuts in and out abruptly between words
//   6. Transmission layer, all keyed by the voice envelope:
//        - push-to-talk: a mechanical button click + a short burst of white noise just BEFORE the first word
//          (the key detector looks ahead into the plugin's own latency, so the click lands before the voice)
//        - carrier static: pink noise under the voice that swells whenever the voice drives the transmitter
//        - squelch tail ("chhh-k") the instant the speaker stops talking
//        - signal dropouts: syllables mute, stutter or garble at random (bad reception / interference)
//
// Every sound is synthesized here at run time: there are no samples. Self-contained (no JUCE) so it can be
// tested offline.
#pragma once
// Included from PossessedEngine.h inside namespace poss, after the shared DSP helpers; not meant to be included on its own.

struct WarZoneParams
{
    bool on = false;
    float mix = 1.0f;      // BLEND: how much of the voice goes over the radio
    float squelch = 0.5f;  // squelch gate threshold: higher = chops harder between words (and keys the radio later)
    float crunch = 0.55f;  // compression + overdrive + hard clipping of the transceiver
    float statik = 0.4f;   // carrier static under the voice (swells with the voice)
    float combat = 0.5f;   // battlefield ambience picked up by the mic
    float dropout = 0.25f; // signal dropouts / interference
    int ptt = 0;           // PTT menu: 0 click + noise burst on key-down and squelch tail on key-up, 1 tail only, 2 off
};

class WarZoneStage
{
public:
    WarZoneParams p;

    // latencySamples: how far the Engine's output lags its input (the key detector reads ahead into it)
    void prepare (double sampleRate, int latencySamples)
    {
        sr = sampleRate;
        lat = std::max (1, latencySamples);
        look = std::min (lat - 1, (int) (sr * 0.028)); // the PTT click leads the first word by ~28 ms
        for (auto* s : { &sSquelch, &sCrunch, &sStatic, &sCombat, &sDrop }) s->setup (sr, 40.0f);
        engCoef = 1.0f - std::exp (-1.0f / (float) (sr * 0.05));
        eng = p.on ? p.mix : 0.0f;
        snap();

        envAtt = 1.0f - std::exp (-1.0f / (float) (sr * 0.001));
        envRel = 1.0f - std::exp (-1.0f / (float) (sr * 0.035));
        envHist.prepare (lat + (int) (sr * 1.5) + 8); keyEnvIn = 0.0f;   // room for the Hell Spawn / reverse-reverb lookahead too
        keyed = false; keyHold = 0; keyHoldLen = (int) (sr * 0.32);
        carrier = 0.0f; carAtt = 1.0f - std::exp (-1.0f / (float) (sr * 0.002)); carRel = 1.0f - std::exp (-1.0f / (float) (sr * 0.004));
        gateOpen = 0.0f; gateHold = 0; gateHoldLen = (int) (sr * 0.03);
        gateAtt = 1.0f - std::exp (-1.0f / (float) (sr * 0.0006)); gateRel = 1.0f - std::exp (-1.0f / (float) (sr * 0.012));
        swell = 0.0f; swellCoef = 1.0f - std::exp (-1.0f / (float) (sr * 0.08));

        // compressor
        compEnv = 0.0f; compAtt = 1.0f - std::exp (-1.0f / (float) (sr * 0.0008)); compRel = 1.0f - std::exp (-1.0f / (float) (sr * 0.07));
        // radio band: two 2-pole sections each side = 24 dB/oct Butterworth, then a narrow mid bell
        hp1.set (sr, 450.0f, 0.5412f); hp2.set (sr, 450.0f, 1.3066f);
        lp1.set (sr, 3000.0f, 0.5412f); lp2.set (sr, 3000.0f, 1.3066f);
        bell.set (sr, 2000.0f, 2.2f);
        spkLP.set (sr, 3400.0f, 0.8f); spkHP.set (sr, 330.0f, 0.7f); dcBlock.set (sr, 20.0f);
        for (auto* f : { &hp1, &hp2, &lp1, &lp2, &bell, &spkLP, &spkHP }) f->reset();
        crushHold = 0.0f; crushHeld = 0.0f;

        // transmission layer
        for (auto& b : pink) b = 0.0f;
        staticBP.set (sr, 1500.0f, 0.45f); staticBP.reset(); crackle = 0.0f;
        clickPing1.set (sr, 2300.0f, 18.0f); clickPing2.set (sr, 4700.0f, 14.0f); clickPing1.reset(); clickPing2.reset();
        burstBP.set (sr, 2600.0f, 0.5f); burstBP.reset();
        tailBP.set (sr, 2200.0f, 0.7f); tailBP.reset();
        clickEnv = 0.0f; clickDecay = std::exp (-1.0f / (float) (sr * 0.0025));
        burstPos = burstLen = 0; tailPos = tailLen = 0; tailClickAt = -1;

        dropPos = dropLen = 0; dropKind = 0; dropPhase = 0.0f; dropSmooth = 1.0f;
        dropCoef = 1.0f - std::exp (-1.0f / (float) (sr * 0.0015));
        fadeDrift.setup (sr, 0.7f, 0xFADEu);

        // combat ambience
        windLP.set (sr, 380.0f, 0.6f); windLP.reset(); windDrift.setup (sr, 0.18f, 0x3141u); gustDrift.setup (sr, 1.1f, 0x2718u);
        boomLP.set (sr, 600.0f, 0.9f); boomLP.reset(); boomCrackHP.set (sr, 1200.0f, 0.7f); boomCrackHP.reset();
        boomCrack = 0.0f; boomAge = 0; boomGain = 0.0f; boomLen = 1;
        nextBoom = (int) (sr * (1.2 + 1.5 * rng.next()));
        shotLP.set (sr, 2200.0f, 0.8f); shotLP.reset(); shotThumpLP.set (sr, 180.0f, 0.9f); shotThumpLP.reset();
        shotEnv = shotThump = 0.0f; shotsLeft = 0; shotGap = shotTimer = 0; shotGain = 0.0f;
        shotDecay = std::exp (-1.0f / (float) (sr * 0.03)); thumpDecay = std::exp (-1.0f / (float) (sr * 0.06));
        nextVolley = (int) (sr * (0.6 + 1.2 * rng.next()));
        rotorBP.set (sr, 260.0f, 1.4f); rotorBP.reset(); rotorThumpLP.set (sr, 120.0f, 0.9f); rotorThumpLP.reset();
        rotorPhase = 0.0f; whinePhase = 0.0f; heliPos = 0; heliLen = 0; nextHeli = (int) (sr * (4.0 + 6.0 * rng.next()));
        heliRate = 18.0f;
    }

    void snap()
    {
        sSquelch.reset (p.squelch); sCrunch.reset (p.crunch); sStatic.reset (p.statik);
        sCombat.reset (p.combat); sDrop.reset (p.dropout);
    }

    // The Engine's latency changed (Hell Spawn's lookahead switched): keep the key detector aligned.
    // No allocation: prepare() sized the history for up to 1.5 s of extra latency.
    void setLatency (int latencySamples)
    {
        lat = std::max (1, std::min (latencySamples, envHist.size() - 9));
        look = std::min (lat - 1, (int) (sr * 0.028));
    }

    void processBlockStart()
    {
        sSquelch.t = clampf (p.squelch, 0, 1); sCrunch.t = clampf (p.crunch, 0, 1); sStatic.t = clampf (p.statik, 0, 1);
        sCombat.t = clampf (p.combat, 0, 1); sDrop.t = clampf (p.dropout, 0, 1);
    }

    bool isActive() const { return p.on || eng > 1e-5f || tailPos < tailLen; }
    bool isKeyed() const { return keyed; }

    // aheadIn: the Engine's input at this sample (it leads L/R by the plugin latency). L/R: the processed voice, in place.
    void process (float aheadIn, float& L, float& R)
    {
        // the key detector always runs, so the radio keys correctly the moment the section is switched on
        const float a = std::abs (aheadIn);
        keyEnvIn += (a - keyEnvIn) * (a > keyEnvIn ? envAtt : envRel);
        envHist.push (keyEnvIn);

        eng += ((p.on ? p.mix : 0.0f) - eng) * engCoef;
        if (! p.on && eng < 1e-5f && tailPos >= tailLen) { eng = 0.0f; keyed = false; carrier = 0.0f; return; }

        const float sq = sSquelch.next(), cr = sCrunch.next(), st = sStatic.next();
        const float cb = sCombat.next(), dr = sDrop.next();

        // ---------------- keying: look-ahead envelope for the PTT, latency-aligned envelope for the squelch gate
        const float envAhead = envHist.read ((float) (lat - look)); // what the output will be doing ~28 ms from now
        const float envNow = envHist.read ((float) lat + 1.0f);     // what the output is doing now
        const float gateThr = dbToGain (-56.0f + 30.0f * sq);       // -56 .. -26 dBFS
        const float keyThr = gateThr * 0.4f;                          // keys ~8 dB below the squelch
        if (! keyed)
        {
            if (p.on && envAhead > keyThr) keyDown();
        }
        else
        {
            if (envAhead < keyThr * 0.7f) { if (++keyHold > keyHoldLen) keyUp(); }
            else keyHold = 0;
        }
        // the transmitter opens right after the click + noise burst
        const bool txOpen = keyed && burstPos >= burstLen;
        carrier += ((txOpen ? 1.0f : 0.0f) - carrier) * (txOpen ? carAtt : carRel);

        // squelch gate (per word) on the latency-aligned envelope
        if (envNow > gateThr) { gateHold = gateHoldLen; }
        else if (gateHold > 0) --gateHold;
        const float gT = gateHold > 0 ? 1.0f : 0.0f;
        gateOpen += (gT - gateOpen) * (gT > gateOpen ? gateAtt : gateRel);
        swell += (clampf (envNow / (gateThr * 6.0f), 0, 1) - swell) * swellCoef;

        // ---------------- 1. combat ambience, mixed under the voice before the radio
        const float voice = 0.5f * (L + R);
        float x = voice + combatSample (cb);

        // ---------------- 2. aggressive compression (10:1, fast attack) with make-up gain
        {
            const float ax = std::abs (x);
            compEnv += (ax - compEnv) * (ax > compEnv ? compAtt : compRel);
            const float envDb = 20.0f * std::log10 (compEnv + 1e-9f);
            const float thrDb = -30.0f - 8.0f * cr;
            const float over = envDb - thrDb;
            const float grDb = over > 0.0f ? over * (1.0f - 1.0f / 10.0f) : 0.0f;
            const float makeup = -thrDb * 0.62f;
            x *= dbToGain (std::min (makeup - grDb, 24.0f));
        }

        // ---------------- 3. band-pass (24 dB/oct each side) + nasal mid bell
        x = lp2.lp (lp1.lp (hp2.hp (hp1.hp (x))));
        x += (2.5f - 1.0f) / 2.2f * bell.bp (x); // +8 dB narrow bell around 2 kHz (SVF band output peaks at Q)

        // ---------------- 4. overdrive + hard clipping of an overloaded handheld, then its tiny speaker
        {
            const float drive = 1.2f + 9.0f * cr * cr;
            const float pre = x * drive, soft = std::tanh (pre), hard = clampf (pre, -1.0f, 1.0f);
            float y = (soft + (hard - soft) * cr) * 0.6f;   // more CRUNCH = harder, squarer clipping
            // cheap codec: sample-rate + bit reduction creeping in at high crunch
            const float crushAmt = clampf ((cr - 0.55f) / 0.45f, 0, 1);
            if (crushAmt > 0.0f)
            {
                const float holdLen = 1.0f + ((float) sr / 9000.0f - 1.0f) * crushAmt;
                crushHold += 1.0f;
                if (crushHold >= holdLen) { crushHold -= holdLen; const float lv = std::pow (2.0f, 9.0f - 4.0f * crushAmt); crushHeld = std::round (y * lv) / lv; }
                y += (crushHeld - y) * crushAmt;
            }
            x = spkLP.lp (spkHP.hp (y));
        }

        // ---------------- 5. squelch gate
        x *= gateOpen;

        // ---------------- 6b. signal dropouts (only while transmitting)
        x *= dropouts (dr);

        // ---------------- 6a. carrier static: pink noise that swells as the voice drives the transmitter
        float stat = 0.0f;
        {
            const float w = rng.bip();
            pink[0] = 0.99886f * pink[0] + w * 0.0555179f; pink[1] = 0.99332f * pink[1] + w * 0.0750759f;
            pink[2] = 0.96900f * pink[2] + w * 0.1538520f; pink[3] = 0.86650f * pink[3] + w * 0.3104856f;
            pink[4] = 0.55000f * pink[4] + w * 0.5329522f; pink[5] = -0.7616f * pink[5] - w * 0.0168980f;
            float pn = (pink[0] + pink[1] + pink[2] + pink[3] + pink[4] + pink[5] + pink[6] + w * 0.5362f) * 0.11f;
            pink[6] = w * 0.115926f;
            pn = staticBP.bp (pn) * 2.2f;
            if (rng.next() < 0.0004f * (0.3f + st)) crackle = (0.4f + 0.6f * rng.next()) * (rng.next() < 0.5f ? -1.0f : 1.0f);
            crackle *= 0.86f;
            const float interference = dropPos < dropLen ? 1.8f : 1.0f; // static flares when the signal drops
            stat = (pn * (0.035f + 0.11f * swell) * interference + crackle * 0.08f) * st;
        }

        float radio = (x + stat) * carrier;

        // ---------------- PTT click + key-up noise burst (before the first word), squelch tail (after the last)
        radio += transmissionSfx();

        radio = dcBlock.hp (radio);
        if (! std::isfinite (radio)) radio = 0.0f;
        L += (radio - L) * eng;
        R += (radio - R) * eng;
    }

private:
    void keyDown()
    {
        keyed = true; keyHold = 0;
        clickEnv = 1.0f;                                       // the mechanical button
        burstPos = 0; burstLen = (int) (sr * (0.018 + 0.012 * rng.next())); // the brief rush as the carrier comes up
        tailPos = tailLen;                                     // a new key cancels a tail still ringing
    }

    void keyUp()
    {
        keyed = false; keyHold = 0;
        tailPos = 0; tailLen = (int) (sr * (0.13 + 0.07 * rng.next())); // "chhhh"
        tailClickAt = tailLen - (int) (sr * 0.012);                      // "-k"
        dropPos = dropLen = 0;
    }

    float transmissionSfx()
    {
        const bool keySfx = p.ptt == 0, tailSfx = p.ptt <= 1;
        float out = 0.0f;
        // mechanical click: a sharp transient ringing two small resonances
        if (clickEnv > 1e-4f)
        {
            const float n = rng.bip() * clickEnv;
            if (keySfx || tailPos < tailLen) out += (n * 0.35f + clickPing1.bp (n) * (1.6f / 18.0f) + clickPing2.bp (n) * (1.1f / 14.0f)) * 0.6f;
            clickEnv *= clickDecay;
        }
        // white-noise rush right after the button, ahead of the first word
        if (burstPos < burstLen)
        {
            const float t = (float) burstPos / (float) burstLen;
            const float e = std::min (1.0f, t * 12.0f) * (1.0f - t * t);
            if (keySfx) out += burstBP.bp (rng.bip()) * e * 0.55f;
            ++burstPos;
        }
        // squelch tail: a hard burst of white noise that chokes off, ending in the "k" of the receiver muting
        if (tailPos < tailLen)
        {
            const float t = (float) tailPos / (float) tailLen;
            const float e = std::min (1.0f, t * 40.0f) * (t < 0.7f ? 1.0f - 0.35f * t / 0.7f : 0.65f * (1.0f - (t - 0.7f) / 0.3f));
            const float n = rng.bip();
            if (tailSfx) out += (tailBP.bp (n) * 0.9f + n * 0.25f) * e * 0.5f;
            if (tailPos == tailClickAt && tailSfx) clickEnv = 0.7f;
            ++tailPos;
        }
        return out * 0.7f;
    }

    float dropouts (float amt)
    {
        float target = 1.0f;
        if (keyed && amt > 1e-3f)
        {
            if (dropPos >= dropLen)
            {
                // new dropouts arrive at up to ~1.6 per second at full DROPOUT
                if (rng.next() < amt * 1.6f / (float) sr)
                {
                    dropPos = 0; dropLen = (int) (sr * (0.035 + 0.13 * rng.next()));
                    dropKind = (int) (rng.next() * 3.0f); dropPhase = 0.0f; dropRate = 22.0f + 26.0f * rng.next();
                    dropDepth = 0.85f + 0.15f * rng.next();
                }
            }
            if (dropPos < dropLen)
            {
                ++dropPos;
                if (dropKind == 0) target = 1.0f - dropDepth;                    // the signal simply drops out
                else if (dropKind == 1)                                           // stutter: chopped syllable
                {
                    dropPhase += dropRate / (float) sr; if (dropPhase >= 1.0f) dropPhase -= 1.0f;
                    target = dropPhase < 0.5f ? 1.0f : 1.0f - dropDepth;
                }
                else target = 0.25f + 0.75f * std::abs (rng.bip()) * (rng.next() < 0.1f ? 1.0f : 0.3f); // garbled
            }
            // slow fading reception
            target *= 1.0f - 0.35f * amt * std::max (0.0f, fadeDrift.next());
        }
        dropSmooth += (target - dropSmooth) * dropCoef;
        return dropSmooth;
    }

    float combatSample (float amt)
    {
        if (amt < 1e-3f) return 0.0f;
        float out = 0.0f;
        // heavy wind / battlefield roar
        {
            const float gust = 0.5f + 0.5f * windDrift.next() + 0.25f * gustDrift.next();
            out += windLP.lp (rng.bip()) * 0.05f * std::max (0.1f, gust);
        }
        // distant explosions: a crack, then a low boom that rolls off
        if (--nextBoom <= 0)
        {
            boomAge = 0; boomLen = (int) (sr * (1.2 + 1.4 * rng.next())); boomGain = 0.25f + 0.75f * rng.next();
            boomCrack = 1.0f;
            nextBoom = (int) (sr * ((3.0 + 6.0 * rng.next()) * (1.6f - amt)));
        }
        if (boomAge < boomLen)
        {
            const float t = (float) boomAge / (float) boomLen;
            if ((boomAge & 63) == 0) boomLP.set (sr, 900.0f * std::pow (0.12f, t), 0.9f);
            const float e = std::min (1.0f, (float) boomAge / (float) (sr * 0.012)) * std::pow (1.0f - t, 2.2f);
            out += boomLP.lp (rng.bip()) * e * boomGain * 1.4f;
            ++boomAge;
        }
        if (boomCrack > 1e-4f) { out += boomCrackHP.hp (rng.bip()) * boomCrack * boomGain * 0.35f; boomCrack *= std::exp (-1.0f / (float) (sr * 0.008)); }
        // muffled gunfire: single shots and automatic bursts
        if (shotsLeft <= 0 && --nextVolley <= 0)
        {
            const bool automatic = rng.next() < 0.55f;
            shotsLeft = automatic ? 4 + (int) (rng.next() * 10.0f) : 1 + (int) (rng.next() * 3.0f);
            shotGap = automatic ? (int) (sr / (9.0 + 4.0 * rng.next())) : (int) (sr * (0.25 + 0.5 * rng.next()));
            shotTimer = 0; shotGain = 0.12f + 0.4f * rng.next();
            nextVolley = (int) (sr * ((1.2 + 4.0 * rng.next()) * (1.6f - amt)));
        }
        if (shotsLeft > 0 && --shotTimer <= 0)
        {
            shotEnv = shotGain * (0.7f + 0.3f * rng.next()); shotThump = shotEnv;
            shotTimer = shotGap + (int) (rng.bip() * (float) shotGap * 0.12f);
            --shotsLeft;
        }
        if (shotEnv > 1e-4f)
        {
            out += shotLP.lp (rng.bip()) * shotEnv + shotThumpLP.lp (rng.bip()) * shotThump * 2.5f;
            shotEnv *= shotDecay; shotThump *= thumpDecay;
        }
        // helicopter passing over: blade slap + turbine whine, fading in and out
        if (heliPos >= heliLen && --nextHeli <= 0)
        {
            heliPos = 0; heliLen = (int) (sr * (7.0 + 7.0 * rng.next())); heliRate = 16.0f + 6.0f * rng.next();
            nextHeli = (int) (sr * ((14.0 + 20.0 * rng.next()) * (1.6f - amt)));
        }
        if (heliPos < heliLen)
        {
            const float t = (float) heliPos / (float) heliLen;
            const float pass = std::pow (std::sin (kPi * t), 2.0f);
            const float doppler = 1.0f + 0.06f * std::cos (kPi * t);   // approaching, then leaving
            rotorPhase += heliRate * doppler / (float) sr; if (rotorPhase >= 1.0f) rotorPhase -= 1.0f;
            whinePhase += 1150.0f * doppler / (float) sr; if (whinePhase >= 1.0f) whinePhase -= 1.0f;
            const float slap = std::pow (0.5f + 0.5f * std::cos (kTwoPi * rotorPhase), 10.0f);
            const float n = rng.bip();
            out += (rotorBP.bp (n) * 1.6f + rotorThumpLP.lp (n) * 3.0f) * slap * pass * 0.12f
                 + std::sin (kTwoPi * whinePhase) * pass * 0.004f;
            ++heliPos;
        }
        return out * amt * 0.5f;
    }

    double sr = 48000;
    int lat = 1536, look = 1344;
    Rng rng { 0xB00Bu };
    Smooth sSquelch, sCrunch, sStatic, sCombat, sDrop;
    float eng = 0, engCoef = 0.001f;

    // keying
    DelayLine envHist; float keyEnvIn = 0, envAtt = 0.1f, envRel = 0.001f;
    bool keyed = false; int keyHold = 0, keyHoldLen = 1;
    float carrier = 0, carAtt = 0.01f, carRel = 0.01f;
    float gateOpen = 0, gateAtt = 0.1f, gateRel = 0.01f; int gateHold = 0, gateHoldLen = 1;
    float swell = 0, swellCoef = 0.001f;

    // radio
    float compEnv = 0, compAtt = 0.1f, compRel = 0.001f;
    SVF hp1, hp2, lp1, lp2, bell, spkLP, spkHP; OnePole dcBlock;
    float crushHold = 0, crushHeld = 0;

    // transmission layer
    std::array<float, 7> pink {};
    SVF staticBP, clickPing1, clickPing2, burstBP, tailBP;
    float crackle = 0, clickEnv = 0, clickDecay = 0.99f;
    int burstPos = 0, burstLen = 0, tailPos = 0, tailLen = 0, tailClickAt = -1;
    int dropPos = 0, dropLen = 0, dropKind = 0; float dropPhase = 0, dropRate = 30, dropDepth = 1, dropSmooth = 1, dropCoef = 0.01f;
    Drift fadeDrift;

    // combat
    SVF windLP, boomLP, boomCrackHP, shotLP, shotThumpLP, rotorBP, rotorThumpLP;
    Drift windDrift, gustDrift;
    float boomCrack = 0, boomGain = 0; int boomAge = 0, boomLen = 1, nextBoom = 1;
    float shotEnv = 0, shotThump = 0, shotGain = 0, shotDecay = 0.99f, thumpDecay = 0.99f; int shotsLeft = 0, shotGap = 1, shotTimer = 0, nextVolley = 1;
    float rotorPhase = 0, whinePhase = 0, heliRate = 18; int heliPos = 0, heliLen = 0, nextHeli = 1;
};
