#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "CDUpdate.h"

class PossessedLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PossessedLookAndFeel();
    // sliders: the ring is drawn in rotarySliderFillColourId. The property "side" puts the value to the right of the
    // dial instead of under it.
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle, float endAngle, juce::Slider&) override;
    juce::Slider::SliderLayout getSliderLayout (juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getTextButtonFont (juce::TextButton&, int h) override;
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool hi, bool down) override;
};

// A small pill switch. "ON" reads ON / OFF; any other label just lights up.
class PowerButton : public juce::ToggleButton
{
public:
    explicit PowerButton (const juce::String& label = "ON") : juce::ToggleButton (label) {}
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

// "STEPS 16": a value you drag, in the sequencer's title row. Double-click resets it.
class StatSlider : public juce::Slider
{
public:
    explicit StatSlider (const juce::String& n);
    void paint (juce::Graphics&) override;
    int idealWidth() const;
private:
    juce::String label;
};

// One sound in the blend: its name (click to edit it), its fader and how much of it is in the mix
class SoundStrip : public juce::Component
{
public:
    SoundStrip (const juce::String& title, juce::Colour);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override { if (onSelect) onSelect(); }
    std::function<void()> onSelect;
    juce::Slider fader { juce::Slider::LinearVertical, juce::Slider::NoTextBox };
    juce::String title; juce::Colour colour;
    bool selected = false, bypassed = false, lamp = false, hasLamp = false;
private:
    struct FaderLook : public juce::LookAndFeel_V4
    {
        void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
        int getSliderThumbRadius (juce::Slider&) override { return 9; }
    } look;
};

// The Castle Danger crest with one arc per sound around it, each filling up with its fader. Click an arc to edit that sound.
class BlendRing : public juce::Component, public juce::SettableTooltipClient
{
public:
    BlendRing();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void setLevel (float);   // output level: the crest glows with your voice
    struct Arc { juce::Colour colour; float amount = 0; };
    std::vector<Arc> arcs; int selected = 0;
    std::function<void (int)> onSelect;
private:
    int arcAt (juce::Point<float>) const;
    juce::Image crest; float glow = 0, shownGlow = -1;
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
    juce::Rectangle<int> clearArea, readout, grid, labelCol, numbers;
    std::array<juce::Rectangle<int>, NumLanes> tabs;
    juce::Point<float> lastMouse;
};

// The preset menu. Picking the preset that's already showing loads it again (a plain ComboBox ignores that), so you can
// always get back to a preset's own settings after tweaking, or reload a preset file you just edited.
class PresetMenu : public juce::ComboBox
{
public:
    std::function<void (int)> onPick;
    void showPopup() override;
};

// In-window modal dialog (message, confirm, or text entry), drawn over the editor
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

// Everything in the window, laid out at 1240 x 960; PossessedEditor scales it to the window's size
class PossessedPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int kW = 1240, kH = 960;
    explicit PossessedPanel (PossessedProcessor&);
    ~PossessedPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void selectSound (int index);
    void selectLoudest();
    void tick() { timerCallback(); }   // headless snapshot tests

private:
    using Attach = juce::AudioProcessorValueTreeState;
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<Attach::SliderAttachment> att;
    };
    struct Menu { juce::ComboBox box; std::unique_ptr<Attach::ComboBoxAttachment> att; };
    struct Card { juce::String title; juce::Colour colour; std::vector<Knob*> knobs; juce::Component* right = nullptr; juce::Component* extra = nullptr; juce::Rectangle<int> bounds; };
    struct Sound
    {
        juce::String title, blurb, onParam; juce::Colour colour;
        std::unique_ptr<SoundStrip> strip; std::unique_ptr<Attach::SliderAttachment> att;
        std::vector<Knob*> knobs; juce::ComboBox* menu = nullptr; juce::String menuLabel;
    };

    Knob* makeKnob (const juce::String& id, const juce::String& text, juce::Colour);
    void makeMenu (Menu&, const juce::String& id, const juce::StringArray& items, const juce::String& tip, bool flat);
    void addSound (const juce::String& title, const juce::String& mixId, const juce::String& onId, juce::Colour, const juce::String& blurb, std::vector<Knob*>);
    void placeKnob (Knob&, juce::Rectangle<int> cell, int dial);
    void timerCallback() override;
    static juce::String knobTip (const juce::String& id);

    PossessedProcessor& proc;
    PossessedLookAndFeel lnf;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<Sound> sounds; int selected = 0;
    std::vector<Card> cards;
    BlendRing ring;

    PresetMenu presetBox;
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

    Menu distMenu, filterMenu, delayMenu, reverbMenu, swellMenu, pttMenu, rateMenu, lengthMenu;
    PowerButton reverseButton { "REVERSE" }, tailsButton { "TAILS" }, seqButton, repeatButton;
    std::unique_ptr<Attach::ButtonAttachment> reverseAtt, tailsAtt, seqAtt, repeatAtt;
    StatSlider steps { "STEPS" }, depth { "DEPTH" }, smooth { "SMOOTH" }, swing { "SWING" };
    std::vector<std::unique_ptr<Attach::SliderAttachment>> statAtts;
    StepLaneEditor laneEditor { proc.apvts };
    Knob* dropKnob = nullptr; std::vector<Knob*> outKnobs;

    // "UPDATE" tag in the header, shown when the site lists a newer version
    cdupdate::Badge updateBadge { "possessed", JucePlugin_VersionString, "https://castledangermusic.com/project/possessed/#download" };
    juce::TooltipWindow tooltipWindow { this, 500 };   // hover any control for a one-line explanation

    juce::Rectangle<int> ringArea, soundsArea, editArea, fxArea, seqArea, repeatArea, outArea, presetArea, meterArea;
    float inMeter = 0.0f, outMeter = 0.0f; bool txShown = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PossessedPanel)
};

class PossessedEditor : public juce::AudioProcessorEditor
{
public:
    explicit PossessedEditor (PossessedProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    PossessedPanel panel;
private:
    PossessedProcessor& proc;
    bool ready = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PossessedEditor)
};
