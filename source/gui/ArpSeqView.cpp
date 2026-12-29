#include "gui/ArpSeqView.h"

#include <algorithm>
#include <cmath>

namespace subforge
{
namespace
{
void styleCompactSlider (juce::Slider& s, const juce::String& suffix, juce::Colour accent)
{
    s.setSliderStyle (juce::Slider::LinearHorizontal);
    s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 38, 18);
    s.setTextValueSuffix (suffix);
    s.setColour (juce::Slider::trackColourId, accent.withAlpha (0.75f));
    s.setColour (juce::Slider::thumbColourId, accent);
    s.setColour (juce::Slider::backgroundColourId, theme::bg0);
    s.setColour (juce::Slider::textBoxTextColourId, theme::textPrimary);
    s.setColour (juce::Slider::textBoxOutlineColourId, theme::line);
}
} // namespace

// =====================================================================================================================
ArpSeqView::MidiDragButton::MidiDragButton (std::function<juce::File()> exportFn)
    : juce::TextButton ("DRAG MIDI")
    , createTempMidi (std::move (exportFn))
{
    setTooltip ("Drag onto your DAW timeline as a .mid clip, or click to export .mid");
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void ArpSeqView::MidiDragButton::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragStarted && e.getDistanceFromDragStart() >= 4 && createTempMidi)
    {
        dragStarted = true;
        const auto file = createTempMidi();
        if (file.existsAsFile())
        {
            juce::StringArray files;
            files.add (file.getFullPathName());
            juce::DragAndDropContainer::performExternalDragDropOfFiles (files, false, this);
        }
    }
}

void ArpSeqView::MidiDragButton::mouseUp (const juce::MouseEvent& e)
{
    const bool wasDrag = dragStarted;
    dragStarted = false;
    if (! wasDrag)
        juce::TextButton::mouseUp (e);
}

