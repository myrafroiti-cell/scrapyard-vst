#pragma once
#include "../dsp/ScrapyardEngine.h"
#include "Parameters.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>

/** JUCE wrapper around scrap::ScrapyardEngine.
    - MIDI notes 36..43 (C1..G1 in Live) play the 8 pads, note 44 (G#1) fires the voice granulator.
    - The step sequencer follows the host: tempo and song position are read every block,
      so it locks to Live's beat grid, tempo changes and loop jumps.
    - With "Run" on, the sequencer also plays while the host is stopped, at the host tempo. */
class ScrapyardProcessor : public juce::AudioProcessor
{
public:
    static constexpr int firstNote = 36;

    ScrapyardProcessor();
    ~ScrapyardProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- editor API (message thread) ---------------------------------------
    juce::AudioProcessorValueTreeState apvts;
    scrap::Pattern& pattern() noexcept { return engine.pattern(); }
    int currentStep() const noexcept { return engine.currentStep(); }
    uint32_t hitCount (int i) const noexcept { return engine.hitCount (i); }

    void hitFromEditor (int index, float velocity = 0.9f) noexcept;
    void dice();
    void chopVoice();
    void clearPattern() { engine.pattern().clear(); }
    void loadKit (scrap::Kit kit);

    bool loadVoiceFile (const juce::File& file);
    const std::vector<float>& displayVoice() const noexcept { return voiceForDisplay; }
    juce::String voiceName() const { return voiceLabel; }
    int voiceVersion() const noexcept { return voiceChanges; }

    double hostTempo() const noexcept { return uiTempo.load(); }
    bool hostPlaying() const noexcept { return uiHostPlaying.load(); }

private:
    void readParams();
    void updateTransport (int numSamples);
    void pushVoice();
    std::vector<float> resampledVoice (double targetRate) const;
    void setParam (const juce::String& id, float plainValue);

    scrap::ScrapyardEngine engine;
    scrap::EngineParams ep;
    scrap::Random uiRng { 0x5EEDu };
    double sampleRate = 48000.0;

    // transport
    bool wasRunning = false;
    double internalPhase = 0.0;
    double lastTempo = 120.0;
    scrap::Transport transport;
    std::atomic<double> uiTempo { 120.0 };
    std::atomic<bool> uiHostPlaying { false };

    // hits from the editor
    std::array<std::atomic<float>, scrap::numPads + 1> editorHits {};

    // voice buffer hand-over to the audio thread
    juce::SpinLock voiceLock;
    std::unique_ptr<std::vector<float>> pendingVoice;
    bool voicePending = false;
    std::vector<float> sourceVoice;   // as loaded, at sourceRate (message thread)
    double sourceRate = 48000.0;
    std::vector<float> voiceForDisplay;
    juce::String voiceLabel { "Placeholder voice (synthetic babble). Load or drop your own recording." };
    juce::String voicePath;
    int voiceChanges = 0;

    juce::AudioFormatManager formats;

    // cached parameter pointers
    std::vector<std::pair<std::atomic<float>*, double*>> doubleParams;
    std::atomic<float>* grainCloud = nullptr;
    std::atomic<float>* grooveParam = nullptr;
    std::atomic<float>* runParam = nullptr;
    std::array<std::atomic<float>*, scrap::numPads> materialParams {};
    std::array<std::atomic<float>*, scrap::numPads + 1> soloParams {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScrapyardProcessor)
};
