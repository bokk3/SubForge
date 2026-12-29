#include "PluginEditor.h"

#include "BuildInfo.h"
#include "state/FactoryPresets.h"

#include <algorithm>
#include <cmath>

namespace subforge
{
namespace
{
juce::String fmtPct (float v)
{
    return juce::String (juce::roundToInt (v * 100.0f)) + "%";
}
juce::String fmtDb (float v)
{
    return (v >= 0.0f ? "+" : "") + juce::String (v, 1) + " dB";
}
juce::String fmtSec (float s)
{
    if (s < 0.1f)
        return juce::String (juce::roundToInt (s * 1000.0f)) + " ms";
    return juce::String (s, 2) + " s";
}
} // namespace

// =====================================================================================================================
// Dual Wavetable Oscillator Card (OSC A in Cyan, OSC B in Violet)
class SubForgeEditor::OscPanel final : public juce::Component
{
public:
    OscPanel (juce::AudioProcessorValueTreeState& apvts, dsp::SynthEngine& eng, const juce::String& pre,
              const juce::String& titleText, juce::Colour accentCol)
        : state (apvts)
        , engine (eng)
        , prefix (pre)
        , title (titleText)
        , accent (accentCol)
    {
        addAndMakeVisible (onBtn);
        onAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, prefix + "_on", onBtn);

