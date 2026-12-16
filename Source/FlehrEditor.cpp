#include "FlehrEditor.h"
#include <cmath>

using namespace juce;
using namespace flehr;

namespace
{
    struct JsRng   // same generator as the concept board, so a seed draws the same tree
    {
        uint32_t a;
        float operator()() { a += 0x6D2B79F5u; uint32_t t = a; t = (t ^ (t >> 15)) * (t | 1u); t = (t + ((t ^ (t >> 7)) * (t | 61u))) ^ t; return (float) ((t ^ (t >> 14))) / 4294967296.0f; }
    };
    String hzText (float f) { return f >= 1000.0f ? String (f / 1000.0f, 1) + "k" : String (roundToInt (f)); }
    const char* paramNames[5] = { "PITCH", "LEVEL", "SPREAD", "CUTOFF", "WOBBLE" };
    void setCol (Component& c, Colour col) { c.getProperties().set ("col", (int64) col.getARGB()); }
    constexpr float groundY = 408.0f;
}

// ============================================================================
// Plant
void PlantView::rebuild (uint32_t seed, int season, int count)
{
    segs.clear(); leaves.clear(); nodes.clear();
    JsRng R { seed };
    const int depths[4] = { 2, 3, 4, 5 };
    const int depth = depths[jlimit (0, 3, season)];
    const Colour leafC[4] = { FPal::mint, FPal::teal, FPal::leaf, FPal::pollen };
    std::vector<Point<float>> mains;
    std::function<void (float, float, float, float, int, bool)> grow = [&] (float x, float y, float ang, float len, int d, bool main)
    {
        const float x2 = x + std::cos (ang) * len, y2 = y + std::sin (ang) * len;
        const Point<float> c ((x + x2) * 0.5f + (R() - 0.5f) * len * 0.3f, (y + y2) * 0.5f);
        segs.push_back ({ { x, y }, c, { x2, y2 }, d >= depth - 1 });
        if (main) mains.push_back ({ x2, y2 });
        if (d <= 0)
        {
            const int n = 2 + (int) (R() * 3);
            for (int k = 0; k < n; ++k)
            {
                const float lx = x2 + (R() - 0.5f) * 22.0f, ly = y2 + (R() - 0.5f) * 22.0f, r = 3.0f + R() * 4.0f;
                leaves.push_back ({ { lx, ly }, r, leafC[jmin (3, (int) (R() * 4))] });
            }
            return;
        }
        const int kids = 2 + (R() < 0.35f ? 1 : 0);
        for (int k = 0; k < kids; ++k)
        {
            const float spread = 0.42f + R() * 0.35f;
            const float na = ang + (k - (kids - 1) * 0.5f) * spread + (R() - 0.5f) * 0.2f;
            grow (x2, y2, na, len * (0.68f + R() * 0.12f), d - 1, d >= depth - 1);
        }
    };
    const float trunk = 330.0f * 0.26f / (1.0f - std::pow (0.74f, (float) depth + 1.0f));
    grow (300.0f, groundY, -MathConstants<float>::halfPi, trunk, depth, false);
    nodes.push_back ({ 300.0f, groundY - trunk });
    // spread the branch nodes over the tree: always take the point farthest from those already chosen
    while ((int) nodes.size() < count && ! mains.empty())
    {
        size_t best = 0; float bestD = -1.0f;
        for (size_t i = 0; i < mains.size(); ++i)
        {
            float d = 1e9f;
            for (auto& n : nodes) d = jmin (d, mains[i].getDistanceFrom (n));
            if (d > bestD) { bestD = d; best = i; }
        }
        nodes.push_back (mains[best]);
        mains.erase (mains.begin() + (long) best);
    }
    repaint();
}

Point<float> PlantView::sway (Point<float> p) const
{
    const float wind = ed.proc.apvts.getRawParameterValue (FID::wind)->load() * 0.01f;
    const float h = jmax (0.0f, (groundY - p.y) / groundY);
    return { p.x + std::sin (phase + p.y * 0.012f) * (1.5f + wind * 9.0f) * h * h, p.y };
}

