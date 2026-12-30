#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

// FILTER lane: 0..1 <-> 120 Hz .. 18 kHz (exponential), the same curve the engine uses
static juce::String seqCutText (float v)
{
    const float hz = 120.0f * std::pow (150.0f, v);
    return hz >= 1000.0f ? juce::String (hz / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz";
}
static float seqCutFromHz (float hz) { return juce::jlimit (0.0f, 1.0f, std::log (juce::jmax (1.0f, hz) / 120.0f) / std::log (150.0f)); }

juce::StringArray PossessedProcessor::seqSoundNames() { return { "As Set", "Demon", "Legion", "Castrato", "Hell Spawn", "War Zone", "Clean", "Tongues", "Banshee", "Swarm" }; }

APVTS::ParameterLayout PossessedProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> ps;
    auto add = [&] (const char* id, const char* name, float lo, float hi, float def, float skewCentre = -1.0f, const char* suffix = "", float interval = 0.0f, int sinceHint = 1)
    {
        NormalisableRange<float> r (lo, hi, interval);
        if (skewCentre > 0) r.setSkewForCentre (skewCentre);
        const String sfx (suffix);
        auto toText = [sfx] (float v, int)
        {
            if (sfx == "st") return (v > 0.04f ? "+" : "") + String (v, 1) + " st";
            if (sfx == "Hz") return v >= 1000.0f ? String (v / 1000.0f, 1) + " kHz" : String (roundToInt (v)) + " Hz";
            if (sfx == "dB") return String (v, 1) + " dB";
            if (sfx == "s")  return String (v, 2) + " s";
            if (sfx == "ms") return v < 10.0f ? String (v, 1) + " ms" : String (roundToInt (v)) + " ms";
            if (sfx == "pan") return std::abs (v) < 0.005f ? String ("C") : (v < 0 ? "L " : "R ") + String (roundToInt (std::abs (v) * 100.0f));
            if (sfx == "cut") return v > 0.995f ? String ("Open") : seqCutText (v);
            if (sfx == "x") return String (roundToInt (v)) + "x";
            if (sfx == "/s") return String (v, 1) + " /s";
            return String (roundToInt (v * 100.0f)) + "%";
        };
        auto fromText = [sfx] (const String& t)
        {
            const float v = t.retainCharacters ("-+.0123456789").getFloatValue();
            if (sfx == "Hz" && t.containsIgnoreCase ("k")) return v * 1000.0f;
            if (sfx == "pan") return t.trim().startsWithIgnoreCase ("L") ? -std::abs (v) / 100.0f : std::abs (v) / 100.0f;
            if (sfx == "cut") return t.containsIgnoreCase ("open") ? 1.0f : seqCutFromHz (t.containsIgnoreCase ("k") ? v * 1000.0f : v);
            if (sfx == "x" || sfx == "/s") return v;
            if (sfx.isEmpty()) return v / 100.0f;
            return v;
        };
        ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, sinceHint }, name, r, def,
                                                             AudioParameterFloatAttributes().withLabel (suffix)
                                                                 .withStringFromValueFunction (toText)
                                                                 .withValueFromStringFunction (fromText)));
    };
    auto choice = [&] (const char* id, const char* name, StringArray items, int def)
    {
        ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def));
    };

    add ("inputDb", "Input", -24, 24, 0, -1, "dB");
    add ("pitch", "Pitch", -24, 24, 0, -1, "st", 0.1f);
    add ("formant", "Formant", -12, 12, 0, -1, "st", 0.1f);
    add ("whisper", "Whisper", 0, 1, 0);
    add ("layerPitch", "Layer Pitch", -24, 24, -12, -1, "st", 0.1f);
    add ("layerFormant", "Layer Formant", -12, 12, 0, -1, "st", 0.1f);
    add ("layerLevel", "Layer Level", 0, 1, 0);
    // (since 2.0 Demon and Legion have a BLEND fader, so their knobs start at a useful setting)
    add ("growl", "Growl", 0, 1, 0.45f);
    add ("rasp", "Rasp", 0, 1, 0.35f);
    add ("spirits", "Spirits", 0, 1, 0.3f);
    add ("ringMix", "Ring Mix", 0, 1, 0);
    add ("ringFreq", "Ring Freq", 5, 2000, 80, 150, "Hz");
    choice ("distType", "Distortion Type", { "Tube", "Fuzz", "Bitcrush", "Radio", "Saturate" }, 0);
    add ("distDrive", "Distortion Drive", 0, 1, 0);
    choice ("filterType", "Filter Type", { "Off", "Low-pass", "Band-pass", "High-pass" }, 0);
    add ("cutoff", "Cutoff", 60, 18000, 2000, 1500, "Hz");
    add ("resonance", "Resonance", 0, 1, 0.2f);
    add ("wobble", "Wobble", 0, 1, 0);
    add ("legion", "Legion", 0, 1, 0.7f);
    add ("legionSpread", "Legion Spread", 0, 1, 0.5f);
    add ("reverseMix", "Reverse Mix", 0, 1, 0);
    add ("reverseLength", "Reverse Length", 0.1f, 1.5f, 0.5f, -1, "s");
    add ("delayMix", "Delay Mix", 0, 1, 0);
    add ("delayTime", "Delay Time", 20, 1500, 350, 300, "ms");
    add ("delayFeedback", "Delay Feedback", 0, 0.9f, 0.4f);
    choice ("delayType", "Delay Type", { "Digital", "Ping-Pong", "Analog", "Tape" }, 1);
    add ("reverbMix", "Reverb Mix", 0, 1, 0);
    add ("reverbSize", "Reverb Size", 0, 1, 0.6f);
    add ("lofi", "Lo-Fi", 0, 1, 0);
    add ("lofiNoise", "Lo-Fi Noise", 0, 1, 0);
    add ("mix", "Dry/Wet", 0, 1, 1);

    // ---- FX rack (performance effects, each with an automatable ON switch)
    auto toggle = [&] (const char* id, const char* name, bool def)
    { ps.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    toggle ("stutterOn", "Stutter On", false);
    choice ("stutterRate", "Stutter Rate", { "1/4", "1/8", "1/16", "1/32", "1/8T", "1/16T" }, 2);
    ps.push_back (std::make_unique<AudioParameterInt> (ParameterID { "stutterSteps", 1 }, "Stutter Steps", 1, 16, 16));
    add ("stutterDepth", "Stutter Depth", 0, 1, 1);
    add ("stutterSmooth", "Stutter Smooth", 0.3f, 30, 3, 5, "ms");
    toggle ("stutterTails", "Stutter Tails", false);
    const uint16_t defPattern = 0b1100110010001000;
    for (int i = 0; i < 16; ++i)
        toggle (("step" + String (i)).toRawUTF8(), ("Stutter Step " + String (i + 1)).toRawUTF8(), (defPattern >> i) & 1);
    toggle ("repeatOn", "Repeat On", false);
    choice ("repeatLength", "Repeat Length", { "1/4", "1/8", "1/16", "1/32", "1/64" }, 2);
    add ("repeatDrop", "Repeat Drop", -12, 12, 0, -1, "st", 0.1f);
    // (TAPE STOP, FREEZE and PITCH DIVE were removed in 1.11.0; sessions and presets that still hold them load fine
    // and simply skip them)
    add ("outputDb", "Output", -36, 12, 0, -1, "dB");

    // ---- CASTRATO: old gramophone record + ethereal pitch-up (added in 1.6.0, kept last so existing automation is untouched)
    toggle ("castratoOn", "Castrato On", true);   // the BLEND fader decides what you hear; this stays for songs that automate it
    add ("castratoShift", "Castrato Shift", -12, 24, 7, -1, "st", 0.1f);
    add ("castratoHalo", "Castrato Halo", 0, 1, 0.5f);
    add ("castratoHorn", "Castrato Horn", 0, 1, 0.7f);
    add ("castratoScratch", "Castrato Scratch", 0, 1, 0.4f);
    add ("castratoHiss", "Castrato Hiss", 0, 1, 0.35f);
    add ("castratoWow", "Castrato Wow", 0, 1, 0.3f);

    // ---- HELL SPAWN (added in 1.7.0, appended last so existing automation and saved sessions are untouched)
    toggle ("hellSpawnOn", "Hell Spawn On", true);   // the BLEND fader decides what you hear; this stays for songs that automate it
    add ("hellSpawnChild", "Hell Spawn Child", 0, 12, 5, -1, "st", 0.1f);
    add ("hellSpawnDemon", "Hell Spawn Demon", 0, 1, 0.55f);
    add ("hellSpawnAir", "Hell Spawn Air", 0, 1, 0.45f);
    add ("hellSpawnPoltergeist", "Hell Spawn Poltergeist", 0, 1, 0.6f);
    add ("hellSpawnDark", "Hell Spawn Dark", 0, 1, 0.65f);
    choice ("hellSpawnSwell", "Hell Spawn Swell", { "Lookahead", "Live" }, 0);

    // ---- WAR ZONE: battlefield field radio (added in 1.7.0, kept last so existing automation is untouched)
    toggle ("warZoneOn", "War Zone On", true);   // the BLEND fader decides what you hear; this stays for songs that automate it
    add ("warZoneSquelch", "War Zone Squelch", 0, 1, 0.5f);
    add ("warZoneCrunch", "War Zone Crunch", 0, 1, 0.55f);
    add ("warZoneStatic", "War Zone Static", 0, 1, 0.4f);
    add ("warZoneCombat", "War Zone Combat", 0, 1, 0.5f);
    add ("warZoneDropout", "War Zone Dropout", 0, 1, 0.25f);
    choice ("warZonePtt", "War Zone PTT", { "Click + Tail", "Tail Only", "Off" }, 0);

    // ---- REVERB rooms + reverse reverb (added in 1.8.0, appended last; the defaults keep the old Classic reverb)
    choice ("reverbType", "Reverb Type", { "Classic", "Cathedral", "Crypt", "Iron Plate", "Sewer Pipe", "Coffin" }, 0);
    toggle ("reverbReverse", "Reverb Reverse", false);

    // ---- STEP SEQUENCER lanes (added in 1.11.0, appended last). The GATE lane is the original step0..15.
    add ("seqSwing", "Seq Swing", 0, 1, 0);
    for (int i = 0; i < 16; ++i)
    {
        const String n (i + 1);
        add (("seqPan" + String (i)).toRawUTF8(), ("Seq Pan " + n).toRawUTF8(), -1, 1, 0, -1, "pan", 0.01f);
        add (("seqCut" + String (i)).toRawUTF8(), ("Seq Filter " + n).toRawUTF8(), 0, 1, 1, -1, "cut");
        add (("seqPitch" + String (i)).toRawUTF8(), ("Seq Pitch " + n).toRawUTF8(), -12, 12, 0, -1, "st", 1.0f);
        choice (("seqSound" + String (i)).toRawUTF8(), ("Seq Sound " + n).toRawUTF8(), seqSoundNames(), 0);
        add (("seqChance" + String (i)).toRawUTF8(), ("Seq Chance " + n).toRawUTF8(), 0, 1, 1, -1, "", 0.01f);
        add (("seqRatchet" + String (i)).toRawUTF8(), ("Seq Ratchet " + n).toRawUTF8(), 1, 4, 1, -1, "x", 1.0f);
        toggle (("seqRev" + String (i)).toRawUTF8(), ("Seq Reverse " + n).toRawUTF8(), false);
    }

    // ---- BLEND faders and three new sounds (added in 2.0, appended last; the version hint keeps the parameter order that
    // Logic and GarageBand remember for the older ones)
    auto add2 = [&] (const char* id, const char* name, float lo, float hi, float def, const char* suffix = "") { add (id, name, lo, hi, def, -1, suffix, 0, 2); };
    add2 ("demonMix", "Demon Blend", 0, 1, 0);
    add2 ("legionMix", "Legion Blend", 0, 1, 0);
    add2 ("castratoMix", "Castrato Blend", 0, 1, 0);
    add2 ("hellSpawnMix", "Hell Spawn Blend", 0, 1, 0);
    add2 ("warZoneMix", "War Zone Blend", 0, 1, 0);
    add2 ("tonguesMix", "Tongues Blend", 0, 1, 0);
    add2 ("tonguesScramble", "Tongues Scramble", 0, 1, 0.6f);
    add2 ("tonguesReverse", "Tongues Reverse", 0, 1, 0.4f);
    add2 ("tonguesSpeed", "Tongues Speed", 3, 16, 7, "/s");
    add2 ("bansheeMix", "Banshee Blend", 0, 1, 0);
    add2 ("bansheeWail", "Banshee Wail", 0, 1, 0.65f);
    add2 ("bansheeShriek", "Banshee Shriek", 0, 1, 0.45f);
    add2 ("bansheeTremble", "Banshee Tremble", 0, 1, 0.3f);
    add2 ("swarmMix", "Swarm Blend", 0, 1, 0);
    add2 ("swarmDensity", "Swarm Density", 0, 1, 0.7f);
    add2 ("swarmBuzz", "Swarm Buzz", 0, 1, 0.5f);
    add2 ("swarmScatter", "Swarm Scatter", 0, 1, 0.4f);
    return { ps.begin(), ps.end() };
}