        populateTableMenu();
        tableBox.onChange = [this]
        {
            const int sel = tableBox.getSelectedId();
            const int importId = engine.getWavetableBank().getNumTables() + 1;
            if (sel == importId)
            {
                launchWavImport();
                return;
            }
            if (sel >= 1 && sel <= engine.getWavetableBank().getNumTables())
            {
                if (auto* p = state.getParameter (prefix + "_table"))
                    p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (sel - 1)));
            }
        };
        addAndMakeVisible (tableBox);
        tableParam = apvts.getRawParameterValue (prefix + "_table");

        warpModeBox.addItemList (dsp::warpModeNames(), 1);
        addAndMakeVisible (warpModeBox);
        warpModeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            apvts, prefix + "_warpMode", warpModeBox);

        specModeBox.addItemList (dsp::spectralMorphNames(), 1);
        specModeBox.setTooltip ("Spectral Morph (2nd-stage, runs together with Warp)");
        addAndMakeVisible (specModeBox);
        specModeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            apvts, prefix + "_specMode", specModeBox);

        advBtn.setTooltip (
            "Advanced: unison mode/range/WT/warp spread, blend, width, power, stack, phase, pitch, pan, resample");
        advBtn.onClick = [this]
        {
            ParamPanel::showAt (advBtn,
                                std::make_unique<ParamPanel> (
                                    state, title + " Advanced & Global Unison",
                                    std::vector<ParamPanel::Item> {
                                        { prefix + "_unisonMode", "Unison Mode", ParamPanel::Kind::combo },
                                        { prefix + "_unisonRange", "Unison Range", ParamPanel::Kind::slider },
                                        { prefix + "_unisonWt", "Unison WT Sprd", ParamPanel::Kind::slider },
                                        { prefix + "_unisonWarp", "Unison Warp Sprd", ParamPanel::Kind::slider },
                                        { prefix + "_blend", "Unison Blend", ParamPanel::Kind::slider },
                                        { prefix + "_width", "Unison Width", ParamPanel::Kind::slider },
                                        { prefix + "_power", "Unison Power", ParamPanel::Kind::slider },
                                        { prefix + "_stack", "Unison Stack", ParamPanel::Kind::combo },
                                        { prefix + "_phase", "Start Phase", ParamPanel::Kind::slider },
                                        { prefix + "_phaseRand", "Phase Random", ParamPanel::Kind::slider },
                                        { prefix + "_stereoPhase", "Stereo Phase", ParamPanel::Kind::slider },
                                        { prefix + "_semi", "Semitones", ParamPanel::Kind::slider },
                                        { prefix + "_fine", "Fine (cents)", ParamPanel::Kind::slider },
                                        { prefix + "_pan", "Pan", ParamPanel::Kind::slider },
                                        { "Resample Synth -> " + title, "Resample", ParamPanel::Kind::action, [this]
                                          {
                                              if (onResampleRequested)
                                                  onResampleRequested();
                                          } } }));
        };
        addAndMakeVisible (advBtn);

        unisonBox.addItemList (
            { "1v", "2v", "3v", "4v", "5v", "6v", "7v", "8v", "9v", "10v", "11v", "12v", "13v", "14v", "15v", "16v" },
            1);
        unisonBox.onChange = [this]
        {
            const int v = unisonBox.getSelectedId();
            if (v >= 1 && v <= dsp::kMaxUnisonVoices)
            {
                if (auto* p = state.getParameter (prefix + "_unison"))
                    p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (v)));
            }
        };
        addAndMakeVisible (unisonBox);
        unisonParam = apvts.getRawParameterValue (prefix + "_unison");

        octBox.addItemList ({ "-4 Oct", "-3 Oct", "-2 Oct", "-1 Oct", "0 Oct", "+1 Oct", "+2 Oct", "+3 Oct", "+4 Oct" },
                            1);
        octBox.onChange = [this]
        {
            const int id = octBox.getSelectedId();
            if (id >= 1 && id <= 9)
            {
                if (auto* p = state.getParameter (prefix + "_oct"))
                    p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (id - 5)));
            }
        };
        addAndMakeVisible (octBox);
        octParam = apvts.getRawParameterValue (prefix + "_oct");

        wtView = std::make_unique<WavetableView> (apvts, engine.getWavetableBank(), prefix, accent);
        addAndMakeVisible (*wtView);

        auto& mod = engine.getModMatrix();
        wtPos = std::make_unique<ModKnob> (apvts, mod, prefix + "_wtPos", "WT POS", accent, false, fmtPct);
        warp = std::make_unique<ModKnob> (apvts, mod, prefix + "_warp", "WARP", theme::lime, false, fmtPct);
        detune = std::make_unique<ModKnob> (apvts, mod, prefix + "_detune", "DETUNE", accent, false, fmtPct);
        width = std::make_unique<ModKnob> (apvts, mod, prefix + "_width", "WIDTH", accent, false, fmtPct);
        spec = std::make_unique<ModKnob> (apvts, mod, prefix + "_spec", "SPECTRAL", theme::amber, false, fmtPct);
        level = std::make_unique<ModKnob> (apvts, mod, prefix + "_level", "LEVEL", accent, false, fmtPct);

        for (auto* k : { wtPos.get(), warp.get(), spec.get(), detune.get(), width.get(), level.get() })
            addAndMakeVisible (*k);

        syncDropdowns();
    }

    void syncDropdowns()
    {
        if (tableParam != nullptr)
        {
            const int idx = juce::jlimit (0, engine.getWavetableBank().getNumTables() - 1,
                                          juce::roundToInt (tableParam->load (std::memory_order_relaxed)));
            if (tableBox.getSelectedId() != idx + 1)
                tableBox.setSelectedId (idx + 1, juce::dontSendNotification);
        }
        if (unisonParam != nullptr)
        {
            const int v = juce::jlimit (1, dsp::kMaxUnisonVoices,
                                        juce::roundToInt (unisonParam->load (std::memory_order_relaxed)));
            if (unisonBox.getSelectedId() != v)
                unisonBox.setSelectedId (v, juce::dontSendNotification);
        }
        if (octParam != nullptr)
        {
            const int oct = juce::jlimit (-4, 4, juce::roundToInt (octParam->load (std::memory_order_relaxed)));
            if (octBox.getSelectedId() != oct + 5)
                octBox.setSelectedId (oct + 5, juce::dontSendNotification);
        }
    }

    void rebuildTableMenu()
    {
        populateTableMenu();
        syncDropdowns();
    }

    std::function<void()> onResampleRequested;

    void refreshTelemetry()
    {
        syncDropdowns();
        const auto posDst = prefix == "oscA"   ? dsp::ModDest::oscAWtPos
                            : prefix == "oscB" ? dsp::ModDest::oscBWtPos
                                               : dsp::ModDest::oscCWtPos;
        wtView->setModulatedPos (engine.getModMatrix().getDestModulation (posDst));
        wtPos->refreshTelemetry();
        warp->refreshTelemetry();
        spec->refreshTelemetry();
        detune->refreshTelemetry();
        width->refreshTelemetry();
        level->refreshTelemetry();
    }

    void paint (juce::Graphics& g) override
    {
        theme::drawCard (g, getLocalBounds().toFloat(), theme::radius, accent);
        auto hdr = getLocalBounds().reduced (10, 8).removeFromTop (24);
        g.setFont (theme::semiBoldFont (13.0f));
        g.setColour (accent);
        g.drawText (title, hdr.removeFromLeft (56), juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced (10, 8);
        auto top = b.removeFromTop (24);
        top.removeFromLeft (56);
        onBtn.setBounds (top.removeFromLeft (44));
        top.removeFromLeft (4);
        octBox.setBounds (top.removeFromRight (66));
        top.removeFromRight (4);
        unisonBox.setBounds (top.removeFromRight (52));
        top.removeFromRight (4);
        tableBox.setBounds (top);

        b.removeFromTop (5);
        auto subRow = b.removeFromTop (22);
        advBtn.setBounds (subRow.removeFromLeft (42));
        subRow.removeFromLeft (4);
        const int halfW = (subRow.getWidth() - 4) / 2;
        warpModeBox.setBounds (subRow.removeFromLeft (halfW));
        subRow.removeFromLeft (4);
        specModeBox.setBounds (subRow);

        b.removeFromTop (5);
        auto knobs = b.removeFromBottom (68);
        const int kw = knobs.getWidth() / 6;
        wtPos->setBounds (knobs.removeFromLeft (kw));
        warp->setBounds (knobs.removeFromLeft (kw));
        spec->setBounds (knobs.removeFromLeft (kw));
        detune->setBounds (knobs.removeFromLeft (kw));
        width->setBounds (knobs.removeFromLeft (kw));
        level->setBounds (knobs);

        b.removeFromBottom (5);
        wtView->setBounds (b);
    }

private:
    void populateTableMenu()
    {
        tableBox.clear (juce::dontSendNotification);
        const auto names = engine.getWavetableBank().getTableNames();
        for (int i = 0; i < names.size(); ++i)
            tableBox.addItem (names[i], i + 1);
        tableBox.addSeparator();
        tableBox.addItem ("+ Import .wav Table...", names.size() + 1);
    }

    void launchWavImport()
    {
        chooser = std::make_unique<juce::FileChooser> ("Import Wavetable (.wav)", juce::File {}, "*.wav");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  const auto file = fc.getResult();
                                  if (file.existsAsFile())
                                  {
                                      int newIdx = -1;
                                      if (engine.getWavetableBank().importWavFile (file, newIdx).wasOk() && newIdx >= 0)
                                      {
                                          populateTableMenu();
                                          if (auto* p = state.getParameter (prefix + "_table"))
                                              p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (newIdx)));
                                          syncDropdowns();
                                          wtView->repaint();
                                      }
                                  }
                                  else
                                  {
                                      syncDropdowns();
                                  }
                              });
    }

    juce::AudioProcessorValueTreeState& state;
    dsp::SynthEngine& engine;
    juce::String prefix;
    juce::String title;
    juce::Colour accent;

    juce::ToggleButton onBtn { "ON" };
    juce::ComboBox tableBox, warpModeBox, specModeBox, unisonBox, octBox;
    juce::TextButton advBtn { "ADV" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> warpModeAtt, specModeAtt;
    std::atomic<float>* tableParam = nullptr;
    std::atomic<float>* unisonParam = nullptr;
    std::atomic<float>* octParam = nullptr;

    std::unique_ptr<WavetableView> wtView;
    std::unique_ptr<ModKnob> wtPos, warp, spec, detune, width, level;
    std::unique_ptr<juce::FileChooser> chooser;
};