void PlantView::paint (Graphics& g)
{
    auto& lf = ed.lnf;
    auto area = getLocalBounds().toFloat();
    g.setColour (FPal::bg); g.fillRoundedRectangle (area, 12.0f);
    const float s = jmin (area.getWidth() / 600.0f, area.getHeight() / 430.0f);
    const float ox = area.getCentreX() - 300.0f * s, oy = area.getCentreY() - 215.0f * s;
    auto T = [&] (Point<float> p) { p = sway (p); return Point<float> (ox + p.x * s, oy + p.y * s); };

    Path ground;
    ground.startNewSubPath (ox + 60 * s, oy + 408 * s); ground.lineTo (ox + 540 * s, oy + 408 * s);
    g.setColour (FPal::grid); g.strokePath (ground, roundStroke (2.0f));
    Path g2; g2.startNewSubPath (ox + 120 * s, oy + 418 * s); g2.lineTo (ox + 480 * s, oy + 418 * s);
    g2.startNewSubPath (ox + 200 * s, oy + 426 * s); g2.lineTo (ox + 400 * s, oy + 426 * s);
    g.strokePath (g2, roundStroke (1.5f));

    Path wood, twigs;
    for (auto& sg : segs)
    {
        auto& p = sg.wood ? wood : twigs;
        p.startNewSubPath (T (sg.a));
        p.quadraticTo (T (sg.c), T (sg.b));
    }
    g.setColour (FPal::teal); g.strokePath (wood, roundStroke (2.4f * s));
    g.setColour (FPal::mint.withAlpha (0.8f)); g.strokePath (twigs, roundStroke (1.4f * s));
    for (auto& l : leaves)
    {
        const float r = l.r * s * (1.0f + glow * 0.25f);
        g.setColour (l.c.withAlpha (0.9f));
        g.fillEllipse (Rectangle<float> (r * 2, r * 2).withCentre (T (l.p)));
    }

    const auto& plant = ed.proc.getPlant();
    std::vector<Rectangle<float>> used;
    for (int pass = 0; pass < 2; ++pass)   // selected label first, so it always shows
    for (int i = 0; i < (int) nodes.size(); ++i)
    {
        const bool on = i == ed.selected;
        if ((pass == 0) != on) continue;
        const int type = plant.b[(size_t) i].type;
        const Colour c = on ? FPal::pollen : FPal::branchColour (type);
        const auto p = T (nodes[(size_t) i]);
        const float r = (on ? 11.0f : 8.0f) * s;
        if (glow > 0.01f)
        {
            g.setColour (c.withAlpha (0.18f * glow));
            g.fillEllipse (Rectangle<float> (r * 4.0f, r * 4.0f).withCentre (p));
        }
        g.setColour (FPal::bg); g.fillEllipse (Rectangle<float> (r * 2, r * 2).withCentre (p));
        g.setColour (c); g.drawEllipse (Rectangle<float> (r * 2, r * 2).withCentre (p), 3.0f * s);
        const bool left = nodes[(size_t) i].x < 300.0f;
        g.setFont (lf.label (12.0f, 0.18f));
        auto box = Rectangle<float> (130.0f, 16.0f).withY (p.y - 8.0f);
        box = left ? box.withRightX (p.x - 16.0f * s) : box.withX (p.x + 16.0f * s);
        if (i == 0) box = Rectangle<float> (130.0f, 16.0f).withCentre ({ p.x + 16.0f * s + 65.0f, p.y });
        const float tw = lf.label (12.0f, 0.18f).getStringWidthFloat (branchLabels[type]) + 4.0f;
        auto tight = (left && i != 0) ? box.withLeft (box.getRight() - tw) : box.withWidth (tw);
        bool clash = false;
        for (auto& u : used) clash |= u.intersects (tight);
        if (clash) continue;   // the chip row below still names it
        used.push_back (tight);
        g.drawText (branchLabels[type], box, left && i != 0 ? Justification::centredRight : Justification::centredLeft);
    }
}

void PlantView::mouseDown (const MouseEvent& e)
{
    auto area = getLocalBounds().toFloat();
    const float s = jmin (area.getWidth() / 600.0f, area.getHeight() / 430.0f);
    const float ox = area.getCentreX() - 300.0f * s, oy = area.getCentreY() - 215.0f * s;
    int best = -1; float bestD = 24.0f;
    for (int i = 0; i < (int) nodes.size(); ++i)
    {
        const auto p = sway (nodes[(size_t) i]);
        const float d = e.position.getDistanceFrom ({ ox + p.x * s, oy + p.y * s });
        if (d < bestD) { bestD = d; best = i; }
    }
    if (best >= 0) ed.selectBranch (best);
}

// ============================================================================
// Branch inspector
BranchPanel::BranchPanel (FlehrEditor& e) : ed (e)
{
    for (int t = 0; t < 6; ++t)
    {
        auto& b = types[(size_t) t];
        b.setButtonText (branchTypeNames[t]);
        setCol (b, FPal::branchColour (t));
        b.onClick = [this, t]
        {
            auto br = ed.proc.getPlant().b[(size_t) ed.selected];
            br.type = t;
            if (t == flehr::sub) br.pitch = jmin (br.pitch, -12.0f);
            ed.proc.setBranch (ed.selected, br);
        };
        addAndMakeVisible (b);
    }
    bars[0].setRange (-24, 24, 1);    bars[0].getProperties().set ("bipolar", true);
    bars[1].setRange (-40, 0, 0.1);
    bars[2].setRange (0, 100, 1);
    bars[3].setRange (100, 18000, 1); bars[3].setSkewFactorFromMidPoint (2000);
    bars[4].setRange (0, 100, 1);
    bars[0].setDoubleClickReturnValue (true, 0); bars[1].setDoubleClickReturnValue (true, -6);
    for (auto& b : bars)
    {
        b.getProperties().set ("thick", true);
        b.onValueChange = [this] { if (! updating) push(); repaint(); };
        addAndMakeVisible (b);
    }
}

