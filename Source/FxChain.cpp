#include "FxChain.h"
#include <cmath>

using namespace juce;

namespace flehr
{
const char* fxNames[numFx] = { "ROOTS", "VINE", "BREEZE", "POLLEN", "CANOPY", "THORN" };
const char* fxSubs[numFx]  = { "saturation + sub", "chorus", "moving filter", "grain delay", "reverb", "bit crush" };
const char* fxParamNames[numFx][3] = {
    { "DRIVE", "SUB", "TONE" }, { "RATE", "DEPTH", "WIDTH" }, { "CUTOFF", "RES", "SWAY" },
    { "TIME", "SCATTER", "FEEDBACK" }, { "SIZE", "DAMP", "BLOOM" }, { "BITS", "RATE", "GRIT" } };

namespace
{
    inline float onePole (double fs, float hz) { return 1.0f - std::exp ((float) (-MathConstants<double>::twoPi * jlimit (5.0f, (float) (0.45 * fs), hz) / fs)); }
    float toneHz (float v)    { return 800.0f * std::pow (2.0f, v * 4.6f); }     // 800 Hz .. 19 kHz
    float vineHz (float v)    { return 0.1f + v * v * 5.0f; }
    float cutHz (float v)     { return 100.0f * std::pow (2.0f, v * 7.6f); }     // 100 Hz .. 19 kHz
    float pollenMs (float v)  { return 30.0f + v * 870.0f; }
    int   thornBits (float v) { return jlimit (2, 16, (int) std::round (16.0f - v * 13.0f)); }
    float thornRate (float v) { return 44100.0f * std::pow (2.0f, -v * 5.4f); }   // 44.1 kHz .. ~1 kHz

