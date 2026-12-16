#pragma once

#include "FlehrProcessor.h"

class FlehrEditor;

// The plant itself: drawn from the seed, sways with WIND, glows while notes play.
struct PlantView : public juce::Component
{
    explicit PlantView (FlehrEditor& e) : ed (e) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void rebuild (uint32_t seed, int season, int count);
    FlehrEditor& ed;
    struct Seg { juce::Point<float> a, c, b; bool wood; };
    struct LeafDot { juce::Point<float> p; float r; juce::Colour c; };
    std::vector<Seg> segs; std::vector<LeafDot> leaves; std::vector<juce::Point<float>> nodes;
    float phase = 0, glow = 0;
    juce::Point<float> sway (juce::Point<float>) const;
};

// Selected branch: type, a picture of its shape, five controls, growth envelope.
struct BranchPanel : public juce::Component
{
    explicit BranchPanel (FlehrEditor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
    void push();
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { envDrag = -1; }
    FlehrEditor& ed;
    std::array<juce::TextButton, 6> types;
    std::array<BarSlider, 5> bars;
    std::array<juce::Rectangle<int>, 5> rows;
    juce::Rectangle<float> waveArea, envArea;
    int envDrag = -1; bool updating = false;
    std::array<juce::Point<float>, 4> envPoints() const;
};

// Root from audio: drop a sound, Flehr grows the closest plant it can find.
struct RootPanel : public juce::Component, public juce::FileDragAndDropTarget
{
    explicit RootPanel (FlehrEditor& e) : ed (e) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { hover = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { hover = false; repaint(); }
    FlehrEditor& ed;
    bool hover = false;
    std::unique_ptr<juce::FileChooser> chooser;
};

// 36 keys, C2..B4; every key shows how its sibling leaf differs.
struct KeyStrip : public juce::Component
{
    explicit KeyStrip (FlehrEditor& e) : ed (e) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    int keyAt (float x) const;
    FlehrEditor& ed;
    int held = -1;
    static constexpr int firstNote = 48, numKeys = 36;
};

class FlehrEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit FlehrEditor (FlehrProcessor&);
    ~FlehrEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int boardW = 1280, boardH = 900;
    FlehrProcessor& proc;
    FLnF lnf;
    int selected = 0;
    void selectBranch (int i);
    void showTab (int t);

private:
    struct Board : public juce::Component
    {
        explicit Board (FlehrEditor& e) : ed (e) {}
        void paint (juce::Graphics&) override;
        FlehrEditor& ed;
    };
    void timerCallback() override;
    void refreshPlant();

    Board board { *this };
    juce::TextButton growButton { "GROW" }, mutateButton { "MUTATE" }, pruneButton { "PRUNE" };
    std::array<juce::TextButton, 7> gardenButtons;
    RootPanel root { *this };
    std::array<juce::TextButton, 2> tabs;
    PlantView plantView { *this };
    std::array<juce::TextButton, 6> chips;
    SeasonRow seasons;
    FxRack rack;
    ChainStrip chain;
    BranchPanel branch { *this };
    std::array<juce::Slider, 8> nature;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> natureAtt;
    KeyStrip keys { *this };
    CreditLink credit;
    juce::TooltipWindow tips { this, 600 };
    int tab = 0, shownVersion = -1;
    juce::Rectangle<float> seedBox, gardenTile, rootTile, centreTile, branchTile, keyTile;
    std::array<juce::Rectangle<float>, 8> natureTiles;
    friend struct Board;
};
