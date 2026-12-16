#include "FlehrFXEditor.h"

using namespace juce;
using namespace flehr;

FlehrFXEditor::FlehrFXEditor (FlehrFXProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      rack (p.apvts, 3, true),
      seasons (p.apvts, fxid::season),
      chain (p.apvts, [&p] { return p.getOrder(); }, [&p] (const std::array<int, numFx>& o) { p.setOrder (o); })
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (board);

    for (auto* b : { &growButton, &mutateButton })
    {
        b->getProperties().set ("tileFill", true);
        b->getProperties().set ("radius", 12.0f);
        board.addAndMakeVisible (*b);
    }
    growButton.getProperties().set ("icon", 0);
    growButton.getProperties().set ("lit", true);
    mutateButton.getProperties().set ("icon", 1);
    mutateButton.getProperties().set ("col", (int64) FPal::teal.getARGB());
    growButton.setTooltip ("Grow a new set of effect settings from a random seed");
    mutateButton.setTooltip ("Nudge every setting a little");
    growButton.onClick = [this] { proc.grow(); board.repaint(); };
    mutateButton.onClick = [this] { proc.mutate(); board.repaint(); };

    board.addAndMakeVisible (rack);
    inMeter.title = "IN"; outMeter.title = "OUT";
    board.addAndMakeVisible (inMeter);
    board.addAndMakeVisible (outMeter);

    for (auto* s : { &dryWet, &output })
    {
        s->setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        s->setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        s->setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
        board.addAndMakeVisible (*s);
    }
    dryWet.setName ("DRY/WET"); output.setName ("OUTPUT");
    output.setDoubleClickReturnValue (true, -1.0);
    dryWetAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, fxid::dryWet, dryWet);
    outputAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, fxid::out, output);

    board.addAndMakeVisible (seasons);
    board.addAndMakeVisible (chain);
    board.addAndMakeVisible (credit);
    rack.refresh (proc.getOrder());

    setResizable (true, true);
    setResizeLimits (boardW / 2, boardH / 2, boardW * 2, boardH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) boardW / boardH);
    setSize (boardW, boardH);
    startTimerHz (30);
}

FlehrFXEditor::~FlehrFXEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void FlehrFXEditor::timerCallback()
{
    inMeter.setLevels (proc.inL.exchange (0.0f), proc.inR.exchange (0.0f));
    outMeter.setLevels (proc.outL.exchange (0.0f), proc.outR.exchange (0.0f));
    rack.refresh (proc.getOrder());
    chain.repaint();
    board.repaint (presetBox.getSmallestIntegerContainer().expanded (2));
    board.repaint (seedBox.getSmallestIntegerContainer().expanded (2));
}

void FlehrFXEditor::paint (Graphics& g) { g.fillAll (FPal::bg); }

void FlehrFXEditor::resized()
{
    board.setBounds (0, 0, boardW, boardH);
    board.setTransform (AffineTransform::scale ((float) getWidth() / (float) boardW));

    // header: 24..84
    auto head = Rectangle<int> (28, 24, boardW - 56, 60);
    auto right = head.removeFromRight (96 * 2 + 10);
    growButton.setBounds (right.removeFromLeft (96).withSizeKeepingCentre (96, 56));
    right.removeFromLeft (10);
    mutateButton.setBounds (right.removeFromLeft (96).withSizeKeepingCentre (96, 56));
    head.removeFromRight (10);
    seedBox = head.removeFromRight (150).withSizeKeepingCentre (150, 56).toFloat();
    head.removeFromRight (10);
    presetBox = head.removeFromRight (230).withSizeKeepingCentre (230, 56).toFloat();

    // middle: 98..574
    auto mid = Rectangle<int> (28, 98, boardW - 56, 476);
    inMeter.setBounds (mid.removeFromLeft (64));
    mid.removeFromLeft (14);
    auto col = mid.removeFromRight (150);
    mid.removeFromRight (14);
    rack.setBounds (mid);
    dryWet.setBounds (col.removeFromTop (138).reduced (6, 10));
    col.removeFromTop (12);
    output.setBounds (col.removeFromTop (138).reduced (6, 10));
    col.removeFromTop (12);
    outMeter.setBounds (col);
    knobTiles[0] = dryWet.getBounds().expanded (6, 10).toFloat();
    knobTiles[1] = output.getBounds().expanded (6, 10).toFloat();

    // footer: 588..686
    footer = Rectangle<float> (28, 588, boardW - 56, 98);
    auto f = footer.toNearestInt().reduced (16, 12);
    auto seasonArea = f.removeFromLeft (420);
    seasons.setBounds (seasonArea.withTrimmedTop (26).withHeight (36).withY (seasonArea.getY() + 30));
    f.removeFromLeft (20);
    credit.setBounds (f.getRight() - 160, f.getY(), 160, 18);
    chain.setBounds (f.withTrimmedTop (30).withHeight (36));
}

void FlehrFXEditor::Board::paint (Graphics& g)
{
    auto& lf = ed.lnf;
    g.fillAll (FPal::bg);

    drawLogo (g, { 28.0f, 29.0f, 50.0f, 50.0f }, true);
    g.setColour (FPal::text);
    auto title = lf.light (30.0f).withExtraKerningFactor (0.47f);
    g.setFont (title);
    g.drawText ("FLEHR", 94, 26, 200, 34, Justification::centredLeft);
    const float w = title.getStringWidthFloat ("FLEHR");
    g.setColour (FPal::mint);
    g.drawText ("FX", 94 + (int) w, 26, 80, 34, Justification::centredLeft);
    g.setColour (FPal::muted);
    g.setFont (lf.label (12.0f, 0.33f));
    g.drawText ("SIX GROWING EFFECTS  /  ALSO INSIDE FLEHR", 94, 60, 500, 18, Justification::centredLeft);

    auto box = [&] (Rectangle<float> r, const String& k, const String& v, Colour c, Font f)
    {
        drawTile (g, r, 12.0f);
        auto in = r.reduced (16.0f, 8.0f);
        g.setColour (FPal::muted); g.setFont (lf.label (11.0f, 0.28f));
        g.drawText (k, in.removeFromTop (16.0f), Justification::centredLeft);
        g.setColour (c); g.setFont (f);
        g.drawText (v, in, Justification::centredLeft);
    };
    box (ed.presetBox, "PRESET", ed.proc.presetName, FPal::text, lf.light (18.0f));
    box (ed.seedBox, "SEED", "#" + String (ed.proc.seed), FPal::mint, lf.thin (22.0f));

    for (auto& t : ed.knobTiles) drawTile (g, t);

    drawTile (g, ed.footer);
    auto f = ed.footer.reduced (16.0f, 12.0f);
    g.setColour (FPal::muted);
    g.setFont (lf.label (12.0f, 0.25f));
    g.drawText ("SEASON  /  ONE CONTROL FOR EVERY EFFECT", f.withWidth (420.0f).withHeight (18.0f), Justification::centredLeft);
    g.drawText ("CHAIN  /  DRAG TO REORDER", f.withTrimmedLeft (440.0f).withHeight (18.0f), Justification::centredLeft);
}
