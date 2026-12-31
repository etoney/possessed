#include "PluginEditor.h"
#include "Presets.h"
#include "BinaryData.h"
#include <map>

// Midnight blue, silver and the crest's electric blue. Every effect and every sound has its own ring colour.
namespace pal
{
const juce::Colour bgDeep  { 0xff04060b }, bgMid { 0xff070b17 }, bgBlue { 0xff0c2358 };
const juce::Colour panel   { 0xff0a0f1c }, card { 0xff0e1320 }, pill { 0xff121a2d }, track { 0xff1d2740 }, well { 0xff050812 };
const juce::Colour line    { 0x2a6ea0ff }, lineSoft { 0x246ea0ff }, lineHot { 0x706ea0ff };
const juce::Colour text    { 0xffe6ecf7 }, muted { 0xff93a0b8 }, dim { 0xff76849f }, silver { 0xffc3cddf }, sky { 0xff8fb8ff };
const juce::Colour blue    { 0xff2e86ff }, ink { 0xff04060b };
}

namespace fnt
{
struct Faces
{
    juce::Typeface::Ptr cinzel = juce::Typeface::createSystemTypefaceFor (BinaryData::CinzelSemiBold_ttf, BinaryData::CinzelSemiBold_ttfSize);
    juce::Typeface::Ptr inter  = juce::Typeface::createSystemTypefaceFor (BinaryData::InterRegular_ttf, BinaryData::InterRegular_ttfSize);
    juce::Typeface::Ptr interB = juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_ttf, BinaryData::InterSemiBold_ttfSize);
    juce::Typeface::Ptr mono   = juce::Typeface::createSystemTypefaceFor (BinaryData::JetBrainsMonoRegular_ttf, BinaryData::JetBrainsMonoRegular_ttfSize);
};
static juce::Font make (juce::Typeface::Ptr f, float points, float tracking)
{
    return juce::Font (juce::FontOptions (f).withPointHeight (points)).withExtraKerningFactor (tracking);
}
static const Faces& faces() { static juce::SharedResourcePointer<Faces> f; return *f; }
static juce::Font title (float px, float tracking = 0.06f) { return make (faces().cinzel, px, tracking); }
static juce::Font ui (float px, float tracking = 0.0f)     { return make (faces().inter, px, tracking); }
static juce::Font bold (float px, float tracking = 0.0f)   { return make (faces().interB, px, tracking); }
static juce::Font mono (float px)                          { return make (faces().mono, px, 0.0f); }
static float width (const juce::Font& f, const juce::String& s) { return juce::GlyphArrangement::getStringWidth (f, s); }
}

static void drawPanel (juce::Graphics& g, juce::Rectangle<int> r, float radius = 16.0f)
{
    g.setColour (pal::panel); g.fillRoundedRectangle (r.toFloat(), radius);
    g.setColour (pal::line);  g.drawRoundedRectangle (r.toFloat().reduced (0.5f), radius, 1.0f);
}

static void drawArrow (juce::Graphics& g, float cx, float cy, juce::Colour c)
{
    juce::Path p; p.addTriangle (cx - 3.6f, cy - 2.2f, cx + 3.6f, cy - 2.2f, cx, cy + 3.0f);
    g.setColour (c); g.fillPath (p);
}

//==============================================================================
PossessedLookAndFeel::PossessedLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, pal::muted);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, pal::blue.withAlpha (0.5f));
    setColour (juce::Slider::rotarySliderFillColourId, pal::blue);
    setColour (juce::Label::textColourId, pal::text);
    setColour (juce::Label::textWhenEditingColourId, pal::text);
    setColour (juce::Label::backgroundWhenEditingColourId, pal::well);
    setColour (juce::Label::outlineWhenEditingColourId, pal::blue);
    setColour (juce::ComboBox::textColourId, pal::text);
    setColour (juce::ComboBox::focusedOutlineColourId, pal::blue);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff0d1424));
    setColour (juce::PopupMenu::textColourId, pal::text);
    setColour (juce::PopupMenu::headerTextColourId, pal::sky);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, pal::blue);
    setColour (juce::PopupMenu::highlightedTextColourId, pal::ink);
    setColour (juce::TextButton::textColourOffId, pal::text);
    setColour (juce::TextButton::textColourOnId, pal::text);
    setColour (juce::TextEditor::backgroundColourId, pal::well);
    setColour (juce::TextEditor::textColourId, pal::text);
    setColour (juce::TextEditor::outlineColourId, pal::lineHot);
    setColour (juce::TextEditor::focusedOutlineColourId, pal::blue);
    setColour (juce::TextEditor::highlightColourId, pal::blue.withAlpha (0.5f));
    setColour (juce::CaretComponent::caretColourId, pal::sky);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff141e36));
    setColour (juce::TooltipWindow::textColourId, pal::text);
    setColour (juce::TooltipWindow::outlineColourId, pal::lineHot);
}

juce::Font PossessedLookAndFeel::getComboBoxFont (juce::ComboBox& b)
{
    if (b.getProperties()["preset"]) return fnt::bold (14.0f);
    return fnt::ui (b.getProperties()["flat"] ? 11.0f : 12.0f);
}
juce::Font PossessedLookAndFeel::getPopupMenuFont() { return fnt::ui (13.5f); }
juce::Font PossessedLookAndFeel::getTextButtonFont (juce::TextButton& b, int) { return b.getButtonText().length() == 1 ? fnt::bold (15.0f) : fnt::ui (11.0f, 0.12f); }

void PossessedLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hi, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool solid = b.getProperties()["solid"];
    if (solid) { g.setColour (pal::pill); g.fillRoundedRectangle (r, r.getHeight() * 0.5f); g.setColour (pal::lineHot); g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f); }
    if (hi || down) { g.setColour (pal::blue.withAlpha (down ? 0.45f : 0.22f)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f); }
}

void PossessedLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    const bool flat = box.getProperties()["flat"], preset = box.getProperties()["preset"], over = box.isMouseOver (true);
    if (! flat && ! preset)
    {
        g.setColour (pal::pill); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (over ? pal::blue : pal::lineHot.withMultipliedAlpha (0.7f)); g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
    }
    else if (over) { g.setColour (pal::blue.withAlpha (0.16f)); g.fillRoundedRectangle (r, 6.0f); }
    drawArrow (g, (float) w - (flat ? 7.0f : 13.0f), (float) h * 0.5f, over ? pal::text : pal::muted);
}

void PossessedLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& l)
{
    const bool flat = box.getProperties()["flat"];
    l.setBounds (flat ? 0 : 10, 0, box.getWidth() - (flat ? 13 : 30), box.getHeight());
    l.setBorderSize ({});
    l.setFont (getComboBoxFont (box));
    l.setColour (juce::Label::textColourId, flat ? pal::muted : pal::text);
    l.setJustificationType (flat || box.getProperties()["preset"] ? juce::Justification::centredRight : juce::Justification::centredLeft);
    l.setMinimumHorizontalScale (0.75f);
}

juce::Label* PossessedLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = juce::LookAndFeel_V4::createSliderTextBox (s);
    const bool side = s.getProperties()["side"];
    l->setFont (fnt::mono (side ? 11.0f : 10.5f));
    l->setBorderSize ({});
    l->setMinimumHorizontalScale (0.7f);
    if (side) l->setJustificationType (juce::Justification::centredLeft);
    return l;
}

juce::Slider::SliderLayout PossessedLookAndFeel::getSliderLayout (juce::Slider& s)
{
    juce::Slider::SliderLayout l;
    auto r = s.getLocalBounds();
    if (s.getProperties()["side"])
    {
        l.sliderBounds = r.removeFromLeft (r.getHeight());
        l.textBoxBounds = r.withTrimmedLeft (4).withTrimmedTop (r.getHeight() / 2).withHeight (15);
    }
    else // dial, then a gap for the name, then the value
    {
        l.textBoxBounds = r.removeFromBottom (13);
        r.removeFromBottom (13);
        l.sliderBounds = r;
    }
    return l;
}

void PossessedLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float startAngle, float endAngle, juce::Slider& s)
{
    const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float size = std::min (b.getWidth(), b.getHeight()), r = size * 0.5f - 3.5f, thick = size > 46.0f ? 3.4f : 3.0f;
    const auto c = b.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const bool over = s.isMouseOverOrDragging();
    const auto col = s.findColour (juce::Slider::rotarySliderFillColourId).withMultipliedBrightness (over ? 1.15f : 1.0f);
    const juce::PathStrokeType stroke (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    juce::Path t; t.addCentredArc (c.x, c.y, r, r, 0, startAngle, endAngle, true);
    g.setColour (pal::track); g.strokePath (t, stroke);
    // rings that have a centre (pitch, dB) fill from the middle, so "0" looks like nothing
    const auto range = s.getRange();
    const bool centred = range.getStart() < 0 && std::abs (range.getStart() + range.getEnd()) < 1.0e-6;
    const float from = centred ? 0.5f * (startAngle + endAngle) : startAngle;
    if (std::abs (angle - from) > 0.01f)
    {
        juce::Path v; v.addCentredArc (c.x, c.y, r, r, 0, std::min (from, angle), std::max (from, angle), true);
        g.setColour (col.withAlpha (over ? 0.32f : 0.18f)); g.strokePath (v, juce::PathStrokeType (thick + 4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (col); g.strokePath (v, stroke);
    }
    const float br = r - thick - 2.5f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1b2540), c.x, c.y - br, juce::Colour (0xff0b101d), c.x, c.y + br, false));
    g.fillEllipse (c.x - br, c.y - br, br * 2, br * 2);
    g.setColour (pal::line); g.drawEllipse (c.x - br, c.y - br, br * 2, br * 2, 1.0f);
    const auto dir = juce::Point<float> (std::sin (angle), -std::cos (angle));
    g.setColour (pal::text); g.drawLine ({ c + dir * (br * 0.25f), c + dir * (br * 0.88f) }, 2.2f);
}

//==============================================================================
void PowerButton::paintButton (juce::Graphics& g, bool hi, bool)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = getToggleState();
    const auto label = getButtonText() == "ON" ? juce::String (on ? "ON" : "OFF") : getButtonText();
    g.setColour (on ? pal::blue : pal::track); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    if (hi) { g.setColour (pal::sky); g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f); }
    g.setColour (on ? pal::ink : pal::muted); g.setFont (fnt::bold (10.0f, 0.1f));
    g.drawText (label, r, juce::Justification::centred, false);
}