void BranchPanel::push()
{
    auto br = ed.proc.getPlant().b[(size_t) ed.selected];
    br.pitch = (float) bars[0].getValue();
    br.levelDb = (float) bars[1].getValue();
    br.spread = (float) bars[2].getValue() * 0.01f;
    br.cutoff = (float) bars[3].getValue();
    br.wobble = (float) bars[4].getValue() * 0.01f;
    ed.proc.setBranch (ed.selected, br);
}

void BranchPanel::refresh()
{
    const auto& br = ed.proc.getPlant().b[(size_t) ed.selected];
    const ScopedValueSetter<bool> svs (updating, true);
    bars[0].setValue (br.pitch, dontSendNotification);
    bars[1].setValue (br.levelDb, dontSendNotification);
    bars[2].setValue (br.spread * 100.0f, dontSendNotification);
    bars[3].setValue (br.cutoff, dontSendNotification);
    bars[4].setValue (br.wobble * 100.0f, dontSendNotification);
    const Colour c = FPal::branchColour (br.type);
    for (auto& b : bars) b.setColour (Slider::trackColourId, c);
    for (int t = 0; t < 6; ++t) types[(size_t) t].setToggleState (t == br.type, dontSendNotification);
    repaint();
}

void BranchPanel::resized()
{
    auto r = getLocalBounds().reduced (16, 12);
    r.removeFromTop (36);
    auto grid = r.removeFromTop (30 * 3 + 6 * 2);
    const int bw = (grid.getWidth() - 6) / 2;
    for (int t = 0; t < 6; ++t) types[(size_t) t].setBounds (grid.getX() + (t % 2) * (bw + 6), grid.getY() + (t / 2) * 36, bw, 30);
    r.removeFromTop (10);
    waveArea = r.removeFromTop (64).toFloat();
    r.removeFromTop (8);
    for (int k = 0; k < 5; ++k)
    {
        rows[(size_t) k] = r.removeFromTop (36);
        bars[(size_t) k].setBounds (rows[(size_t) k].withTrimmedTop (18).withHeight (16));
    }
    r.removeFromTop (8);
    r.removeFromTop (18);
    envArea = r.toFloat();
}

std::array<Point<float>, 4> BranchPanel::envPoints() const
{
    auto& p = ed.proc.apvts;
    auto v = [&] (const String& id) { return p.getRawParameterValue (id)->load(); };
    auto a = envArea.reduced (8.0f, 8.0f).withTrimmedBottom (14.0f);
    const float W = a.getWidth();
    auto seg = [W] (float ms, float max) { return 0.27f * W * std::log1p (ms / 5.0f) / std::log1p (max / 5.0f); };
    const float sy = a.getBottom() - v (FID::sus) * 0.01f * a.getHeight();
    Point<float> p1 (a.getX() + seg (v (FID::atk), 3000), a.getY());
    Point<float> p2 (p1.x + seg (v (FID::dec), 5000), sy);
    Point<float> p3 (p2.x + 0.15f * W, sy);
    Point<float> p4 (p3.x + seg (v (FID::rel), 6000), a.getBottom());
    return { p1, p2, p3, p4 };
}

void BranchPanel::mouseDown (const MouseEvent& e)
{
    envDrag = -1;
    if (! envArea.contains (e.position)) return;
    const auto pts = envPoints();
    float best = 20.0f;
    for (int i : { 0, 1, 3 })
        if (e.position.getDistanceFrom (pts[(size_t) i]) < best) { best = e.position.getDistanceFrom (pts[(size_t) i]); envDrag = i; }
}

