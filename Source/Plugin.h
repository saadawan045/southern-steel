#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Match.h"
#include "Presets.h"

class SteelProcessor : public juce::AudioProcessor, private juce::Timer, private juce::Thread
{
public:
    SteelProcessor();
    ~SteelProcessor() override { stopThread (4000); }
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
    double getTailLengthSeconds() const override { return 3.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    void applyPreset (int);
    int album() const { return juce::jlimit (0, (int) presets().size() - 1, (int) state.state.getProperty ("album", 4)); }
    bool loadIr (const juce::File&);
    juce::String irName() const { return juce::File (state.state.getProperty ("ir", "").toString()).getFileNameWithoutExtension(); }

    int blockAt (int slot) const { return slotOf (order.load(), slot); }
    void moveBlock (int from, int to);

    // Record matching. A song or clip is matched at once from typical playing, and "learning" refines it with your own.
    // A match is remembered for its album on this computer, so picking that album brings it back.
    bool loadReference (const juce::File&);
    void matchTo (const SongBalance&, const juce::String& name);
    static juce::File& libraryFile();
    bool albumHasMatch (int) const;
    void forgetMatch();
    void startLearning();
    void cancelLearning() { stopTimer(); engine.capturePos = -1; learning = false; }
    bool finishLearning();
    void useAlbumCurve();
    bool hasReference() const { return refReady; }
    bool isLearning() const { return learning; }
    float learnProgress() const { return engine.capture.empty() ? 0.0f : juce::jlimit (0.0f, 1.0f, (float) engine.capturePos.load() / (float) engine.capture.size()); }
    juce::String matchName() const { return state.state.getProperty ("matchName", "").toString(); }
    juce::String refName; Curve curve {};
    void setCurve (const Curve&);

    juce::AudioProcessorValueTreeState state;
    std::atomic<float> inPeak { 0 }, outPeak { 0 };
    Engine engine;
private:
    void run() override { while (! threadShouldExit()) { if (! isNonRealtime() && engine.hum.due()) hunt(); wait (60); } }
    void hunt() { engine.hum.analyse (raw[gateThr]->load(), raw[humMode]->load() > 1.5f); }
    void timerCallback() override { if (engine.capturePos.load() >= (int) engine.capture.size()) finishLearning(); }
    void setOrder (unsigned long long);
    void useFactoryCurve();
    void keepMatch (const Curve&, const juce::String&);
    juce::ValueTree library; void loadLibrary();
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    std::array<std::atomic<float>*, numP> raw {};
    std::atomic<unsigned long long> order { packOrder (kDefaultOrder) };
    juce::dsp::Convolution conv { juce::dsp::Convolution::NonUniform { 256 } }; std::atomic<bool> irReady { false };
    Curve ref {}; bool refReady = false, learning = false;
    std::vector<float> mono, l, r; int maxBlock = 512; double rate = 48000;
};