// =====================================================================================================================
// Dedicated Phase-Locked Sub Oscillator + Noise / Sub-Click Card
class SubForgeEditor::SubNoisePanel final : public juce::Component
{
public:
    SubNoisePanel (juce::AudioProcessorValueTreeState& apvts, dsp::SynthEngine& eng, dsp::ModMatrix& mod)
        : state (apvts)
        , engine (eng)
    {
        noiseLoadBtn.setTooltip ("Load a .wav sample into the Sampler (select 'User Sample' noise type)");
        noiseLoadBtn.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Load Sampler / Noise .wav", juce::File {},
                                                           "*.wav;*.aif;*.aiff;*.flac");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc)
                                  {
                                      const auto file = fc.getResult();
                                      if (! file.existsAsFile())
                                          return;
                                      if (const auto sample = dsp::NoiseOscillator::loadSampleFile (file))
                                      {
                                          engine.setNoiseSample (sample);
                                          if (auto* t = state.getParameter ("noise_type"))
                                              t->setValueNotifyingHost (
                                                  t->convertTo0to1 (static_cast<float> (dsp::NoiseType::userSample)));
                                          if (auto* on = state.getParameter ("noise_on"))
                                              on->setValueNotifyingHost (1.0f);
                                      }
                                  });
        };
        addAndMakeVisible (noiseLoadBtn);

        noiseAdvBtn.onClick = [this]
        {
            ParamPanel::showAt (noiseAdvBtn,
                                std::make_unique<ParamPanel> (
                                    state, "Sampler / Noise Advanced",
                                    std::vector<ParamPanel::Item> {
                                        { "noise_pitch", "Pitch (semitones)", ParamPanel::Kind::slider },
                                        { "noise_phase", "Start Phase", ParamPanel::Kind::slider },
                                        { "noise_pan", "Pan", ParamPanel::Kind::slider },
                                        { "noise_keytrack", "Keytrack", ParamPanel::Kind::toggle },
                                        { "noise_oneShot", "One-Shot (no loop)", ParamPanel::Kind::toggle } }));
        };
        addAndMakeVisible (noiseAdvBtn);

        addAndMakeVisible (subOnBtn);
        addAndMakeVisible (subDirectBtn);
        subDirectBtn.setTooltip ("Bypass filters & FX for a pure phase-locked mono sub foundation");
        subShapeBox.addItemList (dsp::subShapeNames(), 1);
        addAndMakeVisible (subShapeBox);

        subOctBox.addItemList ({ "-2 Oct", "-1 Oct", "0 Oct" }, 1);
        subOctBox.onChange = [this]
        {
            const int id = subOctBox.getSelectedId();
            if (id >= 1 && id <= 3)
            {
                if (auto* p = state.getParameter ("sub_oct"))
                    p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (id - 3)));
            }
        };
        addAndMakeVisible (subOctBox);
        subOctParam = apvts.getRawParameterValue ("sub_oct");

        subOnAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "sub_on", subOnBtn);
        subDirectAtt =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "sub_direct", subDirectBtn);
        subShapeAtt =
            std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "sub_shape", subShapeBox);

        subPhase = std::make_unique<ModKnob> (apvts, mod, "sub_phase", "PHASE", theme::lime, false, fmtPct);
        subDrive = std::make_unique<ModKnob> (apvts, mod, "sub_drive", "DRIVE", theme::coral, false, fmtPct);
        subLevel = std::make_unique<ModKnob> (apvts, mod, "sub_level", "LEVEL", theme::lime, false, fmtPct);

        addAndMakeVisible (noiseOnBtn);
        noiseTypeBox.addItemList (dsp::noiseTypeNames(), 1);
        addAndMakeVisible (noiseTypeBox);
        noiseOnAtt =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "noise_on", noiseOnBtn);
        noiseTypeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "noise_type",
                                                                                                 noiseTypeBox);

        noiseColor = std::make_unique<ModKnob> (apvts, mod, "noise_color", "COLOR", theme::amber, false, fmtPct);
        noiseLevel = std::make_unique<ModKnob> (apvts, mod, "noise_level", "LEVEL", theme::amber, false, fmtPct);

        for (auto* k : { subPhase.get(), subDrive.get(), subLevel.get(), noiseColor.get(), noiseLevel.get() })
            addAndMakeVisible (*k);

        syncOct();
    }

    void syncOct()
    {
        if (subOctParam != nullptr)
        {
            const int oct = juce::jlimit (-2, 0, juce::roundToInt (subOctParam->load (std::memory_order_relaxed)));
            if (subOctBox.getSelectedId() != oct + 3)
                subOctBox.setSelectedId (oct + 3, juce::dontSendNotification);
        }
    }

    void refreshTelemetry()
    {
        syncOct();
        subPhase->refreshTelemetry();
        subDrive->refreshTelemetry();
        subLevel->refreshTelemetry();
        noiseColor->refreshTelemetry();
        noiseLevel->refreshTelemetry();
    }

    void paint (juce::Graphics& g) override
    {
        theme::drawCard (g, getLocalBounds().toFloat(), theme::radius, theme::lime);

        auto top = getLocalBounds().reduced (10, 7);
        g.setFont (theme::semiBoldFont (12.0f));
        g.setColour (theme::lime);
        g.drawText ("SUB", top.removeFromTop (20).removeFromLeft (36), juce::Justification::centredLeft);

        g.setColour (theme::line);
        g.drawHorizontalLine (dividerY, 10.0f, static_cast<float> (getWidth() - 10));

        g.setColour (theme::amber);
        g.drawText ("NOISE", 10, dividerY + 6, 48, 18, juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced (10, 6);
        const int subH = static_cast<int> (static_cast<float> (b.getHeight()) * 0.54f);
        auto subArea = b.removeFromTop (subH);

        auto sTop = subArea.removeFromTop (21);
        sTop.removeFromLeft (32);
        subOnBtn.setBounds (sTop.removeFromLeft (38));
        sTop.removeFromLeft (3);
        subDirectBtn.setBounds (sTop.removeFromRight (44));
        sTop.removeFromRight (3);
        subOctBox.setBounds (sTop.removeFromRight (54));
        sTop.removeFromRight (3);
        subShapeBox.setBounds (sTop);

        subArea.removeFromTop (2);
        const int skw = subArea.getWidth() / 3;
        subPhase->setBounds (subArea.removeFromLeft (skw));
        subDrive->setBounds (subArea.removeFromLeft (skw));
        subLevel->setBounds (subArea);

        dividerY = b.getY();
        b.removeFromTop (5);
        auto nTop = b.removeFromTop (21);
        nTop.removeFromLeft (46);
        noiseOnBtn.setBounds (nTop.removeFromLeft (38));
        nTop.removeFromLeft (3);
        noiseAdvBtn.setBounds (nTop.removeFromRight (34));
        nTop.removeFromRight (3);
        noiseLoadBtn.setBounds (nTop.removeFromRight (42));
        nTop.removeFromRight (3);
        noiseTypeBox.setBounds (nTop);

        b.removeFromTop (2);
        const int nkw = b.getWidth() / 2;
        noiseColor->setBounds (b.removeFromLeft (nkw));
        noiseLevel->setBounds (b);
    }

private:
    juce::AudioProcessorValueTreeState& state;
    dsp::SynthEngine& engine;
    int dividerY = 100;
    juce::TextButton noiseLoadBtn { "LOAD" };
    juce::TextButton noiseAdvBtn { "ADV" };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::ToggleButton subOnBtn { "ON" };
    juce::ToggleButton subDirectBtn { "DIR" };
    juce::ComboBox subShapeBox, subOctBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> subOnAtt, subDirectAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> subShapeAtt;
    std::atomic<float>* subOctParam = nullptr;
    std::unique_ptr<ModKnob> subPhase, subDrive, subLevel;

    juce::ToggleButton noiseOnBtn { "ON" };
    juce::ComboBox noiseTypeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> noiseOnAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> noiseTypeAtt;
    std::unique_ptr<ModKnob> noiseColor, noiseLevel;
};

