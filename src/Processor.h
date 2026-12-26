#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "FlipEngine.h"
#include "kit/Kit.h"

/** What the window draws and the player plays: one finished render. */
struct Shown { mf::Result r; mf::Stereo solo, src; mf::Params p; std::vector<float> mono, srcMono; juce::String name; double srcSeconds = 0; int soloBand = -1; };

class FlipProcessor : public juce::AudioProcessor, private juce::Thread
{
public:
    FlipProcessor(); ~FlipProcessor() override;
    void prepareToPlay(double, int) override; void releaseResources() override {} void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported(const BusesLayout& l) const override { const auto o = l.getMainOutputChannelSet(); return (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono()) && l.getMainInputChannelSet() == o; }
    juce::AudioProcessorEditor* createEditor() override; bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Meow Flipper"; }
    bool acceptsMidi() const override { return false; } bool producesMidi() const override { return false; } double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; } int getCurrentProgram() override { return 0; } void setCurrentProgram(int) override {} const juce::String getProgramName(int) override { return "Default"; } void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override; void setStateInformation(const void*, int) override;

    // the sound
    static const juce::StringArray& testNames(); void useTest(int); int testIndex() const { return test.load(); }      // -1: your own sound
    juce::String loadFile(const juce::File&);                                                                             // empty when it worked, else what went wrong
    static juce::AudioFormatManager& formats();
    enum Cap { Idle, Waiting, Recording }; void toggleCapture(); Cap captureState() const { return (Cap) cap.load(); } double captured() const { return capLen.load() / rate.load(); } void finishCapture();      // finishCapture: from the window, moves a finished recording in
    // the pitch line
    std::vector<mf::Point> env() const { const juce::ScopedLock l(dataLock); return line; } void setEnv(std::vector<mf::Point>); static bool validEnv(const std::vector<mf::Point>&);
    // player
    void play(bool); bool playing() const { return wantPlay.load(); } void seek(double seconds) { seekTo = seconds; } double position() const { return pos.load(); } void listenToSource(bool b) { source = b; } bool sourceOn() const { return source.load(); }
    std::atomic<int> solo { -1 }; std::atomic<float> peakIn { 0 }, peakOut { 0 };
    std::shared_ptr<const Shown> shown() const { const juce::ScopedLock l(shownLock); return current; } bool waitForRender(int ms);
    double hostBpm() const { return bpm.load(); } double sampleRate() const { return rate.load(); }
    juce::File writeWav(); static juce::File renders(); mf::Params params() const;

    juce::AudioProcessorValueTreeState apvts; kit::Presets presets; static const juce::StringArray& keys();
private:
    void run() override; static juce::AudioProcessorValueTreeState::ParameterLayout layout(); juce::var extra() const; void setExtra(const juce::var&); void setSource(mf::Stereo, double, juce::String);
    juce::CriticalSection dataLock, shownLock; mf::Stereo src; double srcRate = 44100; juce::String srcName; std::vector<mf::Point> line { { 0, 0 }, { 1, 0 } }; std::atomic<int> test { 0 }, version { 1 }; std::atomic<int> done { 0 };
    std::shared_ptr<const Shown> current; juce::SpinLock slot; std::shared_ptr<const Shown> waiting, live, old; std::atomic<bool> fresh { false };      // audio side: only pointers change hands, the worker frees
    std::atomic<double> bpm { 128 }, rate { 44100 }, pos { 0 }, seekTo { -1 }; std::atomic<bool> wantPlay { false }, source { false }; double at = 0; float gain = 0; bool playSource = false;
    std::atomic<int> cap { 0 }; std::atomic<int> capLen { 0 }; std::atomic<bool> capDone { false }; mf::Stereo rec; int quiet = 0;
    std::vector<std::atomic<float>*> raw;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FlipProcessor)
};
