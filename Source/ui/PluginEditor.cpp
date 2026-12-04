#include "PluginEditor.h"

using namespace scrap;
using namespace scrap::ui;

static juce::String percent (double v) { return juce::String (juce::roundToInt (v * 100)) + "%"; }
static juce::String semis (double v)   { const int s = juce::roundToInt (v); return (s > 0 ? "+" : "") + juce::String (s) + " st"; }

static std::function<juce::String (double)> formatFor (const juce::String& id)
{
    if (id == "pitch" || id == "gpitch") return semis;
    if (id == "gsize") return [] (double v) { return juce::String (juce::roundToInt (v)) + " ms"; };
    if (id == "gcloud") return [] (double v) { return juce::String (juce::roundToInt (v)) + " grains"; };
    return percent;
}

ScrapyardEditor::ScrapyardEditor (ScrapyardProcessor& p)
    : AudioProcessorEditor (p), proc (p), grid (p.pattern()), wave (p.pattern())
{
    setLookAndFeel (&lnf);

    // ---- transport -------------------------------------------------------
    runButton.setClickingTogglesState (true);
    runButton.setTooltip ("Keep the pattern playing at the host tempo while the host is stopped");
    runAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, params::run, runButton);
    addAndMakeVisible (runButton);

    diceButton.onClick = [this] { proc.dice(); grid.repaint(); wave.repaint(); };
    addAndMakeVisible (diceButton);

    for (int k = 0; k < 3; ++k)
    {
        kitButtons[k].onClick = [this, k] { proc.loadKit ((Kit) k); refreshPadText(); grid.repaint(); wave.repaint(); };
        addAndMakeVisible (kitButtons[k]);
    }

    syncLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    syncLabel.setColour (juce::Label::textColourId, colours::mute);
    syncLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (syncLabel);

    // ---- pads --------------------------------------------------------------
    const auto names = params::materialNames();
    for (int i = 0; i <= numPads; ++i)
    {
        pads[i].onHit = [this, i] { proc.hitFromEditor (i); };
        addAndMakeVisible (pads[i]);

        soloButtons[i].setButtonText ("S");
        soloButtons[i].setClickingTogglesState (true);
        soloButtons[i].setColour (juce::TextButton::buttonOnColourId, colours::solo);
        soloButtons[i].setColour (juce::TextButton::buttonColourId, juce::Colours::black.withAlpha (0.3f));
        soloButtons[i].setTitle (i == numPads ? "Solo voice" : "Solo pad " + juce::String (i + 1));
        soloAttachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, params::soloId (i), soloButtons[i]);
        addAndMakeVisible (soloButtons[i]);

        if (i < numPads)
        {
            materialBoxes[i].addItemList (names, 1);
            materialBoxes[i].setTitle ("Sound for pad " + juce::String (i + 1));
            materialAttachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, params::materialId (i), materialBoxes[i]);
            materialBoxes[i].onChange = [this, i] { refreshPadText(); proc.hitFromEditor (i); };
            addAndMakeVisible (materialBoxes[i]);
        }
    }
    pads[numPads].setText ("Voice", "grain burst", juce::MidiMessage::getMidiNoteName (ScrapyardProcessor::firstNote + numPads, true, true, 3));

    // ---- grid + voice ------------------------------------------------------
    grid.rowName = [this] (int row) -> juce::String {
        if (row == numPads) return "Voice";
        const int m = (int) proc.apvts.getRawParameterValue (params::materialId (row))->load();
        return materials()[(size_t) juce::jlimit (0, numMaterials - 1, m)].name;
    };
    addAndMakeVisible (grid);

    wave.onFileDropped = [this] (const juce::File& f) {
        if (! proc.loadVoiceFile (f))
            wave.setVoice (proc.displayVoice(), "Could not read that file. Try WAV, AIFF, FLAC, MP3 or OGG.");
    };
    addAndMakeVisible (wave);

    loadButton.onClick = [this] {
        chooser = std::make_unique<juce::FileChooser> ("Load a voice recording", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.m4a");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc) {
                                  const auto f = fc.getResult();
                                  if (f.existsAsFile() && ! proc.loadVoiceFile (f))
                                      wave.setVoice (proc.displayVoice(), "Could not read that file. Try WAV, AIFF, FLAC, MP3 or OGG.");
                              });
    };
    addAndMakeVisible (loadButton);
    chopButton.onClick = [this] { proc.chopVoice(); grid.repaint(); wave.repaint(); };
    addAndMakeVisible (chopButton);

    clearButton.onClick = [this] { proc.clearPattern(); grid.repaint(); wave.repaint(); };
    addAndMakeVisible (clearButton);

    // ---- knobs -------------------------------------------------------------
    auto make = [this] (const params::KnobDef& d) {
        auto k = std::make_unique<Knob> (proc.apvts, d.id, d.label, formatFor (d.id));
        addAndMakeVisible (*k);
        return k;
    };
    for (auto& d : params::soundKnobs()) soundKnobs.push_back (make (d));
    for (auto& d : params::voiceKnobs())
    {
        if (juce::String (d.id) == "glevel") voiceVolume = make (d);
        else voiceKnobs.push_back (make (d));
    }
    for (auto& d : params::beatKnobs()) beatKnobs.push_back (make (d));

    refreshPadText();
    setSize (1140, 900);
    timerCallback();
    startTimerHz (30);
}