PossessedProcessor::PossessedProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "POSSESSED", createLayout())
{
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (! isFxParam (rp->getParameterID()))
                paramPtrs.push_back ({ rp->getParameterID(), apvts.getRawParameterValue (rp->getParameterID()) });
    for (int i = 0; i < 16; ++i)
    {
        const juce::String n (i);
        stepPtrs[(size_t) i] = apvts.getRawParameterValue ("step" + n);
        auto& l = lanePtrs[(size_t) i];
        l.pan = apvts.getRawParameterValue ("seqPan" + n); l.cut = apvts.getRawParameterValue ("seqCut" + n);
        l.pitch = apvts.getRawParameterValue ("seqPitch" + n); l.sound = apvts.getRawParameterValue ("seqSound" + n);
        l.chance = apvts.getRawParameterValue ("seqChance" + n); l.ratchet = apvts.getRawParameterValue ("seqRatchet" + n);
        l.rev = apvts.getRawParameterValue ("seqRev" + n);
    }
}

bool PossessedProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    const auto& in = layouts.getMainInputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

bool PossessedProcessor::isFxParam (const juce::String& id)
{
    for (auto* prefix : { "stutter", "step", "repeat", "seq" })
        if (id.startsWith (prefix)) return true;
    return false;
}

void PossessedProcessor::pullFxParams()
{
    auto& f = engine.fx.p;
    auto on = [this] (const char* id) { return apvts.getRawParameterValue (id)->load() > 0.5f; };
    auto val = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    f.stutterOn = on ("stutterOn"); f.stutterTails = on ("stutterTails");
    f.stutterRate = (int) val ("stutterRate"); f.stutterSteps = (int) val ("stutterSteps");
    f.stutterDepth = val ("stutterDepth"); f.stutterSmooth = val ("stutterSmooth");
    f.swing = val ("seqSwing");
    uint16_t pattern = 0, rev = 0;
    for (size_t i = 0; i < 16; ++i)
    {
        if (stepPtrs[i]->load() > 0.5f) pattern |= (uint16_t) (1u << i);
        const auto& l = lanePtrs[i];
        if (l.rev->load() > 0.5f) rev |= (uint16_t) (1u << i);
        f.pan[i] = l.pan->load(); f.cut[i] = l.cut->load(); f.pitch[i] = std::round (l.pitch->load());
        f.sound[i] = (int) (l.sound->load() + 0.5f); f.chance[i] = l.chance->load(); f.ratchet[i] = (int) (l.ratchet->load() + 0.5f);
    }
    f.stutterPattern = pattern; f.reversePattern = rev;
    f.repeatOn = on ("repeatOn"); f.repeatLength = (int) val ("repeatLength"); f.repeatDrop = val ("repeatDrop");
}

