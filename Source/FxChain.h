#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>

// ============================================================================
// The six Flehr effects, in chain order. Shared by FlehrFX and Flehr's FX tab.
//   0 ROOTS   saturation + sub      (drive, sub, tone)
//   1 VINE    chorus                (rate, depth, width)
//   2 BREEZE  moving filter         (cutoff, resonance, sway)
//   3 POLLEN  grain delay           (time, scatter, feedback)
//   4 CANOPY  reverb                (size, damp, bloom)
//   5 THORN   bit crush             (bits, rate, grit)
// All controls are 0..1. SEASON scales every mix and the main amounts.
// ============================================================================
namespace flehr
{
    constexpr int numFx = 6;

    struct FxSettings
    {
        std::array<int, numFx> order { 0, 1, 2, 3, 4, 5 };   // chain order, drag to change
        std::array<bool, numFx> on { true, true, true, true, true, false };
        std::array<std::array<float, 3>, numFx> p {{ { 0.38f, 0.22f, 0.55f }, { 0.30f, 0.44f, 0.80f }, { 0.52f, 0.35f, 0.50f },
                                                     { 0.45f, 0.28f, 0.40f }, { 0.72f, 0.60f, 0.30f }, { 0.62f, 0.70f, 0.25f } }};
        std::array<float, numFx> mix { 0.4f, 0.5f, 1.0f, 0.3f, 0.35f, 0.25f };
        int season = 2;
        float dryWet = 0.68f, outDb = -1.0f;
        double bpm = 120.0;
    };

    // Seeded settings for GROW (fresh) and MUTATE (nudge an existing set).
    FxSettings growSettings (uint32_t seed);
    FxSettings mutateSettings (const FxSettings& base, uint32_t seed);
    inline float seasonGain (int s) { const float g[4] = { 0.45f, 0.7f, 1.0f, 1.3f }; return g[juce::jlimit (0, 3, s)]; }
    extern const char* fxNames[numFx];
    extern const char* fxSubs[numFx];
    extern const char* fxParamNames[numFx][3];
    juce::String fxParamText (int fx, int param, float v);

    class FxChain
    {
    public:
        void prepare (double sampleRate, int maxBlock);
        void reset();
        void process (juce::AudioBuffer<float>& buffer, const FxSettings& s);

        std::array<std::atomic<float>, numFx> activity {};   // for the display

    private:
        double fs = 44100.0;
        juce::Random rng { 0x1ea5 };

        // ROOTS
        float rootsLp = 0, subLp = 0, subLp2 = 0, subEnv = 0, toneZ[2] {};
        bool subState = false, lastPos = false;
        // VINE
        std::vector<float> vineBuf[2]; int vinePos = 0; double vinePhase = 0;
        // BREEZE (TPT state-variable low-pass)
        float ic1[2] {}, ic2[2] {}; double swayPhase = 0;
        // POLLEN
        std::vector<float> pollenBuf[2]; int pollenPos = 0;
        struct Grain { double pos = 0; int age = 0, len = 0; float pan = 0.5f; bool on = false; };
        std::array<Grain, 4> grains; int grainTimer = 0;
        // CANOPY
        juce::Reverb reverb;
        // THORN
        float holdL = 0, holdR = 0; double holdPhase = 1.0;

        juce::AudioBuffer<float> dry, tmp;
    };
}
