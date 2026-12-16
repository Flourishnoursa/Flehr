#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "FxChain.h"

// Parameters for the six effects, shared by Flehr (FX tab) and FlehrFX.
namespace flehr::fxid
{
    inline juce::String on (int f)          { return "fx" + juce::String (f) + "on"; }
    inline juce::String p (int f, int k)    { return "fx" + juce::String (f) + "p" + juce::String (k); }
    inline juce::String mix (int f)         { return "fx" + juce::String (f) + "mix"; }
    inline const juce::String season = "fxSeason", dryWet = "fxDryWet", out = "fxOut";

    inline void addParams (juce::AudioProcessorValueTreeState::ParameterLayout& l, bool withSeason)
    {
        using namespace juce;
        const FxSettings d;
        for (int f = 0; f < numFx; ++f)
        {
            const String low = String (fxNames[f]).toLowerCase();
            const String name = low.substring (0, 1).toUpperCase() + low.substring (1);
            l.add (std::make_unique<AudioParameterBool> (ParameterID { on (f), 1 }, name + " On", d.on[(size_t) f]));
            for (int k = 0; k < 3; ++k)
                l.add (std::make_unique<AudioParameterFloat> (ParameterID { p (f, k), 1 }, name + " " + String (fxParamNames[f][k]).toLowerCase(),
                           NormalisableRange<float> (0.0f, 1.0f), d.p[(size_t) f][(size_t) k],
                           AudioParameterFloatAttributes().withStringFromValueFunction ([f, k] (float v, int) { return fxParamText (f, k, v); })));
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { mix (f), 1 }, name + " Mix", NormalisableRange<float> (0.0f, 1.0f), d.mix[(size_t) f],
                       AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; })));
        }
        if (withSeason)
            l.add (std::make_unique<AudioParameterChoice> (ParameterID { season, 1 }, "Season", StringArray { "Sprout", "Young", "Grown", "Bloom" }, 2));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { dryWet, 1 }, "Dry/Wet", NormalisableRange<float> (0.0f, 1.0f), 0.68f,
                   AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; })));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { out, 1 }, "Output", NormalisableRange<float> (-24.0f, 12.0f, 0.1f), -1.0f,
                   AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return (v > 0.05f ? "+" : "") + String (v, 1); })));
    }

    inline void read (juce::AudioProcessorValueTreeState& s, FxSettings& out_)
    {
        for (int f = 0; f < numFx; ++f)
        {
            out_.on[(size_t) f] = s.getRawParameterValue (on (f))->load() > 0.5f;
            for (int k = 0; k < 3; ++k) out_.p[(size_t) f][(size_t) k] = s.getRawParameterValue (p (f, k))->load();
            out_.mix[(size_t) f] = s.getRawParameterValue (mix (f))->load();
        }
        if (auto* se = s.getRawParameterValue (season)) out_.season = (int) se->load();
        out_.dryWet = s.getRawParameterValue (dryWet)->load();
        out_.outDb = s.getRawParameterValue (out)->load();
    }

    inline void set (juce::AudioProcessorValueTreeState& s, const juce::String& id, float plainValue)
    {
        if (auto* prm = s.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (plainValue));
    }

    // GROW / MUTATE results written back to the parameters (so the host sees them)
    inline void write (juce::AudioProcessorValueTreeState& s, const FxSettings& fx)
    {
        for (int f = 0; f < numFx; ++f)
        {
            set (s, on (f), fx.on[(size_t) f] ? 1.0f : 0.0f);
            for (int k = 0; k < 3; ++k) set (s, p (f, k), fx.p[(size_t) f][(size_t) k]);
            set (s, mix (f), fx.mix[(size_t) f]);
        }
    }

    inline juce::String orderToString (const std::array<int, numFx>& o)
    {
        juce::StringArray a; for (auto v : o) a.add (juce::String (v)); return a.joinIntoString (",");
    }
    inline std::array<int, numFx> orderFromString (const juce::String& str)
    {
        std::array<int, numFx> o { 0, 1, 2, 3, 4, 5 };
        juce::StringArray a; a.addTokens (str, ",", "");
        if (a.size() != numFx) return o;
        std::array<bool, numFx> seen {};
        for (int i = 0; i < numFx; ++i)
        {
            const int v = a[i].getIntValue();
            if (v < 0 || v >= numFx || seen[(size_t) v]) return { 0, 1, 2, 3, 4, 5 };
            seen[(size_t) v] = true; o[(size_t) i] = v;
        }
        return o;
    }
}
