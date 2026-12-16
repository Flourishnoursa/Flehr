#include "FlehrLook.h"
#include "BinaryData.h"
#include <cmath>

using namespace juce;
using namespace flehr;

namespace flehr
{
const char* seasonNames[4] = { "SPROUT", "YOUNG", "GROWN", "BLOOM" };
PathStrokeType roundStroke (float t) { return PathStrokeType (t, PathStrokeType::curved, PathStrokeType::rounded); }

void drawLogo (Graphics& g, Rectangle<float> a, bool fxVariant)
{
    const float s = a.getWidth() / 52.0f;
    auto P = [&] (float x, float y) { return Point<float> (a.getX() + x * s, a.getY() + y * s); };
    Path stem; stem.startNewSubPath (P (26, 48)); stem.lineTo (P (26, 22));
    g.setColour (FPal::mint); g.strokePath (stem, roundStroke (2.2f * s));
    Path l1; l1.startNewSubPath (P (26, 30)); l1.cubicTo (P (18, 30), P (12, 24), P (12, 16)); l1.cubicTo (P (20, 16), P (26, 22), P (26, 30)); l1.closeSubPath();
    g.strokePath (l1, roundStroke (2.0f * s));
    Path l2; l2.startNewSubPath (P (26, 24)); l2.cubicTo (P (34, 24), P (40, 18), P (40, 10)); l2.cubicTo (P (32, 10), P (26, 16), P (26, 24)); l2.closeSubPath();
    g.setColour (FPal::teal); g.strokePath (l2, roundStroke (2.0f * s));
    if (fxVariant)
    {
        Path w; w.startNewSubPath (P (4, 40)); w.cubicTo (P (10, 34), P (16, 46), P (22, 40));
        w.startNewSubPath (P (30, 40)); w.cubicTo (P (36, 34), P (42, 46), P (48, 40));
        g.setColour (FPal::pollen); g.strokePath (w, roundStroke (2.0f * s));
    }
    else
    {
        g.setColour (FPal::pollen); g.fillEllipse (Rectangle<float> (8 * s, 8 * s).withCentre (P (26, 12)));
        Path ground; ground.startNewSubPath (P (14, 48)); ground.lineTo (P (38, 48));
        g.setColour (FPal::dim); g.strokePath (ground, roundStroke (2.0f * s));
    }
}
}

void drawTile (Graphics& g, Rectangle<float> r, float radius, Colour fill, Colour edge)
{
    r = r.reduced (1.0f);
    g.setColour (fill); g.fillRoundedRectangle (r, radius);
    g.setColour (edge); g.drawRoundedRectangle (r, radius, 2.0f);
}

// ============================================================================
FLnF::FLnF()
{
    tfThin    = Typeface::createSystemTypefaceFor (BinaryData::BarlowExtraLight_ttf, (size_t) BinaryData::BarlowExtraLight_ttfSize);
    tfLight   = Typeface::createSystemTypefaceFor (BinaryData::BarlowLight_ttf,      (size_t) BinaryData::BarlowLight_ttfSize);
    tfRegular = Typeface::createSystemTypefaceFor (BinaryData::BarlowRegular_ttf,    (size_t) BinaryData::BarlowRegular_ttfSize);
    setColour (PopupMenu::backgroundColourId, FPal::tile);
    setColour (PopupMenu::textColourId, FPal::text);
    setColour (PopupMenu::highlightedBackgroundColourId, FPal::tileHi);
    setColour (PopupMenu::highlightedTextColourId, FPal::mint);
    setColour (TooltipWindow::backgroundColourId, FPal::tile);
    setColour (TooltipWindow::textColourId, FPal::text);
    setColour (TooltipWindow::outlineColourId, FPal::outline);
}
Font FLnF::thin (float h) const  { return Font (FontOptions().withTypeface (tfThin).withHeight (h)); }
Font FLnF::light (float h) const { return Font (FontOptions().withTypeface (tfLight).withHeight (h)); }
Font FLnF::label (float h, float tr) const { return Font (FontOptions().withTypeface (tfRegular).withHeight (h).withKerningFactor (tr)); }
Typeface::Ptr FLnF::getTypefaceForFont (const Font& f) { return tfLight != nullptr ? tfLight : LookAndFeel_V4::getTypefaceForFont (f); }

