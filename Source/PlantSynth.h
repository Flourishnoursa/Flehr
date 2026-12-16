#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <functional>

// ============================================================================
// Flehr: a synth whose sound is a plant grown from a seed.
//   Seed + season -> a Plant: up to 6 branches, each a sound part
//   (SAW, SQUARE, FM, NOISE, PLUCK, SUB) with pitch, level, spread,
//   cutoff and wobble, plus a growth envelope.
//   Every key grows a slightly different sibling (MUTATION).
// ============================================================================
namespace flehr
{
    constexpr int maxBranches = 6, maxVoices = 16;
    enum BranchType { saw = 0, square, fm, noise, pluck, sub };
    extern const char* branchLabels[6];
    extern const char* branchTypeNames[6];

    struct Branch { int type = saw; float pitch = 0, levelDb = -6, spread = 0.2f, cutoff = 4000, wobble = 0.1f; };
    struct Plant
    {
        uint32_t seed = 48213; int season = 2, count = 4;
        std::array<Branch, maxBranches> b {};
        float attackMs = 10, decayMs = 400, sustain = 0.6f, releaseMs = 500;
    };
    Plant growPlant (uint32_t seed, int season);

    struct Nature
    {
        float wind = 0.42f, soil = 0.61f, sun = 0.7f, rain = 0.35f, mutation = 0.18f;
        float glideMs = 40.0f; int voices = 8; float volumeDb = -6.0f;
        float attackMs = 10, decayMs = 400, sustain = 0.6f, releaseMs = 500;   // growth envelope
    };

    class PlantSynth
    {
    public:
        void prepare (double sampleRate, int maxBlock);
        void setPlant (const Plant& p);        // any thread
        Plant getPlant() const;
        void render (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, const Nature& n);
        void renderNoteOffline (const Plant& p, const Nature& n, int note, juce::AudioBuffer<float>& out);   // for matching
        std::atomic<int> activeVoices { 0 };
        std::array<std::atomic<float>, maxBranches> branchMeter {};

    private:
        struct Voice
        {
            bool active = false; int note = -1; float vel = 1; uint64_t age = 0;
            double freq = 440, targetFreq = 440;
            std::array<std::array<double, 2>, maxBranches> ph {};
            std::array<double, maxBranches> modPh {}, wobPh {};
            std::array<std::array<float, 2>, maxBranches> z1 {}, z2 {};
            std::array<float, maxBranches> cents {}, cutMul {}, lvlMul {};
            std::array<std::vector<float>, maxBranches> ks; std::array<int, maxBranches> ksPos {}, ksLen {};
            std::array<float, maxBranches> ksLast {};
            juce::ADSR env;
        };
        void noteOn (int note, float vel, const Nature& n);
        void noteOff (int note);
        void renderVoice (Voice& v, float* L, float* R, int count, const Nature& n);

        double fs = 44100.0;
        Plant plant, pending; std::atomic<bool> hasPending { false };
        mutable juce::SpinLock lock;
        std::array<Voice, maxVoices> voices;
        uint64_t counter = 0;
        double windPh = 0;
        juce::Random rng { 0x51ed };
        juce::Reverb rain;
        juce::AudioBuffer<float> rainBuf;
        float lastFreqForGlide = 0;
    };

    // ---- "Root from audio": search seeds whose plant sounds most like a sample
    class Matcher : private juce::Thread
    {
    public:
        Matcher() : juce::Thread ("FlehrMatcher") {}
        ~Matcher() override { stopThread (4000); }
        void start (const juce::File& f, juce::AudioFormatManager& fm, const Nature& n, int candidates = 240);
        std::atomic<float> progress { 0.0f }, bestScore { 0.0f };
        std::atomic<uint32_t> bestSeed { 0 };
        std::atomic<bool> finished { false }, running { false };
        std::atomic<int> detectedNote { 60 };
        juce::String fileName;
        std::vector<float> targetWave, bestWave;   // 64-point envelopes for the display
    private:
        void run() override;
        juce::AudioBuffer<float> target; double targetRate = 44100.0;
        Nature nature; int numCandidates = 240;
    };
}
