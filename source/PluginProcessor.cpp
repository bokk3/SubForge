#include "PluginProcessor.h"

#include "BuildInfo.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

namespace subforge
{
SubForgeProcessor::SubForgeProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
    , apvts (*this, nullptr, "SubForgeState", state::createParameterLayout())
{
    paramCache.bind (apvts);
    loadFactoryPreset (0);
}

void SubForgeProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    arpSequencer.prepare (sampleRate, samplesPerBlock);
    seqMidiScratch.ensureSize (4096);
}

void SubForgeProcessor::releaseResources()
{
    engine.reset();
    arpSequencer.reset();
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

    seq::TransportInfo transport;
    transport.bpm = 140.0;
    if (auto* ph = getPlayHead())
    {
        if (const auto pos = ph->getPosition(); pos.hasValue())
        {
            if (const auto hostBpm = pos->getBpm(); hostBpm.hasValue() && *hostBpm > 20.0)
                transport.bpm = *hostBpm;
            if (const auto ppq = pos->getPpqPosition(); ppq.hasValue())
            {
                transport.ppqPosition = *ppq;
                transport.hasPpq = true;
            }
            transport.isPlaying = pos->getIsPlaying();
            if (const auto sig = pos->getTimeSignature(); sig.hasValue())
            {
                transport.timeSigNum = std::max (1, sig->numerator);
                transport.timeSigDen = std::max (1, sig->denominator);
            }
        }
    }

    const auto seqParams = paramCache.snapshotArpSeq();
    arpSequencer.processBlock (midiMessages, seqMidiScratch, buffer.getNumSamples(), seqParams, transport);

    const auto params = paramCache.snapshot();
    engine.renderBlock (buffer, seqMidiScratch, params, transport.bpm);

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

const juce::String SubForgeProcessor::getName() const
{
    return build::productName;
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
    const auto& preset = list[static_cast<std::size_t> (currentPreset)];
    state::applyPreset (preset, apvts, engine);
    arpSequencer.requestPanicAndReset();
    presetName = preset.name;
}

void SubForgeProcessor::initPatch()
{
    state::resetToInit (apvts, engine);
    arpSequencer.requestPanicAndReset();
    presetName = "Init Patch";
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

juce::ValueTree SubForgeProcessor::buildStateTree()
{
    juce::ValueTree root ("SubForgePatch");
    root.setProperty ("version", 2, nullptr);
    root.setProperty ("presetName", presetName, nullptr);
    root.setProperty ("presetIndex", currentPreset, nullptr);

    root.appendChild (apvts.copyState(), nullptr);
    root.appendChild (engine.getModMatrix().toValueTree(), nullptr);

    juce::ValueTree lfoTree ("LfoShapes");
    for (int l = 0; l < dsp::kNumLfos; ++l)
    {
        const auto shape = engine.getLfoShape (l);
        juce::ValueTree st ("Lfo");
        st.setProperty ("index", l, nullptr);
        for (int n = 0; n < shape.numNodes; ++n)
        {
            juce::ValueTree nt ("Node");
            nt.setProperty ("x", static_cast<double> (shape.nodes[static_cast<std::size_t> (n)].x), nullptr);
            nt.setProperty ("y", static_cast<double> (shape.nodes[static_cast<std::size_t> (n)].y), nullptr);
            nt.setProperty ("c", static_cast<double> (shape.nodes[static_cast<std::size_t> (n)].curve), nullptr);
            st.appendChild (nt, nullptr);
        }
        lfoTree.appendChild (st, nullptr);
    }
    root.appendChild (lfoTree, nullptr);

    juce::ValueTree fxOrderTree ("FxOrder");
    const auto order = engine.getFxOrder();
    for (int i = 0; i < dsp::kNumFxSlots; ++i)
        fxOrderTree.setProperty ("s" + juce::String (i), static_cast<int> (order[static_cast<std::size_t> (i)]),
                                 nullptr);
    root.appendChild (fxOrderTree, nullptr);
    root.appendChild (arpSequencer.getPatternSnapshot().toValueTree(), nullptr);

    return root;
}

void SubForgeProcessor::applyStateTree (const juce::ValueTree& root)
{
    if (! root.isValid() || ! root.hasType ("SubForgePatch"))
        return;

    presetName = root.getProperty ("presetName", "Custom").toString();
    currentPreset = static_cast<int> (root.getProperty ("presetIndex", 0));

    if (const auto paramsTree = root.getChildWithName (apvts.state.getType()); paramsTree.isValid())
    {
        apvts.replaceState (paramsTree);

        // Bool parameters keep the raw value a host sends (e.g. 0.6), and replaceState skips the write when that
        // already rounds to the saved value, so the host would still read 0.6 back. Snap them to exactly 0 or 1.
        for (auto* p : getParameters())
            if (p->isBoolean())
                p->setValueNotifyingHost (p->getValue() >= 0.5f ? 1.0f : 0.0f);
    }

    if (const auto modTree = root.getChildWithName ("ModMatrix"); modTree.isValid())
        engine.getModMatrix().fromValueTree (modTree);

    if (const auto lfoTree = root.getChildWithName ("LfoShapes"); lfoTree.isValid())
    {
        for (int c = 0; c < lfoTree.getNumChildren(); ++c)
        {
            const auto st = lfoTree.getChild (c);
            const auto lIdx = static_cast<int> (st.getProperty ("index", -1));
            if (! juce::isPositiveAndBelow (lIdx, dsp::kNumLfos))
                continue;
            dsp::LfoShape shape;
            shape.numNodes = std::min (dsp::kMaxLfoNodes, st.getNumChildren());
            for (int n = 0; n < shape.numNodes; ++n)
            {
                const auto nt = st.getChild (n);
                shape.nodes[static_cast<std::size_t> (n)] = {
                    static_cast<float> (static_cast<double> (nt.getProperty ("x", 0.0))),
                    static_cast<float> (static_cast<double> (nt.getProperty ("y", 0.0))),
                    static_cast<float> (static_cast<double> (nt.getProperty ("c", 0.0)))
                };
            }
            if (shape.numNodes >= 2)
                engine.setLfoShape (lIdx, shape);
        }
    }

    if (const auto fxOrderTree = root.getChildWithName ("FxOrder"); fxOrderTree.isValid())
    {
        std::array<dsp::FxSlotId, dsp::kNumFxSlots> order = engine.getFxOrder();
        for (int i = 0; i < dsp::kNumFxSlots; ++i)
        {
            const int v = static_cast<int> (fxOrderTree.getProperty ("s" + juce::String (i), i));
            if (juce::isPositiveAndBelow (v, dsp::kNumFxSlots))
                order[static_cast<std::size_t> (i)] = static_cast<dsp::FxSlotId> (v);
        }
        engine.setFxOrder (order);
    }

    if (const auto seqTree = root.getChildWithName ("ArpSeqPattern"); seqTree.isValid())
    {
        theory::PatternSnapshot restored;
        restored.fromValueTree (seqTree);
        arpSequencer.publishPattern (restored);
        arpSequencer.requestPanicAndReset();
    }
}

void SubForgeProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const auto root = buildStateTree();
    if (const auto xml = root.createXml())
        copyXmlToBinary (*xml, destData);
}

void SubForgeProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return;
    applyStateTree (juce::ValueTree::fromXml (*xml));
}

bool SubForgeProcessor::saveUserPreset (const juce::File& file)
{
    auto root = buildStateTree();
    root.setProperty ("presetName", file.getFileNameWithoutExtension(), nullptr);
    if (const auto xml = root.createXml())
        return xml->writeTo (file);
    return false;
}

bool SubForgeProcessor::loadUserPreset (const juce::File& file)
{
    if (! file.existsAsFile())
        return false;
    const auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr)
        return false;
    applyStateTree (juce::ValueTree::fromXml (*xml));
    presetName = file.getFileNameWithoutExtension();
    return true;
}
} // namespace subforge
