#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "HouseEngine.h"
#include "Presets.h"
#include "PresetGains.h"
#include "SampleBank.h"
#include "Chords.h"

class HouseProcessor : public juce::AudioProcessor, private juce::AudioProcessorValueTreeState::Listener,
                       private juce::AsyncUpdater, private juce::Timer {
public:
    HouseProcessor();
    ~HouseProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "House of Sounds"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 9.0; } // longest reverb + delay feedback tail

    int getNumPrograms() override { return (int) hos::factoryPresets().size(); }
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram(int index) override { loadFactoryPreset(index); }
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    void loadFactoryPreset(int index);
    void surprise(); // new variation of the current sound
    bool undo(); // back to the sound before the last Surprise / A-B / morph step
    bool redo();
    bool canUndo() const { return !history.empty(); }
    bool canRedo() const { return !future.empty(); }
    // A/B compare: two working copies of the sound
    void toggleAB(); int abSlot = 0;
    // Floor-plan morphing: each of the 8 rooms holds one sound; a point on the plan blends the nearest rooms
    std::array<int, 8> morphPreset {};
    float morphX = 0.125f, morphY = 0.25f;
    void setMorphPoint(float x, float y); // 0..1 across the plan
    static void morphWeights(float x, float y, float w[8]);
    // Chord door preview: plays the chosen progression + groove inside the plugin
    void startPreview(int prog, int groove, int key); void stopPreview();
    bool previewing() const { return previewOn.load(); }
    // Key detection from what you play
    hos::KeyGuess guessKey() const;
    void clearKeyMemory() { for (auto& a : pcWeight) a.store(0.f); }
    // live values for the house meter
    std::atomic<float> meterPump { 1.f }, meterWobble { 0.f }; std::atomic<int> meterVoices { 0 }; std::atomic<double> meterBeat { 0.0 };
    // browser state the window restores when it reopens
    int uiRoom = 0, uiTags = 0, uiScroll = 0; bool uiFav = false, uiMine = false; juce::String uiSearch;
    bool saveUserPreset(const juce::String& name);
    bool loadUserPreset(const juce::File& f);
    juce::Array<juce::File> userPresets() const;
    juce::String currentName() const { return presetName; }
    int currentPreset = 0;
    std::function<void()> onPresetChanged;
    juce::StringArray favorites;
    void toggleFavorite(const juce::String& name);
    static juce::File userFolder();
    bool samplesMissing() const { return missing.load(); }
    bool pianoLoading() const { return loadingNow.load(); }
    // note-on events for the window lights (single producer = audio thread, single consumer = UI)
    struct NoteEv { int note; float vel; };
    std::array<NoteEv, 64> noteEvents {}; std::atomic<int> noteWrite { 0 };
    std::atomic<float> level { 0.f };
    double hostBpm() const { return bpmNow.load(); }
    juce::SharedResourcePointer<hos::SampleBank> bank;
    juce::MidiKeyboardState keyboardState; // on-screen keyboard

private:
    hos::Engine engine;
    std::array<std::atomic<float>*, hos::kNumParams> raw {};
    float snapshot[hos::kNumParams] {};
    juce::String presetName { "House Grand" };
    std::atomic<int> pendingPreset { -1 };
    std::atomic<bool> missing { false }, loadingNow { false };
    std::atomic<double> bpmNow { 120.0 };
    std::atomic<bool> applyingPreset { false }, uiDirty { false };
    void notifyUi();
    juce::Random rng;
    struct Snap { std::vector<float> v; juce::String name; int preset; };
    std::vector<Snap> history, future;
    Snap snapNow();
    void applySnap(const Snap&);
    void pushUndo() { history.push_back(snapNow()); future.clear(); if (history.size() > 30) history.erase(history.begin()); }
    Snap ab[2]; bool abUsed[2] {};
    std::vector<hos::ChordNote> previewNotes; std::atomic<bool> previewOn { false }, previewStopReq { false }; double previewBeat = 0; std::vector<int> previewHeld;
    std::array<std::atomic<float>, 12> pcWeight {};
    void parameterChanged(const juce::String& id, float v) override;
    void handleAsyncUpdate() override;
    void timerCallback() override { syncPacks(); }
    void syncPacks();
    void setAllParams(const float* values, bool includeGlobals);
    void loadFavorites();
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HouseProcessor)
};