StatSlider::StatSlider (const juce::String& n) : juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox), label (n)
{
    setMouseDragSensitivity (180);
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
    setRepaintsOnMouseActivity (true);
}
int StatSlider::idealWidth() const { return (int) (fnt::width (fnt::ui (11.0f), label) + fnt::width (fnt::bold (11.0f), label == "SMOOTH" ? "30.0 ms" : "100%")) + 14; }
void StatSlider::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    if (isMouseOverOrDragging()) { g.setColour (pal::blue.withAlpha (0.2f)); g.fillRoundedRectangle (r, 6.0f); }
    r.removeFromLeft (4.0f);
    const auto f = fnt::ui (11.0f);
    g.setFont (f); g.setColour (pal::muted); g.drawText (label, r, juce::Justification::centredLeft, false);
    r.removeFromLeft (fnt::width (f, label) + 5.0f);
    g.setFont (fnt::bold (11.0f)); g.setColour (pal::text); g.drawText (getTextFromValue (getValue()), r, juce::Justification::centredLeft, false);
}

//==============================================================================
SoundStrip::SoundStrip (const juce::String& t, juce::Colour c) : title (t), colour (c)
{
    fader.setLookAndFeel (nullptr);
    fader.setColour (juce::Slider::trackColourId, c);
    fader.setLookAndFeel (&look);
    addAndMakeVisible (fader);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}
void SoundStrip::resized() { fader.setBounds (getLocalBounds().withTrimmedTop (46).withTrimmedBottom (26)); }
void SoundStrip::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const float v = (float) fader.getValue(), a = bypassed ? 0.4f : 1.0f;
    g.setColour (pal::card); g.fillRoundedRectangle (r, 12.0f);
    g.setColour (selected ? colour : pal::lineSoft); g.drawRoundedRectangle (r, 12.0f, selected ? 1.3f : 1.0f);
    const auto name = r.withHeight (34.0f).reduced (2.0f, 0).translated (0, 6.0f);
    if (selected) { g.setColour (colour); g.fillRoundedRectangle (name, 8.0f); }
    g.setColour ((selected ? pal::ink : colour).withMultipliedAlpha (a)); g.setFont (fnt::bold (10.0f, 0.02f));
    g.drawFittedText (title, name.toNearestInt().reduced (2, 2), juce::Justification::centred, title.containsChar (' ') ? 2 : 1, 0.85f);
    if (hasLamp && lamp) { g.setColour (juce::Colour (0xffff4b3a)); g.fillEllipse (r.getRight() - 11.0f, 44.0f, 5.0f, 5.0f); }
    g.setColour (v > 0.001f ? pal::text.withMultipliedAlpha (a) : pal::dim); g.setFont (fnt::mono (12.0f));
    g.drawText (juce::String (juce::roundToInt (v * 100.0f)) + "%", r.withTop (r.getBottom() - 25.0f), juce::Justification::centred, false);
}
void SoundStrip::FaderLook::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    const float cx = (float) x + (float) w * 0.5f, top = (float) y, bot = (float) (y + h);
    const auto col = s.findColour (juce::Slider::trackColourId);
    const auto t = juce::Rectangle<float> (cx - 3.5f, top - 4.0f, 7.0f, bot - top + 8.0f);
    g.setColour (pal::track); g.fillRoundedRectangle (t, 3.5f);
    if (pos < bot - 0.5f)
    {
        g.setColour (col.withAlpha (0.16f)); g.fillRoundedRectangle (t.withTop (pos).expanded (3.0f, 0), 5.0f);
        g.setColour (col); g.fillRoundedRectangle (t.withTop (pos), 3.5f);
    }
    const float r = s.isMouseOverOrDragging() ? 9.0f : 7.5f;
    g.setColour (pal::bgDeep.withAlpha (0.6f)); g.fillEllipse (cx - r - 1, pos - r, 2 * r + 2, 2 * r + 2);
    g.setColour (col); g.fillEllipse (cx - r, pos - r, 2 * r, 2 * r);
    g.setColour (juce::Colours::white.withAlpha (0.35f)); g.drawEllipse (cx - r + 0.5f, pos - r + 0.5f, 2 * r - 1, 2 * r - 1, 1.0f);
}

//==============================================================================
BlendRing::BlendRing() : crest (juce::ImageCache::getFromMemory (BinaryData::crest_png, BinaryData::crest_pngSize)) { setTooltip ("The blend. Click an arc to edit that sound"); }

void BlendRing::setLevel (float level)
{
    const float t = juce::jlimit (0.0f, 1.0f, std::sqrt (level) * 1.3f);
    glow += (t - glow) * (t > glow ? 0.6f : 0.12f);
    if (std::abs (glow - shownGlow) > 0.015f) { shownGlow = glow; repaint(); }
}

int BlendRing::arcAt (juce::Point<float> p) const
{
    const auto d = p - getLocalBounds().toFloat().getCentre();
    const float r = d.getDistanceFromOrigin(), R = (float) std::min (getWidth(), getHeight()) * 0.5f;
    if (r < R * 0.68f || r > R) return -1;
    const int n = (int) arcs.size();
    const float a = std::atan2 (d.x, -d.y) / juce::MathConstants<float>::twoPi;
    return ((int) std::floor (a * (float) n + 0.5f) % n + n) % n;
}
void BlendRing::mouseDown (const juce::MouseEvent& e) { const int i = arcAt (e.position); if (i >= 0 && onSelect) onSelect (i); }
void BlendRing::mouseMove (const juce::MouseEvent& e) { setMouseCursor (arcAt (e.position) >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); }

void BlendRing::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto c = b.getCentre();
    const float R = std::min (b.getWidth(), b.getHeight()) * 0.5f - 5.0f;
    // light behind the crest, breathing with the voice
    juce::ColourGradient halo (juce::Colour (0xff1f56d8).withAlpha (0.45f + 0.5f * glow), c.x, c.y, juce::Colours::transparentBlack, c.x, c.y - R, true);
    halo.addColour (0.55, juce::Colour (0xff12327a).withAlpha (0.3f + 0.45f * glow));
    g.setGradientFill (halo); g.fillEllipse (b.withSizeKeepingCentre (2 * R, 2 * R));
    g.setColour (pal::silver.withAlpha (0.45f)); g.drawEllipse (b.withSizeKeepingCentre (2 * R, 2 * R), 1.2f);

    const float r0 = R * 0.737f, r1 = R * 0.97f, half = juce::MathConstants<float>::pi / (float) arcs.size() - 0.028f;
    auto slice = [&] (float a, float outer)
    {
        juce::Path p;
        p.addCentredArc (c.x, c.y, outer, outer, 0, a - half, a + half, true);
        p.addCentredArc (c.x, c.y, r0, r0, 0, a + half, a - half, false);
        p.closeSubPath(); return p;
    };
    for (size_t i = 0; i < arcs.size(); ++i)
    {
        const float a = (float) i * juce::MathConstants<float>::twoPi / (float) arcs.size();
        const bool sel = (int) i == selected;
        const auto ghost = slice (a, r1);
        g.setColour (juce::Colour (0x126ea0ff)); g.fillPath (ghost);
        g.setColour (sel ? pal::text.withAlpha (0.7f) : juce::Colour (0x476ea0ff)); g.strokePath (ghost, juce::PathStrokeType (1.0f));
        const float v = arcs[i].amount;
        if (v < 0.004f) continue;
        const auto fill = slice (a, r0 + 3.0f + v * (r1 - r0 - 3.0f));
        g.setColour (arcs[i].colour.withAlpha (0.62f + 0.33f * v)); g.fillPath (fill);
        g.setColour (sel ? pal::text : arcs[i].colour); g.strokePath (fill, juce::PathStrokeType (sel ? 1.6f : 1.0f));
    }
    const float ch = R * 1.36f, cw = ch * (float) crest.getWidth() / (float) std::max (1, crest.getHeight());
    g.setOpacity (1.0f); g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (crest, b.withSizeKeepingCentre (cw, ch));
}