// =====================================================================================================================
SubForgeEditor::SubForgeEditor (SubForgeProcessor& proc)
    : AudioProcessorEditor (&proc)
    , procRef (proc)
    , keyboard (proc.getKeyboardState(), juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lookAndFeel);

    auto& apvts = procRef.getParametersState();
    auto& engine = procRef.getEngine();
    auto& mod = engine.getModMatrix();

    // Header preset selector
    prevPresetBtn.onClick = [this]
    {
        const int n = static_cast<int> (state::factoryPresets().size());
        const int next = (procRef.getCurrentPresetIndex() - 1 + n) % n;
        procRef.loadFactoryPreset (next);
        onPatchChanged();
    };
    nextPresetBtn.onClick = [this]
    {
        const int n = static_cast<int> (state::factoryPresets().size());
        const int next = (procRef.getCurrentPresetIndex() + 1) % n;
        procRef.loadFactoryPreset (next);
        onPatchChanged();
    };
    presetBtn.onClick = [this] { showPresetMenu(); };
    randBtn.onClick = [this]
    {
        procRef.randomizePatch();
        onPatchChanged();
    };
    undoBtn.setTooltip ("Undo last patch snapshot");
    undoBtn.onClick = [this]
    {
        if (procRef.undo())
            onPatchChanged();
    };
    redoBtn.setTooltip ("Redo patch snapshot");
    redoBtn.onClick = [this]
    {
        if (procRef.redo())
            onPatchChanged();
    };
    abBtn.setTooltip ("Toggle A/B comparison slot (Alt-click to copy active slot to other)");
    abBtn.onClick = [this]
    {
        if (juce::ModifierKeys::currentModifiers.isAltDown())
            procRef.copyActiveToOtherAB();
        else
            procRef.toggleAB();
        onPatchChanged();
    };
    addAndMakeVisible (prevPresetBtn);
    addAndMakeVisible (presetBtn);
    addAndMakeVisible (nextPresetBtn);
    addAndMakeVisible (randBtn);
    addAndMakeVisible (undoBtn);
    addAndMakeVisible (redoBtn);
    addAndMakeVisible (abBtn);

    // Header view tabs
    tabSynthBtn.onClick = [this] { setActiveTab (ActiveTab::synth); };
    tabFxBtn.onClick = [this] { setActiveTab (ActiveTab::fxRack); };
    tabMatrixBtn.onClick = [this] { setActiveTab (ActiveTab::matrix); };
    tabWtBtn.onClick = [this] { setActiveTab (ActiveTab::wtEdit); };
    tabLabBtn.onClick = [this] { setActiveTab (ActiveTab::bassLab); };
    addAndMakeVisible (tabSynthBtn);
    addAndMakeVisible (tabFxBtn);
    addAndMakeVisible (tabMatrixBtn);
    addAndMakeVisible (tabWtBtn);
    addAndMakeVisible (tabLabBtn);

    settingsBtn.setTooltip (
        "Global settings: polyphony, oversampling, always-glide, pitch-bend, microtuning (.scl/.tun)");
    settingsBtn.onClick = [this]
    {
        ParamPanel::showAt (
            settingsBtn,
            std::make_unique<ParamPanel> (
                procRef.getParametersState(), "SubForge Global (" + procRef.getEngine().getTuningName() + ")",
                std::vector<ParamPanel::Item> {
                    { "voice_max", "Polyphony", ParamPanel::Kind::slider },
                    { "quality_os", "Oversampling", ParamPanel::Kind::combo },
                    { "voice_alwaysGlide", "Always Glide", ParamPanel::Kind::toggle },
                    { "voice_bend", "Pitch Bend Range", ParamPanel::Kind::slider },
                    { "Load .scl / .tun...", "Microtuning", ParamPanel::Kind::action,
                      [this]
                      {
                          presetChooser = std::make_unique<juce::FileChooser> (
                              "Load Microtuning (.scl / .tun)",
                              juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.scl;*.tun");
                          presetChooser->launchAsync (juce::FileBrowserComponent::openMode |
                                                          juce::FileBrowserComponent::canSelectFiles,
                                                      [this] (const juce::FileChooser& fc)
                                                      {
                                                          const auto f = fc.getResult();
                                                          if (! f.existsAsFile())
                                                              return;
                                                          if (f.hasFileExtension (".scl"))
                                                              (void)procRef.getEngine().loadScalaFile (f);
                                                          else
                                                              (void)procRef.getEngine().loadTunFile (f);
                                                          repaint();
                                                      });
                      } },
                    { "Reset 12-TET", "Tuning Reset", ParamPanel::Kind::action,
                      [this]
                      {
                          procRef.getEngine().resetTuningTo12Tet();
                          repaint();
                      } },
                    { "Copy A -> B", "A/B Compare", ParamPanel::Kind::action,
                      [this] { procRef.copyActiveToOtherAB(); } } }));
    };
    addAndMakeVisible (settingsBtn);

    // Header voice & master controls
    addAndMakeVisible (monoBtn);
    addAndMakeVisible (legatoBtn);
    monoAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "voice_mono", monoBtn);
    legatoAtt =
        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "voice_legato", legatoBtn);
    glideKnob = std::make_unique<ModKnob> (apvts, mod, "voice_glide", "GLIDE", theme::lime, false, fmtSec);
    masterKnob = std::make_unique<ModKnob> (apvts, mod, "master_gain", "OUT", theme::cyan, true, fmtDb);
    addAndMakeVisible (*glideKnob);
    addAndMakeVisible (*masterKnob);

    // Main SYNTH page
    oscAPanel = std::make_unique<OscPanel> (apvts, engine, "oscA", "OSC A", theme::cyan);
    oscBPanel = std::make_unique<OscPanel> (apvts, engine, "oscB", "OSC B", theme::violet);
    oscCPanel = std::make_unique<OscPanel> (apvts, engine, "oscC", "OSC C", theme::amber);
    auto bindResample = [this] (OscPanel& panel, int oscIdx)
    {
        panel.onResampleRequested = [this, oscIdx]
        {
            if (procRef.resampleToOsc (oscIdx) >= 0)
            {
                oscAPanel->rebuildTableMenu();
                oscBPanel->rebuildTableMenu();
                oscCPanel->rebuildTableMenu();
                onPatchChanged();
            }
        };
    };
    bindResample (*oscAPanel, 0);
    bindResample (*oscBPanel, 1);
    bindResample (*oscCPanel, 2);
    subNoisePanel = std::make_unique<SubNoisePanel> (apvts, engine, mod);
    miniAnalyzer = std::make_unique<ScopeSpectrum> (engine);
    filterView = std::make_unique<FilterView> (apvts, mod);
    envelopeView = std::make_unique<EnvelopeView> (apvts, mod);
    lfoView = std::make_unique<LfoEditorView> (apvts, engine);

    synthPage.addAndMakeVisible (*oscAPanel);
    synthPage.addAndMakeVisible (*oscBPanel);
    synthPage.addAndMakeVisible (*oscCPanel);
    synthPage.addAndMakeVisible (*subNoisePanel);
    synthPage.addAndMakeVisible (*miniAnalyzer);
    synthPage.addAndMakeVisible (*filterView);
    synthPage.addAndMakeVisible (*envelopeView);
    synthPage.addAndMakeVisible (*lfoView);

    struct QuickBadgeSpec
    {
        dsp::ModSource src;
        const char* text;
        juce::Colour col;
    };
    const std::array<QuickBadgeSpec, 10> qSpecs { { { dsp::ModSource::macro1, "MACRO 1", theme::cyan },
                                                    { dsp::ModSource::macro2, "MACRO 2", theme::lime },
                                                    { dsp::ModSource::macro3, "MACRO 3", theme::violet },
                                                    { dsp::ModSource::macro4, "MACRO 4", theme::coral },
                                                    { dsp::ModSource::velocity, "VEL", theme::amber },
                                                    { dsp::ModSource::modWheel, "MOD WHL", theme::cyan },
                                                    { dsp::ModSource::aftertouch, "AFTERTCH", theme::lime },
                                                    { dsp::ModSource::keytrack, "KEYTRK", theme::violet },
                                                    { dsp::ModSource::random1, "RAND 1", theme::amber },
                                                    { dsp::ModSource::random2, "RAND 2", theme::coral } } };
    for (const auto& qs : qSpecs)
    {
        auto b = std::make_unique<ModSourceBadge> (qs.src, qs.text, qs.col);
        synthPage.addAndMakeVisible (*b);
        quickBadges.push_back (std::move (b));
        quickBadgeSources.push_back (qs.src);
    }
    addChildComponent (synthPage);

    // Secondary pages
    fxRackView = std::make_unique<FxRackView> (apvts, engine);
    modMatrixView = std::make_unique<ModMatrixView> (apvts, mod);
    wtEditorView = std::make_unique<WavetableEditorView> (apvts, engine);
    wtEditorView->onTableListChanged = [this]
    {
        oscAPanel->rebuildTableMenu();
        oscBPanel->rebuildTableMenu();
        oscCPanel->rebuildTableMenu();
    };
    bassLabView = std::make_unique<BassLabView> (procRef, [this] { onPatchChanged(); });
    addChildComponent (*fxRackView);
    addChildComponent (*modMatrixView);
    addChildComponent (*wtEditorView);
    addChildComponent (*bassLabView);

    // Playable studio bass keyboard (centered on bass octaves C1..C5)
    keyboard.setLowestVisibleKey (24);
    keyboard.setKeyWidth (20.0f);
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xff192334));
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff070a0f));
    keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, theme::line);
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, theme::cyan.withAlpha (0.35f));
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, theme::lime.withAlpha (0.80f));
    keyboard.setColour (juce::MidiKeyboardComponent::textLabelColourId, theme::textSecondary);
    keyboard.setColour (juce::MidiKeyboardComponent::upDownButtonBackgroundColourId, theme::bg2);
    keyboard.setColour (juce::MidiKeyboardComponent::upDownButtonArrowColourId, theme::cyan);
    addAndMakeVisible (keyboard);

    keysToggleBtn.setToggleState (true, juce::dontSendNotification);
    keysToggleBtn.onClick = [this]
    {
        keyboardVisible = ! keyboardVisible;
        keysToggleBtn.setToggleState (keyboardVisible, juce::dontSendNotification);
        keyboard.setVisible (keyboardVisible);
        resized();
    };
    addAndMakeVisible (keysToggleBtn);

    updatePresetDisplay();
    setActiveTab (ActiveTab::synth);

    setResizable (true, true);
    setResizeLimits (1120, 700, 1920, 1200);
    setSize (1320, 820);

    startTimerHz (45);
}