void PossessedProcessor::pullParams()
{
    for (auto& [id, ptr] : paramPtrs) poss::setParam (engine.params, id.toRawUTF8(), ptr->load());
}

void PossessedProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    pullParams();
    engine.prepare (sampleRate, samplesPerBlock);
    engine.snapSmoothers();
    setLatencySamples (engine.getLatency());
}

void PossessedProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    pullParams();
    pullFxParams();

    double bpm = 120.0, ppq = -1.0; bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            playing = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition()) ppq = *q;
        }
    engine.fx.setTransport (bpm, ppq, playing);

    const int n = buffer.getNumSamples();
    const int inCh = getTotalNumInputChannels();
    if (inCh == 1 && buffer.getNumChannels() > 1) buffer.copyFrom (1, 0, buffer, 0, 0, n); // mono in -> stereo out

    inLevel.store (std::max (inLevel.load() * 0.8f, buffer.getMagnitude (0, 0, n)));
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : L;
    engine.process (L, R, n);
    if (engine.getLatency() != getLatencySamples()) setLatencySamples (engine.getLatency()); // HELL SPAWN swell mode / on-off changed
    currentStep.store (engine.fx.currentStep);
    warZoneTx.store (engine.warZoneKeyed());
    outLevel.store (std::max (outLevel.load() * 0.8f, buffer.getMagnitude (0, n)));

    for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, n);
}

