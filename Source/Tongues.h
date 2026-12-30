// TONGUES: speaking in tongues (included by PossessedEngine.h, uses its building blocks).
//
// The voice is cut into its own syllables as you sing; the most recent ones are kept and spoken back in the wrong
// order, some of them backwards. It follows your level, so it talks when you talk and stops when you stop.
//   SCRAMBLE  how far back it reaches for a syllable, and how uneven the timing, pitch and position get
//   REVERSE   how many syllables come out backwards
//   SPEED     syllables per second
#pragma once
// (no namespace here: this is included inside namespace poss)

class Tongues
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        buf.prepare ((int) (sr * 4.0f));
        maxAge = (int64_t) (sr * 3.4f);
        fastAtt = coef (0.004f); fastRel = coef (0.045f); slowC = coef (0.4f);
        folAtt = coef (0.012f); folRel = coef (0.16f);
        now = 0; env = slow = follow = 0; open = false; numSegs = 0; head = 0;
        for (auto& g : grains) g = {};
        countdown = 0;
    }

    // Feed every sample (keeps the syllables ready). amount 0 = off.
    inline void process (float in, float amount, float scramble, float reverse, float speed, float& outL, float& outR)
    {
        outL = outR = 0.0f;
        buf.push (in); ++now;
        const float a = std::abs (in);
        env += (a - env) * (a > env ? fastAtt : fastRel);
        slow += (a - slow) * slowC;
        follow += (a - follow) * (a > follow ? folAtt : folRel);
        findSyllables();
        if (amount <= 1e-4f) { for (auto& g : grains) g.on = false; countdown = 0; return; }

        if (--countdown <= 0) startGrain (scramble, reverse, clampf (speed, 1.0f, 30.0f));
        for (auto& g : grains)
        {
            if (! g.on) continue;
            const float t = g.t, fade = xfade();
            const float w = std::min (1.0f, std::min (t, g.len - t) / fade);
            const double pos = g.rev ? g.start + (double) ((g.len - t) * g.rate) : g.start + (double) (t * g.rate);
            const float d = (float) ((double) now - pos);
            if (d >= 2.0f && d < sr * 3.9f)
            {
                const float y = buf.read (d) * (0.5f - 0.5f * std::cos (kPi * std::max (0.0f, w))) * clampf (follow / g.level, 0.0f, 3.0f);
                outL += y * (1.0f - std::max (0.0f, g.pan)); outR += y * (1.0f + std::min (0.0f, g.pan));
            }
            if ((g.t += 1.0f) >= g.len) g.on = false;
        }
    }

private:
    struct Seg { int64_t start = 0; int len = 0; float level = 0.1f; };
    struct Grain { bool on = false, rev = false; double start = 0; float len = 1, t = 0, rate = 1, level = 0.1f, pan = 0; };
    float coef (float seconds) const { return 1.0f - std::exp (-1.0f / (sr * seconds)); }
    float xfade() const { return sr * 0.012f; }

    // a syllable runs from where the level rises to where it falls away again (long notes are cut at 0.35 s)
    void findSyllables()
    {
        if (! open)
        {
            if (env > std::max (0.0015f, 0.6f * slow)) { open = true; segStart = now; segPeak = env; segSum = 0; }
            return;
        }
        segPeak = std::max (segPeak, env); segSum += follow;
        const int len = (int) (now - segStart);
        if (env > 0.4f * segPeak && len < (int) (sr * 0.35f)) return;
        open = false;
        if (len < (int) (sr * 0.05f)) return;
        segs[(size_t) head] = { segStart - (int64_t) (sr * 0.006f), len, std::max (1.0e-3f, segSum / (float) len) };
        head = (head + 1) % kSegs; numSegs = std::min (kSegs, numSegs + 1);
    }

    void startGrain (float scramble, float reverse, float speed)
    {
        countdown = (int) (sr * 0.01f); // look again in 10 ms if there's nothing to say
        if (numSegs == 0 || follow < 1.0e-3f) return;
        const int back = std::min (numSegs - 1, (int) (rng.next() * (1.0f + scramble * (float) (kSegs - 1))));
        Seg s = segs[(size_t) ((head - 1 - back + 2 * kSegs) % kSegs)];
        if (now - s.start > maxAge) s = segs[(size_t) ((head - 1 + kSegs) % kSegs)];
        if (now - s.start > maxAge) return;
        for (auto& g : grains)
        {
            if (g.on) continue;
            g.on = true; g.t = 0; g.rev = rng.next() < reverse;
            g.rate = 1.0f + 0.09f * scramble * rng.bip();
            const float want = sr / speed * (1.0f + 0.35f * scramble * rng.bip());
            g.len = std::max (3.0f * xfade(), std::min (want, (float) s.len / g.rate));
            g.start = (double) s.start; g.level = s.level; g.pan = 0.55f * scramble * rng.bip();
            countdown = std::max (1, (int) (g.len - xfade()));
            return;
        }
    }

    static constexpr int kSegs = 9;
    float sr = 48000;
    DelayLine buf; Rng rng { 0x70466E5u };
    int64_t now = 0, segStart = 0, maxAge = 1;
    float env = 0, slow = 0, follow = 0, segPeak = 0, segSum = 0;
    float fastAtt = 0.01f, fastRel = 0.001f, slowC = 0.0001f, folAtt = 0.001f, folRel = 0.0001f;
    bool open = false; int numSegs = 0, head = 0, countdown = 0;
    std::array<Seg, kSegs> segs {};
    std::array<Grain, 3> grains {};
};
