// LEGION: a chanting choir of the damned, built from one voice.
//
// Modelled on a low Latin demon-chant reference (analysed offline, see the PR notes):
//   * low male register around 80-100 Hz, a narrow, almost monotone chant
//   * every harmonic smeared by roughly +/-25 cents: many singers, never exactly in tune
//   * a quieter choir an octave underneath, plus a voice a fifth above (parallel "organum")
//   * dark: most of the energy below 1 kHz, steep roll-off above
//   * wide in the mids and highs, but the low end stays in the middle
//   * singers enter a little late and swell independently
//
// Each singer is a two-grain delay-line pitch shifter with a fixed detune, a slow pitch
// and loudness drift, its own entry delay, tone and place in the stereo field.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace poss
{
class LegionChoir
{
public:
    static constexpr int kVoices = 8;

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        line.prepare ((int) (sr * 0.24f));
        for (int v = 0; v < kVoices; ++v)
        {
            const auto& d = kTable[(size_t) v];
            auto& s = st[(size_t) v];
            s.phase = 0.37f * (float) v - std::floor (0.37f * (float) v);
            s.win = d.winMs * 0.001f * sr;
            s.tone.set (sampleRate, d.toneHz);
            s.tone.z = 0;
            s.pitchDrift.setup (sampleRate, 0.13f + 0.047f * (float) v, 0x6A09u + (uint32_t) v * 7919u);
            s.ampDrift.setup (sampleRate, 0.21f + 0.061f * (float) v, 0xBB67u + (uint32_t) v * 104729u);
        }
        sideHP.set (sampleRate, 220.0f); sideHP.z = 0;
    }

    void clear() { line.clear(); }

    // Feed every sample (keeps the history ready). Returns false when Legion is off.
    // voices: 0..1 (crowd size, then the low choir comes in), spread: 0..1 (detune, timing, width)
    inline bool process (float in, float voices, float spread, float& outL, float& outR)
    {
        line.push (in);
        if (voices <= 1e-4f) return false;

        const float detuneScale = 0.4f + 1.25f * spread;       // ~ +/-12 .. +/-50 cents across the crowd
        const float driftCents = 4.0f + 8.0f * spread;         // nobody holds the note perfectly
        const float lagScale = 0.5f + 1.0f * spread;           // late, ragged entries
        const float width = 0.3f + 0.7f * spread;
        float accL = 0, accR = 0, power = 0;
        for (int v = 0; v < kVoices; ++v)
        {
            const auto& d = kTable[(size_t) v];
            auto& s = st[(size_t) v];
            const float pd = s.pitchDrift.next(), ad = s.ampDrift.next();
            const float enter = clampf ((voices - d.enter) / 0.22f, 0.0f, 1.0f);
            if (enter <= 0.0f) continue;

            const float cents = d.cents * detuneScale + pd * driftCents;
            const float ratio = d.ratio * (1.0f + 0.000577623f * cents); // 2^(c/1200), linearised
            s.phase += (1.0f - ratio) / s.win;
            s.phase -= std::floor (s.phase);
            const float base = 2.0f + d.lagMs * 0.001f * sr * lagScale;
            const float w1 = 0.5f - 0.5f * std::cos (kTwoPi * s.phase);
            float ph2 = s.phase + 0.5f; if (ph2 >= 1.0f) ph2 -= 1.0f;
            const float y = line.read (base + s.phase * s.win) * w1 + line.read (base + ph2 * s.win) * (1.0f - w1);

            const float g = d.gain * enter * (1.0f + 0.28f * ad);
            power += d.gain * d.gain * enter * enter;
            const float t = s.tone.lp (y) * g;
            const float pan = d.pan * width;
            accL += t * (0.5f - 0.5f * pan);
            accR += t * (0.5f + 0.5f * pan);
        }
        // keep the low end in the middle (like the reference: side sits ~11 dB under mid below 200 Hz)
        // roughly constant choir loudness however many singers are in (they add up incoherently)
        // (2.37 = measured make-up so the choir alone is as loud as the voice going in, summed to mono)
        const float norm = 2.37f / std::sqrt (std::max (power, 0.5f));
        const float mid = 0.5f * (accL + accR) * norm, side = sideHP.hp (0.5f * (accL - accR)) * norm;
        outL = mid + side; outR = mid - side;
        return true;
    }

private:
    struct Voice { float ratio, cents, lagMs, pan, gain, toneHz, winMs, enter; };
    // ratio: 1 = unison, 0.5 = octave down, 1.4983 = a fifth above (parallel organum). cents at Spread = 0.48 (Spread 1 = x1.65).
    // enter: Voices knob position where this singer starts to fade in.
    static constexpr std::array<Voice, kVoices> kTable { {
        {     1.0f,   -24.0f,    14.0f,   -0.55f,    1.00f,  3600.0f,    34.0f,    0.00f },
        {     1.0f,    19.0f,    23.0f,    0.65f,    1.00f,  3300.0f,    38.0f,    0.00f },
        {     1.0f,    -9.0f,    31.0f,    1.00f,    0.90f,  3000.0f,    36.0f,    0.12f },
        {     1.0f,    31.0f,    41.0f,   -1.00f,    0.90f,  2700.0f,    41.0f,    0.20f },
        {     1.0f,     6.0f,    52.0f,   -0.25f,    0.80f,  2500.0f,    32.0f,    0.28f },
        {     0.5f,   -12.0f,    27.0f,   -0.55f,    0.75f,  1600.0f,    50.0f,    0.38f },
        {     0.5f,    14.0f,    37.0f,    0.60f,    0.70f,  1500.0f,    55.0f,    0.52f },
        {  1.4983f,     8.0f,    46.0f,    0.20f,    0.55f,  2600.0f,    28.0f,    0.66f },
    } };

    struct State { float phase = 0, win = 2400; OnePole tone; Drift pitchDrift, ampDrift; };
    float sr = 48000;
    DelayLine line;
    std::array<State, kVoices> st;
    OnePole sideHP;
};
} // namespace poss
