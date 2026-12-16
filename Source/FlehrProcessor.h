#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "PlantSynth.h"
#include "FxChain.h"
#include "FxParams.h"
#include "FlehrLook.h"

namespace FID
{
    inline const juce::String season = "season", wind = "wind", soil = "soil", sun = "sun", rain = "rain", mutation = "mutation",
                              glide = "glide", voices = "voices", volume = "volume", atk = "attack", dec = "decay", sus = "sustain", rel = "release";
}

struct GardenPlant { const char* name; uint32_t seed; int season; };

class FlehrProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    FlehrProcessor();
    ~FlehrProcessor() override;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const std::array<GardenPlant, 7>& garden();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Flehr"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return plantName; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- plant actions (message thread) ----
    void grow();
    void mutate();
    void prune();
    void plantGarden (int index);
    void setBranch (int index, const flehr::Branch&);
    void startMatch (const juce::File&);
    const flehr::Plant& getPlant() const { return plant; }
    int getSeason() const { return (int) apvts.getRawParameterValue (FID::season)->load(); }
    std::array<int, flehr::numFx> getOrder() const { return flehr::unpackOrder (orderPacked.load()); }
    void setOrder (const std::array<int, flehr::numFx>& o) { orderPacked.store (flehr::packOrder (o)); }

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;
    flehr::Matcher matcher;
    juce::AudioFormatManager formats;
    juce::String plantName { "Morning Fern" };
    int gardenIndex = 0;
    std::atomic<int> plantVersion { 0 };
    std::atomic<float> outLevel { 0 };
    flehr::PlantSynth synth;
    juce::String matchFile; float matchScore = 0; std::vector<float> matchTarget, matchWave;

private:
    void timerCallback() override;
    void applyPlant (const flehr::Plant&, bool setEnvelope);
    void setParam (const juce::String& id, float value);

    flehr::Plant plant;
    std::array<bool, flehr::maxBranches> edited {};
    int lastSeason = 2;
    bool matchPending = false;
    flehr::FxChain fx;
    flehr::FxSettings fxSettings;
    std::atomic<uint32_t> orderPacked { flehr::packOrder ({ 0, 1, 2, 3, 4, 5 }) };
    juce::Random rng;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FlehrProcessor)
};