int PossessedProcessor::getNumPrograms() { return (int) poss::factoryPresets().size(); }

const juce::String PossessedProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, getNumPrograms()) ? poss::factoryPresets()[(size_t) index].name : "";
}

// The HOST's program change is ignored: presets are chosen only in the plugin's own preset menu (loadProgram).
// Some hosts (seen in Fender Studio Pro, also reported for Cubase, Live and Bitwig) send a program change with a
// stale "Program" value they remembered: after reopening a session, and even when playback starts. Obeying it threw
// away the saved settings and put the plugin back on an old preset (Torment went back to "Unease"). The saved session
// and the plugin's own preset menu are the only things that change the preset now.
void PossessedProcessor::setCurrentProgram (int) {}

void PossessedProcessor::loadProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
    currentProgram = index;
    currentPresetName = poss::factoryPresets()[(size_t) index].name;
    std::map<juce::String, float> values;
    for (auto& [id, v] : poss::factoryPresets()[(size_t) index].values) values[id] = v;
    applyPresetValues (values, false); // factory presets keep input gain + the SEQUENCER section
    ++presetVersion;
}

void PossessedProcessor::setParamFromPreset (juce::RangedAudioParameter& rp, float plainValue)
{
    const auto& range = rp.getNormalisableRange();
    const float norm = rp.convertTo0to1 (juce::jlimit (range.start, range.end, plainValue));
    if (std::abs (rp.getValue() - norm) < 1.0e-7f) return;
    // a full gesture, so every host (Studio Pro, Logic, Live...) takes the jump and every dial follows it
    rp.beginChangeGesture();
    rp.setValueNotifyingHost (norm);
    rp.endChangeGesture();
}