void FLnF::drawPopupMenuBackground (Graphics& g, int w, int h)
{
    g.fillAll (FPal::tile);
    g.setColour (FPal::outline);
    g.drawRect (0, 0, w, h, 1);
}

// Nature knobs: thick arc, value in the middle, name and hint underneath.
void FLnF::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const bool hasHint = s.getProperties().contains ("hint");
    auto text = r.removeFromBottom (hasHint ? 32.0f : 18.0f);
    const float size = jmin (r.getWidth(), r.getHeight());
    auto b = Rectangle<float> (size, size).withCentre (r.getCentre()).reduced (6.0f);
    const float rad = b.getWidth() * 0.5f, cx = b.getCentreX(), cy = b.getCentreY();
    const Colour c = s.getProperties().contains ("col") ? Colour ((uint32) (int64) s.getProperties()["col"]) : FPal::mint;
    const float stroke = jmax (5.0f, rad * 0.22f);
    Path track; track.addCentredArc (cx, cy, rad, rad, 0, a0, a1, true);
    g.setColour (FPal::outline); g.strokePath (track, roundStroke (stroke));
    Path arc; arc.addCentredArc (cx, cy, rad, rad, 0, a0, jmax (a0 + 0.02f, a0 + pos * (a1 - a0)), true);
    g.setColour (s.isMouseOverOrDragging() ? c.brighter (0.25f) : c); g.strokePath (arc, roundStroke (stroke));
    g.setColour (FPal::text);
    g.setFont (light (rad > 30 ? 19.0f : 17.0f));
    g.drawText (s.getTextFromValue (s.getValue()), b, Justification::centred);
    g.setFont (label (12.0f, 0.25f));
    g.drawText (s.getName(), text.removeFromTop (16.0f), Justification::centred);
    if (hasHint)
    {
        g.setColour (FPal::muted);
        g.setFont (light (12.0f));
        g.drawText (s.getProperties()["hint"].toString(), text, Justification::centredTop);
    }
}

// Bar sliders: a thin rounded bar with the value filled in.
void FLnF::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float, float, float, Slider::SliderStyle, Slider& s)
{
    const float th = s.getProperties().contains ("thick") ? 6.0f : 5.0f;
    auto r = Rectangle<float> ((float) x, (float) y + h * 0.5f - th * 0.5f, (float) w, th);
    g.setColour (FPal::grid);
    g.fillRoundedRectangle (r, th * 0.5f);
    const double norm = s.valueToProportionOfLength (s.getValue());
    Colour c = s.findColour (Slider::trackColourId);
    if (s.isMouseOverOrDragging()) c = c.brighter (0.25f);
    g.setColour (c);
    if (s.getProperties().contains ("bipolar"))
    {
        const float cx = r.getCentreX(), vx = r.getX() + (float) norm * r.getWidth();
        g.fillRoundedRectangle (Rectangle<float> (jmin (cx, vx), r.getY(), jmax (th, std::abs (vx - cx)), th), th * 0.5f);
        g.setColour (FPal::muted); g.fillRect (cx - 0.75f, r.getY() - 3.0f, 1.5f, th + 6.0f);
    }
    else
        g.fillRoundedRectangle (r.withWidth (jmax (th, (float) norm * r.getWidth())), th * 0.5f);
}