ScrapyardEditor::~ScrapyardEditor()
{
    setLookAndFeel (nullptr);
}

void ScrapyardEditor::refreshPadText()
{
    for (int i = 0; i < numPads; ++i)
    {
        const int m = juce::jlimit (0, numMaterials - 1, (int) proc.apvts.getRawParameterValue (params::materialId (i))->load());
        const auto& mat = materials()[(size_t) m];
        pads[i].setText (mat.name, mat.description, juce::MidiMessage::getMidiNoteName (ScrapyardProcessor::firstNote + i, true, true, 3));
    }
    grid.repaint();
}

void ScrapyardEditor::timerCallback()
{
    // pad flashes from MIDI and the sequencer
    for (int i = 0; i <= numPads; ++i)
    {
        const auto h = proc.hitCount (i);
        if (h != lastHits[i]) { lastHits[i] = h; pads[i].flash(); }
        pads[i].tick();
    }

    // dim pads that are not soloed
    bool anySolo = false;
    for (auto& b : soloButtons) anySolo = anySolo || b.getToggleState();
    for (int i = 0; i <= numPads; ++i) pads[i].setDimmed (anySolo && ! soloButtons[i].getToggleState());

    grid.setPlayStep (proc.currentStep());

    const int groove = (int) proc.apvts.getRawParameterValue (params::groove)->load();
    for (int k = 0; k < 3; ++k) kitButtons[k].setToggleState (k == groove, juce::dontSendNotification);

    // tempo-sync status
    const auto bpm = juce::String (proc.hostTempo(), 1) + " BPM";
    syncLabel.setText (proc.hostPlaying() ? juce::String::fromUTF8 ("Synced to host  \xc2\xb7  ") + bpm
                                          : (runButton.getToggleState() ? juce::String::fromUTF8 ("Free-running at host tempo  \xc2\xb7  ") + bpm
                                                                        : juce::String::fromUTF8 ("Host stopped  \xc2\xb7  ") + bpm),
                       juce::dontSendNotification);

    if (proc.voiceVersion() != lastVoiceVersion)
    {
        lastVoiceVersion = proc.voiceVersion();
        wave.setVoice (proc.displayVoice(), proc.voiceName());
    }
    wave.setScan (proc.apvts.getRawParameterValue ("gscan")->load());

    // material changes made from the host (automation, presets)
    int s = 0;
    for (int i = 0; i < numPads; ++i) s = s * 31 + (int) proc.apvts.getRawParameterValue (params::materialId (i))->load();
    if (s != materialSig) { materialSig = s; refreshPadText(); }
}