SubForgeEditor::~SubForgeEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void SubForgeEditor::setActiveTab (ActiveTab tab)
{
    activeTab = tab;
    tabSynthBtn.setToggleState (tab == ActiveTab::synth, juce::dontSendNotification);
    tabFxBtn.setToggleState (tab == ActiveTab::fxRack, juce::dontSendNotification);
    tabMatrixBtn.setToggleState (tab == ActiveTab::matrix, juce::dontSendNotification);
    tabWtBtn.setToggleState (tab == ActiveTab::wtEdit, juce::dontSendNotification);
    tabLabBtn.setToggleState (tab == ActiveTab::bassLab, juce::dontSendNotification);

    synthPage.setVisible (tab == ActiveTab::synth);
    fxRackView->setVisible (tab == ActiveTab::fxRack);
    modMatrixView->setVisible (tab == ActiveTab::matrix);
    wtEditorView->setVisible (tab == ActiveTab::wtEdit);
    bassLabView->setVisible (tab == ActiveTab::bassLab);

    if (tab == ActiveTab::matrix)
        modMatrixView->syncFromMatrix();
    if (tab == ActiveTab::bassLab)
        bassLabView->syncSelection();

    repaint();
}

void SubForgeEditor::updatePresetDisplay()
{
    presetBtn.setButtonText (procRef.getCurrentPresetName());
    abBtn.setButtonText (procRef.getActiveABSlot() == 0 ? "A" : "B");
    abBtn.setToggleState (procRef.getActiveABSlot() == 1, juce::dontSendNotification);
    undoBtn.setEnabled (procRef.canUndo());
    redoBtn.setEnabled (procRef.canRedo());
}

