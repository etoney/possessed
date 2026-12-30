// Factory presets and parameter-ID mapping (shared by the plugin and the offline tests).
#pragma once
#include "PossessedEngine.h"
#include <cstring>
#include <utility>
#include <vector>

namespace poss
{
// Every factory preset is built on one of the SOUNDS (the voice characters at the top of the plugin);
// `sound` is the group it's listed under in the preset menu ("" = Init).
struct Preset { const char* name; const char* sound; std::vector<std::pair<const char*, float>> values; };

// { id, value } pairs applied over the defaults. Choice params use their index.
inline const std::vector<Preset>& factoryPresets()
{
    // distType: 0 Tube, 1 Fuzz, 2 Bitcrush, 3 Radio, 4 Saturate | filterType: 0 Off, 1 LP, 2 BP, 3 HP
    // delayType: 0 Digital, 1 Ping-Pong, 2 Analog, 3 Tape | castratoOn, hellSpawnOn, warZoneOn: 0 off, 1 on
    // hellSpawnSwell: 0 Lookahead, 1 Live | warZonePtt: 0 Click + Tail, 1 Tail Only, 2 Off
    // reverbType: 0 Classic, 1 Cathedral, 2 Crypt, 3 Iron Plate, 4 Sewer Pipe, 5 Coffin | reverbReverse: 0 off, 1 on (adds 1.2 s latency)
    static const std::vector<Preset> p {
        { "Init (Clean)", "", {} },

        // ---- DEMON: growl (sub-octaves), rasp (vocal fry) and spirits (whispering, muttering ghosts)
        // Demon: voiced on a demon-spirit reference (breathy, pitch smeared by whispering, muttering voices
        // panned wide, a low rumble underneath and a long fading tail)
        { "Demon", "DEMON", { { "outputDb", -3.1f }, { "pitch", -10 }, { "formant", -5 }, { "whisper", 0.15f },
                     { "layerPitch", -19 }, { "layerFormant", -7 }, { "layerLevel", 0.35f },
                     { "growl", 0.45f }, { "rasp", 0.35f }, { "spirits", 0.7f }, { "distType", 4 }, { "distDrive", 0.35f },
                     { "filterType", 1 }, { "cutoff", 7500 }, { "resonance", 0.1f },
                     { "reverbMix", 0.3f }, { "reverbSize", 0.75f } } },
        { "Hellhound", "DEMON", { { "outputDb", -5.0f }, { "pitch", -14 }, { "formant", -7 }, { "growl", 0.9f }, { "rasp", 0.5f }, { "spirits", 0.15f },
                         { "distType", 1 }, { "distDrive", 0.3f }, { "filterType", 1 }, { "cutoff", 4000 }, { "resonance", 0.2f },
                         { "reverbMix", 0.15f }, { "reverbSize", 0.4f }, { "mix", 0.85f } } },
        { "Possessed", "DEMON", { { "outputDb", 0.0f }, { "pitch", -7 }, { "formant", -3 }, { "layerPitch", 5 }, { "layerFormant", 2 }, { "layerLevel", 0.4f },
                         { "growl", 0.35f }, { "rasp", 0.3f }, { "spirits", 0.3f }, { "ringMix", 0.1f }, { "ringFreq", 47 },
                         { "distType", 4 }, { "distDrive", 0.4f }, { "wobble", 0.15f }, { "reverbMix", 0.2f } } },
        { "Behind You", "DEMON", { { "outputDb", -6.0f }, { "whisper", 0.75f }, { "formant", 1 }, { "spirits", 0.6f }, { "rasp", 0.15f },
                          { "distType", 4 }, { "distDrive", 0.25f }, { "filterType", 3 }, { "cutoff", 250 }, { "resonance", 0.1f },
                          { "reverbMix", 0.12f }, { "reverbSize", 0.3f }, { "reverbType", 2 } } },
        { "The Haunting", "DEMON", { { "outputDb", 4.0f }, { "pitch", -2 }, { "formant", -1 }, { "whisper", 0.3f }, { "spirits", 0.4f },
                            { "layerPitch", 12 }, { "layerFormant", 3 }, { "layerLevel", 0.2f }, { "filterType", 1 }, { "cutoff", 6500 }, { "resonance", 0.15f },
                            { "wobble", 0.3f }, { "reverseMix", 0.25f }, { "reverseLength", 0.8f },
                            { "delayType", 3 }, { "delayMix", 0.2f }, { "delayTime", 600 }, { "delayFeedback", 0.45f },
                            { "reverbMix", 0.4f }, { "reverbSize", 0.85f }, { "mix", 0.8f } } },
        { "Old Witch", "DEMON", { { "outputDb", -3.2f }, { "pitch", 4 }, { "formant", 1 }, { "rasp", 0.7f }, { "spirits", 0.2f }, { "wobble", 0.25f },
                         { "distType", 4 }, { "distDrive", 0.3f }, { "delayType", 2 }, { "delayMix", 0.12f }, { "delayTime", 260 },
                         { "delayFeedback", 0.3f }, { "reverbMix", 0.25f }, { "reverbSize", 0.5f }, { "reverbType", 2 } } },
        { "Wendigo", "DEMON", { { "outputDb", -4.0f }, { "pitch", -3 }, { "formant", 4 }, { "rasp", 0.5f }, { "growl", 0.2f }, { "wobble", 0.3f },
                       { "layerPitch", 12 }, { "layerFormant", 6 }, { "layerLevel", 0.2f }, { "distType", 0 }, { "distDrive", 0.3f },
                       { "delayType", 3 }, { "delayMix", 0.15f }, { "delayTime", 430 }, { "delayFeedback", 0.35f },
                       { "reverbMix", 0.3f }, { "reverbSize", 0.7f } } },
        // Pure Evil (Emil's own preset, first saved in 1.2.0): an octave-down whisper with a demon voice two octaves up,
        // squeezed through a band-pass and thrown into BACKWARDS ECHO and a long ping-pong. New controls stay at their defaults.
        { "Pure Evil", "DEMON", { { "outputDb", 6.0f }, { "pitch", -12.2f }, { "formant", -12 }, { "whisper", 1.0f },
                         { "layerPitch", 24 }, { "layerFormant", -12 }, { "layerLevel", 1.0f },
                         { "filterType", 2 }, { "cutoff", 2000 }, { "resonance", 0.2f },
                         { "reverseMix", 1.0f }, { "reverseLength", 1.17f },
                         { "delayType", 1 }, { "delayMix", 0.32f }, { "delayTime", 350 }, { "delayFeedback", 0.81f } } },

        // ---- LEGION: the chanting choir (voices = how many, spread = how far they drift)
        // Legion: modelled on a low Latin demon-chant choir (~90 Hz, dark, ~4.6 s cathedral tail)
        { "Legion", "LEGION", { { "outputDb", -3.5f }, { "pitch", -5 }, { "formant", -2 }, { "layerPitch", -12 }, { "layerFormant", -4 }, { "layerLevel", 0.3f },
                      { "legion", 1.0f }, { "legionSpread", 0.6f }, { "growl", 0.15f }, { "distType", 4 }, { "distDrive", 0.3f },
                      { "filterType", 1 }, { "cutoff", 3800 }, { "resonance", 0.1f },
                      { "reverbMix", 0.38f }, { "reverbSize", 0.65f }, { "mix", 0.9f } } },
        { "Cult Chant", "LEGION", { { "outputDb", -1.3f }, { "pitch", -5 }, { "formant", -2.5f }, { "layerPitch", -12 }, { "layerFormant", -5 }, { "layerLevel", 0.45f },
                          { "legion", 0.85f }, { "legionSpread", 0.4f }, { "distType", 4 }, { "distDrive", 0.25f },
                          { "delayType", 2 }, { "delayMix", 0.2f }, { "delayTime", 500 }, { "delayFeedback", 0.35f },
                          { "reverbMix", 0.4f }, { "reverbSize", 0.85f }, { "mix", 0.75f }, { "reverbType", 1 } } },
        { "The Entity", "LEGION", { { "outputDb", 3.0f }, { "pitch", -6 }, { "formant", 3 }, { "legion", 0.55f }, { "legionSpread", 0.3f },
                          { "ringMix", 0.28f }, { "ringFreq", 31 }, { "distType", 2 }, { "distDrive", 0.25f },
                          { "delayType", 0 }, { "delayMix", 0.18f }, { "delayTime", 180 }, { "delayFeedback", 0.45f }, { "reverbMix", 0.2f }, { "mix", 0.9f } } },
        { "The Drowned", "LEGION", { { "outputDb", 0.0f }, { "pitch", -2 }, { "formant", -2 }, { "legion", 0.45f }, { "legionSpread", 0.7f },
                           { "filterType", 1 }, { "cutoff", 900 }, { "resonance", 0.55f }, { "wobble", 0.7f },
                           { "delayType", 2 }, { "delayMix", 0.2f }, { "delayTime", 240 }, { "delayFeedback", 0.45f },
                           { "reverbMix", 0.35f }, { "reverbSize", 0.7f }, { "lofi", 0.1f }, { "reverbType", 4 } } },

        // the chant swells up out of the dark before every word: Legion's choir with the cathedral played backwards
        { "The Summoning", "LEGION", { { "outputDb", -1.8f }, { "pitch", -5 }, { "formant", -2.5f }, { "layerPitch", -12 }, { "layerFormant", -5 }, { "layerLevel", 0.35f },
                             { "legion", 0.8f }, { "legionSpread", 0.5f }, { "distType", 4 }, { "distDrive", 0.25f },
                             { "filterType", 1 }, { "cutoff", 4500 }, { "resonance", 0.1f },
                             { "reverbType", 1 }, { "reverbReverse", 1 }, { "reverbMix", 0.5f }, { "reverbSize", 0.8f }, { "mix", 0.9f } } },

        // ---- CASTRATO: the voice on an old gramophone record, pitched up and haunting
        { "Castrato", "CASTRATO", { { "outputDb", -1.0f }, { "castratoOn", 1 }, { "castratoShift", 7 }, { "castratoHalo", 0.5f }, { "castratoHorn", 0.7f },
                        { "castratoScratch", 0.4f }, { "castratoHiss", 0.35f }, { "castratoWow", 0.3f } } },
        { "Gramophone Seraph", "CASTRATO", { { "outputDb", -1.5f }, { "castratoOn", 1 }, { "castratoShift", 12 }, { "formant", -1.5f }, { "castratoHalo", 0.8f }, { "castratoHorn", 0.9f },
                                 { "castratoScratch", 0.6f }, { "castratoHiss", 0.5f }, { "castratoWow", 0.45f }, { "wobble", 0.08f } } },
        // a drowned choirboy singing from the bottom of the lake: clean record, all halo and space
        { "Siren of the Dead", "CASTRATO", { { "outputDb", 2.0f }, { "castratoOn", 1 }, { "castratoShift", 12 }, { "castratoHalo", 0.85f }, { "castratoHorn", 0.25f },
                                 { "castratoScratch", 0.1f }, { "castratoHiss", 0.1f }, { "castratoWow", 0.35f }, { "formant", 2 },
                                 { "wobble", 0.3f }, { "reverseMix", 0.2f }, { "delayType", 3 }, { "delayMix", 0.2f }, { "delayTime", 520 }, { "delayFeedback", 0.5f },
                                 { "reverbMix", 0.5f }, { "reverbSize", 0.9f }, { "mix", 0.8f } } },
        // a voice on a worn wax cylinder found in the attic: no pitch-up, just the decay
        { "Found Footage", "CASTRATO", { { "outputDb", -2.6f }, { "castratoOn", 1 }, { "castratoShift", 0 }, { "castratoHalo", 0.0f }, { "castratoHorn", 0.6f },
                             { "castratoScratch", 0.7f }, { "castratoHiss", 0.6f }, { "castratoWow", 0.55f },
                             { "lofi", 0.35f }, { "lofiNoise", 0.2f }, { "distType", 4 }, { "distDrive", 0.3f },
                             { "reverbMix", 0.12f }, { "reverbSize", 0.35f } } },

        // ---- HELL SPAWN: a possessed child (child lead, demon twin an octave down, whisper air, poltergeist swell, dark tails)
        // Hell Spawn: everything lives in the HELL SPAWN section (switched on at its default settings): CHILD lifts the singer
        // toward a child's pitch and throat (pull it to 0 for a real child), DEMON is the sub-harmonic layer, AIR the wide
        // whisper, POLTERGEIST the reverse-reverb swell, DARK the subterranean tails.
        { "Hell Spawn", "HELL SPAWN", { { "outputDb", 2.0f }, { "hellSpawnOn", 1 }, { "reverbMix", 0.22f }, { "reverbSize", 0.7f } } },
        // a little girl singing in a broken music box: mostly child, only a hint of what's underneath
        { "Lizzy's Playhouse", "HELL SPAWN", { { "outputDb", 0.0f }, { "hellSpawnOn", 1 }, { "pitch", 3 }, { "hellSpawnChild", 8 }, { "hellSpawnDemon", 0.15f },
                                 { "hellSpawnAir", 0.4f }, { "hellSpawnPoltergeist", 0.3f }, { "hellSpawnDark", 0.3f },
                                 { "wobble", 0.2f }, { "distType", 4 }, { "distDrive", 0.2f },
                                 { "delayType", 3 }, { "delayMix", 0.14f }, { "delayTime", 380 }, { "delayFeedback", 0.3f },
                                 { "reverbMix", 0.22f }, { "reverbSize", 0.4f }, { "lofi", 0.35f }, { "lofiNoise", 0.15f } } },
        // the doll on the knee: a tiny boxed-in throat, with the demon working the strings
        { "Ventriloquist Dummy", "HELL SPAWN", { { "outputDb", 8.5f }, { "hellSpawnOn", 1 }, { "pitch", 0 }, { "formant", 5 }, { "hellSpawnChild", 4 },
                                   { "hellSpawnDemon", 0.3f }, { "hellSpawnAir", 0.2f }, { "hellSpawnPoltergeist", 0.2f }, { "hellSpawnDark", 0.2f },
                                   { "filterType", 2 }, { "cutoff", 1700 }, { "resonance", 0.25f }, { "distType", 4 }, { "distDrive", 0.25f }, { "wobble", 0.1f },
                                   { "delayType", 0 }, { "delayMix", 0.12f }, { "delayTime", 90 }, { "delayFeedback", 0.1f },
                                   { "reverbMix", 0.2f }, { "reverbSize", 0.3f }, { "reverbType", 5 } } },

        // ---- WAR ZONE: a voice on a battlefield field radio (PTT clicks, squelch, static, combat under the voice)
        { "War Zone", "WAR ZONE", { { "outputDb", 0.7f }, { "warZoneOn", 1 }, { "warZoneSquelch", 0.5f }, { "warZoneCrunch", 0.55f },
                        { "warZoneStatic", 0.4f }, { "warZoneCombat", 0.5f }, { "warZoneDropout", 0.25f }, { "warZonePtt", 0 } } },
        // the last call from a unit that's being overrun: shouting into a dying handset with the battle right on top of it
        { "Last Transmission", "WAR ZONE", { { "outputDb", -2.9f }, { "warZoneOn", 1 }, { "warZoneSquelch", 0.55f }, { "warZoneCrunch", 0.75f },
                                 { "warZoneStatic", 0.5f }, { "warZoneCombat", 0.85f }, { "warZoneDropout", 0.45f }, { "warZonePtt", 0 },
                                 { "pitch", -1 }, { "rasp", 0.15f }, { "reverbMix", 0.1f }, { "reverbSize", 0.3f } } },
        // a dead station that still picks up voices: no battle, just static, fading reception and ghostly repeats
        { "Static From Beyond", "WAR ZONE", { { "outputDb", 3.0f }, { "warZoneOn", 1 }, { "warZoneSquelch", 0.4f }, { "warZoneCrunch", 0.4f },
                                  { "warZoneStatic", 0.8f }, { "warZoneCombat", 0.0f }, { "warZoneDropout", 0.55f }, { "warZonePtt", 1 },
                                  { "pitch", -3 }, { "formant", -1 }, { "wobble", 0.35f }, { "spirits", 0.2f },
                                  { "delayType", 3 }, { "delayMix", 0.2f }, { "delayTime", 300 }, { "delayFeedback", 0.35f },
                                  { "reverbMix", 0.25f }, { "mix", 0.9f } } },

        // ---- TONGUES: your own syllables, shuffled and reversed (some of the plain voice stays in so words surface through it)
        { "Tongues", "TONGUES", { { "outputDb", 0.3f }, { "tonguesMix", 0.7f }, { "tonguesScramble", 0.6f }, { "tonguesReverse", 0.4f }, { "tonguesSpeed", 7 },
                       { "pitch", -2 }, { "distType", 4 }, { "distDrive", 0.2f }, { "reverbType", 2 }, { "reverbMix", 0.22f }, { "reverbSize", 0.5f } } },
        // two voices fighting over one throat: the demon speaks, something else babbles underneath
        { "Exorcism", "TONGUES", { { "outputDb", -2.2f }, { "tonguesMix", 0.45f }, { "tonguesScramble", 0.85f }, { "tonguesReverse", 0.6f }, { "tonguesSpeed", 9 },
                        { "demonMix", 0.75f }, { "growl", 0.5f }, { "rasp", 0.35f }, { "spirits", 0.35f }, { "pitch", -5 }, { "formant", -2 },
                        { "distType", 4 }, { "distDrive", 0.3f }, { "reverbType", 1 }, { "reverbMix", 0.2f }, { "reverbSize", 0.5f } } },

        // ---- BANSHEE: a shriek climbing out of the loud notes
        { "Banshee", "BANSHEE", { { "outputDb", 1.7f }, { "bansheeMix", 0.65f }, { "bansheeWail", 0.65f }, { "bansheeShriek", 0.45f }, { "bansheeTremble", 0.3f },
                       { "reverbMix", 0.25f }, { "reverbSize", 0.7f } } },
        // mourning on an old record while the shriek builds behind it
        { "Widow's Wail", "BANSHEE", { { "outputDb", 4.7f }, { "bansheeMix", 0.5f }, { "bansheeWail", 0.4f }, { "bansheeShriek", 0.2f }, { "bansheeTremble", 0.65f },
                            { "castratoOn", 1 }, { "castratoMix", 0.45f }, { "castratoShift", 7 }, { "castratoHalo", 0.6f }, { "castratoHorn", 0.5f }, { "castratoScratch", 0.2f },
                            { "castratoHiss", 0.2f }, { "castratoWow", 0.4f }, { "reverbMix", 0.3f }, { "reverbSize", 0.8f } } },

        // ---- SWARM: the voice made out of insects
        { "Swarm", "SWARM", { { "outputDb", 0.7f }, { "swarmMix", 0.75f }, { "swarmDensity", 0.7f }, { "swarmBuzz", 0.5f }, { "swarmScatter", 0.4f },
                     { "reverbMix", 0.12f }, { "reverbSize", 0.4f } } },
        { "Beelzebub", "SWARM", { { "outputDb", -3.9f }, { "swarmMix", 0.55f }, { "swarmDensity", 1.0f }, { "swarmBuzz", 0.7f }, { "swarmScatter", 0.55f },
                         { "demonMix", 0.8f }, { "growl", 0.55f }, { "rasp", 0.3f }, { "spirits", 0.15f }, { "pitch", -9 }, { "formant", -4 },
                         { "distType", 4 }, { "distDrive", 0.3f }, { "reverbType", 1 }, { "reverbMix", 0.2f }, { "reverbSize", 0.6f } } },

        // ---- BLENDS: several sounds at once, set with the faders
        { "Unholy Choir", "BLENDS", { { "outputDb", 4.1f }, { "legionMix", 0.75f }, { "legion", 0.75f }, { "legionSpread", 0.55f },
                            { "demonMix", 0.5f }, { "growl", 0.4f }, { "rasp", 0.25f }, { "spirits", 0.4f },
                            { "castratoOn", 1 }, { "castratoMix", 0.35f }, { "castratoShift", 12 }, { "castratoHalo", 0.7f }, { "castratoHorn", 0.3f },
                            { "castratoScratch", 0.0f }, { "castratoHiss", 0.0f }, { "castratoWow", 0.2f },
                            { "reverbType", 1 }, { "reverbMix", 0.3f }, { "reverbSize", 0.7f } } },
        { "The Asylum", "BLENDS", { { "outputDb", 1.9f }, { "hellSpawnOn", 1 }, { "hellSpawnMix", 0.55f }, { "hellSpawnChild", 5 }, { "hellSpawnDemon", 0.4f }, { "hellSpawnAir", 0.45f },
                          { "hellSpawnPoltergeist", 0.3f }, { "hellSpawnDark", 0.5f }, { "hellSpawnSwell", 1 },
                          { "tonguesMix", 0.35f }, { "tonguesScramble", 0.7f }, { "tonguesReverse", 0.5f }, { "tonguesSpeed", 6 },
                          { "bansheeMix", 0.3f }, { "bansheeWail", 0.5f }, { "bansheeShriek", 0.3f }, { "bansheeTremble", 0.5f },
                          { "reverbType", 2 }, { "reverbMix", 0.25f }, { "reverbSize", 0.6f } } },
    };
    return p;
}

// Presets and songs from before 2.0 have no BLEND faders: a sound was simply on or off. Turn that into 100% or 0%, so
// they sound as they always did. `Map` is any map from parameter ID to value; anything that already has a fader is left alone.
template <typename Map>
void addBlendToOldSettings (Map& m)
{
    for (auto* id : { "demonMix", "legionMix", "castratoMix", "hellSpawnMix", "warZoneMix", "tonguesMix", "bansheeMix", "swarmMix" })
        if (m.find (id) != m.end()) return;
    auto get = [&m] (const char* id) { auto it = m.find (id); return it != m.end() ? (float) it->second : 0.0f; };
    // Demon and Legion had no switch: they were on when a knob was up. Knobs left at 0 go to their new defaults
    // (nothing to hear while the fader is down).
    const float g = get ("growl"), r = get ("rasp"), s = get ("spirits"), l = get ("legion");
    const bool demon = g > 1e-3f || r > 1e-3f || s > 1e-3f, choir = l > 1e-3f;
    m["demonMix"] = demon ? 1.0f : 0.0f;
    m["legionMix"] = choir ? 1.0f : 0.0f;
    if (demon) { m["growl"] = g; m["rasp"] = r; m["spirits"] = s; } else { m.erase ("growl"); m.erase ("rasp"); m.erase ("spirits"); }
    if (! choir) m.erase ("legion");
    const char* sw[3][2] = { { "castratoOn", "castratoMix" }, { "hellSpawnOn", "hellSpawnMix" }, { "warZoneOn", "warZoneMix" } };
    for (auto& p : sw) { m[p[1]] = get (p[0]) > 0.5f ? 1.0f : 0.0f; m[p[0]] = 1.0f; }
}

// Write a parameter value (by ID) into the engine's Params struct.
inline void setParam (Params& p, const char* id, float v)
{
    struct E { const char* id; float Params::* f; };
    static const E floats[] = {
        { "inputDb", &Params::inputDb }, { "pitch", &Params::pitch }, { "formant", &Params::formant }, { "whisper", &Params::whisper },
        { "layerPitch", &Params::layerPitch }, { "layerFormant", &Params::layerFormant }, { "layerLevel", &Params::layerLevel },
        { "growl", &Params::growl }, { "rasp", &Params::rasp }, { "spirits", &Params::spirits }, { "ringMix", &Params::ringMix }, { "ringFreq", &Params::ringFreq },
        { "distDrive", &Params::distDrive }, { "cutoff", &Params::cutoff }, { "resonance", &Params::resonance },
        { "wobble", &Params::wobble }, { "legion", &Params::legion }, { "legionSpread", &Params::legionSpread },
        { "reverseMix", &Params::reverseMix }, { "reverseLength", &Params::reverseLength },
        { "delayMix", &Params::delayMix }, { "delayTime", &Params::delayTime }, { "delayFeedback", &Params::delayFeedback },
        { "reverbMix", &Params::reverbMix }, { "reverbSize", &Params::reverbSize }, { "reverbReverse", &Params::reverbReverse }, { "mix", &Params::mix }, { "outputDb", &Params::outputDb },
        { "lofi", &Params::lofi }, { "lofiNoise", &Params::lofiNoise },
        { "castratoOn", &Params::castratoOn }, { "castratoShift", &Params::castratoShift }, { "castratoHalo", &Params::castratoHalo },
        { "castratoHorn", &Params::castratoHorn }, { "castratoScratch", &Params::castratoScratch }, { "castratoHiss", &Params::castratoHiss },
        { "castratoWow", &Params::castratoWow },
        { "hellSpawnOn", &Params::hellSpawnOn }, { "hellSpawnChild", &Params::hellSpawnChild }, { "hellSpawnDemon", &Params::hellSpawnDemon },
        { "hellSpawnAir", &Params::hellSpawnAir }, { "hellSpawnPoltergeist", &Params::hellSpawnPoltergeist }, { "hellSpawnDark", &Params::hellSpawnDark },
        { "warZoneOn", &Params::warZoneOn }, { "warZoneSquelch", &Params::warZoneSquelch }, { "warZoneCrunch", &Params::warZoneCrunch },
        { "warZoneStatic", &Params::warZoneStatic }, { "warZoneCombat", &Params::warZoneCombat }, { "warZoneDropout", &Params::warZoneDropout },
        { "demonMix", &Params::demonMix }, { "legionMix", &Params::legionMix }, { "castratoMix", &Params::castratoMix },
        { "hellSpawnMix", &Params::hellSpawnMix }, { "warZoneMix", &Params::warZoneMix },
        { "tonguesMix", &Params::tonguesMix }, { "tonguesScramble", &Params::tonguesScramble }, { "tonguesReverse", &Params::tonguesReverse }, { "tonguesSpeed", &Params::tonguesSpeed },
        { "bansheeMix", &Params::bansheeMix }, { "bansheeWail", &Params::bansheeWail }, { "bansheeShriek", &Params::bansheeShriek }, { "bansheeTremble", &Params::bansheeTremble },
        { "swarmMix", &Params::swarmMix }, { "swarmDensity", &Params::swarmDensity }, { "swarmBuzz", &Params::swarmBuzz }, { "swarmScatter", &Params::swarmScatter },
    };
    for (auto& e : floats) if (std::strcmp (e.id, id) == 0) { p.*(e.f) = v; return; }
    if (std::strcmp (id, "distType") == 0)   { p.distType = (int) (v + 0.5f); return; }
    if (std::strcmp (id, "filterType") == 0) { p.filterType = (int) (v + 0.5f); return; }
    if (std::strcmp (id, "delayType") == 0)  { p.delayType = (int) (v + 0.5f); return; }
    if (std::strcmp (id, "hellSpawnSwell") == 0) { p.hellSpawnSwell = (int) (v + 0.5f); return; }
    if (std::strcmp (id, "warZonePtt") == 0) { p.warZonePtt = (int) (v + 0.5f); return; }
    if (std::strcmp (id, "reverbType") == 0) { p.reverbType = (int) (v + 0.5f); return; }
}
} // namespace poss