// =====================================================================================================================
ArpSeqView::ArpSeqView (juce::AudioProcessorValueTreeState& apvts, seq::ArpSequencerEngine& seqEngine)
    : state (apvts)
    , engine (seqEngine)
{
    rawRoot = apvts.getRawParameterValue ("seq_root");
    rawScale = apvts.getRawParameterValue ("seq_scale");
    rawRate = apvts.getRawParameterValue ("seq_rate");
    rawSwing = apvts.getRawParameterValue ("seq_swing");
    rawGate = apvts.getRawParameterValue ("seq_gate");
    rawBars = apvts.getRawParameterValue ("seq_bars");
    rawDensity = apvts.getRawParameterValue ("seq_density");
    rawSyncopation = apvts.getRawParameterValue ("seq_syncopation");
    rawContour = apvts.getRawParameterValue ("seq_contour");
    rawLeap = apvts.getRawParameterValue ("seq_leap");
    rawChordBias = apvts.getRawParameterValue ("seq_chordBias");
    rawChromatic = apvts.getRawParameterValue ("seq_chromatic");
    rawMutate = apvts.getRawParameterValue ("seq_mutate");
    rawHumanize = apvts.getRawParameterValue ("seq_humanize");
    rawDetProb = apvts.getRawParameterValue ("seq_detProb");
    octavesParam = apvts.getRawParameterValue ("seq_octaves");

    // Header controls
    addAndMakeVisible (onBtn);
    onAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "seq_on", onBtn);

    modeBox.addItemList (seq::arpSeqModeNames(), 1);
    addAndMakeVisible (modeBox);
    modeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "seq_mode", modeBox);

    rootBox.addItemList (theory::MusicTheory::allRootNames(), 1);
    addAndMakeVisible (rootBox);
    rootAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "seq_root", rootBox);

    scaleBox.addItemList (theory::MusicTheory::allScaleNames(), 1);
    addAndMakeVisible (scaleBox);
    scaleAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "seq_scale", scaleBox);

    scaleFoldBtn.setToggleState (scaleFold, juce::dontSendNotification);
    scaleFoldBtn.setTooltip ("Hide out-of-scale notes in the piano roll");
    scaleFoldBtn.onClick = [this]
    {
        scaleFold = scaleFoldBtn.getToggleState();
        rebuildVisibleRows();
        repaint();
    };
    addAndMakeVisible (scaleFoldBtn);

    syncHostBtn.setTooltip ("Sync to DAW PlayHead PPQ (off = internal standalone clock)");
    addAndMakeVisible (syncHostBtn);
    syncHostAtt =
        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "seq_syncHost", syncHostBtn);

    quantizeBtn.setTooltip ("Snap all pattern notes into the active key & scale");
    quantizeBtn.onClick = [this]
    {
        workingPattern.quantizeAllToScale (currentKey());
        commitPattern();
        repaint();
    };
    addAndMakeVisible (quantizeBtn);

    panicBtn.setTooltip ("Stop all sounding sequencer notes and reset playhead");
    panicBtn.onClick = [this] { engine.requestPanicAndReset(); };
    addAndMakeVisible (panicBtn);

    // Arp & Timing controls
    arpDirBox.addItemList (seq::arpDirectionNames(), 1);
    addAndMakeVisible (arpDirBox);
    arpDirAtt =
        std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "seq_arpDir", arpDirBox);

    rateBox.addItemList (theory::seqRateNames(), 1);
    addAndMakeVisible (rateBox);
    rateAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "seq_rate", rateBox);

    octavesBox.addItemList ({ "1 Oct", "2 Oct", "3 Oct", "4 Oct" }, 1);
    octavesBox.onChange = [this]
    {
        const int v = octavesBox.getSelectedId();
        if (v >= 1 && v <= 4)
            if (auto* p = state.getParameter ("seq_octaves"))
                p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (v)));
    };
    addAndMakeVisible (octavesBox);

    chordProgBox.addItemList (seq::chordProgressionNames(), 1);
    addAndMakeVisible (chordProgBox);
    chordProgAtt =
        std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "seq_chordProg", chordProgBox);

    styleCompactSlider (swingSlider, "%", theme::cyan);
    styleCompactSlider (gateSlider, "%", theme::lime);
    addAndMakeVisible (swingSlider);
    addAndMakeVisible (gateSlider);
    swingAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "seq_swing", swingSlider);
    gateAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "seq_gate", gateSlider);

    // Melody Generator controls
    barsBox.addItemList ({ "1 Bar", "2 Bars", "4 Bars", "8 Bars" }, 1);
    addAndMakeVisible (barsBox);
    barsAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "seq_bars", barsBox);

    contourBox.addItemList (theory::melodicContourNames(), 1);
    addAndMakeVisible (contourBox);
    contourAtt =
        std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "seq_contour", contourBox);

    styleCompactSlider (densitySlider, "", theme::cyan);
    styleCompactSlider (syncopSlider, "", theme::violet);
    styleCompactSlider (leapSlider, "", theme::amber);
    styleCompactSlider (chordBiasSlider, "", theme::lime);
    styleCompactSlider (chromaticSlider, "", theme::coral);
    styleCompactSlider (mutateSlider, "", theme::amber);

    for (auto* sl : { &densitySlider, &syncopSlider, &leapSlider, &chordBiasSlider, &chromaticSlider, &mutateSlider })
        addAndMakeVisible (*sl);

    densityAtt =
        std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "seq_density", densitySlider);
    syncopAtt =
        std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "seq_syncopation", syncopSlider);
    leapAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "seq_leap", leapSlider);
    chordBiasAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "seq_chordBias",
                                                                                           chordBiasSlider);
    chromaticAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "seq_chromatic",
                                                                                           chromaticSlider);
    mutateAtt =
        std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "seq_mutate", mutateSlider);

    newSeedBtn.onClick = [this] { generateNewPattern (true); };
    generateBtn.onClick = [this] { generateNewPattern (false); };
    mutateBtn.onClick = [this] { applyMutation(); };
    trAbBtn.onClick = [this] { applyTransform (theory::PatternTransform::abVariation); };
    trAaabBtn.onClick = [this] { applyTransform (theory::PatternTransform::aaabVariation); };
    trInvBtn.onClick = [this] { applyTransform (theory::PatternTransform::invert); };
    trRetBtn.onClick = [this] { applyTransform (theory::PatternTransform::retrograde); };
    trRotLBtn.onClick = [this] { applyTransform (theory::PatternTransform::rotateLeft); };
    trRotRBtn.onClick = [this] { applyTransform (theory::PatternTransform::rotateRight); };
    trOctBtn.onClick = [this] { applyTransform (theory::PatternTransform::octaveJumps); };
    trHumBtn.onClick = [this] { applyTransform (theory::PatternTransform::humanize); };

    for (auto* b : { &newSeedBtn, &generateBtn, &mutateBtn, &trAbBtn, &trAaabBtn, &trInvBtn, &trRetBtn, &trRotLBtn,
                     &trRotRBtn, &trOctBtn, &trHumBtn })
        addAndMakeVisible (*b);

    dragMidiBtn = std::make_unique<MidiDragButton> ([this] { return exportPatternToTempMidiFile(); });
    dragMidiBtn->onClick = [this]
    {
        midiSaveChooser = std::make_unique<juce::FileChooser> (
            "Export SubForge MIDI Pattern", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
            "*.mid");
        midiSaveChooser->launchAsync (juce::FileBrowserComponent::saveMode |
                                          juce::FileBrowserComponent::canSelectFiles |
                                          juce::FileBrowserComponent::warnAboutOverwriting,
                                      [this] (const juce::FileChooser& fc)
                                      {
                                          auto dst = fc.getResult();
                                          if (dst == juce::File {})
                                              return;
                                          if (! dst.hasFileExtension ("mid"))
                                              dst = dst.withFileExtension ("mid");
                                          const auto tmp = exportPatternToTempMidiFile();
                                          if (tmp.existsAsFile())
                                              tmp.copyFileTo (dst);
                                      });
    };
    addAndMakeVisible (*dragMidiBtn);

    prevPageBtn.onClick = [this] { setPage (currentPage - 1); };
    nextPageBtn.onClick = [this] { setPage (currentPage + 1); };
    addAndMakeVisible (prevPageBtn);
    addAndMakeVisible (nextPageBtn);

    // Lane tabs
    const std::array<const char*, static_cast<std::size_t> (LaneTab::count)> tabLabels { "VELOCITY", "GATE", "OCTAVE",
                                                                                         "RATCHET",  "PROB", "TYPE" };
    for (int i = 0; i < static_cast<int> (LaneTab::count); ++i)
    {
        auto& btn = laneTabBtns[static_cast<std::size_t> (i)];
        btn.setButtonText (tabLabels[static_cast<std::size_t> (i)]);
        btn.onClick = [this, i] { setLaneTab (static_cast<LaneTab> (i)); };
        addAndMakeVisible (btn);
    }

    laneLengthSlider.setRange (1.0, static_cast<double> (theory::kMaxPatternSteps), 1.0);
    styleCompactSlider (laneLengthSlider, " st", theme::violet);
    laneLengthSlider.setTooltip ("Polymetric step length for the active lane (independent of other lanes)");
    laneLengthSlider.onValueChange = [this]
    {
        const int v =
            std::clamp (static_cast<int> (std::lround (laneLengthSlider.getValue())), 1, theory::kMaxPatternSteps);
        if (activeLaneLength() != v)
        {
            activeLaneLengthRef() = v;
            commitPattern();
            repaint (laneCard.toNearestInt());
        }
    };
    addAndMakeVisible (laneLengthSlider);

    syncLanesBtn.setTooltip ("Reset all polymetric lane lengths to match pattern length");
    syncLanesBtn.onClick = [this]
    {
        workingPattern.setAllLaneLengths (workingPattern.patternLength);
        syncLaneLengthSlider();
        commitPattern();
        repaint();
    };
    addAndMakeVisible (syncLanesBtn);

    syncFromEngine();
    setLaneTab (LaneTab::velocity);
}