void SubForgeEditor::onPatchChanged()
{
    updatePresetDisplay();
    oscAPanel->syncDropdowns();
    oscBPanel->syncDropdowns();
    oscCPanel->syncDropdowns();
    subNoisePanel->syncOct();
    modMatrixView->syncFromMatrix();
    bassLabView->syncSelection();
    repaint();
}

void SubForgeEditor::showPresetMenu()
{
    juce::PopupMenu menu;
    const auto& presets = state::factoryPresets();
    const juce::StringArray categories { "Neuro & DnB", "Dubstep",        "Techno & Acid", "House & Garage",
                                         "Clean Subs",  "Leads & Plucks", "Pads & Atmos" };

    for (const auto& cat : categories)
    {
        juce::PopupMenu sub;
        for (int i = 0; i < static_cast<int> (presets.size()); ++i)
        {
            const auto& p = presets[static_cast<std::size_t> (i)];
            if (p.category == cat)
                sub.addItem (i + 1, p.name, true, i == procRef.getCurrentPresetIndex());
        }
        menu.addSubMenu (cat, sub);
    }

    menu.addSeparator();
    menu.addItem (1000, "Init Clean Patch");
    menu.addItem (1001, "Randomize Bass Patch");
    menu.addSeparator();
    menu.addItem (1002, "Save User Preset (.sfpreset)...");
    menu.addItem (1003, "Load User Preset (.sfpreset)...");

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetBtn),
                        [this] (int result)
                        {
                            if (result == 1002)
                            {
                                presetChooser = std::make_unique<juce::FileChooser> (
                                    "Save SubForge Preset",
                                    juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.sfpreset");
                                presetChooser->launchAsync (juce::FileBrowserComponent::saveMode |
                                                                juce::FileBrowserComponent::canSelectFiles |
                                                                juce::FileBrowserComponent::warnAboutOverwriting,
                                                            [this] (const juce::FileChooser& fc)
                                                            {
                                                                auto f = fc.getResult();
                                                                if (f == juce::File {})
                                                                    return;
                                                                if (! f.hasFileExtension ("sfpreset"))
                                                                    f = f.withFileExtension ("sfpreset");
                                                                if (procRef.saveUserPreset (f))
                                                                    onPatchChanged();
                                                            });
                                return;
                            }
                            if (result == 1003)
                            {
                                presetChooser = std::make_unique<juce::FileChooser> (
                                    "Load SubForge Preset",
                                    juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.sfpreset");
                                presetChooser->launchAsync (juce::FileBrowserComponent::openMode |
                                                                juce::FileBrowserComponent::canSelectFiles,
                                                            [this] (const juce::FileChooser& fc)
                                                            {
                                                                const auto f = fc.getResult();
                                                                if (f.existsAsFile() && procRef.loadUserPreset (f))
                                                                    onPatchChanged();
                                                            });
                                return;
                            }

                            if (result == 1000)
                            {
                                procRef.initPatch();
                                onPatchChanged();
                            }
                            else if (result == 1001)
                            {
                                procRef.randomizePatch();
                                onPatchChanged();
                            }
                            else if (result >= 1 && result <= static_cast<int> (state::factoryPresets().size()))
                            {
                                procRef.loadFactoryPreset (result - 1);
                                onPatchChanged();
                            }
                        });
}

void SubForgeEditor::refreshAllTelemetry()
{
    auto& engine = procRef.getEngine();
    const float pkL = engine.getMasterPeakL();
    const float pkR = engine.getMasterPeakR();
    smoothedPeakL = pkL > smoothedPeakL ? pkL : smoothedPeakL * 0.86f;
    smoothedPeakR = pkR > smoothedPeakR ? pkR : smoothedPeakR * 0.86f;

    glideKnob->refreshTelemetry();
    masterKnob->refreshTelemetry();

    if (activeTab == ActiveTab::synth)
    {
        oscAPanel->refreshTelemetry();
        oscBPanel->refreshTelemetry();
        oscCPanel->refreshTelemetry();
        subNoisePanel->refreshTelemetry();
        miniAnalyzer->setSampleRate (procRef.getSampleRate());
        miniAnalyzer->refresh();
        filterView->refreshTelemetry();
        envelopeView->refreshTelemetry();
        lfoView->refreshTelemetry();
        auto& mod = engine.getModMatrix();
        for (std::size_t i = 0; i < quickBadges.size(); ++i)
            quickBadges[i]->setActivity (mod.getSourceLevel (quickBadgeSources[i]));
    }
    else if (activeTab == ActiveTab::fxRack)
    {
        fxRackView->refreshTelemetry();
    }
    else if (activeTab == ActiveTab::matrix)
    {
        modMatrixView->refreshTelemetry();
    }
    else if (activeTab == ActiveTab::bassLab)
    {
        bassLabView->refreshTelemetry();
    }

    repaint (peakMeterRect.toNearestInt().expanded (3));
    repaint (statusRect.toNearestInt());
}

