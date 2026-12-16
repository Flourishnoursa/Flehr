// Offline check: every preset seed and season, every FX on, all levels sane.
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/PlantSynth.h"
#include "../Source/FxChain.h"
#include <cstdio>

using namespace juce;
using namespace flehr;

struct Stats { float peak = 0, rms = 0; bool bad = false; };
static Stats measure (const AudioBuffer<float>& b)
{
    Stats s; double sum = 0;
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float v = b.getSample (c, i);
            if (! std::isfinite (v)) s.bad = true;
            s.peak = jmax (s.peak, std::abs (v)); sum += v * v;
        }
    s.rms = (float) std::sqrt (sum / (b.getNumSamples() * b.getNumChannels()));
    return s;
}

int main()
{
    const double fs = 48000; const int block = 256, len = 256 * 560;
    const uint32_t seeds[] = { 48213, 10577, 77034, 3141, 62890, 29411, 51766, 1, 99999 };
    Nature nat;
    int fails = 0;
    float maxPeak = 0;
    auto t0 = Time::getMillisecondCounterHiRes();
    double renderedSec = 0;
    for (auto seed : seeds)
        for (int season = 0; season < 4; ++season)
        {
            PlantSynth syn; syn.prepare (fs, block);
            FxChain fx; fx.prepare (fs, block);
            FxSettings fset; fset.season = season; fset.on = { true, true, true, true, true, true };
            syn.setPlant (growPlant (seed, season));
            AudioBuffer<float> out (2, len), blk (2, block);
            for (int pos = 0; pos < len; pos += block)
            {
                MidiBuffer m;
                if (pos == 0) { m.addEvent (MidiMessage::noteOn (1, 48, 0.9f), 0); m.addEvent (MidiMessage::noteOn (1, 55, 0.9f), 10); m.addEvent (MidiMessage::noteOn (1, 64, 0.9f), 20); m.addEvent (MidiMessage::noteOn (1, 71, 0.9f), 30); }
                if (pos <= (int) fs * 2 && (int) fs * 2 < pos + block) for (int nn : { 48, 55, 64, 71 }) m.addEvent (MidiMessage::noteOff (1, nn), 0);
                syn.render (blk, m, nat);
                fx.process (blk, fset);
                out.copyFrom (0, pos, blk, 0, 0, block); out.copyFrom (1, pos, blk, 1, 0, block);
            }
            renderedSec += 3;
            auto s = measure (out);
            maxPeak = jmax (maxPeak, s.peak);
            const bool ok = ! s.bad && s.peak < 1.6f && s.rms > 0.005f;
            if (! ok) ++fails;
            if (! ok || season == 2)
                std::printf ("seed %5u season %d: peak %.2f rms %.3f %s\n", seed, season, s.peak, s.rms, ok ? "ok" : "FAIL");
        }
    const double cpu = (Time::getMillisecondCounterHiRes() - t0) / 1000.0;
    std::printf ("render speed: %.1fx realtime (4 voices + full FX)\n", renderedSec / cpu);

    // FX alone on a sine: each effect at its defaults
    for (int f = 0; f < numFx; ++f)
    {
        FxChain fx; fx.prepare (fs, block);
        FxSettings s; s.on.fill (false); s.on[(size_t) f] = true; s.dryWet = 1.0f;
        AudioBuffer<float> blk (2, block); float pk = 0; bool bad = false;
        double ph = 0;
        for (int pos = 0; pos < (int) fs * 2; pos += block)
        {
            for (int i = 0; i < block; ++i) { const float v = 0.5f * (float) std::sin (ph); ph += MathConstants<double>::twoPi * 220 / fs; blk.setSample (0, i, v); blk.setSample (1, i, v); }
            fx.process (blk, s);
            auto st = measure (blk); pk = jmax (pk, st.peak); bad |= st.bad;
        }
        // grow/mutate settings stay sane too
        FxChain fx2; fx2.prepare (fs, block);
        auto gs = growSettings (1234 + f * 77); gs.season = 3; gs.on.fill (true);
        float pk2 = 0;
        for (int pos = 0; pos < (int) fs * 2; pos += block)
        {
            for (int i = 0; i < block; ++i) { const float v = 0.5f * (float) std::sin (ph); ph += MathConstants<double>::twoPi * 220 / fs; blk.setSample (0, i, v); blk.setSample (1, i, v); }
            fx2.process (blk, gs);
            auto st = measure (blk); pk2 = jmax (pk2, st.peak); bad |= st.bad;
        }
        const bool ok = ! bad && pk < 1.5f && pk > 0.05f && pk2 < 1.8f;
        if (! ok) ++fails;
        std::printf ("FX %-6s peak %.2f, grown+bloom %.2f %s\n", fxNames[f], pk, pk2, ok ? "ok" : "FAIL");
    }

    // Root from audio: render a known plant to a wav, check the matcher finds something close
    {
        PlantSynth syn; syn.prepare (fs, block);
        AudioBuffer<float> target (2, (int) fs);
        Nature n2;
        syn.renderNoteOffline (growPlant (48213, 2), n2, 57, target);
        File wav = File::getSpecialLocation (File::tempDirectory).getChildFile ("flehr_target.wav");
        wav.deleteFile();
        {
            WavAudioFormat wf;
            std::unique_ptr<AudioFormatWriter> w (wf.createWriterFor (new FileOutputStream (wav), fs, 2, 24, {}, 0));
            w->writeFromAudioSampleBuffer (target, 0, target.getNumSamples());
        }
        AudioFormatManager fm; fm.registerBasicFormats();
        Matcher m; auto t1 = Time::getMillisecondCounterHiRes();
        m.start (wav, fm, n2, 80);
        while (! m.finished.load()) Thread::sleep (50);
        std::printf ("match: note %d (expected 57), best seed %u, score %.0f%% in %.1fs\n",
                     m.detectedNote.load(), m.bestSeed.load(), m.bestScore.load() * 100.0f, (Time::getMillisecondCounterHiRes() - t1) / 1000.0);
        if (std::abs (m.detectedNote.load() - 57) > 1 && std::abs (m.detectedNote.load() - 45) > 1) ++fails;
    }

    std::printf ("max synth peak %.2f; %s\n", maxPeak, fails == 0 ? "ALL OK" : "FAILURES");
    return fails;
}