theory::KeySignature ArpSeqView::currentKey() const noexcept
{
    const int r =
        rawRoot != nullptr ? juce::jlimit (0, 11, juce::roundToInt (rawRoot->load (std::memory_order_relaxed))) : 0;
    const int sc = rawScale != nullptr ? juce::jlimit (0, static_cast<int> (theory::ScaleType::count) - 1,
                                                       juce::roundToInt (rawScale->load (std::memory_order_relaxed)))
                                       : static_cast<int> (theory::ScaleType::naturalMinor);
    return { r, static_cast<theory::ScaleType> (sc) };
}

theory::MelodyGenConfig ArpSeqView::buildGenConfig() const noexcept
{
    theory::MelodyGenConfig cfg;
    cfg.seed = seedCounter;
    cfg.key = currentKey();
    const int barsChoice =
        rawBars != nullptr ? juce::jlimit (0, 3, juce::roundToInt (rawBars->load (std::memory_order_relaxed))) : 0;
    constexpr std::array<int, 4> barVals { 1, 2, 4, 8 };
    cfg.bars = barVals[static_cast<std::size_t> (barsChoice)];
    cfg.baseOctave = baseDisplayOctave;
    cfg.octaveSpan = 2;
    cfg.density = rawDensity != nullptr ? rawDensity->load (std::memory_order_relaxed) : 0.68f;
    cfg.syncopation = rawSyncopation != nullptr ? rawSyncopation->load (std::memory_order_relaxed) : 0.35f;
    cfg.useEuclidean = true;
    cfg.contour = static_cast<theory::MelodicContour> (
        rawContour != nullptr ? juce::jlimit (0, static_cast<int> (theory::MelodicContour::count) - 1,
                                              juce::roundToInt (rawContour->load (std::memory_order_relaxed)))
                              : static_cast<int> (theory::MelodicContour::callAndResponse));
    cfg.leapProbability = rawLeap != nullptr ? rawLeap->load (std::memory_order_relaxed) : 0.25f;
    cfg.chordToneBias = rawChordBias != nullptr ? rawChordBias->load (std::memory_order_relaxed) : 0.78f;
    cfg.chromaticPassing = rawChromatic != nullptr ? rawChromatic->load (std::memory_order_relaxed) : 0.0f;
    cfg.humanizeAmount = rawHumanize != nullptr ? rawHumanize->load (std::memory_order_relaxed) : 0.20f;
    return cfg;
}

void ArpSeqView::rebuildVisibleRows()
{
    visibleMidiRows.clear();
    const auto key = currentKey();
    const int lo = std::clamp ((baseDisplayOctave + 1) * 12 + theory::MusicTheory::pitchClass (key.root), 24, 84);
    const int hi = std::clamp (lo + 24, lo + 12, 108);

    if (scaleFold)
    {
        std::array<int, 128> notes {};
        const int cnt = theory::MusicTheory::collectScaleNotes (key, lo, hi, notes);
        for (int i = cnt - 1; i >= 0; --i)
            visibleMidiRows.push_back (notes[static_cast<std::size_t> (i)]);
    }
    else
    {
        for (int m = hi; m >= lo; --m)
            visibleMidiRows.push_back (m);
    }

    if (visibleMidiRows.empty())
        visibleMidiRows.push_back (48);
}

void ArpSeqView::commitPattern()
{
    workingPattern.clampAll();
    ++workingPattern.revision;
    lastPatternRev = workingPattern.revision;
    engine.publishPattern (workingPattern);
}

void ArpSeqView::syncFromEngine()
{
    workingPattern = engine.getPatternSnapshot();
    seedCounter = workingPattern.seed;
    lastPatternRev = workingPattern.revision;
    if (octavesParam != nullptr)
    {
        const int oct = juce::jlimit (1, 4, juce::roundToInt (octavesParam->load (std::memory_order_relaxed)));
        if (octavesBox.getSelectedId() != oct)
            octavesBox.setSelectedId (oct, juce::dontSendNotification);
    }
    rebuildVisibleRows();
    syncLaneLengthSlider();
    setPage (currentPage);
    repaint();
}

void ArpSeqView::generateNewPattern (bool freshSeed)
{
    if (freshSeed)
        seedCounter = seedCounter * 1664525u + 1013904223u;
    const auto cfg = buildGenConfig();
    theory::MelodyGenerator::generate (workingPattern, cfg);
    commitPattern();
    setPage (0);
    syncLaneLengthSlider();
    repaint();
}

void ArpSeqView::applyMutation()
{
    const float amt = rawMutate != nullptr ? rawMutate->load (std::memory_order_relaxed) : 0.35f;
    const auto cfg = buildGenConfig();
    theory::MelodyGenerator::mutate (workingPattern, cfg, amt, seedCounter ^ (++mutateCounter * 0x9e3779b1u));
    commitPattern();
    repaint();
}

void ArpSeqView::applyTransform (theory::PatternTransform t)
{
    const auto cfg = buildGenConfig();
    theory::MelodyGenerator::applyTransform (workingPattern, t, cfg, seedCounter ^ (++mutateCounter * 0x85ebca77u));
    commitPattern();
    repaint();
}

void ArpSeqView::setLaneTab (LaneTab tab)
{
    activeLane = tab;
    for (int i = 0; i < static_cast<int> (LaneTab::count); ++i)
        laneTabBtns[static_cast<std::size_t> (i)].setToggleState (i == static_cast<int> (tab),
                                                                  juce::dontSendNotification);
    syncLaneLengthSlider();
    repaint (laneCard.toNearestInt());
}

int& ArpSeqView::activeLaneLengthRef() noexcept
{
    switch (activeLane)
    {
        case LaneTab::velocity:
            return workingPattern.velocityLength;
        case LaneTab::gate:
            return workingPattern.gateLength;
        case LaneTab::octave:
            return workingPattern.octaveLength;
        case LaneTab::ratchet:
            return workingPattern.ratchetLength;
        case LaneTab::probability:
            return workingPattern.probabilityLength;
        case LaneTab::stepType:
            return workingPattern.rhythmLength;
        case LaneTab::count:
            break;
    }
    return workingPattern.velocityLength;
}