void SubForgeEditor::timerCallback()
{
    refreshAllTelemetry();
}

void SubForgeEditor::resized()
{
    auto area = getLocalBounds();

    // Header Bar (54 px)
    auto hdr = area.removeFromTop (54);
    headerRect = hdr.toFloat();
    auto hIn = hdr.reduced (12, 8);
    hIn.removeFromLeft (150); // SubForge logo

    // Preset bar + Undo/Redo/AB
    prevPresetBtn.setBounds (hIn.removeFromLeft (22).reduced (0, 6));
    hIn.removeFromLeft (2);
    presetBtn.setBounds (hIn.removeFromLeft (148).reduced (0, 6));
    hIn.removeFromLeft (2);
    nextPresetBtn.setBounds (hIn.removeFromLeft (22).reduced (0, 6));
    hIn.removeFromLeft (4);
    randBtn.setBounds (hIn.removeFromLeft (46).reduced (0, 6));
    hIn.removeFromLeft (4);
    undoBtn.setBounds (hIn.removeFromLeft (42).reduced (0, 6));
    hIn.removeFromLeft (2);
    redoBtn.setBounds (hIn.removeFromLeft (42).reduced (0, 6));
    hIn.removeFromLeft (2);
    abBtn.setBounds (hIn.removeFromLeft (28).reduced (0, 6));
    hIn.removeFromLeft (8);

    // Right side: Peak meter + Master + Glide + Mono/Legato
    peakMeterRect = hIn.removeFromRight (52).reduced (0, 7).toFloat();
    hIn.removeFromRight (6);
    masterKnob->setBounds (hIn.removeFromRight (50).expanded (0, 4));
    hIn.removeFromRight (2);
    glideKnob->setBounds (hIn.removeFromRight (50).expanded (0, 4));
    hIn.removeFromRight (6);
    settingsBtn.setBounds (hIn.removeFromRight (34).reduced (0, 6));
    hIn.removeFromRight (6);
    auto mlCol = hIn.removeFromRight (56);
    monoBtn.setBounds (mlCol.removeFromTop (18));
    mlCol.removeFromTop (2);
    legatoBtn.setBounds (mlCol.removeFromTop (18));
    hIn.removeFromRight (12);

    // Center navigation tabs (5 views)
    const int tabW = std::min (92, std::max (62, (hIn.getWidth() - 20) / 5));
    const int totalTabsW = tabW * 5 + 16;
    auto tabGroup = hIn.withSizeKeepingCentre (totalTabsW, 28);
    tabSynthBtn.setBounds (tabGroup.removeFromLeft (tabW));
    tabGroup.removeFromLeft (4);
    tabFxBtn.setBounds (tabGroup.removeFromLeft (tabW));
    tabGroup.removeFromLeft (4);
    tabMatrixBtn.setBounds (tabGroup.removeFromLeft (tabW));
    tabGroup.removeFromLeft (4);
    tabWtBtn.setBounds (tabGroup.removeFromLeft (tabW));
    tabGroup.removeFromLeft (4);
    tabLabBtn.setBounds (tabGroup);

    // Bottom Status Bar (26 px)
    auto status = area.removeFromBottom (26);
    statusRect = status.toFloat();
    keysToggleBtn.setBounds (status.reduced (10, 3).removeFromLeft (52));

    // Collapsible Keyboard (62 px)
    if (keyboardVisible)
        keyboard.setBounds (area.removeFromBottom (62).reduced (10, 2));

    // Main Content Pages
    synthPage.setBounds (area);
    fxRackView->setBounds (area);
    modMatrixView->setBounds (area);
    wtEditorView->setBounds (area);
    bassLabView->setBounds (area);

    // Layout SYNTH page (2x3 studio grid + quick mod dock)
    auto sp = synthPage.getLocalBounds().reduced (10, 6);
    auto dockRow = sp.removeFromBottom (26);
    sp.removeFromBottom (6);

    const int topH = static_cast<int> (static_cast<float> (sp.getHeight()) * 0.52f);
    auto topRow = sp.removeFromTop (topH);
    sp.removeFromTop (8);
    auto botRow = sp;

    constexpr int gap = 8;
    const int oscW = static_cast<int> (static_cast<float> (topRow.getWidth() - gap * 3) * 0.255f);
    oscAPanel->setBounds (topRow.removeFromLeft (oscW));
    topRow.removeFromLeft (gap);
    oscBPanel->setBounds (topRow.removeFromLeft (oscW));
    topRow.removeFromLeft (gap);
    oscCPanel->setBounds (topRow.removeFromLeft (oscW));
    topRow.removeFromLeft (gap);

    // Right column of top row: Sub/Noise + Live Scope/FFT Analyzer
    const int subH = static_cast<int> (static_cast<float> (topRow.getHeight()) * 0.62f);
    subNoisePanel->setBounds (topRow.removeFromTop (subH));
    topRow.removeFromTop (gap);
    miniAnalyzer->setBounds (topRow);

    // Bottom row: Dual Filter + Envelopes 1-3 + Drawable LFO 1-4
    const int fltW = static_cast<int> (static_cast<float> (botRow.getWidth() - gap * 2) * 0.33f);
    const int envW = static_cast<int> (static_cast<float> (botRow.getWidth() - gap * 2) * 0.26f);
    filterView->setBounds (botRow.removeFromLeft (fltW));
    botRow.removeFromLeft (gap);
    envelopeView->setBounds (botRow.removeFromLeft (envW));
    botRow.removeFromLeft (gap);
    lfoView->setBounds (botRow);

    // Quick modulation drag dock across the bottom of SYNTH page
    dockRow.removeFromLeft (106); // "MOD SOURCES:" caption
    const int bw = std::max (60, (dockRow.getWidth() - gap * 9) / 10);
    for (std::size_t i = 0; i < quickBadges.size(); ++i)
    {
        quickBadges[i]->setBounds (dockRow.removeFromLeft (bw));
        dockRow.removeFromLeft (gap);
    }
}