void FLnF::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    const float rad = b.getProperties().contains ("radius") ? (float) b.getProperties()["radius"] : 9.0f;
    const Colour accent = b.getProperties().contains ("col") ? Colour ((uint32) (int64) b.getProperties()["col"]) : FPal::mint;
    const bool hiEdge = on || b.getProperties().contains ("lit");
    g.setColour (down ? FPal::tileHi.brighter (0.1f) : (over ? FPal::tileHi : (b.getProperties().contains ("tileFill") ? FPal::tile : FPal::bg)));
    g.fillRoundedRectangle (r, rad);
    g.setColour (hiEdge ? accent : FPal::outline);
    g.drawRoundedRectangle (r, rad, b.getProperties().contains ("thin") ? 1.0f : 2.0f);
}

void FLnF::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    auto r = b.getLocalBounds().toFloat();
    const bool on = b.getToggleState();
    const Colour accent = b.getProperties().contains ("col") ? Colour ((uint32) (int64) b.getProperties()["col"]) : FPal::mint;
    Colour c = (on || b.getProperties().contains ("accentText")) ? accent : FPal::muted;
    if (b.getProperties().contains ("plainText")) c = on ? accent : FPal::text;

    if (b.getProperties().contains ("icon"))
    {
        // GROW / MUTATE / PRUNE: small drawn icon above the word
        const int t = (int) b.getProperties()["icon"];
        auto ic = Rectangle<float> (22.0f, 18.0f).withCentre ({ r.getCentreX(), r.getCentreY() - 8.0f });
        auto P = [&] (float px, float py) { return Point<float> (ic.getX() + px, ic.getY() + py); };
        Path p;
        if (t == 0) { p.startNewSubPath (P (11, 17)); p.lineTo (P (11, 6)); p.startNewSubPath (P (11, 9)); p.cubicTo (P (7, 9), P (4, 6), P (4, 2)); p.cubicTo (P (8, 2), P (11, 5), P (11, 9)); p.startNewSubPath (P (11, 7)); p.cubicTo (P (15, 7), P (18, 4), P (18, 1)); }
        else if (t == 1) { p.startNewSubPath (P (3, 15)); p.cubicTo (P (8, 15), P (6, 3), P (11, 3)); p.cubicTo (P (16, 3), P (14, 15), P (19, 15)); }
        else { p.startNewSubPath (P (4, 4)); p.lineTo (P (18, 14)); p.startNewSubPath (P (4, 14)); p.lineTo (P (18, 4)); }
        g.setColour (accent); g.strokePath (p, roundStroke (1.8f));
        if (t == 1) { g.setColour (FPal::pollen); g.fillEllipse (Rectangle<float> (4, 4).withCentre (P (11, 3))); }
        if (t == 2) { g.setColour (accent); g.drawEllipse (Rectangle<float> (5, 5).withCentre (P (4, 4)), 1.0f); g.drawEllipse (Rectangle<float> (5, 5).withCentre (P (4, 14)), 1.0f); }
        g.setColour (accent);
        g.setFont (label (11.0f, 0.28f));
        g.drawText (b.getButtonText(), r.withTop (r.getCentreY() + 5.0f), Justification::centredTop);
        return;
    }
    g.setColour (c);
    const float fs = b.getProperties().contains ("fontSize") ? (float) b.getProperties()["fontSize"] : 12.0f;
    if (b.getProperties().contains ("lightFont")) g.setFont (light (fs));
    else g.setFont (label (fs, b.getProperties().contains ("tracking") ? (float) b.getProperties()["tracking"] : 0.25f));
    auto tr = r.reduced (10.0f, 0.0f);
    if (b.getProperties().contains ("right"))
    {
        g.setColour (FPal::muted);
        g.setFont (light (11.0f));
        g.drawText (b.getProperties()["right"].toString(), tr, Justification::centredRight);
        g.setColour (c);
        g.setFont (light (fs));
    }
    g.drawText (b.getButtonText(), tr, b.getProperties().contains ("left") ? Justification::centredLeft : Justification::centred);
}