int ArpSeqView::activeLaneLength() const noexcept
{
    switch (activeLane)
    {
        case LaneTab::velocity:
            return workingPattern.velocityLength;
        case LaneTab::gate:
            return workingPattern.gateLength;
        case LaneTab::octave:
            return workingPattern.octaveLength;
        case LaneTab::ratchet:
            return workingPattern.ratchetLength;
        case LaneTab::probability:
            return workingPattern.probabilityLength;
        case LaneTab::stepType:
            return workingPattern.rhythmLength;
        case LaneTab::count:
            break;
    }
    return workingPattern.velocityLength;
}

void ArpSeqView::syncLaneLengthSlider()
{
    laneLengthSlider.setValue (static_cast<double> (activeLaneLength()), juce::dontSendNotification);
}

void ArpSeqView::setPage (int newPage)
{
    const int numPages = std::max (1, (workingPattern.patternLength + 15) / 16);
    currentPage = std::clamp (newPage, 0, numPages - 1);
    repaint (gridCard.toNearestInt());
    repaint (laneCard.toNearestInt());
}

void ArpSeqView::refreshTelemetry() noexcept
{
    if (octavesParam != nullptr)
    {
        const int oct = juce::jlimit (1, 4, juce::roundToInt (octavesParam->load (std::memory_order_relaxed)));
        if (octavesBox.getSelectedId() != oct)
            octavesBox.setSelectedId (oct, juce::dontSendNotification);
    }

    const auto key = currentKey();
    if (key != lastKey)
    {
        lastKey = key;
        rebuildVisibleRows();
        repaint();
        return;
    }

    const auto engPat = engine.getPatternSnapshot();
    if (engPat.revision != lastPatternRev)
    {
        workingPattern = engPat;
        seedCounter = workingPattern.seed;
        lastPatternRev = workingPattern.revision;
        syncLaneLengthSlider();
        repaint();
        return;
    }

    const int curStep = engine.getCurrentStep();
    const float playhead = engine.getPlayheadStepFloat();
    const auto chordMask = engine.getActiveChordMask();

    const bool playheadMoved = (curStep != lastPaintedStep) || (std::abs (playhead - lastPlayhead) > 0.03f);
    const bool chordChanged = (chordMask != lastChordMask);

    if (playheadMoved || chordChanged)
    {
        lastPaintedStep = curStep;
        lastPlayhead = playhead;
        lastChordMask = chordMask;
        repaint (headerCard.toNearestInt());
        repaint (gridCard.toNearestInt());
        repaint (laneCard.toNearestInt());
    }
}

void ArpSeqView::resized()
{
    auto area = getLocalBounds().reduced (10, 6);

    // 1. Key & Transport Header (48 px)
    auto hdrArea = area.removeFromTop (48);
    headerCard = hdrArea.toFloat();
    auto h = hdrArea.reduced (10, 8);
    onBtn.setBounds (h.removeFromLeft (44));
    h.removeFromLeft (4);
    modeBox.setBounds (h.removeFromLeft (104));
    h.removeFromLeft (8);

    keyBadgeRect = h.removeFromLeft (148).toFloat();
    h.removeFromLeft (6);
    rootBox.setBounds (h.removeFromLeft (54));
    h.removeFromLeft (4);
    scaleBox.setBounds (h.removeFromLeft (132));
    h.removeFromLeft (6);
    scaleFoldBtn.setBounds (h.removeFromLeft (86));
    h.removeFromLeft (4);
    quantizeBtn.setBounds (h.removeFromLeft (68));
    h.removeFromLeft (4);
    syncHostBtn.setBounds (h.removeFromLeft (84));
    h.removeFromLeft (4);
    panicBtn.setBounds (h.removeFromRight (56));
    h.removeFromRight (8);
    miniKeyRect = h.toFloat();

    area.removeFromTop (6);

    // 2. Generator & Arp Controls Card (76 px, 2 clean rows)
    auto ctrlArea = area.removeFromTop (76);
    controlsCard = ctrlArea.toFloat();
    auto c = ctrlArea.reduced (10, 7);

    auto row1 = c.removeFromTop (28);
    arpDirBox.setBounds (row1.removeFromLeft (112));
    row1.removeFromLeft (4);
    rateBox.setBounds (row1.removeFromLeft (64));
    row1.removeFromLeft (4);
    octavesBox.setBounds (row1.removeFromLeft (62));
    row1.removeFromLeft (4);
    chordProgBox.setBounds (row1.removeFromLeft (132));
    row1.removeFromLeft (8);
    swingSlider.setBounds (row1.removeFromLeft (102));
    row1.removeFromLeft (6);
    gateSlider.setBounds (row1.removeFromLeft (102));
    row1.removeFromLeft (10);

    barsBox.setBounds (row1.removeFromLeft (68));
    row1.removeFromLeft (4);
    contourBox.setBounds (row1.removeFromLeft (114));
    row1.removeFromLeft (6);
    dragMidiBtn->setBounds (row1.removeFromRight (86));
    row1.removeFromRight (4);
    mutateBtn.setBounds (row1.removeFromRight (64));
    row1.removeFromRight (4);
    generateBtn.setBounds (row1.removeFromRight (74));
    row1.removeFromRight (4);
    newSeedBtn.setBounds (row1.removeFromRight (52));

    c.removeFromTop (6);
    auto row2 = c.removeFromTop (26);
    const int sW = 112;
    densitySlider.setBounds (row2.removeFromLeft (sW));
    row2.removeFromLeft (4);
    syncopSlider.setBounds (row2.removeFromLeft (sW));
    row2.removeFromLeft (4);
    leapSlider.setBounds (row2.removeFromLeft (sW));
    row2.removeFromLeft (4);
    chordBiasSlider.setBounds (row2.removeFromLeft (sW));
    row2.removeFromLeft (4);
    chromaticSlider.setBounds (row2.removeFromLeft (sW));
    row2.removeFromLeft (4);
    mutateSlider.setBounds (row2.removeFromLeft (sW));
    row2.removeFromLeft (8);

    const std::array<juce::TextButton*, 8> tBtns { &trAbBtn,   &trAaabBtn, &trInvBtn, &trRetBtn,
                                                   &trRotLBtn, &trRotRBtn, &trOctBtn, &trHumBtn };
    const int tbW = std::max (36, (row2.getWidth() - 7 * 3) / 8);
    for (auto* b : tBtns)
    {
        b->setBounds (row2.removeFromLeft (tbW));
        row2.removeFromLeft (3);
    }

    area.removeFromTop (6);

    // 3. Bottom Tabbed Lane Editor (148 px)
    auto laneArea = area.removeFromBottom (148);
    laneCard = laneArea.toFloat();
    auto lc = laneArea.reduced (10, 7);
    auto lHdr = lc.removeFromTop (24);
    for (auto& b : laneTabBtns)
    {
        b.setBounds (lHdr.removeFromLeft (72));
        lHdr.removeFromLeft (4);
    }
    syncLanesBtn.setBounds (lHdr.removeFromRight (76));
    lHdr.removeFromRight (6);
    laneLengthSlider.setBounds (lHdr.removeFromRight (140));
    lc.removeFromTop (6);
    lc.removeFromLeft (46); // align with piano roll step columns
    lanePlotRect = lc.toFloat();

    area.removeFromBottom (6);

    // 4. Center Colour-Coded Piano Roll / Step Grid (remaining height)
    gridCard = area.toFloat();
    auto gc = area.reduced (10, 7);
    auto gHdr = gc.removeFromTop (22);
    nextPageBtn.setBounds (gHdr.removeFromRight (26));
    gHdr.removeFromRight (4);
    prevPageBtn.setBounds (gHdr.removeFromRight (26));
    gc.removeFromTop (4);
    pianoRailRect = gc.removeFromLeft (46).toFloat();
    pianoGridRect = gc.toFloat();
}