void BranchPanel::mouseDrag (const MouseEvent& e)
{
    if (envDrag < 0) return;
    auto a = envArea.reduced (8.0f, 8.0f).withTrimmedBottom (14.0f);
    const float W = a.getWidth();
    const auto pts = envPoints();
    auto inv = [W] (float dx, float max) { return 5.0f * std::expm1 (jlimit (0.0f, 1.0f, dx / (0.27f * W)) * std::log1p (max / 5.0f)); };
    auto set = [this] (const String& id, float v) { if (auto* p = ed.proc.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
    if (envDrag == 0) set (FID::atk, jmax (0.5f, inv (e.position.x - a.getX(), 3000)));
    if (envDrag == 1)
    {
        set (FID::dec, jmax (5.0f, inv (e.position.x - pts[0].x, 5000)));
        set (FID::sus, jlimit (0.0f, 100.0f, (a.getBottom() - e.position.y) / a.getHeight() * 100.0f));
    }
    if (envDrag == 3) set (FID::rel, jmax (5.0f, inv (e.position.x - pts[2].x, 6000)));
    repaint();
}

void BranchPanel::paint (Graphics& g)
{
    auto& lf = ed.lnf;
    drawTile (g, getLocalBounds().toFloat());
    const auto& br = ed.proc.getPlant().b[(size_t) ed.selected];
    const Colour c = FPal::branchColour (br.type);
    auto head = getLocalBounds().reduced (16, 12).removeFromTop (30).toFloat();
    g.setColour (FPal::muted); g.setFont (lf.label (12.0f, 0.28f));
    g.drawText ("BRANCH " + String (ed.selected + 1), head, Justification::centredLeft);
    g.setColour (c); g.setFont (lf.thin (24.0f));
    g.drawText (branchLabels[br.type], head, Justification::centredRight);

    // the branch's shape
    g.setColour (FPal::bg); g.fillRoundedRectangle (waveArea, 10.0f);
    {
        auto w = waveArea.reduced (10.0f, 10.0f);
        Path p;
        Random r (1234);
        const int N = 160;
        const float bright = jlimit (0.15f, 1.0f, std::log (br.cutoff / 100.0f) / std::log (180.0f));
        float smooth = 0;
        for (int i = 0; i <= N; ++i)
        {
            const float t = (float) i / N, ph = std::fmod (t * 2.0f, 1.0f);
            float y = 0;
            switch (br.type)
            {
                case flehr::saw:    y = 2.0f * ph - 1.0f; break;
                case flehr::square: y = ph < 0.5f ? 0.8f : -0.8f; break;
                case flehr::fm:     y = std::sin (MathConstants<float>::twoPi * (ph + (0.2f + br.spread) * std::sin (MathConstants<float>::twoPi * ph * 2.0f) * 0.4f)); break;
                case flehr::noise:  y = r.nextFloat() * 2.0f - 1.0f; break;
                case flehr::pluck:  y = std::sin (MathConstants<float>::twoPi * t * 6.0f) * std::exp (-t * 4.0f); break;
                default:     y = std::sin (MathConstants<float>::twoPi * t); break;
            }
            smooth += (0.15f + 0.85f * bright) * (y - smooth);   // darker cutoff rounds the edges
            const Point<float> pt (w.getX() + t * w.getWidth(), w.getCentreY() - smooth * w.getHeight() * 0.45f);
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        g.setColour (c); g.strokePath (p, roundStroke (2.0f));
    }

    // control rows
    for (int k = 0; k < 5; ++k)
    {
        auto row = rows[(size_t) k].toFloat().withHeight (16.0f);
        g.setColour (FPal::muted); g.setFont (lf.label (12.0f, 0.18f));
        g.drawText (paramNames[k], row, Justification::centredLeft);
        String v;
        switch (k)
        {
            case 0: v = (br.pitch > 0 ? "+" : "") + String (roundToInt (br.pitch)) + " st"; break;
            case 1: v = String (br.levelDb, 1) + " dB"; break;
            case 2: v = String (roundToInt (br.spread * 100.0f)) + "%"; break;
            case 3: v = hzText (br.cutoff) + " Hz"; break;
            default: v = String (roundToInt (br.wobble * 100.0f)) + "%"; break;
        }
        g.setColour (FPal::text); g.setFont (lf.light (13.0f));
        g.drawText (v, row, Justification::centredRight);
    }

    // growth envelope
    g.setColour (FPal::muted); g.setFont (lf.label (11.0f, 0.28f));
    g.drawText ("GROWTH ENVELOPE", envArea.withY (envArea.getY() - 18.0f).withHeight (16.0f), Justification::centredLeft);
    g.setColour (FPal::bg); g.fillRoundedRectangle (envArea, 8.0f);
    const auto pts = envPoints();
    auto a = envArea.reduced (8.0f, 8.0f).withTrimmedBottom (14.0f);
    Path env;
    env.startNewSubPath (a.getX(), a.getBottom());
    env.quadraticTo ({ a.getX() + (pts[0].x - a.getX()) * 0.3f, a.getY() }, pts[0]);
    env.quadraticTo ({ pts[0].x + (pts[1].x - pts[0].x) * 0.3f, pts[1].y }, pts[1]);
    env.lineTo (pts[2]);
    env.quadraticTo ({ pts[2].x + (pts[3].x - pts[2].x) * 0.3f, pts[3].y }, pts[3]);
    g.setColour (FPal::mint); g.strokePath (env, roundStroke (2.0f));
    for (int i : { 0, 1, 3 })
    {
        g.setColour (i == envDrag ? FPal::text : FPal::pollen);
        g.fillEllipse (Rectangle<float> (8.0f, 8.0f).withCentre (pts[(size_t) i]));
    }
    auto& p = ed.proc.apvts;
    auto txt = [&] (const String& id) { return p.getParameter (id)->getCurrentValueAsText(); };
    g.setColour (FPal::muted); g.setFont (lf.light (11.0f));
    g.drawText ("A " + txt (FID::atk) + "   D " + txt (FID::dec) + "   S " + txt (FID::sus) + "   R " + txt (FID::rel),
                envArea.reduced (8.0f, 3.0f).removeFromBottom (14.0f), Justification::centred);
}

// ============================================================================
// Root from audio
bool RootPanel::isInterestedInFileDrag (const StringArray& files)
{
    for (auto& f : files)
        if (File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg")) return true;
    return false;
}

void RootPanel::filesDropped (const StringArray& files, int, int)
{
    hover = false;
    for (auto& f : files)
        if (File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg")) { ed.proc.startMatch (File (f)); break; }
    repaint();
}

void RootPanel::mouseUp (const MouseEvent&)
{
    chooser = std::make_unique<FileChooser> ("Grow from a sound", File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
    {
        if (fc.getResult().existsAsFile()) ed.proc.startMatch (fc.getResult());
        repaint();
    });
}

void RootPanel::paint (Graphics& g)
{
    auto& lf = ed.lnf;
    auto& m = ed.proc.matcher;
    drawTile (g, getLocalBounds().toFloat(), 16.0f, FPal::tile, hover ? FPal::mint : FPal::outline);
    auto r = getLocalBounds().reduced (14, 12).toFloat();
    auto head = r.removeFromTop (18.0f);
    g.setColour (FPal::muted); g.setFont (lf.label (12.0f, 0.25f));
    g.drawText ("ROOT FROM AUDIO", head, Justification::centredLeft);
    const bool running = m.running.load();
    const bool has = ! ed.proc.matchWave.empty();
    g.setColour (FPal::pollen);
    if (running) g.drawText ("GROWING " + String (roundToInt (m.progress.load() * 100.0f)) + "%", head, Justification::centredRight);
    else if (has) g.drawText ("MATCH " + String (roundToInt (ed.proc.matchScore * 100.0f)) + "%", head, Justification::centredRight);

    r.removeFromTop (8.0f);
    auto wave = r.removeFromTop (56.0f);
    g.setColour (FPal::bg); g.fillRoundedRectangle (wave, 8.0f);
    auto drawEnv = [&] (const std::vector<float>& e, Colour c)
    {
        if (e.size() < 2) return;
        Path p;
        const auto w = wave.reduced (6.0f, 6.0f);
        for (size_t i = 0; i < e.size(); ++i)
        {
            const float x = w.getX() + w.getWidth() * (float) i / (float) (e.size() - 1);
            const float h = e[i] * w.getHeight() * 0.5f;
            p.startNewSubPath (x, w.getCentreY() - h); p.lineTo (x, w.getCentreY() + h);
        }
        g.setColour (c); g.strokePath (p, roundStroke (1.4f));
    };
    if (has) { drawEnv (ed.proc.matchTarget, FPal::dim); drawEnv (ed.proc.matchWave, FPal::mint.withAlpha (0.8f)); }
    else
    {
        // idle: a resting seed-line
        Path p; const auto w = wave.reduced (8.0f, 0.0f);
        for (int i = 0; i <= 60; ++i)
        {
            const float t = i / 60.0f, x = w.getX() + t * w.getWidth();
            const float y = w.getCentreY() + std::sin (t * 40.0f) * 10.0f * std::exp (-t * 3.0f);
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (FPal::dim); g.strokePath (p, roundStroke (1.4f));
    }

    r.removeFromTop (8.0f);
    auto bar = r.removeFromTop (6.0f);
    g.setColour (FPal::grid); g.fillRoundedRectangle (bar, 3.0f);
    const float frac = running ? m.progress.load() : (has ? ed.proc.matchScore : 0.0f);
    g.setColour (running ? FPal::pollen : FPal::mint);
    g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * frac), 3.0f);

    r.removeFromTop (8.0f);
    auto drop = r.removeFromTop (38.0f);
    Path dash; dash.addRoundedRectangle (drop.reduced (1.0f), 10.0f);
    Path dashed; const float pat[] = { 6.0f, 4.0f };
    PathStrokeType (2.0f).createDashedStroke (dashed, dash, pat, 2);
    g.setColour (hover ? FPal::mint : FPal::outline); g.fillPath (dashed);
    g.setColour (hover ? FPal::mint : FPal::muted); g.setFont (lf.light (13.0f));
    String msg = "drop a sound to grow from it";
    if (running) msg = "listening to " + ed.proc.matchFile + "...";
    else if (has) msg = ed.proc.matchFile + "  /  drop another";
    g.drawText (msg, drop.reduced (8.0f, 0.0f), Justification::centred, true);
}

// ============================================================================
// Keys
int KeyStrip::keyAt (float x) const
{
    auto r = getLocalBounds().reduced (10, 6).withTrimmedLeft (132).toFloat();
    if (x < r.getX() || x > r.getRight()) return -1;
    return jlimit (0, numKeys - 1, (int) ((x - r.getX()) / r.getWidth() * numKeys));
}

void KeyStrip::mouseDown (const MouseEvent& e)
{
    held = keyAt (e.position.x);
    if (held >= 0) ed.proc.keyboardState.noteOn (1, firstNote + held, 0.85f);
}

void KeyStrip::mouseDrag (const MouseEvent& e)
{
    const int k = keyAt (e.position.x);
    if (k != held)
    {
        if (held >= 0) ed.proc.keyboardState.noteOff (1, firstNote + held, 0.0f);
        held = k;
        if (held >= 0) ed.proc.keyboardState.noteOn (1, firstNote + held, 0.85f);
    }
}

void KeyStrip::mouseUp (const MouseEvent&)
{
    if (held >= 0) ed.proc.keyboardState.noteOff (1, firstNote + held, 0.0f);
    held = -1;
}

void KeyStrip::paint (Graphics& g)
{
    auto& lf = ed.lnf;
    drawTile (g, getLocalBounds().toFloat(), 14.0f);
    auto r = getLocalBounds().reduced (10, 6);
    auto label = r.removeFromLeft (120).toFloat();
    g.setColour (FPal::muted); g.setFont (lf.label (11.0f, 0.28f));
    g.drawText ("EVERY KEY", label.removeFromTop (label.getHeight() * 0.5f).withTrimmedTop (4.0f), Justification::bottomLeft);
    g.setColour (FPal::mint); g.setFont (lf.light (13.0f));
    g.drawText ("grows a sibling", label, Justification::topLeft);
    r.removeFromLeft (12);
    const float kw = (float) r.getWidth() / numKeys;
    const float mutation = ed.proc.apvts.getRawParameterValue (FID::mutation)->load() * 0.01f;
    const uint32_t seed = ed.proc.getPlant().seed;
    for (int k = 0; k < numKeys; ++k)
    {
        const int note = firstNote + k;
        const bool black = MidiMessage::isMidiNoteBlack (note);
        const bool down = ed.proc.keyboardState.isNoteOnForChannels (0xffff, note);
        auto key = Rectangle<float> (r.getX() + k * kw + 1.0f, (float) r.getY(), kw - 2.0f, (float) r.getHeight());
        g.setColour (down ? FPal::mint.withAlpha (0.3f) : (black ? FPal::bg : FPal::tileHi));
        g.fillRoundedRectangle (key, 4.0f);
        uint32_t h = seed * 2654435761u ^ ((uint32_t) note * 40503u + 0x9e37u); h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12;
        const float rnd = (float) (h & 0xffff) / 65535.0f;
        const float leafH = (key.getHeight() - 10.0f) * jlimit (0.15f, 1.0f, 0.5f + (rnd - 0.5f) * (0.2f + mutation * 1.6f));
        g.setColour (down ? FPal::pollen : (black ? FPal::teal : FPal::mint));
        g.fillRoundedRectangle (Rectangle<float> (5.0f, leafH).withCentre ({ key.getCentreX(), key.getBottom() - 4.0f - leafH * 0.5f }), 2.5f);
        if (note % 12 == 0)
        {
            g.setColour (FPal::muted); g.setFont (lf.light (10.0f));
            g.drawText ("C" + String (note / 12 - 1), key.withHeight (14.0f), Justification::centred);
        }
    }
}

// ============================================================================
// Editor
FlehrEditor::FlehrEditor (FlehrProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      seasons (p.apvts, FID::season),
      rack (p.apvts, 2, false),
      chain (p.apvts, [&p] { return p.getOrder(); }, [&p] (const std::array<int, numFx>& o) { p.setOrder (o); })
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (board);

    auto headButton = [this] (TextButton& b, int icon, Colour c, const String& tip)
    {
        b.getProperties().set ("tileFill", true);
        b.getProperties().set ("radius", 12.0f);
        b.getProperties().set ("icon", icon);
        setCol (b, c);
        b.setTooltip (tip);
        board.addAndMakeVisible (b);
    };
    headButton (growButton, 0, FPal::mint, "Grow a new plant from a random seed");
    headButton (mutateButton, 1, FPal::teal, "Grow from a nearby seed, keeping branches you shaped");
    headButton (pruneButton, 2, FPal::coral, "Cut back one season (fewer branches)");
    growButton.getProperties().set ("lit", true);
    growButton.onClick = [this] { proc.grow(); };
    mutateButton.onClick = [this] { proc.mutate(); };
    pruneButton.onClick = [this] { proc.prune(); };

    for (int i = 0; i < 7; ++i)
    {
        auto& b = gardenButtons[(size_t) i];
        const auto& gp = FlehrProcessor::garden()[(size_t) i];
        b.setButtonText (gp.name);
        b.getProperties().set ("right", "#" + String (gp.seed));
        b.getProperties().set ("left", true);
        b.getProperties().set ("lightFont", true);
        b.getProperties().set ("fontSize", 14.0f);
        b.getProperties().set ("plainText", true);
        b.getProperties().set ("thin", true);
        b.getProperties().set ("radius", 8.0f);
        b.onClick = [this, i] { proc.plantGarden (i); };
        board.addAndMakeVisible (b);
    }
    board.addAndMakeVisible (root);

    const char* tabNames[2] = { "PLANT", "FX" };
    for (int t = 0; t < 2; ++t)
    {
        tabs[(size_t) t].setButtonText (tabNames[t]);
        tabs[(size_t) t].getProperties().set ("thin", true);
        tabs[(size_t) t].getProperties().set ("radius", 7.0f);
        tabs[(size_t) t].getProperties().set ("fontSize", 11.0f);
        tabs[(size_t) t].getProperties().set ("tracking", 0.3f);
        tabs[(size_t) t].onClick = [this, t] { showTab (t); };
        board.addAndMakeVisible (tabs[(size_t) t]);
    }
    board.addAndMakeVisible (plantView);
    for (int i = 0; i < 6; ++i)
    {
        auto& c = chips[(size_t) i];
        c.getProperties().set ("thin", true);
        c.getProperties().set ("radius", 8.0f);
        c.getProperties().set ("accentText", true);
        c.getProperties().set ("fontSize", 11.0f);
        c.getProperties().set ("tracking", 0.1f);
        c.onClick = [this, i] { selectBranch (i); };
        board.addAndMakeVisible (c);
    }
    board.addAndMakeVisible (seasons);
    board.addChildComponent (rack);
    board.addChildComponent (chain);
    board.addAndMakeVisible (branch);

    const char* ids[8]   = { "wind", "soil", "sun", "rain", "mutation", "glide", "voices", "volume" };
    const char* names[8] = { "WIND", "SOIL", "SUN", "RAIN", "MUTATION", "GLIDE", "VOICES", "VOLUME" };
    const char* hints[8] = { "movement", "warmth", "brightness", "space", "per-key variation", "mono slide", "polyphony", "output" };
    const Colour cols[8] = { FPal::teal, FPal::coral, FPal::pollen, FPal::teal, FPal::leaf, FPal::mint, FPal::mint, FPal::mint };
    for (int k = 0; k < 8; ++k)
    {
        auto& s = nature[(size_t) k];
        s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
        s.setName (names[k]);
        s.getProperties().set ("hint", hints[k]);
        setCol (s, cols[k]);
        board.addAndMakeVisible (s);
        natureAtt.push_back (std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ids[k], s));
    }
    nature[7].setDoubleClickReturnValue (true, -6.0);
    board.addAndMakeVisible (keys);
    board.addAndMakeVisible (credit);

    showTab (0);
    setResizable (true, true);
    setResizeLimits (boardW / 2, boardH / 2, boardW * 2, boardH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) boardW / boardH);
    setSize (boardW, boardH);
    refreshPlant();
    startTimerHz (30);
}

FlehrEditor::~FlehrEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void FlehrEditor::showTab (int t)
{
    tab = t;
    for (int i = 0; i < 2; ++i) tabs[(size_t) i].setToggleState (i == t, dontSendNotification);
    plantView.setVisible (t == 0);
    seasons.setVisible (t == 0);
    for (int i = 0; i < 6; ++i) chips[(size_t) i].setVisible (t == 0 && i < proc.getPlant().count);
    rack.setVisible (t == 1);
    chain.setVisible (t == 1);
    board.repaint();
}

void FlehrEditor::selectBranch (int i)
{
    selected = jlimit (0, proc.getPlant().count - 1, i);
    for (int k = 0; k < 6; ++k) chips[(size_t) k].setToggleState (k == selected, dontSendNotification);
    branch.refresh();
    plantView.repaint();
}

void FlehrEditor::refreshPlant()
{
    shownVersion = proc.plantVersion.load();
    const auto& p = proc.getPlant();
    plantView.rebuild (p.seed, proc.getSeason(), p.count);
    for (int i = 0; i < 6; ++i)
    {
        auto& c = chips[(size_t) i];
        const int type = p.b[(size_t) i].type;
        c.setButtonText (branchLabels[type]);
        setCol (c, FPal::branchColour (type));
        c.setVisible (tab == 0 && i < p.count);
    }
    for (int i = 0; i < 7; ++i) gardenButtons[(size_t) i].setToggleState (i == proc.gardenIndex, dontSendNotification);
    selectBranch (jmin (selected, p.count - 1));
    root.repaint();
    board.repaint();
}

void FlehrEditor::timerCallback()
{
    if (proc.plantVersion.load() != shownVersion) refreshPlant();
    const float wind = proc.apvts.getRawParameterValue (FID::wind)->load() * 0.01f;
    plantView.phase += 0.03f + wind * 0.09f;
    const float target = proc.synth.activeVoices.load() > 0 ? 1.0f : 0.0f;
    plantView.glow += (target - plantView.glow) * 0.15f;
    if (tab == 0) plantView.repaint();
    else { rack.refresh (proc.getOrder()); chain.repaint(); }
    keys.repaint();
    branch.repaint (branch.envArea.getSmallestIntegerContainer().expanded (4));
    if (proc.matcher.running.load()) root.repaint();
}

void FlehrEditor::paint (Graphics& g) { g.fillAll (FPal::bg); }

void FlehrEditor::resized()
{
    board.setBounds (0, 0, boardW, boardH);
    board.setTransform (AffineTransform::scale ((float) getWidth() / (float) boardW));

    // header 24..84
    auto head = Rectangle<int> (28, 24, boardW - 56, 60);
    for (auto* b : { &pruneButton, &mutateButton, &growButton })
    {
        b->setBounds (head.removeFromRight (96).withSizeKeepingCentre (96, 56));
        head.removeFromRight (10);
    }
    seedBox = head.removeFromRight (160).withSizeKeepingCentre (160, 56).toFloat();
    credit.setBounds ((int) seedBox.getX() - 190, 60, 170, 18);

    // main grid 98..658
    gardenTile = { 28, 98, 290, 356 };
    rootTile = { 28, 468, 290, 190 };
    centreTile = { 332, 98, 606, 560 };
    branchTile = { 952, 98, 300, 560 };

    auto gr = gardenTile.toNearestInt().reduced (14, 12);
    gr.removeFromTop (26);
    for (auto& b : gardenButtons) { b.setBounds (gr.removeFromTop (34)); gr.removeFromTop (8); }
    root.setBounds (rootTile.toNearestInt());

    auto c = centreTile.toNearestInt().reduced (16, 12);
    auto tabRow = c.removeFromTop (26);
    tabs[0].setBounds (tabRow.removeFromLeft (84)); tabRow.removeFromLeft (6);
    tabs[1].setBounds (tabRow.removeFromLeft (60));
    c.removeFromTop (10);
    auto fxArea = c;
    auto seasonRow = c.removeFromBottom (34);
    seasons.setBounds (seasonRow.withTrimmedLeft (84));
    c.removeFromBottom (10);
    auto chipRow = c.removeFromBottom (28);
    const int cw = (chipRow.getWidth() - 5 * 6) / 6;
    for (int i = 0; i < 6; ++i) chips[(size_t) i].setBounds (chipRow.getX() + i * (cw + 6), chipRow.getY(), cw, 28);
    c.removeFromBottom (10);
    plantView.setBounds (c);
    chain.setBounds (fxArea.removeFromBottom (36));
    fxArea.removeFromBottom (24);
    rack.setBounds (fxArea);

    branch.setBounds (branchTile.toNearestInt());

    // nature row 672..790
    const float nw = (boardW - 56 - 7 * 10) / 8.0f;
    for (int k = 0; k < 8; ++k)
    {
        natureTiles[(size_t) k] = { 28 + k * (nw + 10), 672, nw, 118 };
        nature[(size_t) k].setBounds (natureTiles[(size_t) k].toNearestInt().reduced (8, 8));
    }
    keys.setBounds (28, 804, boardW - 56, 58);
}

void FlehrEditor::Board::paint (Graphics& g)
{
    auto& lf = ed.lnf;
    auto& p = ed.proc;
    g.fillAll (FPal::bg);

    drawLogo (g, { 28.0f, 29.0f, 50.0f, 50.0f }, false);
    g.setColour (FPal::text);
    g.setFont (lf.light (30.0f).withExtraKerningFactor (0.47f));
    g.drawText ("FLEHR", 94, 26, 300, 34, Justification::centredLeft);
    g.setColour (FPal::muted);
    g.setFont (lf.label (12.0f, 0.33f));
    g.drawText ("GENERATIVE SYNTH  /  GROW A SOUND  /  FX", 94, 60, 520, 18, Justification::centredLeft);

    drawTile (g, ed.seedBox, 12.0f);
    auto sb = ed.seedBox.reduced (16.0f, 8.0f);
    g.setColour (FPal::muted); g.setFont (lf.label (11.0f, 0.28f));
    g.drawText ("SEED", sb.removeFromTop (16.0f), Justification::centredLeft);
    g.setColour (FPal::mint); g.setFont (lf.thin (22.0f));
    g.drawText ("#" + String (p.getPlant().seed), sb, Justification::centredLeft);

    drawTile (g, ed.gardenTile);
    auto gh = ed.gardenTile.reduced (14.0f, 12.0f).removeFromTop (18.0f);
    g.setColour (FPal::muted); g.setFont (lf.label (12.0f, 0.25f));
    g.drawText ("GARDEN", gh, Justification::centredLeft);
    g.setColour (FPal::mint);
    g.drawText ("SAVED PLANTS", gh, Justification::centredRight);

    drawTile (g, ed.centreTile);
    auto info = ed.centreTile.reduced (16.0f, 12.0f).removeFromTop (26.0f);
    g.setColour (FPal::muted); g.setFont (lf.label (12.0f, 0.22f));
    if (ed.tab == 0)
        g.drawText (p.plantName.toUpperCase() + "  /  " + String (p.getPlant().count) + " BRANCHES", info, Justification::centredRight);
    else
        g.drawText ("SIX EFFECTS  /  SEASON " + String (seasonNames[p.getSeason()]), info, Justification::centredRight);
    if (ed.tab == 0)
    {
        auto sr = ed.seasons.getBounds().toFloat().withX (ed.centreTile.getX() + 16.0f).withWidth (80.0f);
        g.drawText ("SEASON", sr, Justification::centredLeft);
    }
    else
    {
        auto foot = ed.chain.getBounds().toFloat().withY ((float) ed.chain.getY() - 22.0f).withHeight (18.0f);
        g.drawText ("CHAIN  /  DRAG TO REORDER", foot, Justification::centredLeft);
        g.setColour (FPal::mint);
        g.setFont (lf.light (12.0f));
        g.drawText ("also standalone as FlehrFX", foot, Justification::centredRight);
    }

    for (auto& t : ed.natureTiles) drawTile (g, t);
}