// Pill switch with a dot.
void FLnF::drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    const Colour c = b.getProperties().contains ("col") ? Colour ((uint32) (int64) b.getProperties()["col"]) : FPal::mint;
    g.setColour (FPal::bg); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (on ? c : (over ? FPal::muted : FPal::outline)); g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
    const float d = r.getHeight() - 8.0f;
    auto dot = Rectangle<float> (d, d).withCentre ({ on ? r.getRight() - 4.0f - d * 0.5f : r.getX() + 4.0f + d * 0.5f, r.getCentreY() });
    g.setColour (on ? c : FPal::dim); g.fillEllipse (dot);
}

// ============================================================================
void CreditLink::paint (Graphics& g)
{
    auto& lf = FLnF::of (*this);
    g.setFont (lf.light (13.0f));
    g.setColour (isMouseOver() ? FPal::mint : FPal::muted);
    g.drawText ("Made by Sawdat", getLocalBounds(), Justification::centredRight);
}

// ============================================================================
FxTile::FxTile (AudioProcessorValueTreeState& s, int f, bool b) : state (s), fx (f), big (b)
{
    for (int k = 0; k < 4; ++k)
    {
        auto& bar = bars[(size_t) k];
        bar.setColour (Slider::trackColourId, k == 3 ? FPal::text : FPal::fxColour (fx));
        if (big) bar.getProperties().set ("thick", true);
        bar.onValueChange = [this] { repaint(); };
        addAndMakeVisible (bar);
        att.push_back (std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (state, k < 3 ? fxid::p (fx, k) : fxid::mix (fx), bar));
    }
    bars[3].setTooltip ("How much of this effect you hear");
}

Rectangle<float> FxTile::switchArea() const
{
    return big ? Rectangle<float> ((float) getWidth() - 16.0f - 48.0f, 18.0f, 48.0f, 26.0f)
               : Rectangle<float> ((float) getWidth() - 12.0f - 40.0f, 10.0f, 40.0f, 22.0f);
}

void FxTile::resized()
{
    auto r = getLocalBounds().reduced (big ? 16 : 12, big ? 14 : 10);
    r.removeFromTop (big ? 34 : 24);
    if (big) { r.removeFromTop (8); curveArea = r.removeFromTop (48).toFloat(); r.removeFromTop (6); }
    const int labelW = big ? 76 : 70, valueW = big ? 54 : 52, gap = 8;
    const int rowH = jmin (big ? 30 : 26, r.getHeight() / 4);
    for (int k = 0; k < 4; ++k)
    {
        auto row = r.removeFromTop (rowH);
        rowArea[(size_t) k] = row;
        bars[(size_t) k].setBounds (row.withTrimmedLeft (labelW + gap).withTrimmedRight (valueW + gap));
    }
}

void FxTile::mouseUp (const MouseEvent& e)
{
    if (switchArea().expanded (4).contains (e.position))
        if (auto* p = state.getParameter (fxid::on (fx)))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
            p->endChangeGesture();
            repaint();
        }
}