void SubForgeEditor::paint (juce::Graphics& g)
{
    // Deep cyber-obsidian canvas gradient
    g.setGradientFill (juce::ColourGradient (theme::bg0.brighter (0.04f), 0.0f, 0.0f, theme::bg0, 0.0f,
                                             static_cast<float> (getHeight()), false));
    g.fillAll();

    // Subtle ambient cyan glow at top-left behind logo
    theme::drawGlow (g, { 95.0f, 26.0f }, 120.0f, theme::cyan, 0.14f);

    // Header chrome bar
    g.setGradientFill (
        juce::ColourGradient (theme::bg1Top, 0.0f, 0.0f, theme::bg1, 0.0f, headerRect.getBottom(), false));
    g.fillRect (headerRect);
    g.setColour (theme::line);
    g.drawHorizontalLine (juce::roundToInt (headerRect.getBottom() - 1.0f), 0.0f, static_cast<float> (getWidth()));

    theme::drawSubForgeLogo (g, juce::Rectangle<float> (14.0f, 10.0f, 34.0f, 34.0f));
    g.setFont (theme::font (17.5f, true));
    g.setColour (theme::textPrimary);
    g.drawText ("SUB", 54, 9, 44, 22, juce::Justification::centredLeft);
    g.setColour (theme::cyan);
    g.drawText ("FORGE", 92, 9, 64, 22, juce::Justification::centredLeft);
    g.setFont (theme::monoFont (8.5f, true));
    g.setColour (theme::lime.withAlpha (0.85f));
    g.drawText ("BASS WAVETABLE", 55, 30, 102, 12, juce::Justification::centredLeft);

    // Stereo Peak Meter in Header
    if (peakMeterRect.getWidth() > 16.0f)
    {
        theme::drawWell (g, peakMeterRect, 4.0f);
        auto inner = peakMeterRect.reduced (4.0f, 5.0f);
        const float chH = (inner.getHeight() - 3.0f) * 0.5f;
        auto drawBar = [&] (juce::Rectangle<float> r, float lvl)
        {
            g.setColour (theme::bg2);
            g.fillRoundedRectangle (r, 2.0f);
            const float norm = juce::jlimit (0.0f, 1.0f, lvl);
            if (norm > 0.01f)
            {
                juce::ColourGradient grad (theme::lime, r.getX(), r.getY(), theme::coral, r.getRight(), r.getY(),
                                           false);
                grad.addColour (0.65, theme::cyan);
                g.setGradientFill (grad);
                g.fillRoundedRectangle (r.withWidth (r.getWidth() * norm), 2.0f);
            }
        };
        drawBar (inner.removeFromTop (chH), smoothedPeakL);
        inner.removeFromTop (3.0f);
        drawBar (inner.removeFromTop (chH), smoothedPeakR);
    }

    // Quick Mod Dock caption on SYNTH tab
    if (activeTab == ActiveTab::synth)
    {
        auto dockLbl = synthPage.getBounds().reduced (10, 6).removeFromBottom (26).removeFromLeft (104);
        g.setFont (theme::monoFont (10.0f, true));
        g.setColour (theme::textSecondary);
        g.drawText ("DRAG MOD ->", dockLbl, juce::Justification::centredLeft);
    }

    // Bottom Status Bar
    g.setColour (theme::bg1);
    g.fillRect (statusRect);
    g.setColour (theme::line);
    g.drawHorizontalLine (juce::roundToInt (statusRect.getY()), 0.0f, static_cast<float> (getWidth()));

    auto sb = statusRect.toNearestInt().reduced (10, 0);
    sb.removeFromLeft (64); // KEYS button

    const auto& engine = procRef.getEngine();
    const int maxV = procRef.getParametersState().getRawParameterValue ("voice_max") != nullptr
                         ? juce::roundToInt (procRef.getParametersState().getRawParameterValue ("voice_max")->load())
                         : 16;
    const auto tuningStr = engine.getTuningName();
    const auto stats =
        "VOICES " + juce::String (engine.getActiveVoiceCount()) + "/" + juce::String (maxV) + "   |   CPU " +
        juce::String (procRef.getCpuLoad() * 100.0f, 1) + "%   |   " +
        juce::String (juce::roundToInt (procRef.getSampleRate() > 0.0 ? procRef.getSampleRate() : 48000.0)) + " Hz" +
        (tuningStr != "12-TET" ? ("   |   TUN: " + tuningStr) : "");
    g.setFont (theme::monoFont (10.5f));
    g.setColour (theme::textSecondary);
    g.drawText (stats, sb.removeFromLeft (380), juce::Justification::centredLeft);

    // Version badge pill on bottom-right
    const auto verText = juce::String ("v") + build::versionFull;
    auto verPill = sb.removeFromRight (std::max (66, verText.length() * 8 + 14)).reduced (0, 4).toFloat();
    g.setColour (theme::bg2);
    g.fillRoundedRectangle (verPill, 4.0f);
    g.setColour (theme::cyan.withAlpha (0.45f));
    g.drawRoundedRectangle (verPill, 4.0f, 1.0f);
    g.setFont (theme::monoFont (10.0f, true));
    g.setColour (theme::cyan);
    g.drawText (verText, verPill.toNearestInt(), juce::Justification::centred);

    sb.removeFromRight (10);
    g.setFont (theme::font (10.5f));
    g.setColour (theme::textSecondary.withAlpha (0.75f));
    g.drawText ("Drag ENV / LFO / MACRO pills onto any knob to modulate  |  Shift-drag for fine tune", sb,
                juce::Justification::centredRight);
}
} // namespace subforge