    struct Rng { uint32_t a; float next() { a += 0x6D2B79F5u; uint32_t t = a; t = (t ^ (t >> 15)) * (t | 1u); t ^= t + (t ^ (t >> 7)) * (t | 61u); return (float) ((t ^ (t >> 14)) >> 8) / 16777216.0f; } };
}

String fxParamText (int fx, int param, float v)
{
    if (fx == 0 && param == 2) { const float h = toneHz (v); return h >= 1000 ? String (h / 1000.0f, 1) + "k" : String (roundToInt (h)); }
    if (fx == 1 && param == 0) return String (vineHz (v), 1) + " Hz";
    if (fx == 2 && param == 0) { const float h = cutHz (v); return h >= 1000 ? String (h / 1000.0f, 1) + "k" : String (roundToInt (h)); }
    if (fx == 3 && param == 0) return String (roundToInt (pollenMs (v))) + "ms";
    if (fx == 5 && param == 0) return String (thornBits (v)) + " bit";
    if (fx == 5 && param == 1) return String (thornRate (v) / 1000.0f, 1) + "k";
    return String (roundToInt (v * 100.0f));
}

FxSettings growSettings (uint32_t seed)
{
    Rng r { seed * 2654435761u + 17u };
    FxSettings s;
    for (int i = 0; i < numFx; ++i)
    {
        for (auto& v : s.p[(size_t) i]) v = 0.15f + 0.7f * r.next();
        s.mix[(size_t) i] = i == 2 ? 1.0f : 0.15f + 0.45f * r.next();
        s.on[(size_t) i] = i == 5 ? r.next() < 0.3f : r.next() < 0.85f;
    }
    s.p[2][0] = 0.45f + 0.45f * r.next();   // keep the filter mostly open
    return s;
}

FxSettings mutateSettings (const FxSettings& base, uint32_t seed)
{
    Rng r { seed * 40503u + 99u };
    FxSettings s = base;
    for (int i = 0; i < numFx; ++i)
    {
        for (auto& v : s.p[(size_t) i]) v = jlimit (0.0f, 1.0f, v + (r.next() - 0.5f) * 0.2f);
        if (i != 2) s.mix[(size_t) i] = jlimit (0.0f, 1.0f, s.mix[(size_t) i] + (r.next() - 0.5f) * 0.15f);
    }
    return s;
}

void FxChain::prepare (double sampleRate, int maxBlock)
{
    fs = sampleRate;
    for (auto& b : vineBuf) b.assign ((size_t) (fs * 0.05), 0.0f);
    for (auto& b : pollenBuf) b.assign ((size_t) (fs * 2.5), 0.0f);
    reverb.setSampleRate (fs);
    dry.setSize (2, maxBlock);
    tmp.setSize (2, maxBlock);
    for (auto& a : activity) a.store (0.0f);
    reset();
}

void FxChain::reset()
{
    for (auto& b : vineBuf) std::fill (b.begin(), b.end(), 0.0f);
    for (auto& b : pollenBuf) std::fill (b.begin(), b.end(), 0.0f);
    for (auto& g : grains) g.on = false;
    reverb.reset();
    ic1[0] = ic1[1] = ic2[0] = ic2[1] = 0;
    rootsLp = subLp = subLp2 = subEnv = 0;
}

void FxChain::process (AudioBuffer<float>& buffer, const FxSettings& s)
{
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || n == 0) return;
    if (dry.getNumSamples() < n) { dry.setSize (2, n, false, false, true); tmp.setSize (2, n, false, false, true); }
    dry.copyFrom (0, 0, buffer, 0, 0, n);
    dry.copyFrom (1, 0, buffer, 1, 0, n);
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);
    const float g = seasonGain (s.season);
    auto amt = [g] (float v) { return jlimit (0.0f, 1.0f, v * g); };

    for (int k = 0; k < numFx; ++k)
    {
    const int f = s.order[(size_t) k];
    if (f < 0 || f >= numFx || ! s.on[(size_t) f]) continue;
        // ---- ROOTS: drive, sub octave, tone -------------------------------------
        if (f == 0)
        {
            const auto& p = s.p[0];
            const float drive = amt (p[0]), sub = amt (p[1]), mix = amt (s.mix[0]);
            const float pre = 1.0f + drive * 8.0f;
            const float lpA = onePole (fs, 140.0f), subA = onePole (fs, 180.0f), envA = onePole (fs, 30.0f);
            const float toneA = onePole (fs, toneHz (p[2]));
            float peak = 0;
            for (int i = 0; i < n; ++i)
            {
                float l = L[i], r = R[i];
                const float wl = std::tanh (l * pre) / pre * (1.0f + drive), wr = std::tanh (r * pre) / pre * (1.0f + drive);
                // sub: flip a square at every rising zero crossing of the lows -> one octave down
                const float mono = 0.5f * (l + r);
                rootsLp += lpA * (mono - rootsLp);
                const bool pos = rootsLp > 0.0f;
                if (pos && ! lastPos) subState = ! subState;
                lastPos = pos;
                subEnv += envA * (std::abs (rootsLp) - subEnv);
                subLp += subA * ((subState ? 1.0f : -1.0f) * subEnv - subLp);
                subLp2 += subA * (subLp - subLp2);
                float yl = wl + subLp2 * sub * 2.0f, yr = wr + subLp2 * sub * 2.0f;
                toneZ[0] += toneA * (yl - toneZ[0]); yl = toneZ[0];
                toneZ[1] += toneA * (yr - toneZ[1]); yr = toneZ[1];
                L[i] = l + mix * (yl - l); R[i] = r + mix * (yr - r);
                peak = jmax (peak, std::abs (yl - l));
            }
            activity[0].store (peak);
        }

        // ---- VINE: two modulated delays -------------------------------------------
        if (f == 1)
        {
            const auto& p = s.p[1];
            const float mix = amt (s.mix[1]), depthMs = 0.3f + amt (p[1]) * 7.0f, hz = vineHz (p[0]);
            const int len = (int) vineBuf[0].size();
            const double baseMs = 11.0;
            for (int i = 0; i < n; ++i)
            {
                vineBuf[0][(size_t) vinePos] = L[i];
                vineBuf[1][(size_t) vinePos] = R[i];
                vinePhase += hz / fs;
                if (vinePhase >= 1.0) vinePhase -= 1.0;
                float out[2];
                for (int ch = 0; ch < 2; ++ch)
                {
                    const double ph = vinePhase + (ch == 1 ? 0.25 * p[2] * 2.0 : 0.0);
                    const double d = (baseMs + depthMs * 0.5 * (1.0 + std::sin (MathConstants<double>::twoPi * ph))) * 0.001 * fs;
                    double rp = vinePos - d; if (rp < 0) rp += len;
                    const int i0 = (int) rp; const float fr = (float) (rp - i0);
                    const float a = vineBuf[ch][(size_t) i0], b = vineBuf[ch][(size_t) ((i0 + 1) % len)];
                    out[ch] = a + fr * (b - a);
                }
                vinePos = (vinePos + 1) % len;
                L[i] += mix * (out[0] - L[i] * 0.5f);
                R[i] += mix * (out[1] - R[i] * 0.5f);
            }
            activity[1].store (mix);
        }

        // ---- BREEZE: resonant low-pass that sways with the tempo -------------------
        if (f == 2)
        {
            const auto& p = s.p[2];
            const float mix = amt (s.mix[2]), k = 2.0f - 1.9f * amt (p[1]), sway = amt (p[2]) * 3.0f;
            const double lfoHz = s.bpm / 60.0;   // one sway per beat
            const float base = cutHz (p[0]);
            float a1 = 0, a2 = 0, a3 = 0;
            for (int i = 0; i < n; ++i)
            {
                if ((i & 15) == 0)
                {
                    swayPhase += lfoHz / fs * 16.0;
                    if (swayPhase >= 1.0) swayPhase -= 1.0;
                    const float fc = jlimit (40.0f, (float) (0.45 * fs), base * std::pow (2.0f, -sway * 0.5f * (1.0f - (float) std::cos (MathConstants<double>::twoPi * swayPhase))));
                    const float gg = std::tan (MathConstants<float>::pi * fc / (float) fs);
                    a1 = 1.0f / (1.0f + gg * (gg + k)); a2 = gg * a1; a3 = gg * a2;
                }
                float* chans[2] = { L, R };
                for (int ch = 0; ch < 2; ++ch)
                {
                    const float x = chans[ch][i];
                    const float v3 = x - ic2[ch];
                    const float v1 = a1 * ic1[ch] + a2 * v3;
                    const float v2 = ic2[ch] + a2 * ic1[ch] + a3 * v3;
                    ic1[ch] = 2.0f * v1 - ic1[ch];
                    ic2[ch] = 2.0f * v2 - ic2[ch];
                    chans[ch][i] = x + mix * (v2 - x);
                }
            }
            activity[2].store (mix);
        }

        // ---- POLLEN: scattered grains of the delayed signal --------------------------
        if (f == 3)
        {
            const auto& p = s.p[3];
            const float mix = amt (s.mix[3]), fb = amt (p[2]) * 0.85f, scatter = amt (p[1]);
            const int len = (int) pollenBuf[0].size();
            const double delay = pollenMs (p[0]) * 0.001 * fs;
            const int grainLen = (int) (0.09 * fs);
            tmp.clear (0, n);
            float* tl = tmp.getWritePointer (0); float* tr = tmp.getWritePointer (1);
            for (int i = 0; i < n; ++i)
            {
                if (--grainTimer <= 0)
                {
                    grainTimer = grainLen / 2;
                    for (auto& gr : grains)
                        if (! gr.on)
                        {
                            gr.on = true; gr.age = 0; gr.len = grainLen;
                            gr.pos = pollenPos - delay - (double) rng.nextFloat() * scatter * delay * 0.8;
                            while (gr.pos < 0) gr.pos += len;
                            gr.pan = 0.5f + (rng.nextFloat() - 0.5f) * scatter;
                            break;
                        }
                }
                float ol = 0, orr = 0;
                for (auto& gr : grains)
                {
                    if (! gr.on) continue;
                    const float w = 0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * (float) gr.age / (float) gr.len);
                    const int idx = ((int) gr.pos) % len;
                    ol += w * pollenBuf[0][(size_t) idx] * (1.0f - gr.pan) * 2.0f;
                    orr += w * pollenBuf[1][(size_t) idx] * gr.pan * 2.0f;
                    gr.pos += 1.0;
                    if (++gr.age >= gr.len) gr.on = false;
                }
                pollenBuf[0][(size_t) pollenPos] = L[i] + ol * fb;
                pollenBuf[1][(size_t) pollenPos] = R[i] + orr * fb;
                pollenPos = (pollenPos + 1) % len;
                tl[i] = ol; tr[i] = orr;
            }
            for (int i = 0; i < n; ++i) { L[i] += mix * tl[i]; R[i] += mix * tr[i]; }
            activity[3].store (mix);
        }

        // ---- CANOPY: reverb ------------------------------------------------------------
        if (f == 4)
        {
            const auto& p = s.p[4];
            const float mix = amt (s.mix[4]);
            Reverb::Parameters rp;
            rp.roomSize = jlimit (0.0f, 0.98f, 0.3f + 0.6f * amt (p[0]) + 0.08f * amt (p[2]));
            rp.damping = p[1];
            rp.width = 1.0f;
            rp.wetLevel = 1.0f + 0.5f * amt (p[2]);
            rp.dryLevel = 0.0f;
            reverb.setParameters (rp);
            tmp.copyFrom (0, 0, buffer, 0, 0, n);
            tmp.copyFrom (1, 0, buffer, 1, 0, n);
            reverb.processStereo (tmp.getWritePointer (0), tmp.getWritePointer (1), n);
            for (int i = 0; i < n; ++i) { L[i] += mix * tmp.getSample (0, i) * 0.5f; R[i] += mix * tmp.getSample (1, i) * 0.5f; }
            activity[4].store (mix);
        }

        // ---- THORN: grit, fewer bits, lower rate ------------------------------------------
        if (f == 5)
        {
            const auto& p = s.p[5];
            const float mix = amt (s.mix[5]);
            const float steps = (float) (1 << (thornBits (p[0]) - 1));
            const double inc = jmin (1.0, thornRate (p[1]) / fs);
            const float grit = 1.0f + amt (p[2]) * 6.0f;
            for (int i = 0; i < n; ++i)
            {
                holdPhase += inc;
                if (holdPhase >= 1.0)
                {
                    holdPhase -= 1.0;
                    holdL = std::round (std::tanh (L[i] * grit) * steps) / steps;
                    holdR = std::round (std::tanh (R[i] * grit) * steps) / steps;
                }
                L[i] += mix * (holdL - L[i]);
                R[i] += mix * (holdR - R[i]);
            }
            activity[5].store (mix);
        }
    }

    // ---- dry/wet and output ---------------------------------------------------------------
    const float out = Decibels::decibelsToGain (s.outDb);
    for (int i = 0; i < n; ++i)
    {
        L[i] = (dry.getSample (0, i) + s.dryWet * (L[i] - dry.getSample (0, i))) * out;
        R[i] = (dry.getSample (1, i) + s.dryWet * (R[i] - dry.getSample (1, i))) * out;
    }
}
}
