#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "HouseEngine.h"
#include "Presets.h"
#include "PresetGains.h"
#include "SampleBank.h"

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
    bool undoSurprise(); // back to the sound before the last Surprise
    bool canUndo() const { return !history.empty(); }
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
    std::vector<std::vector<float>> history; std::vector<juce::String> historyNames;
    void parameterChanged(const juce::String& id, float v) override;
    void handleAsyncUpdate() override;
    void timerCallback() override { syncPacks(); }
    void syncPacks();
    void setAllParams(const float* values, bool includeGlobals);
    void loadFavorites();
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HouseProcessor)
};
