#pragma once

#include "ClockEngine.h"
#include <juce_audio_utils/juce_audio_utils.h>

class JapanTimeProcessor final : public juce::AudioProcessor
{
public:
    JapanTimeProcessor();

    void prepareToPlay (double sampleRate, int maximumBlockSize) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;
    bool supportsDoublePrecisionProcessing() const override { return true; }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Japan Time"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    juce::AudioProcessorParameter* getBypassParameter() const override { return parameters.getParameter ("bypass"); }

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    /** The word clock index (0..5) that matches the session's sample rate. */
    int sessionRateIndex() const noexcept { return sessionIndex.load(); }
    /** The word clock index in use: the chosen one, or the session's when following it. */
    int activeRateIndex() const noexcept;

    /** Two complete settings to compare. The host saves both. */
    void selectSlot (int slot);
    void copyToOtherSlot();
    /** Returns every setting in the active slot to its default: the closest estimate of a 701 clocking an interface. */
    void initialise();
    int activeSlot() const noexcept { return slot; }

    /** RMS of what the plugin adds, and the output peak, both in dBFS. */
    float addedLevel() const noexcept { return addedDb.load(); }
    float outputPeak() const noexcept { return peakDb.load(); }

    juce::AudioProcessorValueTreeState parameters;

private:
    template <typename Sample> void render (juce::AudioBuffer<Sample>&, bool forceBypass);
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    struct Group { jt::ClockEngine engine; int left = 0, right = -1; };
    std::vector<std::unique_ptr<Group>> groups;
    std::atomic<int> sessionIndex { 1 };

    int slot = 0;
    juce::ValueTree otherSlot;

    int64_t expectedPosition = -1;
    bool wasPlaying = false;
    double addedPower = 0.0, peakHold = 0.0;
    std::atomic<float> addedDb { -200.0f }, peakDb { -200.0f };

    std::atomic<float>* bypass = nullptr;
    std::atomic<float>* distribution = nullptr;
    std::atomic<float>* wordClock = nullptr;
    std::atomic<float>* depth = nullptr;
    std::atomic<float>* noise = nullptr;
    std::atomic<float>* output = nullptr;
    std::atomic<float>* delta = nullptr;
    std::atomic<float>* weight = nullptr;
    std::atomic<float>* focus = nullptr;
    std::atomic<float>* air = nullptr;
    std::atomic<float>* share = nullptr;
    std::atomic<float>* clockDelta = nullptr;
    std::atomic<float>* voicing = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (JapanTimeProcessor)
};