void ArpSeqView::paint (juce::Graphics& g)
{
    theme::drawCard (g, headerCard, theme::radius, theme::cyan);
    theme::drawCard (g, controlsCard, theme::radius, theme::lineBright);
    theme::drawCard (g, gridCard, theme::radius, theme::cyan);
    theme::drawCard (g, laneCard, theme::radius, theme::violet);

    paintKeyHeader (g);
    paintPianoRoll (g);
    paintLaneEditor (g);
}

void ArpSeqView::paintKeyHeader (juce::Graphics& g) const
{
    const auto key = currentKey();
    const auto chordMask = engine.getActiveChordMask();

    // Key badge pill (e.g. "F# Phrygian")
    g.setColour (theme::bg0);
    g.fillRoundedRectangle (keyBadgeRect, 5.0f);
    g.setColour (theme::cyan.withAlpha (0.75f));
    g.drawRoundedRectangle (keyBadgeRect, 5.0f, 1.2f);
    g.setFont (theme::semiBoldFont (12.0f));
    g.setColour (theme::cyanBright);
    g.drawText (theory::MusicTheory::formatKeyName (key), keyBadgeRect.toNearestInt().reduced (6, 0),
                juce::Justification::centred, true);

    // Compact colour-coded 12-semitone interval / mini-keyboard bar
    if (miniKeyRect.getWidth() >= 96.0f)
    {
        theme::drawWell (g, miniKeyRect, 5.0f);
        auto inner = miniKeyRect.reduced (3.0f, 3.0f);
        const float kw = inner.getWidth() / 12.0f;

        for (int pc = 0; pc < 12; ++pc)
        {
            auto cell = juce::Rectangle<float> (inner.getX() + static_cast<float> (pc) * kw, inner.getY(), kw - 1.5f,
                                                inner.getHeight());
            const auto role = theory::MusicTheory::classifyNote (pc, key, true, chordMask);

            bool sounding = false;
            for (int oct = 0; oct < 10 && ! sounding; ++oct)
                if (engine.isMidiNoteSounding (oct * 12 + pc))
                    sounding = true;

            g.setColour (gui::scale_palette::miniKeyColour (role, sounding));
            g.fillRoundedRectangle (cell, 2.5f);

            g.setColour (sounding ? theme::onAccent : gui::scale_palette::noteText (role));
            g.setFont (theme::monoFont (8.5f, role == theory::NoteRole::root || sounding));
            g.drawText (theory::kRootNames[static_cast<std::size_t> (pc)], cell.toNearestInt(),
                        juce::Justification::centred, false);
        }
    }
}