//==============================================================================
PossessedPanel::PossessedPanel (PossessedProcessor& p) : proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (ring);
    ring.onSelect = [this] (int i) { selectSound (i); };

    // ---- THE SOUNDS
    using juce::Colour;
    {
        const Colour c (0xff2e86ff);
        addSound ("DEMON", "demonMix", {}, c, "A low, growling throat with whispering spirits trailing behind it.",
                  { makeKnob ("growl", "GROWL", c), makeKnob ("rasp", "RASP", c), makeKnob ("spirits", "SPIRITS", c) });
    }
    {
        const Colour c (0xff9b6bff);
        addSound ("LEGION", "legionMix", {}, c, "Many voices speaking as one, from a small group to a low choir.",
                  { makeKnob ("legion", "VOICES", c), makeKnob ("legionSpread", "SPREAD", c) });
    }
    {
        const Colour c (0xffffc24b);
        addSound ("CASTRATO", "castratoMix", "castratoOn", c, {},
                  { makeKnob ("castratoShift", "SHIFT", c), makeKnob ("castratoHalo", "HALO", c), makeKnob ("castratoHorn", "HORN", c),
                    makeKnob ("castratoScratch", "SCRATCH", c), makeKnob ("castratoHiss", "HISS", c), makeKnob ("castratoWow", "WOW", c) });
    }
    {
        const Colour c (0xffff4fb8);
        addSound ("HELL SPAWN", "hellSpawnMix", "hellSpawnOn", c, {},
                  { makeKnob ("hellSpawnChild", "CHILD", c), makeKnob ("hellSpawnDemon", "DEMON", c), makeKnob ("hellSpawnAir", "AIR", c),
                    makeKnob ("hellSpawnPoltergeist", "POLTERGEIST", c), makeKnob ("hellSpawnDark", "DARK", c) });
        makeMenu (swellMenu, "hellSpawnSwell", { "Lookahead", "Live" },
                  "Lookahead: the poltergeist swell rises BEFORE each word (adds 0.6 s of latency your DAW compensates). "
                  "Live: no added latency, the swell rises behind each word instead", false);
        sounds.back().menu = &swellMenu.box; sounds.back().menuLabel = "SWELL";
    }
    {
        const Colour c (0xff9be34b);
        addSound ("WAR ZONE", "warZoneMix", "warZoneOn", c, {},
                  { makeKnob ("warZoneSquelch", "SQUELCH", c), makeKnob ("warZoneCrunch", "CRUNCH", c), makeKnob ("warZoneStatic", "STATIC", c),
                    makeKnob ("warZoneCombat", "COMBAT", c), makeKnob ("warZoneDropout", "DROPOUT", c) });
        makeMenu (pttMenu, "warZonePtt", { "Click + Tail", "Tail Only", "Off" }, "Push-to-talk: a click before the first word, a squelch tail after the last", false);
        sounds.back().menu = &pttMenu.box; sounds.back().menuLabel = "PUSH-TO-TALK";
        sounds.back().strip->hasLamp = true;
    }
    {
        const Colour c (0xffff8a3d);
        addSound ("TONGUES", "tonguesMix", {}, c, "Your syllables shuffled and reversed, as if speaking in tongues.",
                  { makeKnob ("tonguesScramble", "SCRAMBLE", c), makeKnob ("tonguesReverse", "REVERSE", c), makeKnob ("tonguesSpeed", "SPEED", c) });
    }
    {
        const Colour c (0xff5fe6ff);
        addSound ("BANSHEE", "bansheeMix", {}, c, "A shriek that rises out of loud notes and trails off after them.",
                  { makeKnob ("bansheeWail", "WAIL", c), makeKnob ("bansheeShriek", "SHRIEK", c), makeKnob ("bansheeTremble", "TREMBLE", c) });
    }
    {
        const Colour c (0xff2fd9a0);
        addSound ("SWARM", "swarmMix", {}, c, "Your voice made out of buzzing insects.",
                  { makeKnob ("swarmDensity", "DENSITY", c), makeKnob ("swarmBuzz", "BUZZ", c), makeKnob ("swarmScatter", "SCATTER", c) });
    }

    // ---- EFFECTS
    auto card = [this] (const char* title, Colour c, std::initializer_list<std::pair<const char*, const char*>> ks, Menu* m = nullptr)
    {
        Card k; k.title = title; k.colour = c; if (m != nullptr) k.right = &m->box;
        for (auto& [id, name] : ks) k.knobs.push_back (makeKnob (id, name, c));
        cards.push_back (std::move (k));
    };
    makeMenu (distMenu, "distType", { "Tube", "Fuzz", "Bitcrush", "Radio", "Saturate" }, "Tube, Fuzz, Bitcrush, Radio (band-limited and crackling) or Saturate (warm grit that keeps words clear)", true);
    makeMenu (filterMenu, "filterType", { "Off", "Low-pass", "Band-pass", "High-pass" }, "Off, Low-pass (darker), Band-pass (telephone / boxed-in) or High-pass (thin)", true);
    makeMenu (delayMenu, "delayType", { "Digital", "Ping-Pong", "Analog", "Tape" }, "Digital: clean repeats. Ping-Pong: bounces left and right. Analog: darker, gritty. Tape: wobbling, warm, degrading", true);
    makeMenu (reverbMenu, "reverbType", { "Classic", "Cathedral", "Crypt", "Iron Plate", "Sewer Pipe", "Coffin" },
              "The room. Classic is the original reverb; the others are convolution rooms: Cathedral (huge, dark stone), "
              "Crypt (small stone vault), Iron Plate (bright steel plate), Sewer Pipe (metal tunnel, flutter echoes), Coffin (tiny wooden box)", true);
    card ("VOICE",          Colour (0xff35c8ff), { { "pitch", "PITCH" }, { "formant", "FORMANT" }, { "whisper", "WHISPER" } });
    card ("SECOND VOICE",   Colour (0xffa07cff), { { "layerPitch", "PITCH" }, { "layerFormant", "FORMANT" }, { "layerLevel", "LEVEL" } });
    card ("RING MOD",       Colour (0xffffc83d), { { "ringMix", "MIX" }, { "ringFreq", "FREQ" } });
    card ("DISTORT",        Colour (0xffff6b2c), { { "distDrive", "DRIVE" } }, &distMenu);
    card ("FILTER",         Colour (0xff5be36b), { { "cutoff", "CUTOFF" }, { "resonance", "RESO" } }, &filterMenu);
    card ("WOBBLE",         Colour (0xff25e0c0), { { "wobble", "DEPTH" } });
    card ("BACKWARDS ECHO", Colour (0xfff45dd8), { { "reverseMix", "MIX" }, { "reverseLength", "LENGTH" } });
    card ("DELAY",          Colour (0xff4f86ff), { { "delayMix", "MIX" }, { "delayTime", "TIME" }, { "delayFeedback", "FEEDBACK" } }, &delayMenu);
    card ("REVERB",         Colour (0xffd9b8ff), { { "reverbMix", "MIX" }, { "reverbSize", "SIZE" } }, &reverbMenu);
    card ("LO-FI",          Colour (0xffc9e23c), { { "lofi", "DEGRADE" }, { "lofiNoise", "NOISE" } });
    auto toggle = [this] (PowerButton& b, std::unique_ptr<Attach::ButtonAttachment>& att, const char* id, const char* tip)
    {
        b.setTooltip (tip); addAndMakeVisible (b);
        att = std::make_unique<Attach::ButtonAttachment> (proc.apvts, id, b);
    };
    toggle (reverseButton, reverseAtt, "reverbReverse", "True reverse reverb: the room swells up INTO each word and stops as the word lands. "
                                                        "Adds 1.2 s of latency your DAW compensates, so use it for mixing, not for singing through live");
    cards[8].extra = &reverseButton;

    // ---- STEP SEQUENCER, REPEAT, IN / OUT
    toggle (seqButton, seqAtt, "stutterOn", "Engage the step sequencer (automatable)");
    toggle (repeatButton, repeatAtt, "repeatOn", "Engage Repeat: loops the slice you're on, tempo-synced (automatable)");
    toggle (tailsButton, tailsAtt, "stutterTails", "Let delay and reverb ring through the cut (GATE) steps");
    makeMenu (rateMenu, "stutterRate", { "1/4", "1/8", "1/16", "1/32", "1/8T", "1/16T" }, "Step length, locked to your song's tempo", false);
    makeMenu (lengthMenu, "repeatLength", { "1/4", "1/8", "1/16", "1/32", "1/64" }, "Length of the repeated slice", false);
    const std::pair<StatSlider*, const char*> stats[] = { { &steps, "stutterSteps" }, { &depth, "stutterDepth" }, { &smooth, "stutterSmooth" }, { &swing, "seqSwing" } };
    for (auto& [s, id] : stats)
    {
        addAndMakeVisible (*s); s->setTooltip (knobTip (id) + ". Drag to change, double-click to reset");
        statAtts.push_back (std::make_unique<Attach::SliderAttachment> (proc.apvts, id, *s));
        if (auto* prm = proc.apvts.getParameter (id)) s->setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    }
    addAndMakeVisible (laneEditor);
    dropKnob = makeKnob ("repeatDrop", "DROP", pal::blue);
    outKnobs = { makeKnob ("inputDb", "INPUT", pal::silver), makeKnob ("mix", "DRY/WET", pal::silver), makeKnob ("outputDb", "OUTPUT", pal::silver) };

    // ---- presets
    presetBox.getProperties().set ("preset", true);
    presetBox.onPick = [this] (int id)
    {
        if (id >= kUserIdBase && id - kUserIdBase < userFiles.size())
        {
            if (! proc.loadUserPreset (userFiles[id - kUserIdBase]))
            {
                showMessage ("Couldn't load preset", "That preset file is missing or damaged.");
                return;
            }
            selectLoudest();
        }
        else if (id >= 1 && id <= proc.getNumPrograms())
        {
            proc.loadProgram (id - 1);
            // open the card of the sound the preset is built on, so its knobs are the ones you see
            const juce::String group (poss::factoryPresets()[(size_t) (id - 1)].sound);
            for (int i = 0; i < (int) sounds.size(); ++i)
                if (sounds[(size_t) i].title.equalsIgnoreCase (group)) { selectSound (i); return; }
            selectLoudest(); // a blend
        }
    };
    presetBox.onChange = [this] { presetBox.onPick (presetBox.getSelectedId()); }; // the < > arrows
    addAndMakeVisible (presetBox);
    prevButton.onClick = [this] { stepPreset (-1); };
    nextButton.onClick = [this] { stepPreset (1); };
    saveButton.onClick = [this] { promptSave(); };
    deleteButton.onClick = [this] { confirmDelete(); };
    openButton.onClick = [this] { openPresetFolder(); };
    prevButton.setTooltip ("Previous preset"); nextButton.setTooltip ("Next preset"); saveButton.setTooltip ("Save these settings as your own preset");
   #if JUCE_MAC
    openButton.setTooltip ("Open your user presets folder in Finder, to back up, share or add .possessed preset files");
   #else
    openButton.setTooltip ("Open your user presets folder in Explorer, to back up, share or add .possessed preset files");
   #endif
    for (auto* b : { &prevButton, &nextButton, &saveButton, &openButton, &deleteButton }) addAndMakeVisible (*b);
    refreshPresetBox();

    addChildComponent (updateBadge);
    updateBadge.setFont (fnt::bold (10.5f, 0.05f));
    setSize (kW, kH);
    selectLoudest();
    startTimerHz (30);
}

