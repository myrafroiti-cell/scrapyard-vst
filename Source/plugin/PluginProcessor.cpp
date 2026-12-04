#include "PluginProcessor.h"
#include "../dsp/Babble.h"
#include "../ui/PluginEditor.h"

using namespace scrap;

ScrapyardProcessor::ScrapyardProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SCRAPYARD", params::createLayout())
{
    formats.registerBasicFormats();

    auto raw = [this] (const juce::String& id) { return apvts.getRawParameterValue (id); };
    doubleParams = {
        { raw ("timbre"), &ep.timbre }, { raw ("decay"), &ep.decay },   { raw ("pitch"), &ep.pitch },
        { raw ("drive"), &ep.drive },   { raw ("rust"), &ep.rust },     { raw ("space"), &ep.space },
        { raw ("chaos"), &ep.chaos },   { raw ("volume"), &ep.volume }, { raw ("density"), &ep.density },
        { raw ("mutate"), &ep.mutate }, { raw ("gdens"), &ep.voiceDensity },
        { raw ("gsize"), &ep.grain.sizeMs }, { raw ("gpitch"), &ep.grain.pitch }, { raw ("gspray"), &ep.grain.spray },
        { raw ("grev"), &ep.grain.reverse }, { raw ("gscan"), &ep.grain.scan },   { raw ("glevel"), &ep.voiceLevel } };
    grainCloud = raw ("gcloud");
    grooveParam = raw (params::groove);
    runParam = raw (params::run);
    for (int i = 0; i < numPads; ++i) materialParams[(size_t) i] = raw (params::materialId (i));
    for (int i = 0; i <= numPads; ++i) soloParams[(size_t) i] = raw (params::soloId (i));

    voiceForDisplay = makeBabble (48000.0);
    readParams();
    dice();
}

bool ScrapyardProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void ScrapyardProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr;
    {
        const juce::SpinLock::ScopedLockType lock (voiceLock);
        engine.granulator().buffer() = sourceVoice.empty() ? makeBabble (sr) : resampledVoice (sr);
        pendingVoice.reset();
        voicePending = false;
    }
    engine.prepare (sr);
    wasRunning = false;
}

void ScrapyardProcessor::readParams()
{
    for (auto& [p, target] : doubleParams) *target = p->load();
    ep.grain.cloud = (int) std::lround (grainCloud->load());
    ep.groove = (int) std::lround (grooveParam->load());
    for (int i = 0; i < numPads; ++i) ep.material[(size_t) i] = (int) std::lround (materialParams[(size_t) i]->load());
    for (int i = 0; i <= numPads; ++i) ep.solo[(size_t) i] = soloParams[(size_t) i]->load() > 0.5f;
}

// ---- tempo sync ---------------------------------------------------------------
// One pattern = 16 sixteenth notes = 4 quarter-note beats. When the host is playing,
// the bar phase is taken straight from its song position (PPQ) every block, so the
// pattern always sits on the host's grid and follows tempo changes, loops and jumps.
void ScrapyardProcessor::updateTransport (int numSamples)
{
    bool hostIsPlaying = false;
    juce::Optional<double> ppq;

    if (auto* head = getPlayHead())
    {
        if (auto pos = head->getPosition())
        {
            if (auto bpm = pos->getBpm(); bpm && *bpm > 0) lastTempo = *bpm;
            hostIsPlaying = pos->getIsPlaying();
            ppq = pos->getPpqPosition();
        }
    }

    const double perSample = lastTempo / 60.0 / 4.0 / sampleRate;
    transport.phasePerSample = perSample;

    if (hostIsPlaying && ppq)
    {
        double phase = std::fmod (*ppq / 4.0, 1.0);
        if (phase < 0) phase += 1.0;
        transport.running = true;
        transport.barPhase = phase;
        internalPhase = phase;
    }
    else if (runParam->load() > 0.5f)
    {
        if (! wasRunning) internalPhase = 0;
        transport.running = true;
        transport.barPhase = internalPhase;
        internalPhase = std::fmod (internalPhase + perSample * numSamples, 1.0);
    }
    else
    {
        transport.running = false;
    }

    if (transport.running && ! wasRunning)
        engine.restartSequence();
    wasRunning = transport.running;

    uiTempo.store (lastTempo);
    uiHostPlaying.store (hostIsPlaying);
}

void ScrapyardProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();

    // pick up a newly loaded voice (never blocks; tries again next block if busy)
    {
        const juce::SpinLock::ScopedTryLockType lock (voiceLock);
        if (lock.isLocked() && voicePending && pendingVoice)
        {
            std::swap (engine.granulator().buffer(), *pendingVoice); // old buffer is freed on the message thread
            voicePending = false;
        }
    }

    readParams();
    updateTransport (n);

    for (int i = 0; i <= numPads; ++i)
        if (const float v = editorHits[(size_t) i].exchange (0.0f); v > 0)
            engine.trigger (i, v);

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : L;

    // render in slices between MIDI events so hits land on the exact sample
    int cursor = 0;
    Transport t = transport;
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (! msg.isNoteOn()) continue;
        const int index = msg.getNoteNumber() - firstNote;
        if (index < 0 || index > numPads) continue;

        const int at = juce::jlimit (0, n, meta.samplePosition);
        if (at > cursor)
        {
            t.barPhase = engine.render (L + cursor, R + cursor, at - cursor, ep, t);
            cursor = at;
        }
        engine.trigger (index, msg.getFloatVelocity());
    }
    if (cursor < n)
        engine.render (L + cursor, R + cursor, n - cursor, ep, t);

    for (int ch = 2; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, n);
}