void ArpSeqView::paintPianoRoll (juce::Graphics& g) const
{
    const auto key = currentKey();
    const auto chordMask = engine.getActiveChordMask();
    const int pageStart = currentPage * 16;
    const int numPages = std::max (1, (workingPattern.patternLength + 15) / 16);

    // Grid header caption & legend
    auto gHdr = gridCard.toNearestInt().reduced (10, 7).removeFromTop (22);
    g.setFont (theme::semiBoldFont (11.5f));
    g.setColour (theme::cyan);
    g.drawText ("HARMONIC GRID  |  BAR " + juce::String (currentPage + 1) + "/" + juce::String (numPages) +
                    "  |  SEED #" + juce::String (workingPattern.seed % 100000u),
                gHdr.removeFromLeft (340), juce::Justification::centredLeft);

    // Colour legend pills
    auto leg = gHdr.withTrimmedRight (64);
    auto drawLegend = [&] (const juce::String& lbl, juce::Colour col)
    {
        auto slot = leg.removeFromLeft (74);
        g.setColour (col);
        g.fillRoundedRectangle (static_cast<float> (slot.getX()), static_cast<float> (slot.getCentreY() - 4), 8.0f,
                                8.0f, 2.0f);
        g.setFont (theme::monoFont (9.0f));
        g.setColour (theme::textSecondary);
        g.drawText (lbl, slot.withTrimmedLeft (11), juce::Justification::centredLeft, false);
    };
    drawLegend ("ROOT", gui::scale_palette::rootAccent);
    drawLegend ("CHORD", gui::scale_palette::chordAccent);
    drawLegend ("SCALE", gui::scale_palette::scaleAccent);
    drawLegend ("LOCK", gui::scale_palette::lockAccent);
    drawLegend ("SLIDE", gui::scale_palette::slideAccent);

    theme::drawWell (g, pianoGridRect, 6.0f);
    if (visibleMidiRows.empty() || pianoGridRect.getWidth() < 32.0f || pianoGridRect.getHeight() < 32.0f)
        return;

    const int numRows = static_cast<int> (visibleMidiRows.size());
    const float rowH = pianoGridRect.getHeight() / static_cast<float> (numRows);
    const float colW = pianoGridRect.getWidth() / 16.0f;

    // 1. Colour-coded horizontal pitch rows + pitch rail labels
    for (int r = 0; r < numRows; ++r)
    {
        const int midi = visibleMidiRows[static_cast<std::size_t> (r)];
        const auto role = theory::MusicTheory::classifyNote (midi, key, true, chordMask);
        const float y = pianoGridRect.getY() + static_cast<float> (r) * rowH;

        g.setColour (gui::scale_palette::rowBackground (role));
        g.fillRect (pianoGridRect.getX() + 1.0f, y, pianoGridRect.getWidth() - 2.0f, rowH);

        g.setColour (theme::line.withAlpha (role == theory::NoteRole::root ? 0.55f : 0.22f));
        g.drawHorizontalLine (juce::roundToInt (y), pianoGridRect.getX(), pianoGridRect.getRight());

        // Left rail label
        auto railCell = juce::Rectangle<float> (pianoRailRect.getX(), y, pianoRailRect.getWidth() - 3.0f, rowH);
        const bool sounding = engine.isMidiNoteSounding (midi);
        g.setColour (sounding ? gui::scale_palette::noteFill (role)
                              : gui::scale_palette::rowBackground (role).brighter (0.12f));
        g.fillRoundedRectangle (railCell.reduced (1.0f, 0.5f), 2.5f);
        g.setColour (sounding ? theme::onAccent : gui::scale_palette::noteText (role));
        g.setFont (theme::monoFont (std::min (10.0f, std::max (7.5f, rowH * 0.65f)),
                                    role == theory::NoteRole::root || sounding));
        g.drawText (theory::MusicTheory::formatMidiNoteName (midi), railCell.toNearestInt(),
                    juce::Justification::centred, false);
    }

    // 2. Vertical beat / step lines
    for (int c = 0; c <= 16; ++c)
    {
        const float x = pianoGridRect.getX() + static_cast<float> (c) * colW;
        const bool beatLine = (c % 4 == 0);
        g.setColour (beatLine ? theme::lineBright.withAlpha (0.75f) : theme::line.withAlpha (0.28f));
        g.drawVerticalLine (juce::roundToInt (x), pianoGridRect.getY(), pianoGridRect.getBottom());
    }

    // 3. Draw active step notes, ties, slides, locks, ratchets & probability
    for (int col = 0; col < 16; ++col)
    {
        const int stepIdx = pageStart + col;
        if (stepIdx >= workingPattern.patternLength)
            break;

        const auto type = workingPattern.stepTypeAt (stepIdx);
        const auto& rawStep = workingPattern.steps[static_cast<std::size_t> (stepIdx)];
        const float x = pianoGridRect.getX() + static_cast<float> (col) * colW;

        if (type == theory::StepType::rest)
        {
            if (rawStep.locked)
            {
                g.setColour (gui::scale_palette::lockAccent.withAlpha (0.65f));
                g.fillEllipse (x + colW * 0.5f - 3.0f, pianoGridRect.getBottom() - 9.0f, 6.0f, 6.0f);
            }
            continue;
        }

        const int note = workingPattern.pitchAt (stepIdx);
        int rowIdx = -1;
        for (int r = 0; r < numRows; ++r)
        {
            if (visibleMidiRows[static_cast<std::size_t> (r)] == note)
            {
                rowIdx = r;
                break;
            }
        }
        if (rowIdx < 0)
        {
            // Clamp to nearest visible row if outside current 2-octave viewport
            int bestDist = 999;
            for (int r = 0; r < numRows; ++r)
            {
                const int d = std::abs (visibleMidiRows[static_cast<std::size_t> (r)] - note);
                if (d < bestDist)
                {
                    bestDist = d;
                    rowIdx = r;
                }
            }
        }
        if (rowIdx < 0)
            continue;

        const float y = pianoGridRect.getY() + static_cast<float> (rowIdx) * rowH;
        const float gateW = std::max (8.0f, (colW - 3.0f) * workingPattern.gateAt (stepIdx));
        auto noteRect = juce::Rectangle<float> (x + 1.5f, y + 1.5f, gateW, std::max (4.0f, rowH - 3.0f));

        const auto role = theory::MusicTheory::classifyNote (note, key, true, chordMask);
        const float probAlpha = 0.35f + 0.65f * (static_cast<float> (workingPattern.probabilityAt (stepIdx)) * 0.01f);
        auto fillCol = gui::scale_palette::noteFill (role).withAlpha (probAlpha);
        if (type == theory::StepType::tie)
            fillCol = fillCol.withAlpha (probAlpha * 0.55f);

        g.setColour (fillCol);
        g.fillRoundedRectangle (noteRect, 3.0f);

        if (type == theory::StepType::slide)
        {
            g.setColour (gui::scale_palette::slideAccent);
            g.drawRoundedRectangle (noteRect, 3.0f, 1.5f);
            g.drawLine (noteRect.getX() + 2.0f, noteRect.getBottom() - 2.0f, noteRect.getRight() - 2.0f,
                        noteRect.getY() + 2.0f, 1.4f);
        }
        else if (rawStep.locked)
        {
            g.setColour (gui::scale_palette::lockAccent);
            g.drawRoundedRectangle (noteRect, 3.0f, 1.6f);
        }

        // Compact badges inside note cell (ratchet / octave / lock)
        juce::String badge;
        const int ratch = workingPattern.ratchetAt (stepIdx);
        const int oct = workingPattern.octaveOffsetAt (stepIdx);
        if (ratch > 1)
            badge += juce::String (ratch) + "x";
        if (oct != 0)
            badge += (badge.isNotEmpty() ? " " : "") + juce::String (oct > 0 ? "+" : "") + juce::String (oct);
        if (type == theory::StepType::tie)
            badge = "TIE";

        if (badge.isNotEmpty() && noteRect.getWidth() >= 18.0f)
        {
            g.setFont (theme::monoFont (8.5f, true));
            g.setColour (theme::onAccent);
            g.drawText (badge, noteRect.toNearestInt(), juce::Justification::centred, false);
        }
    }

    // 4. Smooth live playhead (30 Hz atomic polling)
    if (engine.getCurrentStep() >= 0)
    {
        const float ph = engine.getPlayheadStepFloat();
        if (ph >= static_cast<float> (pageStart) && ph < static_cast<float> (pageStart + 16))
        {
            const float rel = ph - static_cast<float> (pageStart);
            const float px = pianoGridRect.getX() + rel * colW;
            g.setColour (theme::cyan.withAlpha (0.20f));
            g.fillRect (px - 2.0f, pianoGridRect.getY(), 5.0f, pianoGridRect.getHeight());
            g.setColour (theme::cyanBright);
            g.drawVerticalLine (juce::roundToInt (px), pianoGridRect.getY(), pianoGridRect.getBottom());
        }
    }
}

