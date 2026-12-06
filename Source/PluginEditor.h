#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "CDUpdate.h"

class PossessedLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PossessedLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int h) override;
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool hi, bool down) override;
    juce::Image rustDisc;
};

// A pair of burning demon eyes that watch, blink and flare with the signal.
class DemonEyes : public juce::Component
{
public:
    void update (float level, float dt);
    void paint (juce::Graphics&) override;
private:
    void drawEye (juce::Graphics&, juce::Point<float> c, float w, float h, float tilt, bool mirror);
    float glow = 0.3f, openness = 1.0f, blinkTimer = 3.0f, blinkPhase = -1.0f;
    float lookX = 0, lookTargetX = 0, lookY = 0, lookTargetY = 0, lookTimer = 1.0f, dilate = 0.0f, time = 0, fire = 0;
    juce::Random rnd;
};

// Glowing power switch (ON/OFF) for FX rack sections, also used for small option toggles like TAILS
class PowerButton : public juce::ToggleButton
{
public:
    explicit PowerButton (const juce::String& label = "ON") : juce::ToggleButton (label) {}
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

// The STEP SEQUENCER's lane editor: a row of lane tabs (GATE, PAN, FILTER, PITCH, SOUND, CHANCE, RATCHET, REVERSE)
// over 16 steps of the selected lane. Click or drag across the steps to paint values; double-click (or right-click)
// a step to reset it; CLEAR resets the whole lane.
class StepLaneEditor : public juce::Component, public juce::TooltipClient
{
public:
    enum Lane { Gate, Pan, Filter, Pitch, Sound, Chance, Ratchet, Reverse, NumLanes };
    explicit StepLaneEditor (juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    juce::String getTooltip() override;
    // called by the editor's timer: repaints only when the playhead or a value changed
    void update (int currentStep, int numSteps, bool running);
    void setLane (int l) { lane = juce::jlimit (0, (int) NumLanes - 1, l); repaint(); }
    int getLane() const { return lane; }

private:
    juce::RangedAudioParameter* param (int ln, int step) const { return params[(size_t) ln][(size_t) step]; }
    float plain (int ln, int step) const;
    void setPlain (int ln, int step, float v);
    bool laneUsed (int ln) const;
    int stepAtX (float x) const;
    float valueForY (float y) const;   // 0 (bottom) .. 1 (top) inside the grid
    void paintAt (juce::Point<float>, bool first);
    void resetStep (int step);
    juce::Rectangle<float> cellBounds (int step) const;
    juce::String valueText (int ln, int step) const;

    juce::AudioProcessorValueTreeState& state;
    std::array<std::array<juce::RangedAudioParameter*, 16>, NumLanes> params {};
    int lane = Gate, cur = -1, len = 16, hover = -1;
    bool running = false, dragging = false;
    float dragValue = 0.0f;   // toggle lanes and SOUND: the value a drag paints
    juce::int64 lastHash = 0;
    juce::Rectangle<int> tabArea, clearArea, grid, labelCol, footer;
    std::array<juce::Rectangle<int>, NumLanes> tabs;
    juce::Point<float> lastMouse;
};

// In-window modal dialog (message, confirm, or text entry), drawn over the editor
// The preset menu. Picking the preset that's already showing loads it again (a plain ComboBox ignores that), so you can
// always get back to a preset's own settings after tweaking, or reload a preset file you just edited.
class PresetMenu : public juce::ComboBox
{
public:
    std::function<void (int)> onPick;
    void showPopup() override;
};

class PresetDialog : public juce::Component
{
public:
    PresetDialog (const juce::String& title, const juce::String& message, bool withTextField,
                  const juce::String& initialText, juce::StringArray buttons,
                  std::function<void (int buttonIndex, const juce::String& text)> onClose);
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void parentHierarchyChanged() override;
    void mouseDown (const juce::MouseEvent&) override {} // swallow clicks behind the panel
private:
    void finish (int index);
    juce::String title, message;
    juce::TextEditor field;
    bool hasField;
    juce::OwnedArray<juce::TextButton> buttons;
    std::function<void (int, const juce::String&)> onClose;
    juce::Rectangle<int> panel;
};

class PossessedEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PossessedEditor (PossessedProcessor&);
    ~PossessedEditor() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
        bool big = false;
    };
    struct Section { juce::String title; std::vector<Knob*> knobs; juce::Rectangle<int> bounds; juce::ComboBox* combo = nullptr; };