void ScrapyardEditor::paint (juce::Graphics& g)
{
    g.fillAll (colours::bg);
    auto plate = getLocalBounds().reduced (14).toFloat();
    g.setColour (colours::panel);
    g.fillRoundedRectangle (plate, 6);
    g.setColour (colours::line);
    g.drawRoundedRectangle (plate, 6, 1);
    for (auto x : { plate.getX() + 13, plate.getRight() - 13 })
    {
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.5f), x - 2, plate.getY() + 11,
                                                 juce::Colours::black.withAlpha (0.4f), x + 4, plate.getY() + 17, true));
        g.fillEllipse (x - 4, plate.getY() + 9, 8, 8);
    }

    // title
    g.setFont (juce::FontOptions (48.0f, juce::Font::bold));
    g.setColour (colours::ink);
    g.drawText ("SCRAP", 40, 26, 160, 54, juce::Justification::centredLeft);
    g.setColour (colours::accent);
    g.drawText ("YARD", 40 + juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), "SCRAP"), 26, 160, 54, juce::Justification::centredLeft);
    g.setColour (colours::mute);
    g.setFont (juce::FontOptions (14.0f));
    g.drawText ("Steel, concrete, stone and your own voice, chopped into grains.", 40, 78, 520, 20, juce::Justification::centredLeft);

    // bank headings
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.setColour (colours::mute);
    g.drawText ("SOUND", soundArea.getX(), soundArea.getY() - 22, 200, 18, juce::Justification::centredLeft);
    g.drawText ("VOICE GRANULATOR", voiceArea.getX(), voiceArea.getY() - 22, 200, 18, juce::Justification::centredLeft);
    g.drawText ("BEAT", beatArea.getX(), beatArea.getY() - 22, 200, 18, juce::Justification::centredLeft);

    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("MIDI C1-G1 plays the pads, G#1 fires the voice. The grid follows the host's tempo and song position.",
                40, getHeight() - 42, getWidth() - 80, 18, juce::Justification::centredLeft);
}

void ScrapyardEditor::layoutKnobs (std::vector<std::unique_ptr<Knob>>& knobs, juce::Rectangle<int> area, int perRow)
{
    const int w = area.getWidth() / perRow, h = 88;
    for (size_t i = 0; i < knobs.size(); ++i)
        knobs[i]->setBounds (area.getX() + (int) (i % (size_t) perRow) * w, area.getY() + (int) (i / (size_t) perRow) * h, w, h);
}

void ScrapyardEditor::resized()
{
    auto r = getLocalBounds().reduced (40, 26);

    // header
    auto header = r.removeFromTop (78);
    auto top = header.removeFromTop (44).withTrimmedLeft (380);
    for (int k = 2; k >= 0; --k) { kitButtons[k].setBounds (top.removeFromRight (118)); top.removeFromRight (6); }
    top.removeFromRight (10);
    diceButton.setBounds (top.removeFromRight (100));
    top.removeFromRight (8);
    runButton.setBounds (top.removeFromRight (70));
    syncLabel.setBounds (header.withTrimmedLeft (380).removeFromTop (28).translated (0, 4));

    r.removeFromTop (12);

    // pads
    auto padRow = r.removeFromTop (140);
    const int gap = 10, pw = (padRow.getWidth() - gap * (numPads - 1)) / numPads;
    for (int i = 0; i < numPads; ++i)
    {
        auto col = juce::Rectangle<int> (padRow.getX() + i * (pw + gap), padRow.getY(), pw, padRow.getHeight());
        materialBoxes[i].setBounds (col.removeFromBottom (30));
        col.removeFromBottom (6);
        pads[i].setBounds (col);
        soloButtons[i].setBounds (col.getRight() - 36, col.getY() + 6, 30, 28);
    }

    r.removeFromTop (14);
    grid.setBounds (r.removeFromTop (9 * 24));
    r.removeFromTop (14);

    // voice row
    auto voice = r.removeFromTop (124);
    auto vol = voice.removeFromRight (90);
    voiceVolume->setBounds (vol);
    voice.removeFromRight (10);
    auto buttons = voice.removeFromRight (160);
    loadButton.setBounds (buttons.removeFromTop (40));
    buttons.removeFromTop (8);
    chopButton.setBounds (buttons.removeFromTop (40));
    voice.removeFromRight (10);
    auto vp = voice.removeFromRight (110);
    pads[numPads].setBounds (vp);
    soloButtons[numPads].setBounds (vp.getRight() - 36, vp.getY() + 6, 30, 28);
    voice.removeFromRight (12);
    wave.setBounds (voice);

    // knob banks
    r.removeFromTop (32);
    auto banks = r.removeFromTop (176);
    const int bw = banks.getWidth();
    soundArea = banks.removeFromLeft (bw * 40 / 100);
    banks.removeFromLeft (20);
    voiceArea = banks.removeFromLeft (bw * 34 / 100);
    banks.removeFromLeft (20);
    beatArea = banks;
    layoutKnobs (soundKnobs, soundArea, 4);
    layoutKnobs (voiceKnobs, voiceArea, 3);
    layoutKnobs (beatKnobs, beatArea.withHeight (88), 3);
    clearButton.setBounds (beatArea.getX() + 8, beatArea.getY() + 104, 120, 40);
}