void ArpSeqView::paintLaneEditor (juce::Graphics& g) const
{
    theme::drawWell (g, lanePlotRect, 6.0f);
    if (lanePlotRect.getWidth() < 32.0f || lanePlotRect.getHeight() < 20.0f)
        return;

    const int pageStart = currentPage * 16;
    const int laneLen = activeLaneLength();
    const float colW = lanePlotRect.getWidth() / 16.0f;
    const int curStep = engine.getCurrentStep();

    for (int col = 0; col < 16; ++col)
    {
        const int stepIdx = pageStart + col;
        const bool wrapped = (stepIdx >= laneLen);
        const float x = lanePlotRect.getX() + static_cast<float> (col) * colW;
        auto colRect =
            juce::Rectangle<float> (x + 2.0f, lanePlotRect.getY() + 3.0f, colW - 4.0f, lanePlotRect.getHeight() - 6.0f);

        if (curStep == stepIdx)
        {
            g.setColour (theme::cyan.withAlpha (0.12f));
            g.fillRect (x, lanePlotRect.getY(), colW, lanePlotRect.getHeight());
        }

        const float alpha = wrapped ? 0.30f : 0.88f;
        float normVal = 0.0f;
        juce::Colour barCol = theme::cyan;
        juce::String label;

        switch (activeLane)
        {
            case LaneTab::velocity:
            {
                const int v = workingPattern.velocityAt (stepIdx);
                normVal = static_cast<float> (v) / 127.0f;
                barCol = theme::cyan;
                label = juce::String (v);
                break;
            }
            case LaneTab::gate:
            {
                normVal = workingPattern.gateAt (stepIdx);
                barCol = theme::lime;
                label = juce::String (juce::roundToInt (normVal * 100.0f)) + "%";
                break;
            }
            case LaneTab::octave:
            {
                const int o = workingPattern.octaveOffsetAt (stepIdx);
                normVal = static_cast<float> (o + 2) / 4.0f;
                barCol = o == 0 ? theme::textSecondary : (o > 0 ? theme::lime : theme::violet);
                label = (o > 0 ? "+" : "") + juce::String (o);
                break;
            }
            case LaneTab::ratchet:
            {
                const int r = workingPattern.ratchetAt (stepIdx);
                normVal = static_cast<float> (r) / 4.0f;
                barCol = r > 1 ? gui::scale_palette::ratchetAccent : theme::textSecondary;
                label = juce::String (r) + "x";
                break;
            }
            case LaneTab::probability:
            {
                const int p = workingPattern.probabilityAt (stepIdx);
                normVal = static_cast<float> (p) * 0.01f;
                barCol = theme::amber;
                label = juce::String (p) + "%";
                break;
            }
            case LaneTab::stepType:
            {
                const auto t = workingPattern.stepTypeAt (stepIdx);
                normVal = t == theory::StepType::rest ? 0.15f : (t == theory::StepType::tie ? 0.55f : 0.90f);
                barCol = t == theory::StepType::active  ? theme::cyan
                         : t == theory::StepType::slide ? gui::scale_palette::slideAccent
                         : t == theory::StepType::tie   ? theme::lime
                                                        : theme::lineBright;
                label = t == theory::StepType::active  ? "ON"
                        : t == theory::StepType::slide ? "SLD"
                        : t == theory::StepType::tie   ? "TIE"
                                                       : "---";
                break;
            }
            case LaneTab::count:
                break;
        }

        const float barH = std::max (4.0f, (colRect.getHeight() - 14.0f) * std::clamp (normVal, 0.0f, 1.0f));
        auto barRect =
            juce::Rectangle<float> (colRect.getX(), colRect.getBottom() - 14.0f - barH, colRect.getWidth(), barH);
        g.setColour (barCol.withAlpha (alpha));
        g.fillRoundedRectangle (barRect, 2.5f);

        g.setFont (theme::monoFont (8.5f));
        g.setColour (theme::textSecondary.withAlpha (wrapped ? 0.45f : 0.90f));
        g.drawText (label,
                    juce::Rectangle<float> (colRect.getX(), colRect.getBottom() - 13.0f, colRect.getWidth(), 13.0f)
                        .toNearestInt(),
                    juce::Justification::centred, false);

        // Polymetric wrap boundary marker
        if (stepIdx + 1 == laneLen && col < 15)
        {
            g.setColour (theme::violet);
            g.drawVerticalLine (juce::roundToInt (x + colW), lanePlotRect.getY(), lanePlotRect.getBottom());
        }
    }
}

bool ArpSeqView::handleMiniKeyboardClick (juce::Point<float> pos)
{
    if (! miniKeyRect.contains (pos))
        return false;
    auto inner = miniKeyRect.reduced (3.0f, 3.0f);
    const int pc =
        std::clamp (static_cast<int> ((pos.x - inner.getX()) / std::max (1.0f, inner.getWidth()) * 12.0f), 0, 11);
    if (auto* p = state.getParameter ("seq_root"))
        p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (pc)));
    rebuildVisibleRows();
    repaint();
    return true;
}