    Knob* makeKnob (const juce::String& id, const juce::String& text, bool big = false);
    void layoutSection (Section&, juce::Rectangle<int>);
    void timerCallback() override;
    void buildBackground();

    PossessedProcessor& proc;
    PossessedLookAndFeel lnf;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<Section> sections;

    PresetMenu presetBox;
    juce::ComboBox distTypeBox, filterTypeBox, delayTypeBox, reverbTypeBox;
    PowerButton reverbReverseButton { "REVERSE" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> reverbTypeAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> reverbReverseAtt;
    juce::TooltipWindow tooltipWindow { this, 500 };   // hover any control for a one-line explanation
    static juce::String knobTip (const juce::String& id);
    juce::TextButton prevButton { "<" }, nextButton { ">" }, saveButton { "SAVE" }, openButton { "OPEN" }, deleteButton { "DELETE" };
    juce::Array<juce::File> userFiles;
    int lastPresetVersion = -1;
    std::unique_ptr<PresetDialog> dialog;
    static constexpr int kUserIdBase = 1001;

    void refreshPresetBox();
    void stepPreset (int delta);
    void promptSave();
    void confirmDelete();
    void openPresetFolder();
    void showDialog (const juce::String& title, const juce::String& message, bool withTextField, const juce::String& initialText,
                     juce::StringArray buttons, std::function<void (int, const juce::String&)> onResult);
    void showMessage (const juce::String& title, const juce::String& text);
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> distTypeAtt, filterTypeAtt, delayTypeAtt;
    DemonEyes eyes;
    juce::Image background, logoImage;
    juce::Rectangle<int> eyesWell, logoArea, badgeArea, crestArea, presetArea, stripeArea;
    // "UPDATE" lamp on the Castle Danger plate, shown when the site lists a newer version
    cdupdate::Badge updateBadge { "possessed", JucePlugin_VersionString, "https://castledangermusic.com/project/possessed/#download" };
    juce::Rectangle<int> meterArea;

    // ---- FX rack
    struct FxSection { juce::String title, onParam; juce::Rectangle<int> bounds; PowerButton power; std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att; bool wasOn = false; };
    std::array<FxSection, 2> fxSections;   // STEP SEQUENCER, REPEAT
    StepLaneEditor laneEditor { proc.apvts };
    PowerButton tailsButton { "TAILS" };
    // HELL SPAWN swell mode menu (Lookahead / Live); its ON switch lives on its sound plate
    juce::ComboBox hellSpawnSwellBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> hellSpawnSwellAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> tailsAtt;
    juce::ComboBox stutterRateBox, repeatLengthBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> stutterRateAtt, repeatLengthAtt;
    std::array<std::vector<Knob*>, 2> fxKnobs;
    juce::Rectangle<int> stepArea;

    // ---- SOUNDS: the voice characters, one plate each. A plate with an ON switch (Castrato, Hell Spawn,
    // War Zone) is engaged by it; the knob-only sounds (Demon, Legion) count as engaged when a knob is up.
    struct SoundPlate
    {
        juce::String title, onParam;
        std::vector<Knob*> knobs, engageKnobs;
        juce::ComboBox* combo = nullptr;
        std::unique_ptr<PowerButton> power;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
        juce::Rectangle<int> bounds, badge;
        bool wasOn = false;
        bool engaged() const;
    };
    std::vector<std::unique_ptr<SoundPlate>> soundPlates;
    SoundPlate* addSound (const juce::String& title, const juce::String& onParam, std::vector<Knob*> ks, std::vector<Knob*> engageKs = {});
    void layoutSound (SoundPlate&, juce::Rectangle<int>);
    void drawCastratoBadge (juce::Graphics&, juce::Rectangle<float>, float scale);

    // the three stencilled section bands: SOUNDS, EFFECTS, SEQUENCER
    std::array<juce::Rectangle<int>, 3> bandAreas;

    // WAR ZONE extras: its push-to-talk menu and the TX lamp in its title bar (lit while the radio transmits)
    juce::ComboBox warZonePttBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> warZonePttAtt;
    juce::Rectangle<int> warZoneLamp;
    bool warZoneTxShown = false;
    void layoutFxRack (juce::Rectangle<int> row);
    void placeKnobs (const std::vector<Knob*>& ks, juce::Rectangle<int> area);
    float flicker = 0.0f, inMeter = 0.0f, outMeter = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PossessedEditor)
};
