#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Synth.h"

class KhxProcessor : public juce::AudioProcessor {
public:
    KhxProcessor();
    void prepareToPlay(double sr, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "KHIMAXX"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& d) override;
    void setStateInformation(const void* d, int n) override;

    void setUiState(const juce::String& json);   // full UI state as JSON (message thread)
    juce::String getUiState() const;
    void uiNote(int note, float vel, bool on);   // on-screen keyboard

private:
    khx::Engine engine;
    juce::MidiMessageCollector collector;
    juce::SpinLock lock;
    juce::String uiJson;
    int lastIndex = -2;
    float trim = 1.f;
    double rate = 44100.0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KhxProcessor)
};
