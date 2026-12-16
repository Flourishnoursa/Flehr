#include "PlantSynth.h"
#include <cmath>

using namespace juce;

namespace flehr
{
const char* branchLabels[6]    = { "SAW ROOT", "PAD BLOOM", "FM BRANCH", "NOISE LEAF", "PLUCK TWIG", "SUB TRUNK" };
const char* branchTypeNames[6] = { "SAW", "SQUARE", "FM", "NOISE", "PLUCK", "SUB" };

namespace
{
    constexpr double twoPi = MathConstants<double>::twoPi;
    struct Rng
    {
        uint32_t a;
        float next() { a += 0x6D2B79F5u; uint32_t t = a; t = (t ^ (t >> 15)) * (t | 1u); t ^= t + (t ^ (t >> 7)) * (t | 61u); return (float) ((t ^ (t >> 14)) >> 8) / 16777216.0f; }
        int pick (int n) { return jmin (n - 1, (int) (next() * n)); }
    };
    inline float dbg (float db) { return db <= -59.0f ? 0.0f : std::pow (10.0f, db / 20.0f); }
    inline float onePole (double fs, float hz) { return 1.0f - std::exp ((float) (-twoPi * jlimit (10.0f, (float) (0.45 * fs), hz) / fs)); }
    inline float polyBlep (double t, double dt)
    {
        if (t < dt) { t /= dt; return (float) (t + t - t * t - 1.0); }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
        return 0.0f;
    }
    inline uint32_t hash (uint32_t a, uint32_t b) { uint32_t h = a * 2654435761u ^ (b + 0x9e3779b9u + (a << 6) + (a >> 2)); h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; return h; }
}

Plant growPlant (uint32_t seed, int season)
{
    Rng r { seed };
    Plant p;
    p.seed = seed;
    p.season = jlimit (0, 3, season);
    const int counts[4] = { 2, 3, 5, 6 };
    p.count = counts[p.season];
    const float pitches[9] = { 0, 0, 7, 12, -12, 19, 5, 24, -5 };
    const int rootTypes[4] = { saw, square, fm, pluck };
    bool hasSub = false;
    for (int i = 0; i < maxBranches; ++i)
    {
        Branch b;
        if (i == 0) { b.type = rootTypes[r.pick (4)]; b.pitch = 0; b.levelDb = -4; }
        else
        {
            b.type = r.pick (6);
            if (b.type == sub && hasSub) b.type = saw;
            if (b.type == sub) hasSub = true;
            b.pitch = b.type == sub ? -12.0f : pitches[r.pick (9)];
            b.levelDb = -6.0f - r.next() * 10.0f;
        }
        b.spread = r.next() * 0.6f;
        b.cutoff = 600.0f * std::pow (15.0f, r.next());
        b.wobble = r.next() * 0.35f;
        if (b.type == noise) { b.levelDb -= 6.0f; b.cutoff = jmax (b.cutoff, 2000.0f); }
        p.b[(size_t) i] = b;
    }
    // simpler seasons: gentler envelope; bloom: longer, lusher
    p.attackMs = 1.0f + std::pow (r.next(), 2.0f) * (p.season >= 2 ? 400.0f : 60.0f);
    p.decayMs = 80.0f + r.next() * 1400.0f;
    p.sustain = 0.2f + r.next() * 0.7f;
    p.releaseMs = 80.0f + r.next() * (p.season == 3 ? 2400.0f : 1000.0f);
    return p;
}

// ---------------------------------------------------------------------------
void PlantSynth::prepare (double sampleRate, int maxBlock)
{
    fs = sampleRate;
    for (auto& v : voices)
    {
        v.active = false;
        v.env.setSampleRate (fs);
        for (auto& k : v.ks) k.assign ((size_t) (fs / 20.0) + 4, 0.0f);
    }
    rain.setSampleRate (fs);
    rainBuf.setSize (2, maxBlock);
    for (auto& m : branchMeter) m.store (0.0f);
}

void PlantSynth::setPlant (const Plant& p)
{
    const SpinLock::ScopedLockType sl (lock);
    pending = p;
    hasPending.store (true);
}

Plant PlantSynth::getPlant() const
{
    const SpinLock::ScopedLockType sl (lock);
    return hasPending.load() ? pending : plant;
}

void PlantSynth::noteOn (int note, float vel, const Nature& n)
{
    const double f = 440.0 * std::pow (2.0, (note - 69) / 12.0);
    if (n.voices <= 1)
    {
        // mono: glide the playing voice to the new note
        for (auto& v : voices)
            if (v.active && v.env.isActive())
            {
                v.note = note; v.targetFreq = f; v.vel = vel;
                v.env.noteOn();
                return;
            }
    }
    int activeCount = 0;
    for (auto& v : voices) activeCount += v.active ? 1 : 0;
    Voice* t = nullptr;
    if (activeCount < n.voices)
        for (auto& v : voices) if (! v.active) { t = &v; break; }
    if (t == nullptr)
    {
        for (auto& v : voices) if (v.active && (t == nullptr || v.age < t->age)) t = &v;
        if (t == nullptr) t = &voices[0];
    }
    auto& v = *t;
    v.active = true; v.note = note; v.vel = vel; v.age = ++counter;
    v.freq = v.targetFreq = f;
    v.env.setParameters ({ n.attackMs * 0.001f, n.decayMs * 0.001f, n.sustain, n.releaseMs * 0.001f });
    v.env.reset();
    v.env.noteOn();
    Rng kr { hash (plant.seed, (uint32_t) note) };   // every key grows a sibling
    for (int b = 0; b < maxBranches; ++b)
    {
        v.ph[(size_t) b] = { kr.next(), kr.next() };
        v.modPh[(size_t) b] = 0; v.wobPh[(size_t) b] = kr.next();
        v.z1[(size_t) b] = { 0, 0 }; v.z2[(size_t) b] = { 0, 0 };
        v.cents[(size_t) b] = (kr.next() - 0.5f) * 2.0f * n.mutation * 30.0f;
        v.cutMul[(size_t) b] = std::pow (2.0f, (kr.next() - 0.5f) * 2.0f * n.mutation * 1.5f);
        v.lvlMul[(size_t) b] = dbg ((kr.next() - 0.5f) * 2.0f * n.mutation * 4.0f);
        if (plant.b[(size_t) b].type == pluck)
        {
            const double pf = f * std::pow (2.0, plant.b[(size_t) b].pitch / 12.0);
            const int len = jlimit (2, (int) v.ks[(size_t) b].size() - 1, (int) std::round (fs / pf));
            v.ksLen[(size_t) b] = len; v.ksPos[(size_t) b] = 0; v.ksLast[(size_t) b] = 0;
            for (int i = 0; i < len; ++i) v.ks[(size_t) b][(size_t) i] = rng.nextFloat() * 2.0f - 1.0f;
        }
    }
    lastFreqForGlide = (float) f;
}

void PlantSynth::noteOff (int note)
{
    for (auto& v : voices)
        if (v.active && v.note == note) v.env.noteOff();
}

void PlantSynth::renderVoice (Voice& v, float* L, float* R, int count, const Nature& n)
{
    const float sunMul = std::pow (2.0f, (n.sun - 0.5f) * 4.0f);
    const double glideCoef = n.voices <= 1 && n.glideMs > 1.0f ? 1.0 - std::exp (-1.0 / (n.glideMs * 0.001 * fs)) : 1.0;
    std::array<float, maxBranches> lvl {}, a {};
    std::array<double, maxBranches> ratio {};
    for (int b = 0; b < plant.count; ++b)
    {
        const auto& br = plant.b[(size_t) b];
        lvl[(size_t) b] = dbg (br.levelDb) * v.lvlMul[(size_t) b];
        ratio[(size_t) b] = std::pow (2.0, (br.pitch + v.cents[(size_t) b] / 100.0) / 12.0);
    }
    for (int i = 0; i < count; ++i)
    {
        v.freq += (v.targetFreq - v.freq) * glideCoef;
        const float e = v.env.getNextSample();
        const double wind = std::sin (windPh + i * 0.6 * twoPi / fs);
        float outL = 0, outR = 0;
        if ((i & 15) == 0)
            for (int b = 0; b < plant.count; ++b)
            {
                const float cut = plant.b[(size_t) b].cutoff * sunMul * v.cutMul[(size_t) b] * std::pow (2.0f, (float) wind * n.wind);
                a[(size_t) b] = onePole (fs, cut);
            }
        for (int b = 0; b < plant.count; ++b)
        {
            const auto& br = plant.b[(size_t) b];
            v.wobPh[(size_t) b] += 5.0 / fs;
            const double vib = std::pow (2.0, (std::sin (twoPi * v.wobPh[(size_t) b]) * br.wobble * 30.0 + wind * n.wind * 12.0) / 1200.0);
            const double f = v.freq * ratio[(size_t) b] * vib;
            float s[2] = { 0, 0 };
            for (int c = 0; c < 2; ++c)
            {
                const double det = c == 0 ? 1.0 : std::pow (2.0, br.spread * 25.0 / 1200.0);
                const double dt = jmin (0.45, f * det / fs);
                double& ph = v.ph[(size_t) b][(size_t) c];
                switch (br.type)
                {
                    case saw:    s[c] = (float) (2.0 * ph - 1.0) - polyBlep (ph, dt); break;
                    case square: s[c] = (ph < 0.5 ? 1.0f : -1.0f) + polyBlep (ph, dt) - polyBlep (std::fmod (ph + 0.5, 1.0), dt); break;
                    case fm:
                    {
                        if (c == 0) v.modPh[(size_t) b] += 2.0 * f / fs;
                        s[c] = (float) std::sin (twoPi * ph + (1.0 + br.spread * 4.0) * std::sin (twoPi * v.modPh[(size_t) b]) * (0.4 + 0.6 * e));
                        break;
                    }
                    case noise:  s[c] = rng.nextFloat() * 2.0f - 1.0f; break;
                    case pluck:
                    {
                        if (c == 1) { s[1] = s[0]; break; }
                        auto& buf = v.ks[(size_t) b];
                        const int len = v.ksLen[(size_t) b];
                        int& pos = v.ksPos[(size_t) b];
                        const float cur = buf[(size_t) pos];
                        const float nxt = 0.5f * (cur + v.ksLast[(size_t) b]) * (0.990f + 0.009f * (br.cutoff / 9000.0f));
                        v.ksLast[(size_t) b] = cur;
                        buf[(size_t) pos] = nxt;
                        pos = (pos + 1) % jmax (2, len);
                        s[0] = cur;
                        break;
                    }
                    default:     s[c] = (float) std::sin (twoPi * ph); break;   // sub
                }
                ph += dt; if (ph >= 1.0) ph -= 1.0;
            }
            for (int c = 0; c < 2; ++c)
            {
                float& z1 = v.z1[(size_t) b][(size_t) c];
                float& z2 = v.z2[(size_t) b][(size_t) c];
                z1 += a[(size_t) b] * (s[c] - z1);
                z2 += a[(size_t) b] * (z1 - z2);
            }
            const float spreadPan = 0.5f + 0.5f * br.spread;
            const float g = lvl[(size_t) b] * 0.5f;
            outL += g * (v.z2[(size_t) b][0] * spreadPan + v.z2[(size_t) b][1] * (1.0f - spreadPan));
            outR += g * (v.z2[(size_t) b][1] * spreadPan + v.z2[(size_t) b][0] * (1.0f - spreadPan));
        }
        L[i] += outL * e * v.vel;
        R[i] += outR * e * v.vel;
    }
    if (! v.env.isActive()) v.active = false;
}

void PlantSynth::render (AudioBuffer<float>& out, const MidiBuffer& midi, const Nature& n)
{
    {
        const SpinLock::ScopedTryLockType sl (lock);
        if (sl.isLocked() && hasPending.load()) { plant = pending; hasPending.store (false); }
    }
    const int num = out.getNumSamples();
    out.clear();
    float* L = out.getWritePointer (0);
    float* R = out.getWritePointer (out.getNumChannels() > 1 ? 1 : 0);
    int pos = 0;
    auto span = [&] (int upTo)
    {
        upTo = jlimit (0, num, upTo);
        if (upTo <= pos) return;
        for (auto& v : voices) if (v.active) renderVoice (v, L + pos, R + pos, upTo - pos, n);
        windPh += (upTo - pos) * 0.6 * twoPi / fs;
        pos = upTo;
    };
    for (const auto meta : midi)
    {
        span (meta.samplePosition);
        const auto m = meta.getMessage();
        if (m.isNoteOn()) noteOn (m.getNoteNumber(), m.getFloatVelocity(), n);
        else if (m.isNoteOff()) noteOff (m.getNoteNumber());
        else if (m.isAllNotesOff() || m.isAllSoundOff()) for (auto& v : voices) v.env.noteOff();
    }
    span (num);

    int act = 0;
    for (auto& v : voices) act += v.active ? 1 : 0;
    activeVoices.store (act);

    // SOIL: warmth (soft saturation), RAIN: space, then volume
    const float drive = 1.0f + n.soil * 3.0f, vol = Decibels::decibelsToGain (n.volumeDb);
    for (int i = 0; i < num; ++i)
    {
        L[i] = std::tanh (L[i] * drive) / std::tanh (drive);
        if (R != L) R[i] = std::tanh (R[i] * drive) / std::tanh (drive);
    }
    if (n.rain > 0.01f && out.getNumChannels() > 1)
    {
        if (rainBuf.getNumSamples() < num) rainBuf.setSize (2, num, false, false, true);
        rainBuf.copyFrom (0, 0, out, 0, 0, num); rainBuf.copyFrom (1, 0, out, 1, 0, num);
        Reverb::Parameters rp; rp.roomSize = 0.82f; rp.damping = 0.45f; rp.width = 1; rp.wetLevel = 1; rp.dryLevel = 0;
        rain.setParameters (rp);
        rain.processStereo (rainBuf.getWritePointer (0), rainBuf.getWritePointer (1), num);
        out.addFrom (0, 0, rainBuf, 0, 0, num, n.rain * 0.45f);
        out.addFrom (1, 0, rainBuf, 1, 0, num, n.rain * 0.45f);
    }
    out.applyGain (vol);
}

void PlantSynth::renderNoteOffline (const Plant& p, const Nature& n, int note, AudioBuffer<float>& out)
{
    plant = p;
    for (auto& v : voices) v.active = false;
    Nature dryNature = n; dryNature.attackMs = p.attackMs; dryNature.decayMs = p.decayMs; dryNature.sustain = p.sustain; dryNature.releaseMs = p.releaseMs; dryNature.rain = 0; dryNature.voices = 1; dryNature.glideMs = 0;
    MidiBuffer on; on.addEvent (MidiMessage::noteOn (1, note, 0.9f), 0);
    const int block = 512, total = out.getNumSamples();
    AudioBuffer<float> b (2, block);
    for (int pos = 0; pos < total; pos += block)
    {
        const int len = jmin (block, total - pos);
        AudioBuffer<float> view (b.getArrayOfWritePointers(), 2, len);
        MidiBuffer m;
        if (pos == 0) m = on;
        if (pos <= (int) (total * 0.7) && (int) (total * 0.7) < pos + len) m.addEvent (MidiMessage::noteOff (1, note), (int) (total * 0.7) - pos);
        render (view, m, dryNature);
        out.copyFrom (0, pos, view, 0, 0, len);
    }
}

// ---------------------------------------------------------------------------
// Matching: compare spectrum shape (24 bands) and loudness over time (16 steps)
namespace
{
    struct Features { std::array<float, 24> bands {}; std::array<float, 16> env {}; };
    Features analyse (const float* x, int n, double rate)
    {
        Features f;
        constexpr int order = 11, N = 1 << order;
        dsp::FFT fft (order);
        std::vector<float> buf ((size_t) N * 2);
        int frames = 0;
        for (int start = 0; start + N <= n; start += N / 2, ++frames)
        {
            for (int i = 0; i < N; ++i) buf[(size_t) i] = x[start + i] * (0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * i / N));
            std::fill (buf.begin() + N, buf.end(), 0.0f);
            fft.performFrequencyOnlyForwardTransform (buf.data(), true);
            for (int k = 1; k < N / 2; ++k)
            {
                const double hz = k * rate / N;
                if (hz < 40 || hz > 16000) continue;
                const int band = jlimit (0, 23, (int) (std::log2 (hz / 40.0) / std::log2 (400.0) * 24.0));
                f.bands[(size_t) band] += buf[(size_t) k] * buf[(size_t) k];
            }
        }
        float tot = 1e-9f;
        for (auto& b : f.bands) { b = std::log10 (b + 1e-9f); }
        float mean = 0; for (auto b : f.bands) mean += b; mean /= 24.0f;
        for (auto& b : f.bands) b -= mean;
        for (int s = 0; s < 16; ++s)
        {
            const int a = n * s / 16, b = n * (s + 1) / 16;
            float m = 0; for (int i = a; i < b; ++i) m = jmax (m, std::abs (x[i]));
            f.env[(size_t) s] = m; tot = jmax (tot, m);
        }
        for (auto& e : f.env) e /= tot;
        return f;
    }
    float distance (const Features& a, const Features& b)
    {
        float d = 0;
        for (int i = 0; i < 24; ++i) d += std::pow (a.bands[(size_t) i] - b.bands[(size_t) i], 2.0f);
        for (int i = 0; i < 16; ++i) d += 4.0f * std::pow (a.env[(size_t) i] - b.env[(size_t) i], 2.0f);
        return d;
    }
    int detectNote (const float* x, int n, double rate)
    {
        // autocorrelation over the loudest part, 50..1000 Hz
        int start = 0; float peak = 0;
        for (int i = 0; i < n; ++i) if (std::abs (x[i]) > peak) { peak = std::abs (x[i]); start = i; }
        start = jmin (start + (int) (0.02 * rate), jmax (0, n - (int) (0.1 * rate)));
        const int len = jmin ((int) (0.08 * rate), n - start);
        const int minLag = (int) (rate / 1000.0), maxLag = jmin (len - 1, (int) (rate / 50.0));
        std::vector<double> corr ((size_t) maxLag + 2, 0.0);
        double best = 0;
        for (int lag = minLag; lag < maxLag; ++lag)
        {
            double c = 0;
            for (int i = 0; i + lag < len; ++i) c += x[start + i] * x[start + i + lag];
            c /= (double) (len - lag);
            corr[(size_t) lag] = c;
            best = jmax (best, c);
        }
        // first strong peak, not the biggest one: avoids landing an octave low
        int bestLag = (int) (rate / 261.6);
        for (int lag = minLag + 1; lag < maxLag - 1; ++lag)
            if (corr[(size_t) lag] >= 0.85 * best && corr[(size_t) lag] >= corr[(size_t) lag - 1] && corr[(size_t) lag] >= corr[(size_t) lag + 1])
            { bestLag = lag; break; }
        return jlimit (24, 96, (int) std::round (69 + 12 * std::log2 (rate / bestLag / 440.0)));
    }
    std::vector<float> envelope64 (const float* x, int n)
    {
        std::vector<float> e (64, 0.0f); float top = 1e-9f;
        for (int s = 0; s < 64; ++s) { for (int i = n * s / 64; i < n * (s + 1) / 64; ++i) e[(size_t) s] = jmax (e[(size_t) s], std::abs (x[i])); top = jmax (top, e[(size_t) s]); }
        for (auto& v : e) v /= top;
        return e;
    }
}

