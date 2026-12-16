#include "FlehrFXProcessor.h"
#include "FlehrFXEditor.h"

using namespace juce;
using namespace flehr;

FlehrFXProcessor::FlehrFXProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "FLEHRFX", createLayout())
{
}

AudioProcessorValueTreeState::ParameterLayout FlehrFXProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    fxid::addParams (l, true);
    return l;
}

bool FlehrFXProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return out == AudioChannelSet::stereo() && (l.getMainInputChannelSet() == out || l.getMainInputChannelSet() == AudioChannelSet::mono());
}

void FlehrFXProcessor::prepareToPlay (double sr, int block)
{
    chain.prepare (sr, block);
}

void FlehrFXProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (getTotalNumInputChannels() == 1 && buffer.getNumChannels() > 1) buffer.copyFrom (1, 0, buffer, 0, 0, n);
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        if (c > 1) buffer.clear (c, 0, n);
    inL.store (jmax (inL.load(), buffer.getMagnitude (0, 0, n)));
    inR.store (jmax (inR.load(), buffer.getMagnitude (1, 0, n)));

    fxid::read (apvts, settings);
    settings.order = getOrder();
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm()) settings.bpm = *bpm;
    chain.process (buffer, settings);

    outL.store (jmax (outL.load(), buffer.getMagnitude (0, 0, n)));
    outR.store (jmax (outR.load(), buffer.getMagnitude (1, 0, n)));
}

String FlehrFXProcessor::nameForSeed (uint32_t s)
{
    if (s == 48213) return "Morning Fern";
    const char* a[] = { "Quiet", "Morning", "Copper", "Glass", "Wild", "Night", "Slow", "Saffron", "Velvet", "Dusty", "Hollow", "Silver" };
    const char* b[] = { "Fern", "Ivy", "Moss", "Bloom", "Willow", "Thicket", "Orchard", "Meadow", "Reed", "Canopy", "Jasmine", "Cedar" };
    const uint32_t h = s * 2654435761u;
    return String (a[(h >> 8) % 12]) + " " + b[(h >> 20) % 12];
}

void FlehrFXProcessor::grow()
{
    seed = 1000 + (uint32_t) rng.nextInt (98999);
    FxSettings cur; fxid::read (apvts, cur);
    auto s = growSettings (seed);
    fxid::write (apvts, s);
    presetName = nameForSeed (seed);
}

void FlehrFXProcessor::mutate()
{
    FxSettings cur; fxid::read (apvts, cur);
    seed = (seed + 1 + (uint32_t) rng.nextInt (40)) % 99999;
    fxid::write (apvts, mutateSettings (cur, seed));
    if (! presetName.endsWithChar ('*')) presetName << "*";
}

void FlehrFXProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("order", fxid::orderToString (getOrder()), nullptr);
    state.setProperty ("seed", (int) seed, nullptr);
    state.setProperty ("name", presetName, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void FlehrFXProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = ValueTree::fromXml (*xml);
    setOrder (fxid::orderFromString (state.getProperty ("order", "").toString()));
    seed = (uint32_t) (int) state.getProperty ("seed", 48213);
    presetName = state.getProperty ("name", "Morning Fern").toString();
    apvts.replaceState (state);
}

AudioProcessorEditor* FlehrFXProcessor::createEditor() { return new FlehrFXEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FlehrFXProcessor(); }