PossessedPanel::~PossessedPanel()
{
    for (auto& s : sounds) s.strip->fader.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

juce::String PossessedPanel::knobTip (const juce::String& id)
{
    static const std::map<juce::String, juce::String> tips {
        { "growl", "Adds sub-octaves under the voice: one octave down, then two" },
        { "rasp", "Creaky vocal-fry rattle and roughness" },
        { "spirits", "A swarm of whispering, muttering ghosts around you" },
        { "legion", "How many voices join the chanting choir" },
        { "legionSpread", "How out of tune, ragged and wide the choir is" },
        { "castratoShift", "Raises the voice into the castrato range (semitones)" },
        { "castratoHalo", "Ethereal doubled voices and an octave-up shimmer" },
        { "castratoHorn", "How narrow and honky the gramophone horn is" },
        { "castratoScratch", "Clicks, pops and the once-per-turn record scratch" },
        { "castratoHiss", "Shellac surface hiss" },
        { "castratoWow", "Turntable wow and flutter (slow pitch wander)" },
        { "hellSpawnChild", "Lifts the voice toward a child (0 for a real child)" },
        { "hellSpawnDemon", "The demon twin an octave below, with a metallic growl" },
        { "hellSpawnAir", "A whisper layer wrapped around your head" },
        { "hellSpawnPoltergeist", "A reverse-reverb swell, like a ghostly breath into each word" },
        { "hellSpawnDark", "Darkens the reverb and delay tails (underground)" },
        { "warZoneSquelch", "How hard the radio gate chops between words" },
        { "warZoneCrunch", "Compression, overdrive and clipping of the handset" },
        { "warZoneStatic", "Carrier hiss and crackle under the voice" },
        { "warZoneCombat", "Explosions, gunfire and helicopters around the radio operator" },
        { "warZoneDropout", "Bad reception: syllables drop out, stutter or garble" },
        { "tonguesScramble", "How far back it reaches for a syllable, and how uneven the timing and pitch get" },
        { "tonguesReverse", "How many syllables come out backwards" },
        { "tonguesSpeed", "Syllables per second" },
        { "bansheeWail", "How far the shriek climbs while you hold a loud note" },
        { "bansheeShriek", "How torn and piercing it is" },
        { "bansheeTremble", "Shaking pitch and volume" },
        { "swarmDensity", "How many insects are in the swarm" },
        { "swarmBuzz", "From a soft hum to harsh, rasping wings" },
        { "swarmScatter", "How far they stray from the note and across the speakers, and how long they linger" },
        { "pitch", "Pitch of the main voice: down = bigger and darker, up = smaller" },
        { "formant", "Throat size without changing the note: down = monster, up = child or doll" },
        { "whisper", "Turns the voice into a breathy, pitchless whisper" },
        { "layerPitch", "Pitch of a second voice made from the same performance" },
        { "layerFormant", "Throat size of the second voice" },
        { "layerLevel", "How loud the second voice is (0 = off)" },
        { "ringMix", "Ring modulator amount: metallic, robotic, inhuman" },
        { "ringFreq", "Ring mod frequency: low = stuttery, high = metallic" },
        { "distDrive", "Distortion amount (0 = off); pick the type in the menu" },
        { "cutoff", "Filter frequency; pick the filter type in the menu" },
        { "resonance", "Filter resonance: a whistling peak at the cutoff" },
        { "wobble", "Seasick tape-style pitch wobble" },
        { "reverseMix", "Backwards echoes that play your words in reverse after you sing them (not a reverb)" },
        { "reverseLength", "How long each backwards slice is" },
        { "delayMix", "Echo level" },
        { "delayTime", "Time between echoes" },
        { "delayFeedback", "How many times the echoes repeat" },
        { "reverbMix", "How much room you hear" },
        { "reverbSize", "How big the room is and how long it rings (with REVERSE: how long the swell is)" },
        { "lofi", "Narrows the sound, adds wobble and grit, then crushes bits and sample rate" },
        { "lofiNoise", "Tape hiss and crackle" },
        { "inputDb", "Gain into the plugin (how hard the distortion is hit)" },
        { "mix", "Blend of your untouched voice and the processed one" },
        { "outputDb", "Final level" },
        { "stutterSteps", "Pattern length for every lane (steps past it are dimmed)" },
        { "stutterDepth", "How far the volume drops on a lit GATE step" },
        { "stutterSmooth", "Edge softness of the gate, pan and filter steps: low = hard chop, high = gliding" },
        { "seqSwing", "Delays every second step for a shuffle: 0 = straight, about 67% = triplet swing" },
        { "repeatDrop", "Pitch change per repeat: negative = sinking, positive = rising panic" }
    };
    auto it = tips.find (id);
    return it != tips.end() ? it->second : juce::String();
}

PossessedPanel::Knob* PossessedPanel::makeKnob (const juce::String& id, const juce::String& text, juce::Colour c)
{
    auto k = std::make_unique<Knob>();
    k->slider.setColour (juce::Slider::rotarySliderFillColourId, c);
    k->slider.setMouseDragSensitivity (220);
    k->label.setText (text, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setFont (fnt::ui (10.5f, 0.04f));
    k->label.setBorderSize ({});
    k->label.setMinimumHorizontalScale (0.75f);
    k->label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (k->slider); addAndMakeVisible (k->label);
    k->slider.lookAndFeelChanged(); // rebuild the value box in our own style
    k->att = std::make_unique<Attach::SliderAttachment> (proc.apvts, id, k->slider);
    k->slider.setTooltip (knobTip (id));
    k->slider.setTitle (text); k->slider.setComponentID (id);
    if (auto* prm = proc.apvts.getParameter (id))
        k->slider.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    knobs.push_back (std::move (k));
    return knobs.back().get();
}

void PossessedPanel::makeMenu (Menu& m, const juce::String& id, const juce::StringArray& items, const juce::String& tip, bool flat)
{
    m.box.getProperties().set ("flat", flat);
    m.box.addItemList (items, 1);
    m.box.setTooltip (tip);
    addAndMakeVisible (m.box);
    m.att = std::make_unique<Attach::ComboBoxAttachment> (proc.apvts, id, m.box);
}

void PossessedPanel::addSound (const juce::String& title, const juce::String& mixId, const juce::String& onId, juce::Colour c, const juce::String& blurb, std::vector<Knob*> ks)
{
    const int index = (int) sounds.size();
    Sound s;
    s.title = title; s.blurb = blurb; s.onParam = onId; s.colour = c; s.knobs = std::move (ks);
    s.strip = std::make_unique<SoundStrip> (title, c);
    s.strip->onSelect = [this, index] { selectSound (index); };
    auto& f = s.strip->fader;
    f.setTitle (title + " blend");
    f.setTooltip ("How much " + title + " is in the blend. Click its name for its own controls");
    s.att = std::make_unique<Attach::SliderAttachment> (proc.apvts, mixId, f);
    f.setDoubleClickReturnValue (true, 0.0);
    f.onDragStart = [this, index]
    {
        selectSound (index);
        // a song that automates the older ON switch may have left it off: touching the fader means you want to hear it
        const auto on = sounds[(size_t) index].onParam;
        if (on.isNotEmpty())
            if (auto* prm = proc.apvts.getParameter (on); prm != nullptr && prm->getValue() < 0.5f)
            { prm->beginChangeGesture(); prm->setValueNotifyingHost (1.0f); prm->endChangeGesture(); }
    };
    f.onValueChange = [this, index]
    {
        auto& snd = sounds[(size_t) index];
        snd.strip->repaint();
        if ((size_t) index < ring.arcs.size()) { ring.arcs[(size_t) index].amount = (float) snd.strip->fader.getValue(); ring.repaint(); }
        if (index == selected) repaint (editArea.withHeight (60));
    };
    addAndMakeVisible (*s.strip);
    ring.arcs.push_back ({ c, (float) f.getValue() });
    sounds.push_back (std::move (s));
}

void PossessedPanel::selectSound (int index)
{
    selected = juce::jlimit (0, (int) sounds.size() - 1, index);
    for (int i = 0; i < (int) sounds.size(); ++i)
    {
        auto& s = sounds[(size_t) i];
        const bool on = i == selected;
        if (s.strip->selected != on) { s.strip->selected = on; s.strip->repaint(); }
        for (auto* k : s.knobs) { k->slider.setVisible (on); k->label.setVisible (on); }
        if (s.menu != nullptr) s.menu->setVisible (on);
    }
    ring.selected = selected; ring.repaint();
    repaint (editArea);
}

// the window opens on (and blends and your own presets jump to) the loudest sound, so there's something to tweak
void PossessedPanel::selectLoudest()
{
    int loudest = 0;
    for (int i = 1; i < (int) sounds.size(); ++i)
        if (sounds[(size_t) i].strip->fader.getValue() > sounds[(size_t) loudest].strip->fader.getValue() + 1e-6) loudest = i;
    selectSound (loudest);
}

void PossessedPanel::placeKnob (Knob& k, juce::Rectangle<int> cell, int dial)
{
    if (k.slider.getProperties()["side"])
    {
        k.slider.setBounds (cell);
        k.label.setJustificationType (juce::Justification::centredLeft);
        k.label.setBounds (cell.withTrimmedLeft (cell.getHeight() + 4).withHeight (cell.getHeight() / 2));
        return;
    }
    const auto r = cell.withHeight (dial + 26);
    k.slider.setBounds (r);
    k.label.setBounds (r.withTrimmedTop (dial).withHeight (13));
}

void PossessedPanel::resized()
{
    // header
    presetArea = { 544, 35, 520, 40 };
    {
        auto r = presetArea.reduced (4);
        prevButton.setBounds (r.removeFromLeft (32));
        deleteButton.setBounds (r.removeFromRight (70)); openButton.setBounds (r.removeFromRight (56)); saveButton.setBounds (r.removeFromRight (56));
        r.removeFromRight (8);
        nextButton.setBounds (r.removeFromRight (32));
        r.removeFromLeft (62); // PRESET
        presetBox.setBounds (r);
    }
    updateBadge.setBounds (400, 44, 140, 22);

    // the blend: crest, faders, the selected sound's controls
    ringArea   = { 20, 106, 300, 316 };
    soundsArea = { 334, 106, 572, 316 };
    editArea   = { 920, 106, 300, 316 };
    ring.setBounds (ringArea.withSizeKeepingCentre (298, 298));
    {
        auto r = soundsArea.reduced (16, 14).withTrimmedTop (32);
        const int n = (int) sounds.size(), gap = 6;
        const float w = (float) (r.getWidth() - gap * (n - 1)) / (float) n;
        for (int i = 0; i < n; ++i)
            sounds[(size_t) i].strip->setBounds (juce::Rectangle<float> ((float) r.getX() + (float) i * (w + (float) gap), (float) r.getY(), w, (float) r.getHeight()).toNearestInt());
    }
    for (auto& s : sounds)
    {
        auto r = editArea.reduced (16, 0).withTrimmedTop (72);
        const int w = r.getWidth() / 3;
        for (size_t i = 0; i < s.knobs.size(); ++i)
            placeKnob (*s.knobs[i], { r.getX() + (int) (i % 3) * w, r.getY() + (int) (i / 3) * 90, w, 80 }, 54);
        if (s.menu != nullptr)
        {
            const int lw = (int) fnt::width (fnt::ui (11.0f, 0.12f), s.menuLabel) + 12;
            s.menu->setBounds (editArea.getX() + 16 + lw, editArea.getBottom() - 48, 120, 28);
        }
    }

    // effects: two rows of five
    fxArea = { 20, 436, 1200, 264 };
    {
        auto r = fxArea.reduced (16, 0).withTrimmedTop (42).withTrimmedBottom (12);
        const float gap = 8.0f, w = ((float) r.getWidth() - 4 * gap) / 5.0f, h = ((float) r.getHeight() - gap) / 2.0f;
        for (size_t i = 0; i < cards.size(); ++i)
        {
            auto& c = cards[i];
            c.bounds = juce::Rectangle<float> ((float) r.getX() + (float) (i % 5) * (w + gap), (float) r.getY() + (float) (i / 5) * (h + gap), w, h).toNearestInt();
            if (c.right != nullptr) c.right->setBounds (c.bounds.getRight() - 96, c.bounds.getY() + 5, 90, 18);
            auto k = c.bounds.reduced (6, 0).withTrimmedTop (27);
            if (c.extra != nullptr) c.extra->setBounds (k.removeFromRight (74).withHeight (22).translated (-4, 12));
            const int cw = k.getWidth() / (int) c.knobs.size();
            for (auto* kn : c.knobs) placeKnob (*kn, k.removeFromLeft (cw), 43);
        }
    }

    // sequencer, repeat, in / out
    seqArea    = { 20, 714, 750, 228 };
    repeatArea = { 784, 714, 206, 228 };
    outArea    = { 1004, 714, 216, 228 };
    {
        auto r = seqArea.reduced (16, 12);
        auto row = r.removeFromTop (24);
        row.removeFromLeft ((int) fnt::width (fnt::title (16.0f), "Step Sequencer") + 14);
        seqButton.setBounds (row.removeFromLeft (44)); row.removeFromLeft (10);
        rateMenu.box.setBounds (row.removeFromLeft (74)); row.removeFromLeft (8);
        tailsButton.setBounds (row.removeFromLeft (54)); row.removeFromLeft (8);
        for (auto* s : { &steps, &depth, &smooth, &swing }) { s->setBounds (row.removeFromLeft (s->idealWidth())); row.removeFromLeft (2); }
        r.removeFromTop (8);
        laneEditor.setBounds (r);
    }
    {
        auto r = repeatArea.reduced (16, 12);
        repeatButton.setBounds (r.removeFromTop (24).removeFromRight (44));
        r.removeFromTop (30);
        lengthMenu.box.setBounds (r.removeFromTop (28));
        r.removeFromTop (18);
        dropKnob->slider.getProperties().set ("side", true); dropKnob->slider.lookAndFeelChanged();
        placeKnob (*dropKnob, r.removeFromTop (48), 0);
    }
    {
        auto r = outArea.reduced (16, 12);
        meterArea = r.removeFromRight (36);
        r.removeFromRight (4);
        r.removeFromTop (30);
        for (auto* k : outKnobs)
        {
            k->slider.getProperties().set ("side", true); k->slider.lookAndFeelChanged();
            placeKnob (*k, r.removeFromTop (48), 0); r.removeFromTop (9);
        }
    }
}

void PossessedPanel::paint (juce::Graphics& g)
{
    {
        juce::ColourGradient bg (pal::bgBlue, 220.0f, 240.0f, pal::bgDeep, 1240.0f, 560.0f, true);
        bg.addColour (0.5, pal::bgMid);
        g.setGradientFill (bg); g.fillAll();
    }
    // header
    g.setColour (pal::text); g.setFont (fnt::title (46.0f, 0.14f));
    g.drawText ("POSSESSED", 21, 18, 400, 56, juce::Justification::centredLeft, false);
    g.setFont (fnt::ui (11.0f, 0.48f)); g.setColour (pal::sky);
    g.drawText ("VOCAL DESTRUCTION", 24, 72, 260, 18, juce::Justification::centredLeft, false);
    g.setFont (fnt::ui (11.0f, 0.08f)); g.setColour (pal::dim);
    g.drawText ("v" + juce::String (JucePlugin_VersionString), 24 + (int) fnt::width (fnt::ui (11.0f, 0.48f), "VOCAL DESTRUCTION") + 6, 72, 80, 18, juce::Justification::centredLeft, false);

    g.setColour (pal::panel); g.fillRoundedRectangle (presetArea.toFloat(), 20.0f);
    g.setColour (pal::lineHot.withMultipliedAlpha (0.7f)); g.drawRoundedRectangle (presetArea.toFloat().reduced (0.5f), 20.0f, 1.0f);
    g.setColour (pal::muted); g.setFont (fnt::ui (10.0f, 0.22f));
    g.drawText ("PRESET", prevButton.getRight() + 8, presetArea.getY(), 70, presetArea.getHeight(), juce::Justification::centredLeft, false);
    g.setColour (pal::line); g.fillRect (nextButton.getRight() + 3, presetArea.getY() + 10, 1, 20);

    g.setColour (pal::text); g.setFont (fnt::title (16.0f, 0.04f));
    g.drawText ("Castle Danger", 1070, 38, 150, 20, juce::Justification::centredRight, false);
    g.setColour (pal::muted); g.setFont (fnt::ui (9.5f, 0.28f));
    g.drawText ("MUSIC COMPANY", 1080, 57, 143, 14, juce::Justification::centredRight, false);

    for (auto& a : { ringArea, soundsArea, editArea, fxArea, seqArea, repeatArea, outArea }) drawPanel (g, a);
    auto heading = [&g] (const char* t, juce::Rectangle<int> a)
    {
        g.setColour (pal::silver); g.setFont (fnt::title (16.0f));
        g.drawText (t, a.getX() + 16, a.getY() + 12, a.getWidth() - 32, 24, juce::Justification::centredLeft, false);
        return a.getX() + 16 + (int) fnt::width (fnt::title (16.0f), t) + 14;
    };
    heading ("The Sounds", soundsArea);
    g.setColour (pal::muted); g.setFont (fnt::ui (11.0f));
    g.drawText ("Blend any of them. 0% is off.", soundsArea.getX(), soundsArea.getY() + 12, soundsArea.getWidth() - 16, 24, juce::Justification::centredRight, false);
    {
        const int x = heading ("Effects", fxArea);
        g.setGradientFill (juce::ColourGradient (pal::lineHot, (float) x, 0, juce::Colours::transparentBlack, (float) fxArea.getRight() - 16.0f, 0, false));
        g.fillRect (x, fxArea.getY() + 24, fxArea.getRight() - 16 - x, 1);
    }
    heading ("Step Sequencer", seqArea); heading ("Repeat", repeatArea); heading ("In / Out", outArea);
    g.setColour (pal::muted); g.setFont (fnt::ui (11.0f, 0.1f));
    g.drawText ("LENGTH", repeatArea.getX() + 18, lengthMenu.box.getY() - 22, 100, 16, juce::Justification::centredLeft, false);

    // the selected sound
    if (juce::isPositiveAndBelow (selected, (int) sounds.size()))
    {
        const auto& s = sounds[(size_t) selected];
        auto r = editArea.reduced (16, 14);
        g.setColour (pal::muted); g.setFont (fnt::ui (10.0f, 0.24f)); g.drawText ("EDITING", r.getX(), r.getY(), 100, 13, juce::Justification::centredLeft, false);
        g.setColour (s.colour); g.setFont (fnt::title (23.0f, 0.0f)); g.drawText (s.title, r.getX(), r.getY() + 13, 190, 28, juce::Justification::centredLeft, false);
        const auto pct = juce::String (juce::roundToInt (s.strip->fader.getValue() * 100.0)) + "%";
        g.setFont (fnt::mono (12.0f)); g.setColour (pal::text); g.drawText (pct, r.getRight() - 40, r.getY() + 19, 40, 18, juce::Justification::centredRight, false);
        g.setColour (pal::muted); g.drawText ("BLEND", r.getRight() - (int) fnt::width (fnt::mono (12.0f), pct) - 46, r.getY() + 19, 54, 18, juce::Justification::centredLeft, false);
        if (s.blurb.isNotEmpty())
        {
            g.setColour (pal::line); g.fillRect (r.getX(), editArea.getY() + 172, r.getWidth(), 1);
            juce::AttributedString t; t.append (s.blurb, fnt::ui (13.0f), juce::Colour (0xffb4c0d6)); t.setLineSpacing (4.0f);
            t.draw (g, juce::Rectangle<int> (r.getX(), editArea.getY() + 188, r.getWidth(), 80).toFloat());
        }
        if (s.menu != nullptr)
        {
            g.setColour (pal::muted); g.setFont (fnt::ui (11.0f, 0.12f));
            g.drawText (s.menuLabel, r.getX(), s.menu->getY(), 140, s.menu->getHeight(), juce::Justification::centredLeft, false);
        }
    }

    for (auto& c : cards)
    {
        const auto r = c.bounds.toFloat();
        g.setColour (pal::card); g.fillRoundedRectangle (r, 12.0f);
        g.setColour (pal::lineSoft); g.drawRoundedRectangle (r.reduced (0.5f), 12.0f, 1.0f);
        g.setColour (pal::text); g.setFont (fnt::bold (10.5f, 0.12f));
        g.drawText (c.title, c.bounds.getX() + 9, c.bounds.getY() + 7, 150, 14, juce::Justification::centredLeft, false);
    }

    // meters
    auto bar = [&g] (juce::Rectangle<float> b, float level, const char* name)
    {
        const auto lbl = b.removeFromBottom (13.0f);
        g.setColour (pal::muted); g.setFont (fnt::ui (8.0f)); g.drawText (name, lbl, juce::Justification::centredBottom, false);
        b = b.withSizeKeepingCentre (7.0f, b.getHeight());
        g.setColour (pal::bgDeep); g.fillRoundedRectangle (b, 3.5f);
        const float frac = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (level, -60.0f) + 48.0f) / 48.0f);
        if (frac < 0.01f) return;
        juce::ColourGradient m (juce::Colour (0xff2fd27a), 0, b.getBottom(), juce::Colour (0xffff3b4e), 0, b.getY(), false);
        m.addColour (0.7, juce::Colour (0xff2fd27a)); m.addColour (0.86, juce::Colour (0xffe8d44d));
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (b.withTop (b.getBottom() - b.getHeight() * frac).getSmallestIntegerContainer());
        g.setGradientFill (m); g.fillRoundedRectangle (b, 3.5f);
    };
    auto m = meterArea.toFloat();
    bar (m.removeFromLeft (18.0f), inMeter, "IN"); bar (m, outMeter, "OUT");
}

