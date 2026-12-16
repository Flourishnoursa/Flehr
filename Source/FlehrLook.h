#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "FxChain.h"
#include "FxParams.h"

// Shared look for Flehr and FlehrFX: greens on near-black, Barlow type.
namespace FPal
{
    const juce::Colour bg      { 0xff030605 };
    const juce::Colour tile    { 0xff0a110e };
    const juce::Colour tileHi  { 0xff13201a };
    const juce::Colour outline { 0xff3a4a43 };
    const juce::Colour grid    { 0xff16201b };
    const juce::Colour text    { 0xffe4efe9 };
    const juce::Colour muted   { 0xff8fa59a };
    const juce::Colour dim     { 0xff4a5a52 };
    const juce::Colour mint    { 0xff3ee0a1 };
    const juce::Colour teal    { 0xff2fc9c2 };
    const juce::Colour leaf    { 0xff8be04e };
    const juce::Colour pollen  { 0xffe8d84a };
    const juce::Colour coral   { 0xffff7a6b };
    inline juce::Colour fxColour (int f) { const juce::Colour c[6] = { coral, mint, teal, pollen, leaf, coral }; return c[juce::jlimit (0, 5, f)]; }
    inline juce::Colour branchColour (int type) { const juce::Colour c[6] = { mint, mint, teal, pollen, leaf, coral }; return c[juce::jlimit (0, 5, type)]; }
}

namespace flehr
{
    extern const char* seasonNames[4];
    inline uint32_t packOrder (const std::array<int, numFx>& o) { uint32_t v = 0; for (int i = 0; i < numFx; ++i) v |= (uint32_t) (o[(size_t) i] & 15) << (i * 4); return v; }
    inline std::array<int, numFx> unpackOrder (uint32_t v) { std::array<int, numFx> o {}; for (int i = 0; i < numFx; ++i) o[(size_t) i] = (int) ((v >> (i * 4)) & 15); return o; }
    juce::PathStrokeType roundStroke (float t);
    void drawLogo (juce::Graphics&, juce::Rectangle<float> area, bool fxVariant);
}

class FLnF : public juce::LookAndFeel_V4
{
public:
    FLnF();
    juce::Font thin (float h) const;
    juce::Font light (float h) const;
    juce::Font label (float h, float tracking = 0.2f) const;
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawPopupMenuBackground (juce::Graphics&, int, int) override;
    juce::Font getPopupMenuFont() override { return label (15.0f, 0.05f); }
    static FLnF& of (juce::Component& c) { return dynamic_cast<FLnF&> (c.getLookAndFeel()); }
private:
    juce::Typeface::Ptr tfThin, tfLight, tfRegular;
};

// A rounded tile with an outline, used everywhere.
void drawTile (juce::Graphics&, juce::Rectangle<float>, float radius = 16.0f, juce::Colour fill = FPal::tile, juce::Colour edge = FPal::outline);

// Thin bar slider: label on the left, value on the right are drawn by the owner.
struct BarSlider : public juce::Slider
{
    BarSlider() : juce::Slider (juce::Slider::LinearHorizontal, juce::Slider::NoTextBox) { setColour (juce::Slider::trackColourId, FPal::mint); setMouseDragSensitivity (220); }
};

// Credit link shown in both plugins.
struct CreditLink : public juce::Component
{
    CreditLink() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override { juce::URL ("https://soundcloud.com/sawdat").launchInDefaultBrowser(); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
};

// ---- one effect: name, on/off switch, three controls and mix -----------------
class FxTile : public juce::Component
{
public:
    FxTile (juce::AudioProcessorValueTreeState&, int fxIndex, bool big);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void refresh() { repaint(); }
    int position = 0;   // place in the chain, 1..6 (shown as the number)
private:
    void drawCurve (juce::Graphics&, juce::Rectangle<float>);
    juce::Rectangle<float> switchArea() const;
    juce::AudioProcessorValueTreeState& state;
    const int fx; const bool big;
    std::array<BarSlider, 4> bars;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> att;
    juce::Rectangle<float> curveArea;
    std::array<juce::Rectangle<int>, 4> rowArea;
};

// Chips for the chain order; drag one to move it.
class ChainStrip : public juce::Component
{
public:
    ChainStrip (juce::AudioProcessorValueTreeState& s, std::function<std::array<int, flehr::numFx>()> get, std::function<void (const std::array<int, flehr::numFx>&)> set)
        : state (s), getOrder (std::move (get)), setOrder (std::move (set)) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = -1; repaint(); }
private:
    juce::Rectangle<float> chip (int slot) const;
    juce::AudioProcessorValueTreeState& state;
    std::function<std::array<int, flehr::numFx>()> getOrder;
    std::function<void (const std::array<int, flehr::numFx>&)> setOrder;
    int dragging = -1;
};

// Six tiles in a grid (3x2 for FlehrFX, 2x3 inside Flehr).
class FxRack : public juce::Component
{
public:
    FxRack (juce::AudioProcessorValueTreeState&, int columns, bool big);
    void resized() override;
    void refresh (const std::array<int, flehr::numFx>& order);
private:
    std::vector<std::unique_ptr<FxTile>> tiles;
    int cols;
};

// Two vertical peak bars with a dB readout.
struct StereoMeter : public juce::Component
{
    void paint (juce::Graphics&) override;
    void setLevels (float l, float r);
    juce::String title;
    float levelL = 0, levelR = 0, held = 0;
};

// Season row: four buttons bound to a choice parameter.
class SeasonRow : public juce::Component, private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
{
public:
    SeasonRow (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    ~SeasonRow() override;
    void resized() override;
private:
    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override;
    juce::AudioProcessorValueTreeState& state; juce::String id;
    std::array<juce::TextButton, 4> buttons;
};
