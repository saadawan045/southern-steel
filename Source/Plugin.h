#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "Presets.h"

class SteelProcessor : public juce::AudioProcessor
{
public:
    SteelProcessor();
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); conv.reset(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Southern Steel"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.2; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    void applyPreset (int);
    int album() const { return (int) state.state.getProperty ("album", 4); }
    bool loadIr (const juce::File&);
    juce::String irName() const { return juce::File (state.state.getProperty ("ir", "").toString()).getFileNameWithoutExtension(); }

    juce::AudioProcessorValueTreeState state;
    std::atomic<float> inPeak { 0 }, outPeak { 0 };
private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    std::array<std::atomic<float>*, numP> raw {};
    Engine engine; juce::dsp::Convolution conv; std::atomic<bool> irReady { false };
    std::vector<float> mono, l, r; int maxBlock = 512;
};