void PossessedPanel::timerCallback()
{
    const float in = proc.inLevel.exchange (0.0f), out = proc.outLevel.exchange (0.0f);
    const float pi = inMeter, po = outMeter;
    inMeter = std::max (in, inMeter * 0.85f); outMeter = std::max (out, outMeter * 0.85f);
    if (std::abs (pi - inMeter) + std::abs (po - outMeter) > 1.0e-4f) repaint (meterArea.expanded (6, 2));
    ring.setLevel (outMeter);

    if (proc.presetVersion.load() != lastPresetVersion) refreshPresetBox();
    laneEditor.update (proc.currentStep.load(), (int) proc.apvts.getRawParameterValue ("stutterSteps")->load(), seqButton.getToggleState());
    for (auto& s : sounds)
    {
        const bool off = s.onParam.isNotEmpty() && proc.apvts.getRawParameterValue (s.onParam)->load() < 0.5f;
        const bool tx = s.strip->hasLamp && ! off && s.strip->fader.getValue() > 0.001 && proc.warZoneTx.load();
        if (off != s.strip->bypassed || tx != s.strip->lamp) { s.strip->bypassed = off; s.strip->lamp = tx; s.strip->repaint(); }
    }
}

//==============================================================================
void PossessedPanel::refreshPresetBox()
{
    lastPresetVersion = proc.presetVersion.load();
    userFiles = PossessedProcessor::getUserPresets();
    const auto current = proc.getCurrentPresetName();

    presetBox.clear (juce::dontSendNotification);
    // factory presets, grouped under the SOUND each one is built on
    juce::String group = "-";
    for (int i = 0; i < proc.getNumPrograms(); ++i)
    {
        const juce::String sound (poss::factoryPresets()[(size_t) i].sound);
        if (sound != group)
        {
            group = sound;
            if (sound.isNotEmpty()) { presetBox.addSeparator(); presetBox.addSectionHeading (sound == "BLENDS" ? juce::String ("Blends") : "Sound: " + sound); }
        }
        presetBox.addItem (proc.getProgramName (i), i + 1);
    }
    presetBox.addSeparator();
    presetBox.addSectionHeading ("User Presets");
    if (userFiles.isEmpty()) { presetBox.addItem ("(none saved yet)", 999); presetBox.setItemEnabled (999, false); }
    for (int i = 0; i < userFiles.size(); ++i) presetBox.addItem (userFiles[i].getFileNameWithoutExtension(), kUserIdBase + i);

    int chosen = 0;
    for (int i = 0; i < userFiles.size() && chosen == 0; ++i)
        if (userFiles[i] == PossessedProcessor::fileForPresetName (current)) chosen = kUserIdBase + i;
    for (int i = 0; i < proc.getNumPrograms() && chosen == 0; ++i)
        if (proc.getProgramName (i) == current) chosen = i + 1;
    if (chosen != 0) presetBox.setSelectedId (chosen, juce::dontSendNotification);
    else presetBox.setText (current, juce::dontSendNotification);
    deleteButton.setEnabled (chosen >= kUserIdBase);
}