void PossessedProcessor::applyPresetValues (const std::map<juce::String, float>& presetValues, bool includeFx)
{
    auto values = presetValues;
    poss::addBlendToOldSettings (values); // presets from before 2.0: a sound that was on goes to 100%
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            const auto id = rp->getParameterID();
            if (id == "inputDb") continue; // keep the user's input gain staging
            if (! includeFx && isFxParam (id)) continue;
            const auto it = values.find (id);
            setParamFromPreset (*rp, it != values.end() ? it->second : rp->convertFrom0to1 (rp->getDefaultValue()));
        }
}

// Every version since 1.0 kept the parameter IDs when a control was relabelled (REVERSE became BACKWARDS ECHO, LAYER
// became SECOND VOICE, LO-FI became DEGRADE), so old presets load by ID. Removed controls
// (TAPE STOP, FREEZE, PITCH DIVE in 1.11.0) are skipped. This table also accepts the panel labels, for hand-edited or shared files; if an ID is ever renamed, map the old ID to the new one here.
static const std::pair<const char*, const char*> kLegacyIds[] = {
    { "backwardsEchoMix", "reverseMix" }, { "backwardsEchoLength", "reverseLength" },
    { "secondVoicePitch", "layerPitch" }, { "secondVoiceFormant", "layerFormant" }, { "secondVoiceLevel", "layerLevel" },
    { "degrade", "lofi" }, { "degradeNoise", "lofiNoise" },
    { "dryWet", "mix" }, { "input", "inputDb" }, { "output", "outputDb" },
};

juce::RangedAudioParameter* PossessedProcessor::findPresetParam (const juce::String& rawId)
{
    const auto id = rawId.trim();
    if (id.isEmpty()) return nullptr;
    if (auto* rp = apvts.getParameter (id)) return rp;
    for (auto& [oldId, newId] : kLegacyIds)
        if (id.equalsIgnoreCase (oldId)) return apvts.getParameter (newId);
    for (auto* p : getParameters()) // tolerate hand-edited files: case-insensitive ID, or the parameter's name
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (id.equalsIgnoreCase (rp->getParameterID()) || id.equalsIgnoreCase (rp->getName (64)))
                return rp;
    return nullptr;
}

//==============================================================================
juce::File PossessedProcessor::getUserPresetFolder()
{
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory); // ~/Library on macOS, %APPDATA% on Windows
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    return base.getChildFile ("Castle Danger").getChildFile ("Possessed").getChildFile ("Presets");
}

