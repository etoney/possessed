#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Presets.h"
#include <map>

class PossessedProcessor : public juce::AudioProcessor
{
public:
    PossessedProcessor();
    ~PossessedProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Possessed"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 15.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;   // the HOST's program change: ignored (see .cpp)
    void loadProgram (int index);                   // our own preset menu: always loads the preset
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }; // for the meters

    // ---- user presets (stored as files, shared by every project and DAW)
    static juce::File getUserPresetFolder();
    static juce::Array<juce::File> getUserPresets();
    static juce::File fileForPresetName (const juce::String& name);
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::File& file);
    juce::String getCurrentPresetName() const { return currentPresetName; }
    std::atomic<int> presetVersion { 0 }; // bumped whenever a preset is loaded or saved
    std::atomic<int> currentStep { -1 };  // stutter playhead, for the UI
    std::atomic<bool> warZoneTx { false }; // WAR ZONE radio is keyed (transmitting), for the TX lamp
    std::atomic<int> editorWidth { 0 };     // the window size you left it at (0 = not set yet), saved with the song
    static bool isFxParam (const juce::String& id);
    static juce::StringArray seqSoundNames(); // SOUND lane choices (index = poss::StepSound) // FX rack params are kept when loading factory presets

private:
    void pullParams();
    void pullFxParams();
    static void upgradeOldState (juce::ValueTree&);
    // preset loading: every parameter not in `values` goes back to its default (input gain always kept)
    void applyPresetValues (const std::map<juce::String, float>& values, bool includeFx);
    static void setParamFromPreset (juce::RangedAudioParameter&, float plainValue);
    juce::RangedAudioParameter* findPresetParam (const juce::String& id); // current, legacy or hand-typed IDs
    std::array<std::atomic<float>*, 16> stepPtrs {};
    struct LanePtrs { std::atomic<float>* pan = nullptr, * cut = nullptr, * pitch = nullptr, * sound = nullptr, * chance = nullptr, * ratchet = nullptr, * rev = nullptr; };
    std::array<LanePtrs, 16> lanePtrs {};

    poss::Engine engine;
    std::vector<std::pair<juce::String, std::atomic<float>*>> paramPtrs;
    int currentProgram = 0;
    juce::String currentPresetName { "Init (Clean)" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PossessedProcessor)
};
