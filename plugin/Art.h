#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "ArtData.h"

/** The rendered pictures. Two of their dots are one of the window as designed. */
namespace art
{
inline juce::Image picture (const void* d, int n) { return juce::ImageCache::getFromMemory (d, n); }
inline const juce::Colour gilt { 0xffdeb668 }, cream { 0xffecdebe }, ink { 0xff221c18 };
/** Heights are as in print. */
inline juce::Font face (float size, bool bold = false, bool italic = false) { return juce::Font (juce::FontOptions ("Georgia", size, (bold ? juce::Font::bold : 0) | (italic ? juce::Font::italic : 0)).withPointHeight (size)); }
/** Gold leaf on wood. */
inline void gold (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Justification j) { g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawText (t, r.translated (0.5f, 1), j); g.setColour (gilt); g.drawText (t, r, j); }

/** The whole window's picture, kept at the size at which the screen shows it. */
struct Backdrop
{
    juce::Image image; float scale = 0;
    void fit (juce::Graphics& g)
    {
        const float s = juce::jlimit (0.5f, 2.0f, g.getInternalContext().getPhysicalPixelScaleFactor()); if (std::abs (s - scale) < 0.001f) return;
        const auto whole = picture (artdata::board_jpg, artdata::board_jpgSize); scale = s; const int w = juce::roundToInt ((float) whole.getWidth() * s / 2), h = juce::roundToInt ((float) whole.getHeight() * s / 2);
        image = juce::SoftwareImageType().convert (whole.rescaled (w, h, juce::Graphics::highResamplingQuality)).convertedToFormat (juce::Image::ARGB);
    }
    /** Draws an image of this size, or part of one, for a component whose corner is this far down. */
    void draw (juce::Graphics& g, const juce::Image& i, float down) const { g.setOpacity (1); g.drawImageTransformed (i, juce::AffineTransform::scale (1 / scale).translated (0, -down)); }
};

/** A Bakelite knob. The sheet shows the turn of one of its 24 flutes, so the light on it stands still while it turns. */
inline void knob (juce::Graphics& g, juce::Point<float> c, float radius, float angle)
{
    const auto sheet = picture (artdata::knobs_png, artdata::knobs_pngSize); const int w = sheet.getHeight(), steps = sheet.getWidth() / w; constexpr double flute = juce::MathConstants<double>::twoPi / 24;
    const double at = (angle / flute - std::floor (angle / flute)) * steps; const int nearest = juce::roundToInt (at);
    g.setOpacity (1); g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImageTransformed (sheet.getClippedImage ({ nearest % steps * w, 0, w, w }), juce::AffineTransform::translation (-(float) w / 2, -(float) w / 2).rotated ((float) ((at - nearest) * flute / steps)).scaled (radius * 2.45f / (float) w).translated (c));
    g.setColour (juce::Colour (0xfff4f2ea)); g.drawLine ({ c.getPointOnCircumference (radius * 0.48f, angle), c.getPointOnCircumference (radius * 0.88f, angle) }, 2.5f);
}
/** The penny, over the point where it touches a string. up: how far it is lifted, 0 to 1. */
inline void coin (juce::Graphics& g, juce::Point<float> c, float up, float opacity, float tilt = 0)
{
    const auto box = juce::Rectangle<float> (100, 100).withCentre (c.translated (0, -8 - 10 * up)); g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.setOpacity (opacity * (0.75f - 0.35f * up)); g.drawImage (picture (artdata::shadow_png, artdata::shadow_pngSize), box.translated (13 + 12 * up, 16 + 18 * up));
    g.setOpacity (opacity); const auto i = picture (artdata::coin_png, artdata::coin_pngSize); g.drawImageTransformed (i, juce::AffineTransform::translation (-(float) i.getWidth() / 2, -(float) i.getHeight() / 2).scaled (100.0f / (float) i.getWidth()).rotated (tilt).translated (box.getCentre()));
}

class Look : public juce::LookAndFeel_V4
{
public:
    Look()
    {
        using namespace juce; const Colour none (0x00000000), dark (0xff211c18);
        for (int id : { (int) Slider::textBoxOutlineColourId, (int) Slider::textBoxBackgroundColourId, (int) ComboBox::outlineColourId, (int) ComboBox::backgroundColourId }) setColour (id, none);
        setColour (Slider::textBoxTextColourId, cream); setColour (Slider::textBoxHighlightColourId, gilt.withAlpha (0.4f)); setColour (Label::textColourId, cream); setColour (ComboBox::textColourId, cream); setColour (TextEditor::textColourId, cream); setColour (TextEditor::backgroundColourId, dark); setColour (TextEditor::focusedOutlineColourId, gilt); setColour (CaretComponent::caretColourId, gilt);
        setColour (PopupMenu::backgroundColourId, dark); setColour (PopupMenu::textColourId, cream); setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff5b2a1a)); setColour (PopupMenu::highlightedTextColourId, Colours::white); setColour (TooltipWindow::backgroundColourId, cream); setColour (TooltipWindow::textColourId, ink); setColour (TooltipWindow::outlineColourId, ink);
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return face (13); }
    juce::Font getPopupMenuFont() override { return face (13.5f); }
    juce::Font getLabelFont (juce::Label&) override { return face (11.5f); }
    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b) override
    {
        juce::Path p; p.addTriangle ((float) w - 20, (float) h / 2 - 2, (float) w - 10, (float) h / 2 - 2, (float) w - 15, (float) h / 2 + 4); g.setColour (gilt); g.fillPath (p); if (b.hasKeyboardFocus (false)) g.drawRect (3, 3, w - 6, h - 6);
    }
    void positionComboBoxText (juce::ComboBox& b, juce::Label& l) override { l.setBounds (8, 1, b.getWidth() - 34, b.getHeight() - 2); l.setFont (face (13)); }
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float at, float a0, float a1, juce::Slider& s) override
    {
        const juce::Point<float> c ((float) x + (float) w / 2, (float) y + (float) h / 2); for (int m = 0; m <= 10; ++m) { const float a = a0 + (a1 - a0) * (float) m / 10; g.setColour (gilt); g.drawLine ({ c.getPointOnCircumference (33, a), c.getPointOnCircumference (m % 5 == 0 ? 37.5f : 36.0f, a) }, 1.4f); }
        knob (g, c, 27, a0 + (a1 - a0) * at); if (s.hasKeyboardFocus (false)) { g.setColour (gilt); g.drawEllipse (juce::Rectangle<float> (62, 62).withCentre (c), 1); }
    }
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        // The ivory itself is in the picture. Pressed, it goes into its own shadow.
        const auto r = b.getLocalBounds().toFloat().reduced (0.5f); const bool in = down || b.getToggleState();
        if (in) { g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.62f), r.getTopLeft(), juce::Colours::black.withAlpha (0.12f), { r.getX() + 3, r.getY() + 11 }, false)); g.fillRoundedRectangle (r, 3); } else if (over) { g.setColour (juce::Colours::white.withAlpha (0.18f)); g.fillRoundedRectangle (r, 3); }
        if (b.hasKeyboardFocus (false)) { g.setColour (juce::Colour (0xff8a5a20)); g.drawRoundedRectangle (r.reduced (3), 2, 1); }
    }
    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down) override { const bool in = down || b.getToggleState(); g.setFont (face (13, b.getToggleState())); g.setColour (b.getToggleState() ? juce::Colour (0xff8c1f14) : ink); g.drawText (b.getButtonText(), b.getLocalBounds().translated (0, in ? 1 : 0), juce::Justification::centred); }
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool) override
    {
        if (! b.getToggleState()) { const auto from = (b.getPosition() - juce::Point<int> (690, 680)) * 2; g.setOpacity (1); g.setImageResamplingQuality (juce::Graphics::highResamplingQuality); g.drawImage (picture (artdata::off_jpg, artdata::off_jpgSize), 0, 0, 32, 40, from.x, from.y, 64, 80); }
        const auto r = b.getLocalBounds().toFloat().withTrimmedLeft (38); g.setFont (face (13.5f)); gold (g, b.getButtonText(), r, juce::Justification::centredLeft); if (b.hasKeyboardFocus (false)) g.drawRoundedRectangle (r.reduced (-3, 9), 3, 1);
    }
};
}