// ---- editor actions ---------------------------------------------------------
void ScrapyardProcessor::hitFromEditor (int index, float velocity) noexcept
{
    if (index >= 0 && index <= numPads)
        editorHits[(size_t) index].store (velocity);
}

void ScrapyardProcessor::dice()
{
    readParams();
    engine.pattern().dice (ep.density, ep.groove, ep.voiceDensity, uiRng);
}

void ScrapyardProcessor::chopVoice()
{
    engine.pattern().diceVoice (apvts.getRawParameterValue ("gdens")->load(), uiRng);
}

void ScrapyardProcessor::setParam (const juce::String& id, float plainValue)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
}

void ScrapyardProcessor::loadKit (Kit kit)
{
    const auto& mats = kitMaterials (kit);
    for (int i = 0; i < numPads; ++i)
        setParam (params::materialId (i), (float) mats[(size_t) i]);
    setParam (params::groove, (float) (int) kit);
    dice();
}

// ---- voice loading ------------------------------------------------------------
bool ScrapyardProcessor::loadVoiceFile (const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples < 256)
        return false;

    const int len = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 20.0));
    const int chans = (int) reader->numChannels;
    juce::AudioBuffer<float> tmp (chans, len);
    reader->read (&tmp, 0, len, 0, true, true);

    std::vector<float> mono ((size_t) len, 0.0f);
    for (int c = 0; c < chans; ++c)
    {
        const float* d = tmp.getReadPointer (c);
        for (int i = 0; i < len; ++i) mono[(size_t) i] += d[i] / (float) chans;
    }
    float peak = 0;
    for (float v : mono) peak = std::max (peak, std::abs (v));
    if (peak > 0.0001f)
        for (auto& v : mono) v *= 0.9f / peak;

    sourceVoice = std::move (mono);
    sourceRate = reader->sampleRate;
    voicePath = file.getFullPathName();
    voiceLabel = file.getFileName() + juce::String::fromUTF8 ("  \xc2\xb7  ") + juce::String (len / sourceRate, 1) + " s";
    pushVoice();
    return true;
}

std::vector<float> ScrapyardProcessor::resampledVoice (double targetRate) const
{
    if (sourceVoice.empty()) return {};
    if (std::abs (sourceRate - targetRate) < 0.5) return sourceVoice;

    const double ratio = sourceRate / targetRate;
    const auto outLen = (size_t) std::max (1.0, std::floor ((double) sourceVoice.size() / ratio));
    std::vector<float> out (outLen);
    for (size_t i = 0; i < outLen; ++i)
    {
        const double pos = (double) i * ratio;
        const auto i0 = (size_t) pos;
        const auto i1 = std::min (i0 + 1, sourceVoice.size() - 1);
        const float f = (float) (pos - (double) i0);
        out[i] = sourceVoice[i0] * (1.0f - f) + sourceVoice[i1] * f;
    }
    return out;
}

void ScrapyardProcessor::pushVoice()
{
    auto fresh = std::make_unique<std::vector<float>> (resampledVoice (sampleRate));
    voiceForDisplay = *fresh;
    {
        const juce::SpinLock::ScopedLockType lock (voiceLock);
        std::swap (pendingVoice, fresh); // previous pending (or the swapped-out old buffer) dies below
        voicePending = true;
    }
    ++voiceChanges;
}

// ---- state ------------------------------------------------------------------
void ScrapyardProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    juce::ValueTree pat ("PATTERN");
    juce::StringArray pads, voice;
    auto& p = engine.pattern();
    for (int s = 0; s < Pattern::steps; ++s)
    {
        for (int q = 0; q < numPads; ++q) pads.add (juce::String (p.pad (s, q), 3));
        voice.add (juce::String (p.voice (s), 3));
        voice.add (juce::String (p.voiceStart (s), 3));
    }
    pat.setProperty ("pads", pads.joinIntoString (" "), nullptr);
    pat.setProperty ("voice", voice.joinIntoString (" "), nullptr);
    pat.setProperty ("voicePath", voicePath, nullptr);
    state.removeChild (state.getChildWithName ("PATTERN"), nullptr);
    state.appendChild (pat, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void ScrapyardProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr) return;
    auto state = juce::ValueTree::fromXml (*xml);
    if (! state.hasType (apvts.state.getType())) return;

    const auto pat = state.getChildWithName ("PATTERN");
    apvts.replaceState (state);

    if (pat.isValid())
    {
        juce::StringArray pads, voice;
        pads.addTokens (pat["pads"].toString(), " ", "");
        voice.addTokens (pat["voice"].toString(), " ", "");
        auto& p = engine.pattern();
        if (pads.size() == Pattern::steps * numPads)
            for (int s = 0; s < Pattern::steps; ++s)
                for (int q = 0; q < numPads; ++q)
                    p.setPad (s, q, pads[s * numPads + q].getFloatValue());
        if (voice.size() == Pattern::steps * 2)
            for (int s = 0; s < Pattern::steps; ++s)
                p.setVoice (s, voice[s * 2].getFloatValue(), voice[s * 2 + 1].getFloatValue());

        const juce::File f (pat["voicePath"].toString());
        if (pat["voicePath"].toString().isNotEmpty() && f.existsAsFile())
            loadVoiceFile (f);
    }
}

juce::AudioProcessorEditor* ScrapyardProcessor::createEditor()
{
    return new ScrapyardEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ScrapyardProcessor();
}
