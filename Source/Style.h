#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// MASSIMO look: flat, squircle (superellipse n=5) everything, skins.
namespace ui
{
    using juce::Colour;

    struct Skin
    {
        const char* name;
        Colour bg, band, text, strong, body, mark, arc, fill, onFill, field, accent, hot, specIn, specOut, gr, curve;
    };

    inline const std::vector<Skin>& skins()
    {
        static std::vector<Skin> s = {
            // SAUCE: light ivory, black/greys, green accents (CONTROLUNA family)
            { "SAUCE", Colour (0xfff2eee5), Colour (0xffe4ded1), Colour (0xff4a4945), Colour (0xff121212), Colour (0xfffbf9f4), Colour (0xff121212),
                       Colour (0xff2f8f4e), Colour (0xff2f8f4e), Colour (0xfffbf9f4), Colour (0xb3ffffff), Colour (0xff1f6b3a), Colour (0xffd1342f),
                       Colour (0xffcdc6b6), Colour (0xff121212), Colour (0xff2f8f4e), Colour (0xff2f8f4e) },
            { "SMOKE", Colour (0xff2b2c30), Colour (0xff36383d), Colour (0xffc8c6c1), Colour (0xfff4f1ea), Colour (0xff1b1c1f), Colour (0xfff4f1ea),
                       Colour (0xffd8c8a6), Colour (0xffd8c8a6), Colour (0xff1b1c1f), Colour (0x991b1c1f), Colour (0xffe6d3b0), Colour (0xffe07a5f),
                       Colour (0xff63666d), Colour (0xffefece6), Colour (0xffd8c8a6), Colour (0xffefdcb8) },
            { "ABYSS", Colour (0xff1d304b), Colour (0xff253c5c), Colour (0xffb5c8e2), Colour (0xfff2f7ff), Colour (0xff13223a), Colour (0xfff2f7ff),
                       Colour (0xff8ed2ff), Colour (0xff8ed2ff), Colour (0xff13223a), Colour (0x9913223a), Colour (0xffffb68a), Colour (0xffff6b7d),
                       Colour (0xff5a7ca8), Colour (0xffe4eeff), Colour (0xff8ed2ff), Colour (0xffffd6a6) },
            { "MOON",  Colour (0xff0b0b0c), Colour (0xff18181a), Colour (0xffe9e6df), Colour (0xffffffff), Colour (0xff161618), Colour (0xffffffff),
                       Colour (0xffd8c8a6), Colour (0xffe9e6df), Colour (0xff0b0b0c), Colour (0x12ffffff), Colour (0xffd8c8a6), Colour (0xffe07a5f),
                       Colour (0xff55534f), Colour (0xffffffff), Colour (0xffd8c8a6), Colour (0xffefe4cc) },
            { "PAPER", Colour (0xffece6da), Colour (0xffded6c6), Colour (0xff3a352e), Colour (0xff141210), Colour (0xfff7f3ea), Colour (0xff141210),
                       Colour (0xff141210), Colour (0xff141210), Colour (0xffece6da), Colour (0x8cffffff), Colour (0xffc8553d), Colour (0xffd1342f),
                       Colour (0xffb9b0a0), Colour (0xff141210), Colour (0xff2f6f9f), Colour (0xffc8553d) },
            { "RUST",  Colour (0xff2a1f1a), Colour (0xff34261f), Colour (0xffd9c4b0), Colour (0xfff6ebe0), Colour (0xff1a1310), Colour (0xfff6ebe0),
                       Colour (0xffd9824a), Colour (0xffd9824a), Colour (0xff1a1310), Colour (0x991a1310), Colour (0xffe8b04f), Colour (0xffe0503c),
                       Colour (0xff6b4a3a), Colour (0xfff3e3d3), Colour (0xffd9824a), Colour (0xfff0b97a) },
        };
        return s;
    }

    inline int& skinIndex() { static int i = 0; return i; }
    inline const Skin& sk() { return skins()[(size_t) juce::jlimit (0, (int) skins().size() - 1, skinIndex())]; }

