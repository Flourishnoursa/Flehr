#pragma once

#include "FlehrFXProcessor.h"

class FlehrFXEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit FlehrFXEditor (FlehrFXProcessor&);
    ~FlehrFXEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int boardW = 1180, boardH = 720;

private:
    struct Board : public juce::Component
    {
        explicit Board (FlehrFXEditor& e) : ed (e) {}
        void paint (juce::Graphics&) override;
        FlehrFXEditor& ed;
    };
    void timerCallback() override;

    FlehrFXProcessor& proc;
    FLnF lnf;
    Board board { *this };
    juce::TextButton growButton { "GROW" }, mutateButton { "MUTATE" };
    FxRack rack;
    StereoMeter inMeter, outMeter;
    juce::Slider dryWet, output;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> dryWetAtt, outputAtt;
    SeasonRow seasons;
    ChainStrip chain;
    CreditLink credit;
    juce::TooltipWindow tips { this, 600 };
    juce::Rectangle<float> presetBox, seedBox, footer;
    std::array<juce::Rectangle<float>, 2> knobTiles;
};