void FxTile::paint (Graphics& g)
{
    auto& lf = FLnF::of (*this);
    const bool on = state.getRawParameterValue (fxid::on (fx))->load() > 0.5f;
    const Colour c = FPal::fxColour (fx);
    g.setOpacity (1.0f);
    drawTile (g, getLocalBounds().toFloat(), big ? 16.0f : 14.0f, big ? FPal::tile : FPal::bg, on ? c.withAlpha (0.85f) : FPal::outline);

    auto head = getLocalBounds().reduced (big ? 16 : 12, big ? 14 : 10).removeFromTop (big ? 34 : 24).toFloat();
    if (big)
    {
        g.setColour (on ? c : FPal::muted);
        g.setFont (lf.thin (30.0f));
        g.drawText (String (position), head.removeFromLeft (26.0f), Justification::centredLeft);
        head.removeFromLeft (8.0f);
        auto t = head.withTrimmedRight (60.0f);
        g.setFont (lf.label (17.0f, 0.24f));
        g.drawText (fxNames[fx], t.removeFromTop (19.0f), Justification::centredLeft);
        g.setColour (FPal::muted);
        g.setFont (lf.light (13.0f));
        g.drawText (fxSubs[fx], t, Justification::centredLeft);
    }
    else
    {
        g.setColour (FPal::muted);
        g.setFont (lf.light (12.0f));
        g.drawText (String (position), head.removeFromLeft (12.0f), Justification::centredLeft);
        head.removeFromLeft (4.0f);
        g.setColour (on ? c : FPal::muted);
        g.setFont (lf.label (15.0f, 0.2f));
        const float nw = lf.label (15.0f, 0.2f).getStringWidthFloat (fxNames[fx]) + 10.0f;
        g.drawText (fxNames[fx], head.removeFromLeft (nw), Justification::centredLeft);
        g.setColour (FPal::muted);
        g.setFont (lf.light (12.0f));
        g.drawText (fxSubs[fx], head.withTrimmedRight (50.0f), Justification::centredLeft);
    }

    // switch
    auto sw = switchArea();
    g.setColour (big ? FPal::bg : FPal::tile); g.fillRoundedRectangle (sw, sw.getHeight() * 0.5f);
    g.setColour (on ? c : FPal::outline); g.drawRoundedRectangle (sw, sw.getHeight() * 0.5f, 1.0f);
    const float d = sw.getHeight() - 8.0f;
    g.setColour (on ? c : FPal::dim);
    g.fillEllipse (Rectangle<float> (d, d).withCentre ({ on ? sw.getRight() - 4.0f - d * 0.5f : sw.getX() + 4.0f + d * 0.5f, sw.getCentreY() }));

    if (big) drawCurve (g, curveArea);

    for (int k = 0; k < 4; ++k)
    {
        auto row = rowArea[(size_t) k].toFloat();
        g.setColour (FPal::muted);
        g.setFont (lf.label (big ? 13.0f : 12.0f, 0.08f));
        g.drawText (k < 3 ? fxParamNames[fx][k] : "MIX", row.withWidth (big ? 76.0f : 70.0f), Justification::centredLeft);
        g.setColour (FPal::text);
        g.setFont (lf.light (big ? 13.0f : 12.0f));
        const float v = (float) bars[(size_t) k].getValue();
        g.drawText (k < 3 ? fxParamText (fx, k, v) : String (roundToInt (v * 100.0f)) + "%", row.removeFromRight (big ? 54.0f : 52.0f), Justification::centredRight);
    }
    if (! on)
    {
        g.setColour (FPal::bg.withAlpha (0.35f));
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (3.0f), 14.0f);
    }
}

// A small picture of what each effect does with its current settings.
void FxTile::drawCurve (Graphics& g, Rectangle<float> a)
{
    g.setColour (FPal::bg); g.fillRoundedRectangle (a, 10.0f);
    auto r = a.reduced (8.0f, 6.0f);
    float p[3]; for (int k = 0; k < 3; ++k) p[k] = (float) bars[(size_t) k].getValue();
    Path path;
    const int N = 90;
    for (int i = 0; i <= N; ++i)
    {
        const float t = (float) i / N;
        float y = 0.5f;
        switch (fx)
        {
            case 0: { const float x = t * 2.0f - 1.0f, d = 1.0f + p[0] * 8.0f; y = 0.5f - 0.45f * std::tanh (x * d) / std::tanh (d); break; }
            case 1: y = 0.5f - 0.42f * (0.25f + 0.75f * p[1]) * std::sin (t * MathConstants<float>::twoPi * (1.0f + p[0] * 4.0f)); break;
            case 2: { const float fc = 0.05f + p[0] * 0.9f, f = t; const float q = 1.0f + p[1] * 6.0f;
                      const float x = f / fc; const float mag = 1.0f / std::sqrt (std::pow (1.0f - x * x, 2.0f) + std::pow (x / q, 2.0f));
                      y = 0.85f - 0.55f * jlimit (0.0f, 1.6f, mag) / 1.6f * 1.4f; break; }
            case 3: { const float tap = 0.1f + p[0] * 0.25f; const int k = (int) (t / tap); const float local = std::fmod (t, tap) / tap;
                      y = 0.9f - (local < 0.12f ? 0.8f * std::pow (0.3f + p[2] * 0.6f, (float) k) : 0.0f); break; }
            case 4: y = 0.9f - 0.8f * std::exp (-t * (1.0f + (1.0f - p[0]) * 8.0f)) * (0.85f + 0.15f * std::sin (t * 140.0f) * (1.0f - p[1])); break;
            default: { const float steps = 2.0f + (1.0f - p[0]) * 14.0f; const float x = t * 2.0f - 1.0f;
                       y = 0.5f - 0.45f * std::round (x * steps) / steps; break; }
        }
        const Point<float> pt (r.getX() + t * r.getWidth(), r.getY() + jlimit (0.0f, 1.0f, y) * r.getHeight());
        if (i == 0) path.startNewSubPath (pt); else path.lineTo (pt);
    }
    g.setColour (FPal::fxColour (fx));
    g.strokePath (path, roundStroke (2.0f));
}