void PossessedPanel::openPresetFolder()
{
    auto folder = PossessedProcessor::getUserPresetFolder();
    if (! folder.createDirectory() || ! folder.startAsProcess()) // opens the folder itself in Finder / Explorer
        showMessage ("Couldn't open the presets folder", "Your user presets live in:\n" + folder.getFullPathName());
    refreshPresetBox(); // pick up files added by hand while the plugin was open
}

void PresetMenu::showPopup()
{
    // same as ComboBox::showPopup, except the result is always reported, even when it's the item already selected
    auto* root = getRootMenu();
    if (root == nullptr || root->getNumItems() == 0) { juce::ComboBox::showPopup(); return; }
    juce::PopupMenu menu (*root);
    const int selected = getSelectedId();
    for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
        if (auto& item = it.getItem(); item.itemID != 0) item.isTicked = item.itemID == selected;
    menu.setLookAndFeel (&getLookAndFeel());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this)
                            .withItemThatMustBeVisible (selected).withInitiallySelectedItem (selected)
                            .withMinimumWidth (getWidth()).withMaximumNumColumns (1).withStandardItemHeight (getHeight()),
                        [safe = juce::Component::SafePointer<PresetMenu> (this)] (int result)
                        {
                            if (safe == nullptr) return;
                            safe->hidePopup(); // tells the ComboBox its list has closed; without this it never opens again
                            if (result == 0) return;
                            if (result == safe->getSelectedId()) { if (safe->onPick) safe->onPick (result); }
                            else safe->setSelectedId (result, juce::sendNotificationSync);
                        });
}

void PossessedPanel::stepPreset (int delta)
{
    std::vector<int> ids;
    for (int i = 0; i < proc.getNumPrograms(); ++i) ids.push_back (i + 1);
    for (int i = 0; i < userFiles.size(); ++i) ids.push_back (kUserIdBase + i);
    auto it = std::find (ids.begin(), ids.end(), presetBox.getSelectedId());
    const int pos = it == ids.end() ? 0 : (int) (it - ids.begin());
    const int n = (int) ids.size();
    presetBox.setSelectedId (ids[(size_t) (((pos + delta) % n + n) % n)], juce::sendNotificationSync);
}

void PossessedPanel::showDialog (const juce::String& title, const juce::String& message, bool withTextField, const juce::String& initialText,
                                  juce::StringArray buttons, std::function<void (int, const juce::String&)> onResult)
{
    juce::Component::SafePointer<PossessedPanel> safe (this);
    dialog = std::make_unique<PresetDialog> (title, message, withTextField, initialText, buttons,
        [safe, onResult] (int index, const juce::String& text)
        {
            // close first, then act (the result may open another dialog)
            juce::MessageManager::callAsync ([safe, onResult, index, text]
            {
                if (safe == nullptr) return;
                safe->dialog.reset();
                if (onResult) onResult (index, text);
            });
        });
    addAndMakeVisible (*dialog);
    dialog->setBounds (getLocalBounds());
}

void PossessedPanel::showMessage (const juce::String& title, const juce::String& text)
{
    showDialog (title, text, false, {}, { "OK" }, {});
}

void PossessedPanel::promptSave()
{
    const bool onUser = presetBox.getSelectedId() >= kUserIdBase;
    juce::Component::SafePointer<PossessedPanel> safe (this);
    auto doSave = [safe] (const juce::String& name)
    {
        if (safe == nullptr) return;
        if (! safe->proc.saveUserPreset (name))
            safe->showMessage ("Couldn't save preset", "Possessed couldn't write the preset file to:\n"
                                                         + PossessedProcessor::getUserPresetFolder().getFullPathName());
        else safe->refreshPresetBox();
    };

    showDialog ("SAVE PRESET", "Name your preset:", true, onUser ? proc.getCurrentPresetName() : juce::String(), { "Save", "Cancel" },
        [safe, doSave] (int button, const juce::String& text)
        {
            if (button != 0 || safe == nullptr) return;
            const auto name = text.trim();
            if (name.isEmpty()) { safe->showMessage ("SAVE PRESET", "Please enter a name for the preset."); return; }
            for (int i = 0; i < safe->proc.getNumPrograms(); ++i)
                if (safe->proc.getProgramName (i).equalsIgnoreCase (name))
                {
                    safe->showMessage ("SAVE PRESET", "\"" + name + "\" is a factory preset name. Please choose another name.");
                    return;
                }
            if (PossessedProcessor::fileForPresetName (name).existsAsFile())
            {
                safe->showDialog ("REPLACE PRESET?", "A preset named \"" + name + "\" already exists. Replace it with the current settings?",
                                  false, {}, { "Replace", "Cancel" },
                                  [doSave, name] (int b, const juce::String&) { if (b == 0) doSave (name); });
                return;
            }
            doSave (name);
        });
}

void PossessedPanel::confirmDelete()
{
    const int id = presetBox.getSelectedId();
    if (id < kUserIdBase || id - kUserIdBase >= userFiles.size()) return;
    const auto file = userFiles[id - kUserIdBase];
    juce::Component::SafePointer<PossessedPanel> safe (this);
    showDialog ("DELETE PRESET?", "Delete \"" + file.getFileNameWithoutExtension() + "\"? This can't be undone.", false, {},
                { "Delete", "Cancel" }, [safe, file] (int b, const juce::String&)
                {
                    if (b != 0 || safe == nullptr) return;
                    file.deleteFile();
                    safe->refreshPresetBox();
                });
}

//==============================================================================
PresetDialog::PresetDialog (const juce::String& t, const juce::String& m, bool withTextField, const juce::String& initialText,
                            juce::StringArray names, std::function<void (int, const juce::String&)> cb)
    : title (t), message (m), hasField (withTextField), onClose (std::move (cb))
{
    setWantsKeyboardFocus (true);
    if (hasField)
    {
        field.setText (initialText, false);
        field.setInputRestrictions (60);
        field.setSelectAllWhenFocused (true);
        field.setFont (fnt::ui (14.0f));
        field.setIndents (10, 8);
        field.onReturnKey = [this] { finish (0); };
        field.onEscapeKey = [this] { finish ((int) buttons.size() - 1); };
        addAndMakeVisible (field);
    }
    for (int i = 0; i < names.size(); ++i)
    {
        auto* b = buttons.add (new juce::TextButton (names[i].toUpperCase()));
        b->getProperties().set ("solid", true);
        b->onClick = [this, i] { finish (i); };
        addAndMakeVisible (b);
    }
}

void PresetDialog::parentHierarchyChanged()
{
    if (isShowing())
        juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<PresetDialog> (this)]
        {
            if (sp == nullptr) return;
            if (sp->hasField) sp->field.grabKeyboardFocus(); else sp->grabKeyboardFocus();
        });
}

void PresetDialog::finish (int index)
{
    if (onClose == nullptr) return;
    auto cb = std::move (onClose);
    onClose = nullptr;
    cb (index, field.getText());
}

bool PresetDialog::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::returnKey) { finish (0); return true; }
    if (k == juce::KeyPress::escapeKey) { finish ((int) buttons.size() - 1); return true; }
    return true; // keep keys from leaking to the host while the dialog is open
}

void PresetDialog::resized()
{
    panel = getLocalBounds().withSizeKeepingCentre (420, hasField ? 200 : 170);
    auto r = panel.reduced (24, 20);
    r.removeFromTop (32); // title
    r.removeFromTop (hasField ? 24 : 52); // message
    if (hasField) r.removeFromTop (4);
    if (hasField) field.setBounds (r.removeFromTop (34));
    auto row = r.removeFromBottom (32);
    for (int i = (int) buttons.size() - 1; i >= 0; --i) { buttons[i]->setBounds (row.removeFromRight (100)); row.removeFromRight (8); }
}

