#include "FlehrProcessor.h"
#include "FlehrEditor.h"

using namespace juce;
using namespace flehr;

namespace
{
    std::unique_ptr<AudioParameterFloat> fp (const String& id, const String& name, NormalisableRange<float> r, float def, std::function<String (float, int)> txt)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, AudioParameterFloatAttributes().withStringFromValueFunction (std::move (txt)));
    }
    String num (float v, int) { return String (roundToInt (v)); }
    String ms (float v, int)  { return v >= 1000.0f ? String (v / 1000.0f, 2) + "s" : String (roundToInt (v)) + "ms"; }
}

const std::array<GardenPlant, 7>& FlehrProcessor::garden()
{
    static const std::array<GardenPlant, 7> g {{
        { "Morning Fern", 48213, 2 }, { "Glass Ivy", 10577, 1 }, { "Saffron Bloom", 77034, 3 }, { "Old Plane Tree", 3141, 3 },
        { "Night Jasmine", 62890, 2 }, { "Copper Moss", 29411, 1 }, { "Pomegranate", 51766, 2 } }};
    return g;
}

FlehrProcessor::FlehrProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "FLEHR", createLayout())
{
    formats.registerBasicFormats();
    lastSeason = getSeason();
    applyPlant (growPlant (48213, lastSeason), false);
    startTimerHz (15);
}

FlehrProcessor::~FlehrProcessor() { stopTimer(); }

AudioProcessorValueTreeState::ParameterLayout FlehrProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { FID::season, 1 }, "Season", StringArray { "Sprout", "Young", "Grown", "Bloom" }, 2));
    l.add (fp (FID::wind, "Wind", { 0, 100, 1 }, 42, num));
    l.add (fp (FID::soil, "Soil", { 0, 100, 1 }, 61, num));
    l.add (fp (FID::sun, "Sun", { 0, 100, 1 }, 70, num));
    l.add (fp (FID::rain, "Rain", { 0, 100, 1 }, 35, num));
    l.add (fp (FID::mutation, "Mutation", { 0, 100, 1 }, 18, num));
    l.add (fp (FID::glide, "Glide", { 0, 1000, 1, 0.4f }, 40, [] (float v, int) { return String (roundToInt (v)) + "ms"; }));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { FID::voices, 1 }, "Voices", 1, 16, 8));
    l.add (fp (FID::volume, "Volume", { -36, 6, 0.1f }, -6, [] (float v, int) { return (v > 0.05f ? "+" : "") + String (v, 1); }));
    l.add (fp (FID::atk, "Attack", { 0.5f, 3000, 0.1f, 0.3f }, 10, ms));
    l.add (fp (FID::dec, "Decay", { 5, 5000, 1, 0.35f }, 400, ms));
    l.add (fp (FID::sus, "Sustain", { 0, 100, 1 }, 60, [] (float v, int) { return String (roundToInt (v)) + "%"; }));
    l.add (fp (FID::rel, "Release", { 5, 6000, 1, 0.35f }, 500, ms));
    fxid::addParams (l, false);
    return l;
}

bool FlehrProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void FlehrProcessor::prepareToPlay (double sr, int block)
{
    synth.prepare (sr, block);
    synth.setPlant (plant);
    fx.prepare (sr, block);
    keyboardState.reset();
}

void FlehrProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);
    auto v = [this] (const String& id) { return apvts.getRawParameterValue (id)->load(); };
    Nature n;
    n.wind = v (FID::wind) * 0.01f;  n.soil = v (FID::soil) * 0.01f;  n.sun = v (FID::sun) * 0.01f;
    n.rain = v (FID::rain) * 0.01f;  n.mutation = v (FID::mutation) * 0.01f;
    n.glideMs = v (FID::glide);      n.voices = (int) v (FID::voices); n.volumeDb = v (FID::volume);
    n.attackMs = v (FID::atk); n.decayMs = v (FID::dec); n.sustain = v (FID::sus) * 0.01f; n.releaseMs = v (FID::rel);
    synth.render (buffer, midi, n);

    fxid::read (apvts, fxSettings);
    fxSettings.season = (int) v (FID::season);
    fxSettings.order = getOrder();
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm()) fxSettings.bpm = *bpm;
    fx.process (buffer, fxSettings);
    outLevel.store (jmax (outLevel.load(), buffer.getMagnitude (0, buffer.getNumSamples())));
}

// ---------------------------------------------------------------------------
void FlehrProcessor::setParam (const String& id, float value)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

void FlehrProcessor::applyPlant (const Plant& p, bool setEnvelope)
{
    plant = p;
    synth.setPlant (plant);
    if (setEnvelope)
    {
        setParam (FID::atk, p.attackMs); setParam (FID::dec, p.decayMs);
        setParam (FID::sus, p.sustain * 100.0f); setParam (FID::rel, p.releaseMs);
    }
    ++plantVersion;
}

void FlehrProcessor::grow()
{
    edited.fill (false);
    gardenIndex = -1;
    const uint32_t seed = 10000 + (uint32_t) rng.nextInt (89999);
    plantName = "Seedling";
    applyPlant (growPlant (seed, getSeason()), true);
}

