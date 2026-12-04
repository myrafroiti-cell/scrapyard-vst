#pragma once
#include "../dsp/Pattern.h"
#include "ScrapLookAndFeel.h"
#include <functional>
#include <juce_audio_processors/juce_audio_processors.h>

namespace scrap::ui
{
/** A heavy rubber pad: click to play, flashes orange on every hit. */
class PadButton : public juce::Component
{
public:
    std::function<void()> onHit;

    void setText (const juce::String& n, const juce::String& d, const juce::String& noteName)
    {
        name = n; desc = d; note = noteName;
        setTitle (name + " pad");
        repaint();
    }

    void flash() { flashUntil = juce::Time::getMillisecondCounter() + 110; repaint(); }
    void setDimmed (bool d) { if (dimmed != d) { dimmed = d; repaint(); } }
    void tick() { if (lit && juce::Time::getMillisecondCounter() > flashUntil) repaint(); }

    void mouseDown (const juce::MouseEvent&) override { if (onHit) onHit(); flash(); }

    void paint (juce::Graphics& g) override
    {
        lit = juce::Time::getMillisecondCounter() < flashUntil;
        auto r = getLocalBounds().toFloat().reduced (1);
        if (lit)
        {
            g.setColour (colours::accent.withAlpha (0.35f));
            g.fillRoundedRectangle (r.expanded (1), 9);
            g.setColour (colours::accent);
            g.fillRoundedRectangle (r.translated (0, 2), 8);
        }
        else
        {
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.fillRoundedRectangle (r.translated (0, 2), 8);
            g.setGradientFill (juce::ColourGradient (colours::steel2, r.getX(), r.getY(), colours::steel, r.getRight(), r.getBottom(), false));
            g.fillRoundedRectangle (r, 8);
        }
        g.setOpacity (dimmed ? 0.38f : 1.0f);
        const auto txt = lit ? colours::accentInk : juce::Colour (0xffe9e6df);
        const auto sub = lit ? colours::accentInk : juce::Colour (0xffa9a59c);
        auto inner = getLocalBounds().reduced (10);

        g.setColour (sub);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (note, inner.removeFromTop (16), juce::Justification::topLeft);

        auto bottom = inner.removeFromBottom (34);
        g.setColour (txt);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (name, bottom.removeFromTop (17), juce::Justification::bottomLeft, true);
        g.setColour (sub);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (desc, bottom, juce::Justification::topLeft, true);

        if (dimmed)
        {
            g.setOpacity (1.0f);
            g.setColour (colours::panel.withAlpha (0.6f));
            g.fillRoundedRectangle (r, 8);
        }
    }

private:
    juce::String name, desc, note;
    juce::uint32 flashUntil = 0;
    bool lit = false, dimmed = false;
};

/** 9 x 16 punch-card step grid. Click or drag to draw; the playhead follows the sequencer. */
class StepGrid : public juce::Component
{
public:
    static constexpr int labelW = 96, rows = numPads + 1;
    std::function<juce::String (int row)> rowName;

    explicit StepGrid (Pattern& p) : pattern (p) {}

    void setPlayStep (int s) { if (s != playStep) { playStep = s; repaint(); } }

    void paint (juce::Graphics& g) override
    {
        const float cw = cellW(), ch = cellH();
        for (int q = 0; q < rows; ++q)
        {
            g.setColour (q == numPads ? colours::accent : colours::mute);
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawText (rowName ? rowName (q) : juce::String(), 0, (int) (q * ch), labelW - 6, (int) ch, juce::Justification::centredLeft, true);

            for (int s = 0; s < Pattern::steps; ++s)
            {
                auto r = juce::Rectangle<float> (labelW + s * cw, q * ch, cw, ch).reduced (2);
                const bool on = isOn (s, q), now = s == playStep;
                if (on)
                {
                    g.setColour (now ? colours::accent : colours::ink);
                    g.fillRoundedRectangle (r, 3);
                }
                else
                {
                    g.setColour (colours::bg);
                    g.fillRoundedRectangle (r, 3);
                    g.setColour (s % 4 == 0 ? colours::mute : colours::line);
                    if (q == numPads)
                    {
                        const float dashes[] { 3.0f, 3.0f };
                        juce::Path p; p.addRoundedRectangle (r, 3);
                        juce::Path dashed; juce::PathStrokeType (1.0f).createDashedStroke (dashed, p, dashes, 2);
                        g.fillPath (dashed);
                    }
                    else
                        g.drawRoundedRectangle (r, 3, 1);
                }
                if (now)
                {
                    g.setColour (colours::accent);
                    g.drawRoundedRectangle (r.expanded (1), 3, 2);
                }
            }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        int s, q;
        if (! cellAt (e.position, s, q)) return;
        drawValue = ! isOn (s, q);
        apply (s, q);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        int s, q;
        if (cellAt (e.position, s, q)) apply (s, q);
    }

private:
    float cellW() const { return (getWidth() - labelW) / (float) Pattern::steps; }
    float cellH() const { return getHeight() / (float) rows; }

    bool isOn (int s, int q) const { return q == numPads ? pattern.voice (s) > 0 : pattern.pad (s, q) > 0; }

    bool cellAt (juce::Point<float> p, int& s, int& q) const
    {
        if (p.x < labelW) return false;
        s = (int) ((p.x - labelW) / cellW());
        q = (int) (p.y / cellH());
        return s >= 0 && s < Pattern::steps && q >= 0 && q < rows;
    }

    void apply (int s, int q)
    {
        if (isOn (s, q) == drawValue) return;
        if (q == numPads)
            pattern.setVoice (s, drawValue ? 0.85f : 0.0f, drawValue ? (float) juce::Random::getSystemRandom().nextDouble() : pattern.voiceStart (s));
        else
            pattern.setPad (s, q, drawValue ? 0.85f : 0.0f);
        repaint();
    }

    Pattern& pattern;
    int playStep = -1;
    bool drawValue = true;
};

/** Waveform of the voice buffer, with the grain start points of the voice row marked. Accepts dropped audio files. */
class WaveformView : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    std::function<void (const juce::File&)> onFileDropped;

