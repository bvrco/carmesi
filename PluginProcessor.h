#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/Chain.h"
#include "Presets.h"

#ifndef CM_MASK
 #define CM_MASK 127
#endif

class CarmesiProcessor : public juce::AudioProcessor, private juce::AsyncUpdater {
public:
    CarmesiProcessor();
    ~CarmesiProcessor() override { cancelPendingUpdate(); }
    static constexpr int moduleMask = CM_MASK;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return (moduleMask & (cm::mSpace | cm::mFx)) ? 12.0 : 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    float value(int id) const { return raw[(size_t) id]->load(); }
    void setValue(int id, float plain);

    // Presets: la lista combina los de fábrica y los del usuario.
    struct PresetRef { juce::String folder, name; int factory = -1; juce::File file; };
    std::vector<PresetRef> listPresets() const;
    void loadPreset(const PresetRef&);
    void stepPreset(int delta);
    bool saveUserPreset(const juce::String& folder, const juce::String& name);
    void applyRecipe(int index);
    juce::String presetLabel() const { return apvts.state.getProperty("preset", "Sin preset").toString(); }
    static juce::File userPresetDirectory();

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> inPeak { 0 }, outPeak { 0 }, pitchMidi { -1 }, gainReduction { 0 }, essReduction { 0 }, tempo { 120 };
    std::atomic<int> targetNote { -1 };
    double currentSampleRate = 48000;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static bool presetKeeps(int id);
    void applyValueString(const juce::String&);
    void handleAsyncUpdate() override { setLatencySamples(pendingLatency.load()); }

    cm::Chain chain;
    std::array<std::atomic<float>*, cm::kNumParams> raw {};
    juce::AudioBuffer<float> scratch;
    std::atomic<int> pendingLatency { 0 };
    int reportedLatency = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CarmesiProcessor)
};