bool ArpSeqView::handlePianoRollInteraction (juce::Point<float> pos, bool rightClick, bool shiftHeld)
{
    if (! pianoGridRect.contains (pos) || visibleMidiRows.empty())
        return false;

    const int col = std::clamp (
        static_cast<int> ((pos.x - pianoGridRect.getX()) / std::max (1.0f, pianoGridRect.getWidth()) * 16.0f), 0, 15);
    const int stepIdx = currentPage * 16 + col;
    if (stepIdx < 0 || stepIdx >= theory::kMaxPatternSteps)
        return false;

    auto& st = workingPattern.steps[static_cast<std::size_t> (stepIdx)];

    if (rightClick)
    {
        st.locked = ! st.locked;
        commitPattern();
        repaint (gridCard.toNearestInt());
        return true;
    }

    if (shiftHeld)
    {
        st.type = (st.type == theory::StepType::rest) ? theory::StepType::active : theory::StepType::rest;
        commitPattern();
        repaint (gridCard.toNearestInt());
        repaint (laneCard.toNearestInt());
        return true;
    }

    const int numRows = static_cast<int> (visibleMidiRows.size());
    const int row =
        std::clamp (static_cast<int> ((pos.y - pianoGridRect.getY()) / std::max (1.0f, pianoGridRect.getHeight()) *
                                      static_cast<float> (numRows)),
                    0, numRows - 1);
    st.midiNote = visibleMidiRows[static_cast<std::size_t> (row)];
    if (st.type == theory::StepType::rest)
        st.type = theory::StepType::active;
    commitPattern();
    repaint (gridCard.toNearestInt());
    repaint (laneCard.toNearestInt());
    return true;
}

bool ArpSeqView::handleLaneInteraction (juce::Point<float> pos, bool isInitialClick)
{
    if (! lanePlotRect.contains (pos))
        return false;

    const int col = std::clamp (
        static_cast<int> ((pos.x - lanePlotRect.getX()) / std::max (1.0f, lanePlotRect.getWidth()) * 16.0f), 0, 15);
    const int stepIdx = currentPage * 16 + col;
    if (stepIdx < 0 || stepIdx >= theory::kMaxPatternSteps)
        return false;

    const float usableH = std::max (10.0f, lanePlotRect.getHeight() - 18.0f);
    const float norm = std::clamp (1.0f - (pos.y - (lanePlotRect.getY() + 3.0f)) / usableH, 0.0f, 1.0f);
    auto& st = workingPattern.steps[static_cast<std::size_t> (stepIdx)];

    switch (activeLane)
    {
        case LaneTab::velocity:
            st.velocity = std::clamp (static_cast<int> (std::lround (1.0f + norm * 126.0f)), 1, 127);
            break;
        case LaneTab::gate:
            st.gate = std::clamp (0.05f + norm * 0.95f, 0.05f, 1.0f);
            break;
        case LaneTab::octave:
            st.octaveOffset = std::clamp (static_cast<int> (std::lround (norm * 4.0f)) - 2, -2, 2);
            break;
        case LaneTab::ratchet:
            st.ratchet = std::clamp (static_cast<int> (std::lround (1.0f + norm * 3.0f)), 1, 4);
            break;
        case LaneTab::probability:
            st.probability = std::clamp (static_cast<int> (std::lround (norm * 100.0f)), 0, 100);
            break;
        case LaneTab::stepType:
            if (isInitialClick)
                st.type = static_cast<theory::StepType> ((static_cast<int> (st.type) + 1) %
                                                         static_cast<int> (theory::StepType::count));
            break;
        case LaneTab::count:
            break;
    }

    commitPattern();
    repaint (gridCard.toNearestInt());
    repaint (laneCard.toNearestInt());
    return true;
}

void ArpSeqView::mouseDown (const juce::MouseEvent& e)
{
    if (handleMiniKeyboardClick (e.position))
        return;

    if (handlePianoRollInteraction (e.position, e.mods.isRightButtonDown(), e.mods.isShiftDown()))
    {
        draggingGrid = ! e.mods.isRightButtonDown() && ! e.mods.isShiftDown();
        return;
    }

    if (handleLaneInteraction (e.position, true))
        draggingLane = true;
}

void ArpSeqView::mouseDrag (const juce::MouseEvent& e)
{
    if (draggingGrid)
        handlePianoRollInteraction (e.position, false, false);
    else if (draggingLane)
        handleLaneInteraction (e.position, false);
}

void ArpSeqView::mouseUp (const juce::MouseEvent&)
{
    draggingGrid = false;
    draggingLane = false;
}

juce::File ArpSeqView::exportPatternToTempMidiFile() const
{
    const auto rate = static_cast<theory::SeqRate> (
        rawRate != nullptr ? juce::jlimit (0, static_cast<int> (theory::SeqRate::count) - 1,
                                           juce::roundToInt (rawRate->load (std::memory_order_relaxed)))
                           : static_cast<int> (theory::SeqRate::sixteenth));
    const float swing = rawSwing != nullptr ? rawSwing->load (std::memory_order_relaxed) : 0.0f;
    const float gate = rawGate != nullptr ? rawGate->load (std::memory_order_relaxed) : 1.0f;
    const bool detProb = rawDetProb != nullptr ? (rawDetProb->load (std::memory_order_relaxed) >= 0.5f) : true;

    const auto midi = workingPattern.exportToMidiFile (rate, swing, gate, 128.0, detProb);
    const auto safeKey =
        theory::MusicTheory::formatKeyName (currentKey()).replaceCharacter (' ', '_').replaceCharacter ('#', 's');
    const auto outFile =
        juce::File::getSpecialLocation (juce::File::tempDirectory)
            .getChildFile ("SubForge_" + safeKey + "_" + juce::String (workingPattern.seed % 10000u) + ".mid");
    if (outFile.existsAsFile())
        outFile.deleteFile();
    if (auto stream = std::unique_ptr<juce::FileOutputStream> (outFile.createOutputStream()))
        midi.writeTo (*stream);
    return outFile;
}
} // namespace subforge