// ============================================================================
Rectangle<float> ChainStrip::chip (int slot) const
{
    const float gap = 22.0f, w = ((float) getWidth() - gap * (numFx - 1)) / numFx;
    return { slot * (w + gap), (float) getHeight() * 0.5f - 15.0f, w, 30.0f };
}

void ChainStrip::paint (Graphics& g)
{
    auto& lf = FLnF::of (*this);
    const auto order = getOrder();
    for (int i = 0; i < numFx; ++i)
    {
        const int f = order[(size_t) i];
        const bool on = state.getRawParameterValue (fxid::on (f))->load() > 0.5f;
        auto r = chip (i);
        if (i == dragging) { g.setColour (FPal::tileHi); g.fillRoundedRectangle (r, 15.0f); }
        g.setColour (on ? FPal::fxColour (f) : FPal::outline);
        g.drawRoundedRectangle (r.reduced (0.5f), 15.0f, 1.0f);
        g.setColour (on ? FPal::fxColour (f) : FPal::muted);
        g.setFont (lf.label (12.0f, 0.18f));
        g.drawText (fxNames[f], r, Justification::centred);
        if (i < numFx - 1)
        {
            const float ax = r.getRight() + 6.0f, ay = r.getCentreY();
            Path arrow; arrow.startNewSubPath (ax, ay); arrow.lineTo (ax + 10.0f, ay);
            arrow.startNewSubPath (ax + 6.0f, ay - 4.0f); arrow.lineTo (ax + 10.0f, ay); arrow.lineTo (ax + 6.0f, ay + 4.0f);
            g.setColour (FPal::outline); g.strokePath (arrow, roundStroke (1.4f));
        }
    }
}

void ChainStrip::mouseDown (const MouseEvent& e)
{
    dragging = -1;
    for (int i = 0; i < numFx; ++i) if (chip (i).contains (e.position)) dragging = i;
    repaint();
}

void ChainStrip::mouseDrag (const MouseEvent& e)
{
    if (dragging < 0) return;
    const float slotW = (float) getWidth() / numFx;
    const int target = jlimit (0, numFx - 1, (int) (e.position.x / slotW));
    if (target != dragging)
    {
        auto o = getOrder();
        const int f = o[(size_t) dragging];
        std::vector<int> v (o.begin(), o.end());
        v.erase (v.begin() + dragging);
        v.insert (v.begin() + target, f);
        for (int i = 0; i < numFx; ++i) o[(size_t) i] = v[(size_t) i];
        setOrder (o);
        dragging = target;
    }
    repaint();
}

// ============================================================================
FxRack::FxRack (AudioProcessorValueTreeState& s, int columns, bool big) : cols (columns)
{
    for (int f = 0; f < numFx; ++f)
    {
        tiles.push_back (std::make_unique<FxTile> (s, f, big));
        addAndMakeVisible (*tiles.back());
    }
}

