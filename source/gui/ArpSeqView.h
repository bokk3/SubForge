#pragma once

#include "gui/ScalePalette.h"
#include "gui/Theme.h"
#include "seq/ArpSequencerEngine.h"
#include "theory/MelodyGenerator.h"
#include "theory/MusicTheory.h"
#include "theory/PatternModel.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <memory>
#include <vector>

namespace subforge
{
// Full-featured colour-coded Melody Generator & Polymetric Arpeggiator studio tab.
class ArpSeqView final : public juce::Component
{
public:
    ArpSeqView (juce::AudioProcessorValueTreeState& apvts, seq::ArpSequencerEngine& seqEngine);
    ~ArpSeqView() override = default;

    void refreshTelemetry() noexcept;
    void syncFromEngine();

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;

private:
    enum class LaneTab : int
    {
        velocity = 0,
        gate,
        octave,
        ratchet,
        probability,
        stepType,
        count
    };

    class MidiDragButton final : public juce::TextButton
    {
    public:
        explicit MidiDragButton (std::function<juce::File()> exportFn);
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent& e) override;

    private:
        std::function<juce::File()> createTempMidi;
        bool dragStarted = false;
    };

    theory::KeySignature currentKey() const noexcept;
    theory::MelodyGenConfig buildGenConfig() const noexcept;
    void rebuildVisibleRows();
    void commitPattern();
    void generateNewPattern (bool freshSeed);
    void applyMutation();
    void applyTransform (theory::PatternTransform t);
    void setLaneTab (LaneTab tab);
    int& activeLaneLengthRef() noexcept;
    int activeLaneLength() const noexcept;
    void syncLaneLengthSlider();
    void setPage (int newPage);

    void paintKeyHeader (juce::Graphics& g) const;
    void paintPianoRoll (juce::Graphics& g) const;
    void paintLaneEditor (juce::Graphics& g) const;

    bool handleMiniKeyboardClick (juce::Point<float> pos);
    bool handlePianoRollInteraction (juce::Point<float> pos, bool rightClick, bool shiftHeld);
    bool handleLaneInteraction (juce::Point<float> pos, bool isInitialClick);

    juce::File exportPatternToTempMidiFile() const;

    juce::AudioProcessorValueTreeState& state;
    seq::ArpSequencerEngine& engine;
    theory::PatternSnapshot workingPattern;

    // Raw APVTS parameter pointers for lock-free UI reading
    std::atomic<float>* rawRoot = nullptr;
    std::atomic<float>* rawScale = nullptr;
    std::atomic<float>* rawRate = nullptr;
    std::atomic<float>* rawSwing = nullptr;
    std::atomic<float>* rawGate = nullptr;
    std::atomic<float>* rawBars = nullptr;
    std::atomic<float>* rawDensity = nullptr;
    std::atomic<float>* rawSyncopation = nullptr;
    std::atomic<float>* rawContour = nullptr;
    std::atomic<float>* rawLeap = nullptr;
    std::atomic<float>* rawChordBias = nullptr;
    std::atomic<float>* rawChromatic = nullptr;
    std::atomic<float>* rawMutate = nullptr;
    std::atomic<float>* rawHumanize = nullptr;
    std::atomic<float>* rawDetProb = nullptr;

    // Top Key & Transport Controls
    juce::ToggleButton onBtn { "ON" };
    juce::ComboBox modeBox;
    juce::ComboBox rootBox;
    juce::ComboBox scaleBox;
    juce::ToggleButton scaleFoldBtn { "SCALE FOLD" };
    juce::ToggleButton syncHostBtn { "HOST SYNC" };
    juce::TextButton quantizeBtn { "QUANTIZE" };
    juce::TextButton panicBtn { "PANIC" };

    // Arp & Timing Controls
    juce::ComboBox arpDirBox;
    juce::ComboBox rateBox;
    juce::ComboBox octavesBox;
    juce::ComboBox chordProgBox;
    juce::Slider swingSlider;
    juce::Slider gateSlider;

    // Melody Generator Controls
    juce::ComboBox barsBox;
    juce::ComboBox contourBox;
    juce::Slider densitySlider;
    juce::Slider syncopSlider;
    juce::Slider leapSlider;
    juce::Slider chordBiasSlider;
    juce::Slider chromaticSlider;
    juce::Slider mutateSlider;
    juce::TextButton newSeedBtn { "SEED" };
    juce::TextButton generateBtn { "GENERATE" };
    juce::TextButton mutateBtn { "MUTATE" };
    juce::TextButton trAbBtn { "A/B" };
    juce::TextButton trAaabBtn { "AAAB" };
    juce::TextButton trInvBtn { "INV" };
    juce::TextButton trRetBtn { "RET" };
    juce::TextButton trRotLBtn { "<ROT" };
    juce::TextButton trRotRBtn { "ROT>" };
    juce::TextButton trOctBtn { "OCT" };
    juce::TextButton trHumBtn { "HUM" };
    std::unique_ptr<MidiDragButton> dragMidiBtn;

    // Page buttons (16 steps per page for 1..8 bars)
    juce::TextButton prevPageBtn { "<" };
    juce::TextButton nextPageBtn { ">" };

    // Lane Tabs & Polymetric Lane Length
    std::array<juce::TextButton, static_cast<std::size_t> (LaneTab::count)> laneTabBtns;
    juce::Slider laneLengthSlider;
    juce::TextButton syncLanesBtn { "SYNC LEN" };

    // APVTS attachments
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt, syncHostAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAtt, rootAtt, scaleAtt, arpDirAtt,
        rateAtt, chordProgAtt, barsAtt, contourAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> swingAtt, gateAtt, densityAtt, syncopAtt,
        leapAtt, chordBiasAtt, chromaticAtt, mutateAtt;
    std::atomic<float>* octavesParam = nullptr;

    // UI state
    bool scaleFold = true;
    int baseDisplayOctave = 3;
    int currentPage = 0;
    LaneTab activeLane = LaneTab::velocity;
    std::vector<int> visibleMidiRows; // top-to-bottom MIDI notes displayed in piano roll
    std::uint32_t seedCounter = 0x5f01b455u;
    std::uint32_t mutateCounter = 1u;

    // Telemetry change-tracking (avoids idle repaints)
    int lastPaintedStep = -2;
    float lastPlayhead = -1.0f;
    std::uint16_t lastChordMask = 0xffffu;
    theory::KeySignature lastKey { -1, theory::ScaleType::naturalMinor };
    std::uint32_t lastPatternRev = 0;

    // Cached layout areas
    juce::Rectangle<float> headerCard;
    juce::Rectangle<float> keyBadgeRect;
    juce::Rectangle<float> miniKeyRect;
    juce::Rectangle<float> controlsCard;
    juce::Rectangle<float> gridCard;
    juce::Rectangle<float> pianoRailRect;
    juce::Rectangle<float> pianoGridRect;
    juce::Rectangle<float> laneCard;
    juce::Rectangle<float> lanePlotRect;

    bool draggingGrid = false;
    bool draggingLane = false;
    std::unique_ptr<juce::FileChooser> midiSaveChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ArpSeqView)
};
} // namespace subforge