void PresetDialog::paint (juce::Graphics& g)
{
    g.fillAll (pal::bgDeep.withAlpha (0.78f));
    drawPanel (g, panel);
    g.setColour (pal::blue.withAlpha (0.6f)); g.drawRoundedRectangle (panel.toFloat().reduced (0.5f), 16.0f, 1.0f);
    auto r = panel.reduced (24, 20);
    g.setColour (pal::silver); g.setFont (fnt::title (18.0f, 0.04f));
    g.drawText (title, r.removeFromTop (32), juce::Justification::centredLeft);
    g.setColour (pal::text); g.setFont (fnt::ui (13.0f));
    g.drawFittedText (message, r.removeFromTop (hasField ? 24 : 52), juce::Justification::topLeft, 3);
}

//==============================================================================
// STEP SEQUENCER lane editor
namespace
{
const char* const kLaneNames[StepLaneEditor::NumLanes] = { "GATE", "PAN", "FILTER", "PITCH", "SOUND", "CHANCE", "RATCHET", "REVERSE" };
const juce::Colour kLaneColours[StepLaneEditor::NumLanes] = {
    juce::Colour (0xff2e86ff), juce::Colour (0xff35c8ff), juce::Colour (0xffff8a3d), juce::Colour (0xff9b6bff),
    juce::Colour (0xffff4fb8), juce::Colour (0xff9be34b), juce::Colour (0xffffc24b), juce::Colour (0xffc3cddf) };
const char* const kLaneTips[StepLaneEditor::NumLanes] = {
    "GATE: lit steps cut the volume (the stutter). DEPTH sets how far, SMOOTH how soft",
    "PAN: drag up for the right speaker, down for the left. Bounce the voice from side to side",
    "FILTER: a resonant low-pass per step. Drag down to close it for a talking, wah-like sweep; top = open",
    "PITCH: shift the voice up to 12 semitones up or down on each step, for a melody out of one note",
    "SOUND: hand a step to one voice character (or CLEAN). Empty steps play the sounds as they're set above",
    "CHANCE: how likely each step is to fire. A step that doesn't fire plays as an empty step in every lane",
    "RATCHET: retrigger the step 2, 3 or 4 times (s-s-s-stutter)",
    "REVERSE: lit steps play the moment just before them backwards" };
const char* const kLaneIdPrefix[StepLaneEditor::NumLanes] = { "step", "seqPan", "seqCut", "seqPitch", "seqSound", "seqChance", "seqRatchet", "seqRev" };
// SOUND lane rows, top to bottom, with their parameter values (CLEAN keeps its old value, so it isn't last in the list)
struct SoundRow { const char* name; int value; juce::uint32 colour; };
constexpr int kNumRows = 9;
const SoundRow kSoundRows[kNumRows] = {
    { "DEMON", poss::kSoundDemon, 0xff2e86ff }, { "LEGION", poss::kSoundLegion, 0xff9b6bff }, { "CASTRATO", poss::kSoundCastrato, 0xffffc24b },
    { "HELL SPAWN", poss::kSoundHellSpawn, 0xffff4fb8 }, { "WAR ZONE", poss::kSoundWarZone, 0xff9be34b }, { "TONGUES", poss::kSoundTongues, 0xffff8a3d },
    { "BANSHEE", poss::kSoundBanshee, 0xff5fe6ff }, { "SWARM", poss::kSoundSwarm, 0xff2fd9a0 }, { "CLEAN", poss::kSoundClean, 0xffe6ecf7 } };
int soundRow (float v) { const int s = juce::roundToInt (v); for (int i = 0; i < kNumRows; ++i) if (kSoundRows[i].value == s) return i; return -1; }
}

StepLaneEditor::StepLaneEditor (juce::AudioProcessorValueTreeState& s) : state (s)
{
    for (int l = 0; l < NumLanes; ++l)
        for (int i = 0; i < 16; ++i)
            params[(size_t) l][(size_t) i] = state.getParameter (kLaneIdPrefix[l] + juce::String (i));
    setRepaintsOnMouseActivity (false);
}

float StepLaneEditor::plain (int ln, int step) const
{
    auto* p = param (ln, step);
    return p != nullptr ? p->convertFrom0to1 (p->getValue()) : 0.0f;
}

void StepLaneEditor::setPlain (int ln, int step, float v)
{
    auto* p = param (ln, step);
    if (p == nullptr) return;
    const float norm = p->convertTo0to1 (p->getNormalisableRange().snapToLegalValue (v));
    if (std::abs (p->getValue() - norm) < 1.0e-6f) return;
    p->beginChangeGesture();
    p->setValueNotifyingHost (norm);
    p->endChangeGesture();
    repaint();
}

bool StepLaneEditor::laneUsed (int ln) const
{
    for (int i = 0; i < 16; ++i)
        if (auto* p = param (ln, i))
            if (std::abs (p->getValue() - p->getDefaultValue()) > 1.0e-4f) return true;
    return false;
}

void StepLaneEditor::resized()
{
    auto r = getLocalBounds();
    auto t = r.removeFromTop (26);
    for (int l = 0; l < NumLanes; ++l)
    {
        tabs[(size_t) l] = t.removeFromLeft ((int) fnt::width (fnt::bold (10.0f, 0.08f), kLaneNames[l]) + 22);
        t.removeFromLeft (4);
    }
    clearArea = t.removeFromRight (52);
    t.removeFromRight (4);
    readout = t;
    r.removeFromTop (8);
    labelCol = r.removeFromLeft (64);
    numbers = r.removeFromBottom (13);
    r.removeFromBottom (2);
    labelCol = labelCol.withBottom (r.getBottom());
    grid = r;
}

juce::Rectangle<float> StepLaneEditor::cellBounds (int step) const
{
    // 16 cells in four groups of four, with a slightly wider gap between groups
    const float groupGap = 4.0f, gw = ((float) grid.getWidth() - 3.0f * groupGap) / 16.0f;
    const float x = (float) grid.getX() + (float) step * gw + (float) (step / 4) * groupGap;
    return { x + 1.5f, (float) grid.getY(), gw - 3.0f, (float) grid.getHeight() };
}

int StepLaneEditor::stepAtX (float x) const
{
    for (int i = 0; i < 16; ++i)
    {
        const auto c = cellBounds (i).expanded (3.5f, 0);
        if (x >= c.getX() && x < c.getRight()) return i;
    }
    if (x < (float) grid.getX()) return 0;
    if (x >= (float) grid.getRight()) return 15;
    return -1;
}

float StepLaneEditor::valueForY (float y) const
{
    return juce::jlimit (0.0f, 1.0f, 1.0f - (y - (float) grid.getY()) / (float) std::max (1, grid.getHeight()));
}

juce::String StepLaneEditor::valueText (int ln, int step) const
{
    const float v = plain (ln, step);
    switch (ln)
    {
        case Gate:    return v > 0.5f ? "CUT" : "OPEN";
        case Reverse: return v > 0.5f ? "BACK" : "NORMAL";
        case Sound:   { const int r = soundRow (v); return r < 0 ? "AS SET" : juce::String (kSoundRows[r].name); }
        case Ratchet: return juce::String (juce::roundToInt (v)) + "x";
        default:      if (auto* p = param (ln, step)) return p->getText (p->getValue(), 16); return {};
    }
}

void StepLaneEditor::resetStep (int step)
{
    if (auto* p = param (lane, step)) setPlain (lane, step, p->convertFrom0to1 (p->getDefaultValue()));
    if (lane == Gate) setPlain (Gate, step, 0.0f); // reset = open (the factory pattern is only a starting point)
}

void StepLaneEditor::paintAt (juce::Point<float> pos, bool first)
{
    const int step = stepAtX (pos.x);
    if (step < 0) return;
    const float t = valueForY (pos.y);
    switch (lane)
    {
        case Gate: case Reverse:
            if (first) dragValue = plain (lane, step) > 0.5f ? 0.0f : 1.0f;
            setPlain (lane, step, dragValue);
            break;
        case Sound:
        {
            const int row = juce::jlimit (0, kNumRows - 1, (int) ((pos.y - (float) grid.getY()) / ((float) grid.getHeight() / (float) kNumRows)));
            const float v = (float) kSoundRows[row].value;
            if (first) dragValue = juce::roundToInt (plain (Sound, step)) == kSoundRows[row].value ? 0.0f : v;
            setPlain (Sound, step, dragValue);
            break;
        }
        case Pan:     { float v = t * 2.0f - 1.0f; if (std::abs (v) < 0.07f) v = 0.0f; setPlain (Pan, step, v); break; }
        case Filter:  setPlain (Filter, step, t > 0.97f ? 1.0f : t); break;
        case Pitch:   setPlain (Pitch, step, (float) juce::roundToInt (t * 24.0f - 12.0f)); break;
        case Chance:  setPlain (Chance, step, (float) juce::roundToInt (t * 20.0f) / 20.0f); break;
        case Ratchet: setPlain (Ratchet, step, (float) juce::jlimit (1, 4, 1 + (int) (t * 4.0f))); break;
        default: break;
    }
    hover = step;
}

void StepLaneEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto pos = e.position;
    lastMouse = pos;
    for (int l = 0; l < NumLanes; ++l)
        if (tabs[(size_t) l].toFloat().contains (pos)) { setLane (l); return; }
    if (clearArea.toFloat().contains (pos))
    {
        for (int i = 0; i < 16; ++i) resetStep (i);
        return;
    }
    if (! grid.toFloat().expanded (4.0f, 0).contains (pos)) return;
    if (e.mods.isPopupMenu()) { const int st = stepAtX (pos.x); if (st >= 0) resetStep (st); return; }
    dragging = true;
    paintAt (pos, true);
}

void StepLaneEditor::mouseDrag (const juce::MouseEvent& e)
{
    lastMouse = e.position;
    if (dragging) paintAt (e.position, false);
}

void StepLaneEditor::mouseUp (const juce::MouseEvent&) { dragging = false; }

void StepLaneEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! grid.toFloat().contains (e.position) || lane == Gate || lane == Reverse || lane == Sound) return; // toggles: a double-click is two clicks
    const int st = stepAtX (e.position.x);
    if (st >= 0) resetStep (st);
}

void StepLaneEditor::mouseMove (const juce::MouseEvent& e)
{
    lastMouse = e.position;
    const int h = grid.toFloat().expanded (4.0f, 0).contains (e.position) ? stepAtX (e.position.x) : -1;
    if (h != hover) { hover = h; repaint (readout); }
}