void Matcher::start (const File& f, AudioFormatManager& fm, const Nature& n, int candidates)
{
    stopThread (2000);
    std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (f));
    if (r == nullptr) return;
    targetRate = r->sampleRate;
    const int len = (int) std::min<int64> (r->lengthInSamples, (int64) (1.5 * targetRate));
    target.setSize (2, len);
    r->read (&target, 0, len, 0, true, r->numChannels > 1);
    if (r->numChannels > 1) { target.addFrom (0, 0, target, 1, 0, len); target.applyGain (0, 0, len, 0.5f); }
    fileName = f.getFileName();
    nature = n; numCandidates = candidates;
    progress = 0; bestScore = 0; finished = false; running = true;
    startThread();
}

void Matcher::run()
{
    const float* x = target.getReadPointer (0);
    const int n = target.getNumSamples();
    const Features tf = analyse (x, n, targetRate);
    const int note = detectNote (x, n, targetRate);
    detectedNote = note;
    targetWave = envelope64 (x, n);
    PlantSynth synth;
    synth.prepare (targetRate, 512);
    AudioBuffer<float> out (2, n);
    float bestD = 1e9f;
    Rng seeds { (uint32_t) Time::getMillisecondCounter() };
    for (int c = 0; c < numCandidates && ! threadShouldExit(); ++c)
    {
        const uint32_t seed = 10000 + (uint32_t) (seeds.next() * 89999.0f);
        const Plant p = growPlant (seed, 2);
        for (int oct = 0; oct < 2; ++oct)
        {
        const int tryNote = note + 12 * oct;   // the detector can land an octave low
        if (tryNote > 96) break;
        out.clear();
        synth.renderNoteOffline (p, nature, tryNote, out);
        const Features cf = analyse (out.getReadPointer (0), n, targetRate);
        const float d = distance (tf, cf);
        if (d < bestD)
        {
            detectedNote = tryNote;
            bestD = d;
            bestSeed = seed;
            bestScore = jlimit (0.0f, 1.0f, std::exp (-d / 40.0f));
            bestWave = envelope64 (out.getReadPointer (0), n);
        }
        }
        progress = (float) (c + 1) / (float) numCandidates;
    }
    running = false;
    finished = true;
}
}
