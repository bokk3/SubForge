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
    pushUndoSnapshot();
    abSlots[0] = buildStateTree();
    abSlots[1] = abSlots[0].createCopy();
}

void SubForgeProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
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
    presetName = preset.name;
    macroNames = { "MACRO 1", "MACRO 2", "MACRO 3", "MACRO 4" };
    pushUndoSnapshot();
}

void SubForgeProcessor::initPatch()
{
    state::resetToInit (apvts, engine);
    presetName = "Init Patch";
    macroNames = { "MACRO 1", "MACRO 2", "MACRO 3", "MACRO 4" };
    pushUndoSnapshot();
}

void SubForgeProcessor::randomizePatch()
{
    state::randomizeBassPatch (apvts, engine, random);
    presetName = "Random Bass";
    pushUndoSnapshot();
}

juce::String SubForgeProcessor::getCurrentPresetName() const
{
    return presetName;
}

void SubForgeProcessor::pushUndoSnapshot()
{
    constexpr std::size_t maxUndo = 32;
    auto snap = buildStateTree();
    if (undoIndex >= 0 && undoIndex + 1 < static_cast<int> (undoStack.size()))
        undoStack.erase (undoStack.begin() + undoIndex + 1, undoStack.end());
    undoStack.push_back (std::move (snap));
    if (undoStack.size() > maxUndo)
        undoStack.erase (undoStack.begin());
    undoIndex = static_cast<int> (undoStack.size()) - 1;
}

bool SubForgeProcessor::undo()
{
    if (! canUndo())
        return false;
    --undoIndex;
    applyStateTree (undoStack[static_cast<std::size_t> (undoIndex)]);
    return true;
}

bool SubForgeProcessor::redo()
{
    if (! canRedo())
        return false;
    ++undoIndex;
    applyStateTree (undoStack[static_cast<std::size_t> (undoIndex)]);
    return true;
}

void SubForgeProcessor::toggleAB()
{
    abSlots[static_cast<std::size_t> (activeAbSlot)] = buildStateTree();
    activeAbSlot = 1 - activeAbSlot;
    if (abSlots[static_cast<std::size_t> (activeAbSlot)].isValid())
        applyStateTree (abSlots[static_cast<std::size_t> (activeAbSlot)]);
}

void SubForgeProcessor::copyActiveToOtherAB()
{
    const auto snap = buildStateTree();
    abSlots[static_cast<std::size_t> (activeAbSlot)] = snap;
    abSlots[static_cast<std::size_t> (1 - activeAbSlot)] = snap.createCopy();
}

void SubForgeProcessor::setMacroName (int index, const juce::String& name)
{
    if (! juce::isPositiveAndBelow (index, 4))
        return;
    const auto trimmed = name.trim();
    macroNames[static_cast<std::size_t> (index)] =
        trimmed.isNotEmpty() ? trimmed.substring (0, 14) : ("MACRO " + juce::String (index + 1));
}

juce::String SubForgeProcessor::getMacroName (int index) const
{
    if (! juce::isPositiveAndBelow (index, 4))
        return "MACRO";
    return macroNames[static_cast<std::size_t> (index)];
}

int SubForgeProcessor::resampleToOsc (int oscIndex, int midiNote, int numFrames)
{
    const int idxClamped = juce::jlimit (0, 2, oscIndex);
    const auto params = paramCache.snapshot();
    const auto wtName = "Resample " + juce::String (resampleCounter++);
    auto wt = engine.resampleToWavetable (params, 140.0, wtName, midiNote, numFrames);
    if (wt == nullptr)
        return -1;
    const int tableIdx = engine.getWavetableBank().addOrReplaceCustomTable (std::move (wt));
    const juce::String prefix = idxClamped == 0 ? "oscA" : (idxClamped == 1 ? "oscB" : "oscC");
    if (auto* p = apvts.getParameter (prefix + "_table"))
        p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (tableIdx)));
    if (auto* on = apvts.getParameter (prefix + "_on"))
        on->setValueNotifyingHost (1.0f);
    pushUndoSnapshot();
    return tableIdx;
}

