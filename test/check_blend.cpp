// Offline test for the BLEND faders: moving any fader (or its ON switch) must not click, every blend must stay finite
// and at a sane level, and settings from before 2.0 must load at 100% or 0%.
#include "Presets.h"
#include <cstdio>
#include <map>
#include <string>
using namespace poss;

int main()
{
    const int sr = 48000, block = 256; bool ok = true;
    struct S { const char* name; float Params::* mix; } sounds[] = {
        { "demon", &Params::demonMix }, { "legion", &Params::legionMix }, { "castrato", &Params::castratoMix }, { "hell spawn", &Params::hellSpawnMix },
        { "war zone", &Params::warZoneMix }, { "tongues", &Params::tonguesMix }, { "banshee", &Params::bansheeMix }, { "swarm", &Params::swarmMix } };
    for (auto& s : sounds)
    {
        Engine e; auto& p = e.params;
        p.growl = 0.45f; p.rasp = 0.35f; p.spirits = 0.3f; p.legion = 0.7f; p.castratoOn = p.hellSpawnOn = p.warZoneOn = 1; p.hellSpawnSwell = 1;
        p.castratoScratch = 0; p.castratoHiss = 0; p.warZonePtt = 2; p.warZoneCombat = 0; p.warZoneStatic = 0; p.warZoneDropout = 0; // their own clicks aren't ours
        p.demonMix = p.legionMix = p.castratoMix = p.hellSpawnMix = p.warZoneMix = p.tonguesMix = p.bansheeMix = p.swarmMix = 0;
        e.prepare (sr, block); e.snapSmoothers();
        std::vector<float> L, R; std::vector<size_t> moves; Rng rng (99);
        float ph = 0;
        for (int b = 0; b < 1500; ++b)
        {
            if (b > 200 && b % 90 == 0) { p.*(s.mix) = (b / 90) % 2 ? 1.0f : ((b / 180) % 2 ? 0.5f : 0.0f); moves.push_back (L.size()); }
            float l[block], r[block];
            for (int i = 0; i < block; ++i) { ph += 150.0f / (float) sr; if (ph > 1) ph -= 1; l[i] = r[i] = 0.25f * std::sin (kTwoPi * ph) + 0.08f * std::sin (kTwoPi * 3 * ph); }
            e.process (l, r, block);
            L.insert (L.end(), l, l + block); R.insert (R.end(), r, r + block);
        }
        auto step = [&] (size_t a, size_t z) { float m = 0; for (size_t i = std::max<size_t> (a, 2); i < std::min (z, L.size()); ++i) m = std::max ({ m, std::abs (L[i] - 2 * L[i - 1] + L[i - 2]), std::abs (R[i] - 2 * R[i - 1] + R[i - 2]) }); return m; };
        float steady = 0, moving = 0, peak = 0; bool finite = true;
        for (size_t k = 0; k < moves.size(); ++k)
        {
            moving = std::max (moving, step (moves[k], moves[k] + 9600));
            steady = std::max (steady, step (moves[k] + 13000, moves[k] + 23000));
        }
        for (size_t i = 0; i < L.size(); ++i) { finite = finite && std::isfinite (L[i]) && std::isfinite (R[i]); peak = std::max ({ peak, std::abs (L[i]), std::abs (R[i]) }); }
        const bool good = finite && peak < 1.25f && moving < std::max (0.03f, 2.5f * steady);
        ok &= good;
        std::printf ("%-11s roughest sample while moving %.4f, steady %.4f, peak %.2f  %s\n", s.name, moving, steady, peak, good ? "ok" : "FAIL");
    }
    {
        std::map<std::string, float> m { { "rasp", 0.2f }, { "castratoOn", 1.0f }, { "warZoneOn", 0.0f }, { "legion", 0.0f } };
        addBlendToOldSettings (m);
        const bool good = m["demonMix"] == 1.0f && m["growl"] == 0.0f && m["castratoMix"] == 1.0f && m["warZoneMix"] == 0.0f && m["warZoneOn"] == 1.0f
                          && m["legionMix"] == 0.0f && m.find ("legion") == m.end();
        auto again = m; addBlendToOldSettings (again);
        ok &= good && again == m;
        std::printf ("old settings: %s\n", good && again == m ? "ok" : "FAIL");
    }
    std::printf ("%s\n", ok ? "ALL OK" : "SOME CHECKS FAILED");
    return ok ? 0 : 1;
}