    WaveformView (Pattern& p) : pattern (p) {}

    void setVoice (const std::vector<float>& data, const juce::String& label)
    {
        caption = label;
        peaks.clear();
        const int bins = 600;
        const size_t n = data.size();
        if (n > 0)
            for (int b = 0; b < bins; ++b)
            {
                float lo = 0, hi = 0;
                for (size_t i = n * (size_t) b / bins; i < n * (size_t) (b + 1) / bins; ++i)
                {
                    lo = juce::jmin (lo, data[i]);
                    hi = juce::jmax (hi, data[i]);
                }
                peaks.push_back ({ lo, hi });
            }
        repaint();
    }

    void setScan (float s) { if (std::abs (s - scan) > 1.0e-4f) { scan = s; repaint(); } }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (colours::steel);
        g.fillRoundedRectangle (r, 6);

        const float W = r.getWidth(), H = r.getHeight(), mid = H / 2;
        g.setColour (juce::Colour (0xff8d8a84));
        if (! peaks.empty())
            for (int x = 0; x < (int) W; ++x)
            {
                const auto& pk = peaks[(size_t) juce::jmin ((int) peaks.size() - 1, (int) ((float) x * (float) peaks.size() / W))];
                g.fillRect ((float) x, mid - pk.second * H * 0.42f, 1.0f, juce::jmax (1.0f, (pk.second - pk.first) * H * 0.42f));
            }

        g.setColour (colours::accent.withAlpha (0.45f));
        for (int s = 0; s < Pattern::steps; ++s)
            if (pattern.voice (s) > 0)
                g.fillRect (std::fmod (pattern.voiceStart (s) + scan, 1.0f) * W, 0.0f, 2.0f, H);

        g.setColour (juce::Colour (0xffbdb8ae));
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (caption, getLocalBounds().reduced (10, 6), juce::Justification::bottomLeft, true);

        if (dragging)
        {
            g.setColour (colours::accent);
            g.drawRoundedRectangle (r.reduced (1.5f), 6, 3);
        }
    }

    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        return files.size() == 1 && juce::File (files[0]).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;m4a");
    }
    void fileDragEnter (const juce::StringArray&, int, int) override { dragging = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragging = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override
    {
        dragging = false;
        repaint();
        if (onFileDropped) onFileDropped (juce::File (files[0]));
    }

private:
    Pattern& pattern;
    std::vector<std::pair<float, float>> peaks;
    juce::String caption;
    float scan = 0;
    bool dragging = false;
};

/** Rotary knob with its label and value readout, attached to a parameter. */
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const juce::String& id, const juce::String& text, std::function<juce::String (double)> fmt)
    {
        slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, true, 80, 16);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        slider.setTitle (text);
        slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        slider.setColour (juce::Slider::textBoxTextColourId, colours::mute);
        addAndMakeVisible (slider);
        label.setText (text, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        addAndMakeVisible (label);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, slider);
        slider.textFromValueFunction = fmt;
        slider.updateText();
        slider.setDoubleClickReturnValue (true, state.getParameter (id)->convertFrom0to1 (state.getParameter (id)->getDefaultValue()));
    }

    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromBottom (16));
        slider.setBounds (r);
    }

private:
    juce::Slider slider;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};
} // namespace scrap::ui
