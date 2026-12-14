#pragma once
#include <JuceHeader.h>
#include "ParameterSnapshot.h"
#include "CompDSDSP.h"
class ReviCompDSAudioProcessor final : public juce::AudioProcessor
{
public:
    ReviCompDSAudioProcessor(); ~ReviCompDSAudioProcessor() override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;
    juce::AudioProcessorValueTreeState& getValueTreeState() { return apvts; }
    float getCurrentGRdB() const { return currentGRdB.load(); }
    rcds::ParameterSnapshot captureParameterSnapshot();
    void applyParameterSnapshot (const rcds::ParameterSnapshot& snapshot);
    int getActiveABSlot() const { return activeABSlot; }
    void setActiveABSlot (int slot);
    void copyABSlotAToB();
    const rcds::ParameterSnapshot& getABSlot (int slot) const { return slot == 1 ? abSlotB : abSlotA; }
    juce::StringArray getUserPresetNames() const { return rcds::listUserPresetNames(); }
    bool userPresetExists (const juce::String& name) const { return rcds::userPresetExists (name); }
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    // GUI preset-menu re-selection: choosing the factory preset that
    // is already current changes no parameter value, so the
    // processBlock change poll would never re-apply it. The editor
    // calls this right after setting the preset parameter from the
    // menu; the next processBlock then applies that preset once.
    void requestPresetReapply (int index) { pendingPresetReapply.store (index); }
    bool deleteUserPreset (const juce::String& name) { return rcds::deleteUserPreset (name); }
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    static constexpr const char* bypassParameterID = "bypass";
    static constexpr const char* inputParameterID = "input";
    static constexpr const char* attackParameterID = "attack";
    static constexpr const char* releaseParameterID = "release";
    static constexpr const char* ratioParameterID = "ratio";
    static constexpr const char* aggressiveParameterID = "british";
    static constexpr const char* distParameterID = "dist";
    static constexpr const char* audioHPParameterID = "audioHP";
    static constexpr const char* bandEmphasisParameterID = "bandEmphasis";
    static constexpr const char* mixParameterID = "mix";
    static constexpr const char* outputParameterID = "output";
    static constexpr const char* presetParameterID = "preset";
    static const juce::StringArray& factoryPresetNames();
private:
    void applyPresetIfChanged();
    void setParameterValue (const char* parameterID, float plainValue);
    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float>* bypassParameter=nullptr; std::atomic<float>* inputParameter=nullptr;
    std::atomic<float>* attackParameter=nullptr; std::atomic<float>* releaseParameter=nullptr;
    std::atomic<float>* ratioParameter=nullptr; std::atomic<float>* aggressiveParameter=nullptr;
    std::atomic<float>* distParameter=nullptr; std::atomic<float>* audioHPParameter=nullptr;
    std::atomic<float>* bandEmphasisParameter=nullptr; std::atomic<float>* mixParameter=nullptr;
    std::atomic<float>* outputParameter=nullptr; std::atomic<float>* presetParameter=nullptr;
    int lastPreset=-1;
    std::atomic<int> pendingPresetReapply { -1 };
    rcds::ParameterSnapshot abSlotA, abSlotB; int activeABSlot=0;
    double currentSampleRate=44100.0;
    rcds::DetectorEnvelope envelope; rcds::DetectorShaper detectorShaper;
    std::atomic<float> currentGRdB{0.0f}; float meterGR=0.0f;
    juce::dsp::Oversampling<float> oversampling { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true };
    juce::AudioBuffer<float> wetBuffer;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedInput, smoothedOutput, smoothedMix, smoothedBypassGain;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReviCompDSAudioProcessor)
};