juce::Array<juce::File> PossessedProcessor::getUserPresets()
{
    auto files = getUserPresetFolder().findChildFiles (juce::File::findFiles, false, "*.possessed");
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
               { return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()) < 0; });
    return files;
}

juce::File PossessedProcessor::fileForPresetName (const juce::String& name)
{
    return getUserPresetFolder().getChildFile (juce::File::createLegalFileName (name.trim()) + ".possessed");
}

bool PossessedProcessor::saveUserPreset (const juce::String& rawName)
{
    const auto name = rawName.trim();
    if (name.isEmpty()) return false;
    const auto file = fileForPresetName (name);
    if (! file.getParentDirectory().createDirectory()) return false;

    juce::XmlElement xml ("PossessedPreset");
    xml.setAttribute ("name", name);
    xml.setAttribute ("pluginVersion", JucePlugin_VersionString);
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            auto* e = xml.createNewChildElement ("PARAM");
            e->setAttribute ("id", rp->getParameterID());
            e->setAttribute ("value", (double) rp->convertFrom0to1 (rp->getValue()));
        }
    if (! xml.writeTo (file)) return false;
    currentPresetName = name;
    ++presetVersion;
    return true;
}

bool PossessedProcessor::loadUserPreset (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    // a saved preset (<PossessedPreset>) or a copied plugin state (<POSSESSED>): both hold <PARAM id=".." value=".."/>
    if (xml == nullptr || ! (xml->hasTagName ("PossessedPreset") || xml->hasTagName (apvts.state.getType()))) return false;

    // Presets saved by older versions don't have the controls added since (and may use old IDs): map the old IDs,
    // apply what's there and put everything the file doesn't mention back to its default, so the sound matches the
    // preset and not whatever was dialled in before.
    std::map<juce::String, float> values;
    bool hasFx = false;
    for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
    {
        auto* rp = findPresetParam (e->getStringAttribute ("id"));
        const auto valueText = e->getStringAttribute ("value").trim();
        if (rp == nullptr || valueText.isEmpty()) continue;
        if (valueText.equalsIgnoreCase ("true") || valueText.equalsIgnoreCase ("false"))
            values[rp->getParameterID()] = valueText.equalsIgnoreCase ("true") ? 1.0f : 0.0f;
        else if (valueText.containsAnyOf ("0123456789"))
            values[rp->getParameterID()] = (float) valueText.getDoubleValue();
        else continue;
        hasFx = hasFx || isFxParam (rp->getParameterID());
    }
    // a preset from before the SEQUENCER existed leaves the stutter pattern alone, like a factory preset does
    applyPresetValues (values, hasFx);

    currentPresetName = xml->getStringAttribute ("name", file.getFileNameWithoutExtension());
    if (currentPresetName.isEmpty()) currentPresetName = file.getFileNameWithoutExtension();
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
    ++presetVersion;
    return true;
}

void PossessedProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("presetName", currentPresetName, nullptr);
    state.setProperty ("editorWidth", editorWidth.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

// Songs saved before 2.0 have no BLEND faders: set them so the song sounds as it did (see addBlendToOldSettings)
void PossessedProcessor::upgradeOldState (juce::ValueTree& state)
{
    std::map<juce::String, float> before;
    for (const auto& c : state)
        if (c.hasProperty ("id")) before[c.getProperty ("id").toString()] = (float) c.getProperty ("value");
    auto after = before;
    poss::addBlendToOldSettings (after);
    if (after == before) return;
    for (int i = state.getNumChildren(); --i >= 0;)
        if (after.find (state.getChild (i).getProperty ("id").toString()) == after.end()) state.removeChild (i, nullptr); // back to its default
    for (auto& [id, v] : after)
    {
        auto c = state.getChildWithProperty ("id", id);
        if (! c.isValid()) { c = juce::ValueTree ("PARAM"); c.setProperty ("id", id, nullptr); state.appendChild (c, nullptr); }
        c.setProperty ("value", v, nullptr);
    }
}

void PossessedProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            currentProgram = vt.getProperty ("program", 0);
            currentPresetName = vt.getProperty ("presetName", getProgramName (currentProgram)).toString();
            editorWidth.store ((int) vt.getProperty ("editorWidth", 0));
            upgradeOldState (vt);
            apvts.replaceState (vt);
            ++presetVersion;
        }
}

juce::AudioProcessorEditor* PossessedProcessor::createEditor() { return new PossessedEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PossessedProcessor(); }