void FlehrProcessor::mutate()
{
    // a nearby seed, keeping the branches you shaped by hand
    const uint32_t seed = (plant.seed + 1 + (uint32_t) rng.nextInt (60)) % 100000;
    auto p = growPlant (seed, getSeason());
    for (int i = 0; i < maxBranches; ++i) if (edited[(size_t) i]) p.b[(size_t) i] = plant.b[(size_t) i];
    gardenIndex = -1;
    if (! plantName.endsWithChar ('*')) plantName << "*";
    applyPlant (p, true);
}

void FlehrProcessor::prune()
{
    if (getSeason() > 0) setParam (FID::season, (float) (getSeason() - 1));
    timerCallback();
}

void FlehrProcessor::plantGarden (int index)
{
    const auto& g = garden()[(size_t) jlimit (0, 6, index)];
    edited.fill (false);
    gardenIndex = index;
    plantName = g.name;
    setParam (FID::season, (float) g.season);
    lastSeason = g.season;
    applyPlant (growPlant (g.seed, g.season), true);
}

void FlehrProcessor::setBranch (int index, const Branch& b)
{
    if (index < 0 || index >= maxBranches) return;
    plant.b[(size_t) index] = b;
    edited[(size_t) index] = true;
    synth.setPlant (plant);
    ++plantVersion;
}

void FlehrProcessor::startMatch (const File& f)
{
    Nature n;
    matcher.start (f, formats, n, 160);
    matchFile = f.getFileNameWithoutExtension();
    matchPending = matcher.running.load();
    ++plantVersion;
}

void FlehrProcessor::timerCallback()
{
    // season changed (button, host automation, PRUNE): regrow at the new size, keep hand-shaped branches
    const int s = getSeason();
    if (s != lastSeason)
    {
        lastSeason = s;
        auto p = growPlant (plant.seed, s);
        for (int i = 0; i < maxBranches; ++i) if (edited[(size_t) i]) p.b[(size_t) i] = plant.b[(size_t) i];
        applyPlant (p, false);
    }
    if (matchPending && matcher.finished.load())
    {
        matchPending = false;
        matchScore = matcher.bestScore.load();
        matchTarget = matcher.targetWave;
        matchWave = matcher.bestWave;
        edited.fill (false);
        gardenIndex = -1;
        plantName = "Root of " + matchFile;
        setParam (FID::season, 2.0f);
        lastSeason = 2;
        applyPlant (growPlant (matcher.bestSeed.load(), 2), true);
    }
}

// ---------------------------------------------------------------------------
void FlehrProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("order", fxid::orderToString (getOrder()), nullptr);
    state.setProperty ("name", plantName, nullptr);
    state.setProperty ("garden", gardenIndex, nullptr);
    state.setProperty ("seed", (int) plant.seed, nullptr);
    StringArray br, ed;
    for (int i = 0; i < maxBranches; ++i)
    {
        const auto& b = plant.b[(size_t) i];
        br.add (String (b.type) + ":" + String (b.pitch) + ":" + String (b.levelDb) + ":" + String (b.spread) + ":" + String (b.cutoff) + ":" + String (b.wobble));
        ed.add (edited[(size_t) i] ? "1" : "0");
    }
    state.setProperty ("branches", br.joinIntoString (";"), nullptr);
    state.setProperty ("edited", ed.joinIntoString (""), nullptr);
    state.setProperty ("matchFile", matchFile, nullptr);
    state.setProperty ("matchScore", matchScore, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void FlehrProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = ValueTree::fromXml (*xml);
    apvts.replaceState (state);
    setOrder (fxid::orderFromString (state.getProperty ("order", "").toString()));
    plantName = state.getProperty ("name", "Morning Fern").toString();
    gardenIndex = state.getProperty ("garden", -1);
    matchFile = state.getProperty ("matchFile", "").toString();
    matchScore = state.getProperty ("matchScore", 0.0f);
    lastSeason = getSeason();
    auto p = growPlant ((uint32_t) (int) state.getProperty ("seed", 48213), lastSeason);
    StringArray br; br.addTokens (state.getProperty ("branches", "").toString(), ";", "");
    const String ed = state.getProperty ("edited", "").toString();
    for (int i = 0; i < maxBranches && i < br.size(); ++i)
    {
        StringArray f; f.addTokens (br[i], ":", "");
        if (f.size() != 6) continue;
        auto& b = p.b[(size_t) i];
        b.type = jlimit (0, 5, f[0].getIntValue()); b.pitch = f[1].getFloatValue(); b.levelDb = f[2].getFloatValue();
        b.spread = f[3].getFloatValue(); b.cutoff = f[4].getFloatValue(); b.wobble = f[5].getFloatValue();
        edited[(size_t) i] = ed[i] == '1';
    }
    applyPlant (p, false);
}

AudioProcessorEditor* FlehrProcessor::createEditor() { return new FlehrEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FlehrProcessor(); }