void StepLaneEditor::mouseExit (const juce::MouseEvent&) { if (hover != -1) { hover = -1; repaint (readout); } }

juce::String StepLaneEditor::getTooltip()
{
    for (int l = 0; l < NumLanes; ++l)
        if (tabs[(size_t) l].toFloat().contains (lastMouse)) return kLaneTips[l];
    if (clearArea.toFloat().contains (lastMouse)) return "Reset every step of this lane";
    if (grid.toFloat().contains (lastMouse)) return juce::String (kLaneTips[lane]) + ". Double-click or right-click a step to reset it";
    return {};
}

void StepLaneEditor::update (int currentStep, int numSteps, bool isRunning)
{
    juce::int64 h = (juce::int64) lane * 1000003 + (isRunning ? currentStep : -1) * 131 + numSteps * 7 + (isRunning ? 1 : 0);
    for (int l = 0; l < NumLanes; ++l)
        for (int i = 0; i < 16; ++i)
            if (auto* p = param (l, i))
                h = h * 31 + (juce::int64) juce::roundToInt (p->getValue() * 10000.0f);
    if (h == lastHash) return;
    lastHash = h; cur = currentStep; len = numSteps; running = isRunning;
    repaint();
}

void StepLaneEditor::paint (juce::Graphics& g)
{
    // ---- lane tabs; a lane that's been programmed shows a dot
    for (int l = 0; l < NumLanes; ++l)
    {
        const auto r = tabs[(size_t) l].toFloat().reduced (0.5f);
        const bool sel = l == lane; const auto c = kLaneColours[l];
        g.setColour (sel ? c : pal::pill); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        if (! sel) { g.setColour (c.withAlpha (0.35f)); g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f); }
        g.setColour (sel ? pal::ink : c); g.setFont (fnt::bold (10.0f, 0.08f));
        g.drawText (kLaneNames[l], r, juce::Justification::centred, false);
        if (laneUsed (l)) g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre ({ r.getRight() - 6.5f, r.getY() + 6.5f }));
    }
    g.setColour (pal::muted); g.setFont (fnt::ui (10.0f, 0.1f));
    g.drawText ("CLEAR", clearArea, juce::Justification::centred, false);
    g.setColour (pal::lineHot.withMultipliedAlpha (0.6f)); g.drawRoundedRectangle (clearArea.toFloat().reduced (0.5f), 13.0f, 1.0f);
    if (hover >= 0)
    {
        g.setColour (pal::text); g.setFont (fnt::mono (10.5f));
        g.drawFittedText (juce::String (hover + 1) + ": " + valueText (lane, hover), readout, juce::Justification::centredRight, 1, 0.7f);
    }

    // ---- scale down the left
    g.setFont (fnt::ui (9.5f, 0.04f)); g.setColour (pal::dim);
    const auto lc = labelCol.toFloat().withTrimmedRight (6.0f);
    auto label3 = [&] (const char* top, const char* mid, const char* bot)
    {
        g.drawText (top, lc.withHeight (12.0f), juce::Justification::centredLeft, false);
        g.drawText (mid, lc.withSizeKeepingCentre (lc.getWidth(), 12.0f), juce::Justification::centredLeft, false);
        g.drawText (bot, lc.withTrimmedTop (lc.getHeight() - 12.0f), juce::Justification::centredLeft, false);
    };
    const float rowH = (float) grid.getHeight() / (float) kNumRows;
    switch (lane)
    {
        case Gate:    label3 ("", "CUT", ""); break;
        case Reverse: label3 ("", "BACK", ""); break;
        case Pan:     label3 ("RIGHT", "CENTER", "LEFT"); break;
        case Filter:  label3 ("OPEN", "", "DARK"); break;
        case Pitch:   label3 ("+12 st", "0", "-12 st"); break;
        case Chance:  label3 ("ALWAYS", "50%", "NEVER"); break;
        case Ratchet:
            for (int k = 0; k < 4; ++k)
                g.drawText (juce::String (4 - k) + "x", lc.withY ((float) grid.getY() + (float) k * (float) grid.getHeight() / 4.0f).withHeight ((float) grid.getHeight() / 4.0f), juce::Justification::centredLeft, false);
            break;
        case Sound:
            g.setFont (fnt::ui (9.0f));
            for (int k = 0; k < kNumRows; ++k)
            {
                g.setColour (juce::Colour (kSoundRows[k].colour).withAlpha (0.85f));
                g.drawText (kSoundRows[k].name, labelCol.toFloat().withY ((float) grid.getY() + (float) k * rowH).withHeight (rowH), juce::Justification::centredLeft, false);
            }
            break;
        default: break;
    }

    const auto col = kLaneColours[lane];
    for (int i = 0; i < 16; ++i)
    {
        const auto c = cellBounds (i);
        const float alpha = (i < len ? 1.0f : 0.3f) * (running ? 1.0f : 0.6f), v = plain (lane, i);
        g.setColour (pal::well); g.fillRoundedRectangle (c, 5.0f);
        g.setColour (pal::lineSoft); g.drawRoundedRectangle (c.reduced (0.5f), 5.0f, 1.0f);

        auto lit = [&] (juce::Rectangle<float> r, juce::Colour k)
        {
            if (r.getHeight() < 0.5f) return;
            g.setGradientFill (juce::ColourGradient (k.withAlpha (alpha), 0, r.getY(), k.withAlpha (alpha * 0.4f), 0, std::max (r.getBottom(), r.getY() + 30.0f), false));
            g.fillRoundedRectangle (r, 3.5f);
        };
        auto idle = [&] (juce::Rectangle<float> r) { g.setColour (col.withAlpha (0.13f * alpha)); g.fillRoundedRectangle (r, 3.5f); }; // left at its neutral setting
        auto tag = [&] (const juce::String& txt, float y)
        {
            g.setColour (pal::text.withAlpha (alpha)); g.setFont (fnt::mono (10.0f));
            g.drawText (txt, c.withY (y).withHeight (13.0f), juce::Justification::centred, false);
        };
        const auto in = c.reduced (1.5f);
        const float midY = in.getCentreY();
        switch (lane)
        {
            case Gate: if (v > 0.5f) lit (in, col); break;
            case Reverse:
                if (v > 0.5f)
                {
                    lit (in, col);
                    juce::Path tri; tri.addTriangle (in.getCentreX() - 8, midY, in.getCentreX() + 6, midY - 8, in.getCentreX() + 6, midY + 8);
                    g.setColour (pal::ink.withAlpha (alpha)); g.fillPath (tri);
                }
                break;
            case Pan: case Pitch:
            {
                const float n = lane == Pan ? v : v / 12.0f;
                g.setColour (pal::lineHot.withMultipliedAlpha (0.6f)); g.fillRect (in.getX() + 2, midY - 0.5f, in.getWidth() - 4, 1.0f);
                if (std::abs (n) > 1e-3f)
                {
                    const float h = std::abs (n) * in.getHeight() * 0.5f;
                    lit (n > 0 ? in.withTop (midY - h).withBottom (midY) : in.withTop (midY).withBottom (midY + h), col);
                    tag (lane == Pitch ? (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)) : juce::String (v > 0 ? "R" : "L"), n > 0 ? midY + 2.0f : midY - 15.0f);
                }
                break;
            }
            case Filter: case Chance:
            {
                const auto b = in.withTop (in.getBottom() - juce::jlimit (0.0f, 1.0f, v) * in.getHeight());
                if (v > 0.995f) idle (b); else lit (b, col);
                if (lane == Chance && v < 0.995f) tag (juce::String (juce::roundToInt (v * 100.0f)), in.getY() + 1.0f);
                break;
            }
            case Ratchet:
            {
                const int n = juce::jlimit (1, 4, juce::roundToInt (v));
                const float ch = in.getHeight() / 4.0f;
                for (int k = 0; k < n; ++k)
                {
                    const auto block = juce::Rectangle<float> (in.getX(), in.getBottom() - (float) (k + 1) * ch + 1.0f, in.getWidth(), ch - 2.0f);
                    if (n > 1) lit (block, col); else idle (block);
                }
                break;
            }
            case Sound:
            {
                g.setColour (pal::lineSoft);
                for (int k = 1; k < kNumRows; ++k) g.fillRect (in.getX() + 3, (float) grid.getY() + (float) k * rowH - 0.5f, in.getWidth() - 6, 1.0f);
                const int row = soundRow (v);
                if (row >= 0) lit (juce::Rectangle<float> (in.getX(), (float) grid.getY() + (float) row * rowH + 1.0f, in.getWidth(), rowH - 2.0f), juce::Colour (kSoundRows[row].colour));
                break;
            }
            default: break;
        }
        const bool head = running && i == cur;
        if (head) { g.setColour (pal::text); g.drawRoundedRectangle (c.reduced (0.5f), 5.0f, 1.6f); }
        g.setColour (head ? pal::text : pal::dim.withMultipliedAlpha (i < len ? 1.0f : 0.4f)); g.setFont (fnt::mono (9.5f));
        g.drawText (juce::String (i + 1), c.withY ((float) numbers.getY()).withHeight ((float) numbers.getHeight()), juce::Justification::centred, false);
    }
}

//==============================================================================
// The window: resizable from 60% to 150% (drag the corner), opening at a size that fits the screen
PossessedEditor::PossessedEditor (PossessedProcessor& p) : AudioProcessorEditor (&p), panel (p), proc (p)
{
    constexpr int W = PossessedPanel::kW, H = PossessedPanel::kH;
    addAndMakeVisible (panel);
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) W / (double) H);
    setResizeLimits (W * 6 / 10, H * 6 / 10, W * 3 / 2, H * 3 / 2);
    int w = proc.editorWidth.load();
    if (w <= 0)
    {
        w = W;
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) // leave room for the DAW's own title bar
            w = juce::jlimit (W * 6 / 10, W, juce::roundToInt ((d->userBounds.getHeight() - 90.0f) * (float) W / (float) H));
    }
    setSize (w, juce::roundToInt ((double) w * H / W));
    ready = true;
}

void PossessedEditor::paint (juce::Graphics& g) { g.fillAll (pal::bgDeep); }

void PossessedEditor::resized()
{
    panel.setBounds (0, 0, PossessedPanel::kW, PossessedPanel::kH);
    panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) PossessedPanel::kW, (float) getHeight() / (float) PossessedPanel::kH));
    if (ready) proc.editorWidth.store (getWidth());
}