    inline juce::Font font (float h, bool bold = false) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }
    inline juce::Font titleFont (float h)
    {
        static const juce::String face = []
        {
            auto names = juce::Font::findAllTypefaceNames();
            for (auto n : { "Helvetica", "Helvetica Neue", "Nimbus Sans", "Liberation Sans", "Arimo" }) if (names.contains (n)) return juce::String (n);
            return juce::String();
        }();
        return face.isEmpty() ? font (h, true) : juce::Font (juce::FontOptions (face, h, juce::Font::bold));
    }

    inline float spow (float v, float e) { return (v < 0 ? -1.0f : 1.0f) * std::pow (std::abs (v), e); }

    // superellipse |x|^n + |y|^n = 1
    inline juce::Path squircle (juce::Rectangle<float> r, float n = 5.0f)
    {
        juce::Path p; const int N = 96; const float cx = r.getCentreX(), cy = r.getCentreY(), rx = r.getWidth() * 0.5f, ry = r.getHeight() * 0.5f;
        for (int i = 0; i <= N; ++i)
        {
            float t = juce::MathConstants<float>::twoPi * (float) i / N;
            float x = cx + rx * spow (std::cos (t), 2.0f / n), y = cy + ry * spow (std::sin (t), 2.0f / n);
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        p.closeSubPath(); return p;
    }
    // rectangle with superellipse corners of radius rad (used for panels / displays)
    inline juce::Path squircleRect (juce::Rectangle<float> r, float rad, float n = 5.0f)
    {
        rad = std::min ({ rad, r.getWidth() * 0.5f, r.getHeight() * 0.5f });
        juce::Path p; const int N = 12; bool first = true;
        auto corner = [&] (float cx, float cy, float a0)
        {
            for (int i = 0; i <= N; ++i)
            {
                float t = a0 + juce::MathConstants<float>::halfPi * (float) i / N;
                float x = cx + rad * spow (std::cos (t), 2.0f / n), y = cy + rad * spow (std::sin (t), 2.0f / n);
                if (first) { p.startNewSubPath (x, y); first = false; } else p.lineTo (x, y);
            }
        };
        corner (r.getRight() - rad, r.getY() + rad, -juce::MathConstants<float>::halfPi);
        corner (r.getRight() - rad, r.getBottom() - rad, 0);
        corner (r.getX() + rad, r.getBottom() - rad, juce::MathConstants<float>::halfPi);
        corner (r.getX() + rad, r.getY() + rad, juce::MathConstants<float>::pi);
        p.closeSubPath(); return p;
    }
    // arc that follows the squircle outline between angles a0..a1 (radians, 0 = up, clockwise)
    inline juce::Path squircleArc (juce::Point<float> c, float rx, float ry, float a0, float a1, float n = 5.0f)
    {
        juce::Path p; int N = std::max (8, (int) (std::abs (a1 - a0) * 30));
        for (int i = 0; i <= N; ++i)
        {
            float a = a0 + (a1 - a0) * (float) i / N, t = a - juce::MathConstants<float>::halfPi;
            float x = c.x + rx * spow (std::cos (t), 2.0f / n), y = c.y + ry * spow (std::sin (t), 2.0f / n);
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        return p;
    }
    inline juce::Point<float> squirclePoint (juce::Point<float> c, float rx, float ry, float a, float n = 5.0f)
    {
        float t = a - juce::MathConstants<float>::halfPi;
        return { c.x + rx * spow (std::cos (t), 2.0f / n), c.y + ry * spow (std::sin (t), 2.0f / n) };
    }

    //================================================================ one line weight for everything
    constexpr float LW = 2.4f;
    inline void hline (juce::Graphics& g, float y, float x0, float x1) { g.fillRect (juce::Rectangle<float> (x0, y - LW * 0.5f, x1 - x0, LW)); }
    inline void vline (juce::Graphics& g, float x, float y0, float y1) { g.fillRect (juce::Rectangle<float> (x - LW * 0.5f, y0, LW, y1 - y0)); }
    inline void line (juce::Graphics& g, juce::Line<float> l) { g.drawLine (l, LW); }
    inline juce::PathStrokeType stroke() { return juce::PathStrokeType (LW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); }

    //================================================================ soft gradients (work for light and dark skins)
    inline Colour up (Colour c, float a)   { return c.interpolatedWith (juce::Colours::white, a); }
    inline Colour down (Colour c, float a) { return c.interpolatedWith (juce::Colours::black, a); }
    inline void fillGrad (juce::Graphics& g, const juce::Path& p, juce::Rectangle<float> r, Colour c, float amt = 0.06f)
    {
        g.setGradientFill (juce::ColourGradient (up (c, amt), r.getX(), r.getY(), down (c, amt), r.getX(), r.getBottom(), false));
        g.fillPath (p);
    }
    inline void fillGradRect (juce::Graphics& g, juce::Rectangle<float> r, Colour c, float amt = 0.06f)
    {
        g.setGradientFill (juce::ColourGradient (up (c, amt), r.getX(), r.getY(), down (c, amt), r.getX(), r.getBottom(), false));
        g.fillRect (r);
    }
    // vertical fade of a colour (for filled histories / spectra)
    inline void fillFade (juce::Graphics& g, const juce::Path& p, juce::Rectangle<float> r, Colour c, float aTop, float aBottom)
    {
        g.setGradientFill (juce::ColourGradient (c.withMultipliedAlpha (aTop), r.getX(), r.getY(), c.withMultipliedAlpha (aBottom), r.getX(), r.getBottom(), false));
        g.fillPath (p);
    }
    // broadcast LED: squircle with a soft halo when lit
    inline void led (juce::Graphics& g, juce::Rectangle<float> r, Colour lit, bool on, Colour off)
    {
        if (on)
        {
            g.setColour (lit.withAlpha (0.22f)); g.fillPath (squircle (r.expanded (r.getWidth() * 0.45f)));
            fillGrad (g, squircle (r), r, lit, 0.18f);
        }
        else { g.setColour (off); g.fillPath (squircle (r)); }
    }
    // LCD-style readout box
    inline void lcd (juce::Graphics& g, juce::Rectangle<float> r, Colour field)
    {
        auto p = squircleRect (r, 5);
        g.setGradientFill (juce::ColourGradient (down (field, 0.05f), r.getX(), r.getY(), up (field, 0.04f), r.getX(), r.getBottom(), false));
        g.fillPath (p);
    }

    inline void wordmark (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, Colour c)
    {
        // Helvetica Bold title, optically fitted to the box
        auto f = titleFont (r.getHeight() * 0.92f);
        juce::GlyphArrangement ga; ga.addLineOfText (f, s, 0, 0);
        auto bb = ga.getBoundingBox (0, -1, true);
        juce::Path p; ga.createPath (p);
        float sc = r.getHeight() / bb.getHeight();
        p.applyTransform (juce::AffineTransform::translation (-bb.getX(), -bb.getY()).scaled (sc).translated (r.getX(), r.getY()));
        g.setColour (c); g.fillPath (p);
        g.strokePath (p, juce::PathStrokeType (0.8f));
    }
}
