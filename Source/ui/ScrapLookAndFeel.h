#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace scrap::ui
{
namespace colours
{
    const juce::Colour bg       { 0xff16171a };
    const juce::Colour panel    { 0xff212328 };
    const juce::Colour ink      { 0xffeceae5 };
    const juce::Colour mute     { 0xff9a978f };
    const juce::Colour steel    { 0xff0d0e10 };
    const juce::Colour steel2   { 0xff2e3137 };
    const juce::Colour line     { 0xff34373d };
    const juce::Colour accent   { 0xffff4f1c };
    const juce::Colour accentInk{ 0xff1a0a04 };
    const juce::Colour solo     { 0xffffd21f };
}

/** Riveted-steel faceplate look: dark steel, concrete grey, one safety orange. */
class ScrapLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ScrapLookAndFeel()
    {
        using namespace colours;
        setColour (juce::ResizableWindow::backgroundColourId, bg);
        setColour (juce::TextButton::buttonColourId, bg);
        setColour (juce::TextButton::buttonOnColourId, accent);
        setColour (juce::TextButton::textColourOffId, ink);
        setColour (juce::TextButton::textColourOnId, accentInk);
        setColour (juce::ComboBox::backgroundColourId, bg);
        setColour (juce::ComboBox::textColourId, ink);
        setColour (juce::ComboBox::outlineColourId, line);
        setColour (juce::ComboBox::arrowColourId, mute);
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::textColourId, ink);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, accent);
        setColour (juce::PopupMenu::highlightedTextColourId, accentInk);
        setColour (juce::Label::textColourId, ink);
        setColour (juce::Slider::textBoxTextColourId, mute);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override
    {
        using namespace colours;
        const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4);
        const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) / 2.0f;
        const auto c = bounds.getCentre();
        const float ang = start + pos * (end - start);
        const float stroke = r * 0.17f;

        juce::Path track;
        track.addCentredArc (c.x, c.y, r - stroke / 2, r - stroke / 2, 0, start, end, true);
        g.setColour (line);
        g.strokePath (track, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (pos > 0.004f)
        {
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, r - stroke / 2, r - stroke / 2, 0, start, ang, true);
            g.setColour (accent);
            g.strokePath (arc, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        const float cap = r * 0.68f;
        g.setColour (steel);
        g.fillEllipse (c.x - cap, c.y - cap, cap * 2, cap * 2);
        g.setColour (ink);
        const juce::Point<float> tip (c.x + std::sin (ang) * cap * 0.85f, c.y - std::cos (ang) * cap * 0.85f);
        g.drawLine ({ c, tip }, stroke * 0.65f);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        using namespace colours;
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool on = b.getToggleState();
        auto fill = on ? b.findColour (juce::TextButton::buttonOnColourId) : b.findColour (juce::TextButton::buttonColourId);
        if (over && ! on) fill = fill.brighter (0.08f);
        if (down) fill = fill.darker (0.15f);
        g.setColour (fill);
        g.fillRoundedRectangle (r, 5);
        g.setColour (on ? fill : line);
        g.drawRoundedRectangle (r, 5, 1);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int h) override
    {
        return juce::Font (juce::FontOptions (juce::jmin (15.0f, h * 0.45f), juce::Font::bold));
    }
};
} // namespace scrap::ui
