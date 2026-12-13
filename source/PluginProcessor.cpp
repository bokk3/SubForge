#include "PluginProcessor.h"

#include "BuildInfo.h"
#include "PluginEditor.h"

namespace subforge
{
SubForgeProcessor::SubForgeProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
    , apvts (*this, nullptr, "SubForgeParams", state::createParameterLayout())
{
    paramCache.bind (apvts);
    loadFactoryPreset (0); // Start on our flagship "Neuro Reese" bass patch!
}

const juce::String SubForgeProcessor::getName() const
{
    return build::productName;
}

void SubForgeProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    keyboardState.reset();
}

void SubForgeProcessor::releaseResources()
{
    engine.reset();
}

bool SubForgeProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void SubForgeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    const auto t0 = juce::Time::getMillisecondCounterHiRes();

    keyboardState.processNextMidiBuffer (midiMessages, 0, buffer.getNumSamples(), true);

    double bpm = 140.0;
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition(); pos.hasValue())
            if (const auto hostBpm = pos->getBpm(); hostBpm.hasValue() && *hostBpm > 20.0)
                bpm = *hostBpm;

    const auto params = paramCache.snapshot();
    engine.renderBlock (buffer, midiMessages, params, bpm);

    const auto elapsedMs = juce::Time::getMillisecondCounterHiRes() - t0;
    const auto budgetMs = static_cast<double> (buffer.getNumSamples()) / std::max (8000.0, getSampleRate()) * 1000.0;
    if (budgetMs > 0.0)
    {
        const auto load = static_cast<float> (std::clamp (elapsedMs / budgetMs, 0.0, 1.0));
        const auto prev = cpuLoad.load (std::memory_order_relaxed);
        cpuLoad.store (prev * 0.85f + load * 0.15f, std::memory_order_relaxed);
    }
}

juce::AudioProcessorEditor* SubForgeProcessor::createEditor()
{
    return new SubForgeEditor (*this);
}

int SubForgeProcessor::getNumPrograms()
{
    return static_cast<int> (state::factoryPresets().size());
}

int SubForgeProcessor::getCurrentProgram()
{
    return currentPreset;
}

void SubForgeProcessor::setCurrentProgram (int index)
{
    loadFactoryPreset (index);
}

const juce::String SubForgeProcessor::getProgramName (int index)
{
    const auto& list = state::factoryPresets();
    if (juce::isPositiveAndBelow (index, static_cast<int> (list.size())))
        return list[static_cast<std::size_t> (index)].name;
    return {};
}

void SubForgeProcessor::loadFactoryPreset (int index)
{
    const auto& list = state::factoryPresets();
    if (list.empty())
        return;
    currentPreset = juce::jlimit (0, static_cast<int> (list.size()) - 1, index);
    const auto& p = list[static_cast<std::size_t> (currentPreset)];
    state::applyPreset (p, apvts, engine);
    presetName = p.name;
}

void SubForgeProcessor::initPatch()
{
    state::resetToInit (apvts, engine);
    presetName = "Init Bass";
}

void SubForgeProcessor::randomizePatch()
{
    state::randomizeBassPatch (apvts, engine, random);
    presetName = "Random Bass";
}

juce::String SubForgeProcessor::getCurrentPresetName() const
{
    return presetName;
}

void SubForgeProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree root ("SubForgeState");
    root.setProperty ("schemaVersion", 1, nullptr);
    root.setProperty ("pluginVersion", juce::String (build::versionFull), nullptr);
    root.setProperty ("presetName", presetName, nullptr);
    root.setProperty ("presetIndex", currentPreset, nullptr);
    root.appendChild (apvts.copyState(), nullptr);
    root.appendChild (engine.getModMatrix().toValueTree(), nullptr);

    juce::ValueTree shapes ("LfoShapes");
    for (int l = 0; l < dsp::kNumLfos; ++l)
    {
        const auto s = engine.getLfoShape (l);
        juce::ValueTree lt ("Lfo");
        lt.setProperty ("index", l, nullptr);
        for (int n = 0; n < s.numNodes; ++n)
        {
            juce::ValueTree nt ("Node");
            nt.setProperty ("x", s.nodes[static_cast<std::size_t> (n)].x, nullptr);
            nt.setProperty ("y", s.nodes[static_cast<std::size_t> (n)].y, nullptr);
            nt.setProperty ("c", s.nodes[static_cast<std::size_t> (n)].curve, nullptr);
            lt.appendChild (nt, nullptr);
        }
        shapes.appendChild (lt, nullptr);
    }
    root.appendChild (shapes, nullptr);

    if (const auto xml = root.createXml())
        copyXmlToBinary (*xml, destData);
}

void SubForgeProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return;
    const auto root = juce::ValueTree::fromXml (*xml);
    if (! root.isValid() || ! root.hasType ("SubForgeState"))
        return;

    presetName = root.getProperty ("presetName", "Custom").toString();
    currentPreset = static_cast<int> (root.getProperty ("presetIndex", 0));

    if (const auto paramsTree = root.getChildWithName ("SubForgeParams"); paramsTree.isValid())
        apvts.replaceState (paramsTree);

    if (const auto modTree = root.getChildWithName ("ModMatrix"); modTree.isValid())
        engine.getModMatrix().fromValueTree (modTree);

    if (const auto shapes = root.getChildWithName ("LfoShapes"); shapes.isValid())
    {
        for (int i = 0; i < shapes.getNumChildren(); ++i)
        {
            const auto lt = shapes.getChild (i);
            const auto lIdx = static_cast<int> (lt.getProperty ("index", i));
            if (! juce::isPositiveAndBelow (lIdx, dsp::kNumLfos))
                continue;
            dsp::LfoShape s;
            s.numNodes = std::min (dsp::kMaxLfoNodes, lt.getNumChildren());
            for (int n = 0; n < s.numNodes; ++n)
            {
                const auto nt = lt.getChild (n);
                s.nodes[static_cast<std::size_t> (n)] = { static_cast<float> (nt.getProperty ("x", 0.0f)),
                                                          static_cast<float> (nt.getProperty ("y", 0.0f)),
                                                          static_cast<float> (nt.getProperty ("c", 0.0f)) };
            }
            if (s.numNodes >= 2)
                engine.setLfoShape (lIdx, s);
        }
    }
}
} // namespace subforge
