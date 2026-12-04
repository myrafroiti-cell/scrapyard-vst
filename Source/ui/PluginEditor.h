#pragma once
#include "../plugin/PluginProcessor.h"
#include "Components.h"
#include "ScrapLookAndFeel.h"

class ScrapyardEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ScrapyardEditor (ScrapyardProcessor&);
    ~ScrapyardEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshPadText();
    void layoutKnobs (std::vector<std::unique_ptr<scrap::ui::Knob>>& knobs, juce::Rectangle<int> area, int perRow);

    ScrapyardProcessor& proc;
    scrap::ui::ScrapLookAndFeel lnf;

    juce::TextButton runButton { "Run" }, diceButton { "Dice beat" }, clearButton { "Clear grid" };
    juce::TextButton kitButtons[3] { juce::TextButton ("Scrapyard"), juce::TextButton ("Drum & Bass"), juce::TextButton ("Half-time") };
    juce::Label syncLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> runAttachment;

    scrap::ui::PadButton pads[scrap::numPads + 1];
    juce::TextButton soloButtons[scrap::numPads + 1];
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> soloAttachments[scrap::numPads + 1];
    juce::ComboBox materialBoxes[scrap::numPads];
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> materialAttachments[scrap::numPads];

    scrap::ui::StepGrid grid;
    scrap::ui::WaveformView wave;
    juce::TextButton loadButton { "Load voice file" }, chopButton { "Chop voice" };
    std::unique_ptr<juce::FileChooser> chooser;

    std::vector<std::unique_ptr<scrap::ui::Knob>> soundKnobs, voiceKnobs, beatKnobs;
    std::unique_ptr<scrap::ui::Knob> voiceVolume;

    juce::Rectangle<int> soundArea, voiceArea, beatArea;
    uint32_t lastHits[scrap::numPads + 1] {};
    int lastVoiceVersion = -1;
    int materialSig = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScrapyardEditor)
};
