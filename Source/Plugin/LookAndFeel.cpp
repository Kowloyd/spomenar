#include "LookAndFeel.h"

AtriumLook::AtriumLook()
{
    using namespace theme;
    setColour (juce::ResizableWindow::backgroundColourId, graphite);
    setColour (juce::Label::textColourId, text);
    setColour (juce::ComboBox::backgroundColourId, panel);
    setColour (juce::ComboBox::outlineColourId, edge);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::arrowColourId, amber);
    setColour (juce::TextButton::buttonColourId, panel);
    setColour (juce::TextButton::buttonOnColourId, amber.darker (0.4f));
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::TextEditor::backgroundColourId, display);
    setColour (juce::TextEditor::textColourId, amber);
    setColour (juce::TextEditor::outlineColourId, edge);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, amber.darker (0.5f));
    setColour (juce::ListBox::backgroundColourId, display);
    setColour (juce::Slider::textBoxTextColourId, amber);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::trackColourId, amber.darker (0.3f));
    setColour (juce::Slider::backgroundColourId, display);
}
juce::Font AtriumLook::font (float h, bool bold) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }
juce::Font AtriumLook::mono (float h)            { return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, juce::Font::bold)); }

void AtriumLook::brushed (juce::Graphics& g, juce::Rectangle<int> r, juce::Colour base)
{
    g.setGradientFill (juce::ColourGradient (base.brighter (0.08f), 0.0f, (float) r.getY(), base.darker (0.12f), 0.0f, (float) r.getBottom(), false));
    g.fillRect (r);
    juce::Random rnd (42);
    for (int y = r.getY(); y < r.getBottom(); ++y)
    {
        g.setColour (juce::Colours::white.withAlpha (0.018f * rnd.nextFloat()));
        g.fillRect (r.getX(), y, r.getWidth(), 1);
    }
}
void AtriumLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3.0f);
    const float d = juce::jmin (area.getWidth(), area.getHeight()), r = d * 0.5f;
    const auto c = area.getCentre();
    const float a = a0 + pos * (a1 - a0);
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);

    juce::Path back, arc;
    back.addCentredArc (c.x, c.y, r, r, 0.0f, a0, a1, true);
    arc.addCentredArc (c.x, c.y, r, r, 0.0f, a0, a, true);
    g.setColour (theme::edge); g.strokePath (back, juce::PathStrokeType (2.5f));
    g.setColour (s.isEnabled() ? accent : theme::dim); g.strokePath (arc, juce::PathStrokeType (2.5f));

    const float k = r * 0.76f;
    const auto knob = juce::Rectangle<float> (2 * k, 2 * k).withCentre (c);
    g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillEllipse (knob.translated (0.0f, 1.5f).expanded (0.5f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5a5f64), c.x, c.y - k, juce::Colour (0xff2a2d30), c.x, c.y + k, false)); g.fillEllipse (knob);
    g.setColour (theme::aluminium.withAlpha (0.35f)); g.drawEllipse (knob.reduced (0.5f), 1.0f);

    juce::Path mark; mark.addRoundedRectangle (-1.25f, -k + 2.0f, 2.5f, k * 0.45f, 1.0f);
    g.setColour (theme::text); g.fillPath (mark, juce::AffineTransform::rotation (a).translated (c.x, c.y));
}