juce::ValueTree SubForgeProcessor::buildStateTree()
{
    juce::ValueTree root ("SubForgePatch");
    root.setProperty ("version", 3, nullptr);
    root.setProperty ("presetName", presetName, nullptr);
    root.setProperty ("presetIndex", currentPreset, nullptr);

    juce::ValueTree macroTree ("MacroNames");
    for (int m = 0; m < 4; ++m)
        macroTree.setProperty ("m" + juce::String (m), macroNames[static_cast<std::size_t> (m)], nullptr);
    root.appendChild (macroTree, nullptr);

    root.appendChild (apvts.copyState(), nullptr);
    root.appendChild (engine.getModMatrix().toValueTree(), nullptr);

    juce::ValueTree lfoTree ("LfoShapes");
    for (int l = 0; l < dsp::kNumLfos; ++l)
    {
        const auto shape = engine.getLfoShape (l);
        auto st = shape.toValueTree();
        st.setProperty ("index", l, nullptr);
        lfoTree.appendChild (st, nullptr);
    }
    root.appendChild (lfoTree, nullptr);

    juce::ValueTree fxOrderTree ("FxOrder");
    const auto order = engine.getFxOrder();
    for (int i = 0; i < dsp::kNumFxSlots; ++i)
        fxOrderTree.setProperty ("s" + juce::String (i), static_cast<int> (order[static_cast<std::size_t> (i)]),
                                 nullptr);
    root.appendChild (fxOrderTree, nullptr);

    return root;
}

void SubForgeProcessor::applyStateTree (const juce::ValueTree& root)
{
    if (! root.isValid() || ! root.hasType ("SubForgePatch"))
        return;

    presetName = root.getProperty ("presetName", "Custom").toString();
    currentPreset = static_cast<int> (root.getProperty ("presetIndex", 0));

    if (const auto macroTree = root.getChildWithName ("MacroNames"); macroTree.isValid())
    {
        for (int m = 0; m < 4; ++m)
            setMacroName (m,
                          macroTree.getProperty ("m" + juce::String (m), "MACRO " + juce::String (m + 1)).toString());
    }
    else
    {
        macroNames = { "MACRO 1", "MACRO 2", "MACRO 3", "MACRO 4" };
    }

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
            const auto shape = dsp::LfoShape::fromValueTree (st);
            if (shape.numNodes >= 2)
                engine.setLfoShape (lIdx, shape);
        }
    }

    if (const auto fxOrderTree = root.getChildWithName ("FxOrder"); fxOrderTree.isValid())
    {
        std::array<dsp::FxSlotId, dsp::kNumFxSlots> order {};
        std::array<bool, dsp::kNumFxSlots> used {};
        int writeIdx = 0;
        for (int i = 0; i < dsp::kNumFxSlots; ++i)
        {
            const auto prop = "s" + juce::String (i);
            if (! fxOrderTree.hasProperty (prop))
                continue;
            const int v = static_cast<int> (fxOrderTree.getProperty (prop, -1));
            if (juce::isPositiveAndBelow (v, dsp::kNumFxSlots) && ! used[static_cast<std::size_t> (v)])
            {
                order[static_cast<std::size_t> (writeIdx++)] = static_cast<dsp::FxSlotId> (v);
                used[static_cast<std::size_t> (v)] = true;
            }
        }
        // Append any missing slots (e.g. upgrading 9-slot preset to 10-slot FX rack)
        for (int v = 0; v < dsp::kNumFxSlots && writeIdx < dsp::kNumFxSlots; ++v)
            if (! used[static_cast<std::size_t> (v)])
                order[static_cast<std::size_t> (writeIdx++)] = static_cast<dsp::FxSlotId> (v);
        engine.setFxOrder (order);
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
