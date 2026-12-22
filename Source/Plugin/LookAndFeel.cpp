#include "LookAndFeel.h"

namespace
{
float hash (int x, int y) { auto h = (juce::uint32) x * 374761393u + (juce::uint32) y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return (float) ((h ^ (h >> 16)) & 0xffff) / 65535.0f; }
float noise (float x, float y)                  // smooth value noise, 0..1
{
    const int i = (int) std::floor (x), j = (int) std::floor (y); float u = x - (float) i, v = y - (float) j; u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
    return juce::jmap (v, juce::jmap (u, hash (i, j), hash (i + 1, j)), juce::jmap (u, hash (i, j + 1), hash (i + 1, j + 1)));
}
}

AtriumLook::AtriumLook()
{
    using namespace theme;
    const auto clear = juce::Colours::transparentBlack, white = juce::Colours::white;
    for (const auto& [id, c] : std::initializer_list<std::pair<int, juce::Colour>> {
        { juce::ResizableWindow::backgroundColourId, cream }, { juce::Label::textColourId, text },
        { juce::ComboBox::backgroundColourId, panel }, { juce::ComboBox::outlineColourId, edge }, { juce::ComboBox::focusedOutlineColourId, accent }, { juce::ComboBox::textColourId, text }, { juce::ComboBox::arrowColourId, accent },
        { juce::TextButton::buttonColourId, panel }, { juce::TextButton::buttonOnColourId, accent }, { juce::TextButton::textColourOffId, text }, { juce::TextButton::textColourOnId, white },
        { juce::TextEditor::backgroundColourId, white }, { juce::TextEditor::textColourId, text }, { juce::TextEditor::outlineColourId, edge }, { juce::TextEditor::focusedOutlineColourId, accent },
        { juce::TextEditor::highlightColourId, accent.withAlpha (0.25f) }, { juce::TextEditor::highlightedTextColourId, text }, { juce::CaretComponent::caretColourId, accent },
        { juce::PopupMenu::backgroundColourId, panel }, { juce::PopupMenu::textColourId, text }, { juce::PopupMenu::highlightedBackgroundColourId, accent }, { juce::PopupMenu::highlightedTextColourId, white },
        { juce::ListBox::backgroundColourId, white.interpolatedWith (panel, 0.5f) }, { juce::ScrollBar::thumbColourId, accent.withAlpha (0.6f) },
        { juce::AlertWindow::backgroundColourId, cream }, { juce::AlertWindow::textColourId, text }, { juce::AlertWindow::outlineColourId, edge },
        { juce::TooltipWindow::backgroundColourId, panel }, { juce::TooltipWindow::textColourId, text }, { juce::TooltipWindow::outlineColourId, edge },
        { juce::Slider::textBoxTextColourId, text }, { juce::Slider::textBoxOutlineColourId, edge }, { juce::Slider::textBoxBackgroundColourId, clear },
        { juce::Slider::trackColourId, accent.withAlpha (0.28f) }, { juce::Slider::backgroundColourId, white } })
        setColour (id, c);
}
juce::Font AtriumLook::font (float h, bool bold) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }
juce::Font AtriumLook::mono (float h)            { return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, juce::Font::bold)); }

void AtriumLook::brushed (juce::Graphics& g, juce::Rectangle<int> r, juce::Colour base)
{
    g.setGradientFill (juce::ColourGradient (base.brighter (0.25f), 0.0f, (float) r.getY(), base.darker (0.05f), 0.0f, (float) r.getBottom(), false));
    g.fillRect (r);
    juce::Random rnd (42);
    for (int y = r.getY(); y < r.getBottom(); ++y)
    {
        g.setColour (juce::Colours::black.withAlpha (0.012f * rnd.nextFloat()));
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
    g.setColour (theme::knobBottom.withAlpha (0.30f)); g.fillEllipse (knob.translated (0.0f, 1.5f).expanded (0.5f));
    g.setGradientFill (juce::ColourGradient (theme::knobTop, c.x, c.y - k, theme::knobBottom, c.x, c.y + k, false)); g.fillEllipse (knob);
    g.setColour (theme::cream.withAlpha (0.30f)); g.drawEllipse (knob.reduced (0.5f), 1.0f);

    juce::Path mark; mark.addRoundedRectangle (-1.25f, -k + 2.0f, 2.5f, k * 0.45f, 1.0f);
    g.setColour (theme::cream); g.fillPath (mark, juce::AffineTransform::rotation (a).translated (c.x, c.y));
}

// Four walnut boards with mitred corners. The grain runs along each board.
juce::Image AtriumLook::woodFrame (int w, int h, int t)
{
    juce::Image img (juce::Image::ARGB, juce::jmax (1, w), juce::jmax (1, h), true);
    const juce::Image::BitmapData px (img, juce::Image::BitmapData::writeOnly);
    const juce::Colour dark (0xff4a2a16), mid (0xff7c4a27), light (0xffa86c3e); const float k = (float) t / (float) theme::frame;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const int d[4] { y, h - 1 - y, x, w - 1 - x };          // distance to the top, bottom, left and right edge
            const int side = (int) (std::min_element (d, d + 4) - d);
            if (d[side] >= t) { x = juce::jmax (x, w - t - 1); continue; }     // skip the opening
            const float along = (float) (side < 2 ? x : y) / k, across = (float) d[side] / k, seed = 40.0f * (float) side;
            const float warp = 9.0f * noise (along * 0.006f + seed, across * 0.03f) + 2.0f * noise (along * 0.03f, across * 0.12f + seed);
            const float rings = 0.5f + 0.5f * std::sin ((across + warp * 3.2f) * 0.62f);
            const float fibre = noise (along * 0.045f + seed, across * 2.3f), pores = noise (along * 0.16f + seed, across * 3.7f + 90.0f);
            auto c = dark.interpolatedWith (mid, 0.35f + 0.65f * rings).interpolatedWith (light, 0.55f * fibre * rings + 0.12f * noise (along * 0.01f, seed));
            if (pores > 0.80f) c = c.darker ((pores - 0.80f) * 2.2f);
            // Rounded profile: light from above, shade towards the opening.
            const float p = across / (float) theme::frame, lit[4] { 0.20f, -0.16f, 0.05f, -0.06f };
            const float shade = lit[side] * std::cos (p * juce::MathConstants<float>::pi) + (p > 0.90f ? -0.45f * (p - 0.90f) * 10.0f : 0.0f) + (across < 1.2f ? -0.25f : 0.0f);
            c = shade >= 0 ? c.brighter (shade) : c.darker (-shade);
            int near = std::numeric_limits<int>::max(); for (int i = 0; i < 4; ++i) if (i != side) near = juce::jmin (near, d[i] - d[side]);
            if ((float) near < 0.9f * k) c = c.darker (0.55f);      // mitre joint
            px.setPixelColour (x, y, c);
        }
    return img;
}
