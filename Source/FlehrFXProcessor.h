#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "FxChain.h"
#include "FxParams.h"
#include "FlehrLook.h"

// FlehrFX: the six Flehr effects as a standalone effect plugin.
class FlehrFXProcessor : public juce::AudioProcessor
{
public:
    FlehrFXProcessor();
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "FlehrFX"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return presetName; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    void grow();
    void mutate();
    std::array<int, flehr::numFx> getOrder() const { return flehr::unpackOrder (orderPacked.load()); }
    void setOrder (const std::array<int, flehr::numFx>& o) { orderPacked.store (flehr::packOrder (o)); }
    static juce::String nameForSeed (uint32_t seed);

    juce::AudioProcessorValueTreeState apvts;
    uint32_t seed = 48213;
    juce::String presetName { "Morning Fern" };
    std::atomic<float> inL { 0 }, inR { 0 }, outL { 0 }, outR { 0 };

private:
    flehr::FxChain chain;
    flehr::FxSettings settings;
    std::atomic<uint32_t> orderPacked { flehr::packOrder ({ 0, 1, 2, 3, 4, 5 }) };
    juce::Random rng;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FlehrFXProcessor)
};