void FxRack::refresh (const std::array<int, numFx>& order)
{
    bool changed = false;
    for (int i = 0; i < numFx; ++i)
    {
        auto& t = *tiles[(size_t) order[(size_t) i]];
        if (t.position != i + 1) { t.position = i + 1; changed = true; }
        t.refresh();
    }
    if (changed) resized();
}

void FxRack::resized()
{
    const int rows = (numFx + cols - 1) / cols, gap = 12;
    const int w = (getWidth() - gap * (cols - 1)) / cols, h = (getHeight() - gap * (rows - 1)) / rows;
    // tiles appear in chain order, reading left to right
    std::vector<FxTile*> sorted;
    for (auto& t : tiles) sorted.push_back (t.get());
    std::sort (sorted.begin(), sorted.end(), [] (FxTile* a, FxTile* b) { return a->position < b->position; });
    for (int i = 0; i < numFx; ++i)
        sorted[(size_t) i]->setBounds ((i % cols) * (w + gap), (i / cols) * (h + gap), w, h);
}

// ============================================================================
void StereoMeter::setLevels (float l, float r)
{
    levelL = jmax (l, levelL * 0.85f);
    levelR = jmax (r, levelR * 0.85f);
    held = jmax (jmax (l, r), held * 0.97f);
    repaint();
}

void StereoMeter::paint (Graphics& g)
{
    auto& lf = FLnF::of (*this);
    drawTile (g, getLocalBounds().toFloat());
    auto r = getLocalBounds().reduced (0, 10);
    g.setColour (FPal::muted);
    g.setFont (lf.label (11.0f, 0.28f));
    g.drawText (title, r.removeFromTop (16), Justification::centred);
    auto txt = r.removeFromBottom (20);
    const float db = Decibels::gainToDecibels (held, -60.0f);
    g.setColour (FPal::text);
    g.setFont (lf.light (13.0f));
    g.drawText (db <= -59.5f ? String ("-inf") : String (db, 1), txt, Justification::centred);
    r.removeFromTop (8); r.removeFromBottom (6);
    auto bars = r.withSizeKeepingCentre (24, r.getHeight()).toFloat();
    auto fill = [&] (Rectangle<float> b, float lvl)
    {
        g.setColour (FPal::grid); g.fillRoundedRectangle (b, 3.0f);
        const float norm = jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (lvl, -60.0f) + 60.0f) / 63.0f);
        g.setColour (lvl > 1.0f ? FPal::coral : FPal::mint);
        g.fillRoundedRectangle (b.withTop (b.getBottom() - norm * b.getHeight()), 3.0f);
    };
    fill (bars.removeFromLeft (10.0f), levelL);
    bars.removeFromLeft (4.0f);
    fill (bars.removeFromLeft (10.0f), levelR);
}

// ============================================================================
SeasonRow::SeasonRow (AudioProcessorValueTreeState& s, const String& paramId) : state (s), id (paramId)
{
    for (int i = 0; i < 4; ++i)
    {
        auto& b = buttons[(size_t) i];
        b.setButtonText (seasonNames[i]);
        b.setClickingTogglesState (false);
        b.onClick = [this, i]
        {
            if (auto* p = state.getParameter (id))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (p->convertTo0to1 ((float) i));
                p->endChangeGesture();
            }
        };
        addAndMakeVisible (b);
    }
    state.addParameterListener (id, this);
    handleAsyncUpdate();
}

SeasonRow::~SeasonRow() { state.removeParameterListener (id, this); }

void SeasonRow::handleAsyncUpdate()
{
    const int cur = (int) state.getRawParameterValue (id)->load();
    for (int i = 0; i < 4; ++i) buttons[(size_t) i].setToggleState (i == cur, dontSendNotification);
}

void SeasonRow::resized()
{
    const int gap = 6, w = (getWidth() - gap * 3) / 4;
    for (int i = 0; i < 4; ++i) buttons[(size_t) i].setBounds (i * (w + gap), 0, w, getHeight());
}
