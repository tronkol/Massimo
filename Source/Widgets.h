#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Style.h"
#include "Params.h"

namespace ui
{
    //==================================================================== look & feel (combos, popups, tooltips)
    struct LAF : juce::LookAndFeel_V4
    {
        LAF() { refresh(); }
        void refresh()
        {
            auto& s = sk();
            setColour (juce::PopupMenu::backgroundColourId, s.body);
            setColour (juce::PopupMenu::textColourId, s.text);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, s.fill);
            setColour (juce::PopupMenu::highlightedTextColourId, s.onFill);
            setColour (juce::TooltipWindow::backgroundColourId, s.body);
            setColour (juce::TooltipWindow::textColourId, s.strong);
            setColour (juce::TooltipWindow::outlineColourId, s.text.withAlpha (0.3f));
            setColour (juce::ComboBox::textColourId, s.strong);
        }
        void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&) override
        {
            auto& s = sk(); auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h);
            fillGrad (g, squircleRect (r, 6), r, s.body, 0.07f);
            juce::Path a; float cx = (float) w - 15, cy = (float) h * 0.5f;
            a.startNewSubPath (cx - 4.5f, cy - 2.5f); a.lineTo (cx, cy + 2.5f); a.lineTo (cx + 4.5f, cy - 2.5f);
            g.setColour (s.strong); g.strokePath (a, stroke());
        }
        juce::Font getComboBoxFont (juce::ComboBox&) override { return font (12, true); }
        void positionComboBoxText (juce::ComboBox& b, juce::Label& l) override
        { l.setBounds (6, 0, b.getWidth() - 24, b.getHeight()); l.setFont (font (12, true)); l.setJustificationType (juce::Justification::centredLeft); }
        juce::Font getPopupMenuFont() override { return font (12.5f, true); }
        void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
        { g.fillAll (sk().body); }
        void drawTooltip (juce::Graphics& g, const juce::String& t, int w, int h) override
        {
            auto& s = sk(); g.fillAll (s.body);
            g.setColour (s.strong); g.setFont (font (12)); g.drawFittedText (t, 8, 4, w - 16, h - 8, juce::Justification::centredLeft, 4);
        }
        juce::Rectangle<int> getTooltipBounds (const juce::String& t, juce::Point<int> p, juce::Rectangle<int> parent) override
        {
            int w = std::min (300, (int) juce::GlyphArrangement::getStringWidth (font (12), t) + 20);
            int lines = 1 + (int) (juce::GlyphArrangement::getStringWidth (font (12), t) / 280.0f);
            int h = 10 + 16 * lines;
            return juce::Rectangle<int> (p.x > parent.getCentreX() ? p.x - (w + 12) : p.x + 24, p.y > parent.getCentreY() ? p.y - (h + 6) : p.y + 6, w, h).constrainedWithin (parent);
        }
    };

    //==================================================================== knob (broadcast hardware style: thick value ring, dot pointer, LCD value)
    struct Knob : juce::Component, juce::Slider::Listener
    {
        juce::Slider s; const prm::Def* def = nullptr; bool side = false; // side: dial left, label + value right
        juce::Rectangle<float> labelR, chipR;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
        static constexpr float labelH = 18, chipH = 24;

        Knob()
        {
            s.setSliderStyle (juce::Slider::RotaryVerticalDrag); s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
            s.setMouseDragSensitivity (260); s.setVelocityBasedMode (false);
            s.setLookAndFeel (&knobLAF); s.addListener (this);
            addAndMakeVisible (s);
        }
        ~Knob() override { s.setLookAndFeel (nullptr); }
        void bind (juce::AudioProcessorValueTreeState& st, const juce::String& id)
        {
            att.reset(); def = prm::find (id);
            att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (st, id, s);
            if (def) { s.setDoubleClickReturnValue (true, def->def); s.setTooltip (def->name + ": " + def->tip); }
            repaint();
        }
        void sliderValueChanged (juce::Slider*) override { repaint(); }
        void resized() override
        {
            const float W = (float) getWidth(), H = (float) getHeight();
            if (side)
            {
                float d = std::min ({ H - 4.0f, W * 0.50f, 124.0f });
                s.setBounds (juce::Rectangle<float> (4, (H - d) * 0.5f, d, d).toNearestInt());
                float x = d + 12, w = W - x - 4, cy = H * 0.5f;
                labelR = { x, cy - labelH - 3, w, labelH };
                chipR = { x, cy + 3, std::min (w, 92.0f), chipH };
                return;
            }
            float avail = H - labelH - chipH - 12.0f;
            float d = std::min ({ W - 12.0f, avail, 136.0f });
            float cy = labelH + 4 + avail * 0.5f;
            s.setBounds (juce::Rectangle<float> (d, d).withCentre ({ W * 0.5f, cy }).toNearestInt());
            labelR = { 0, 0, W, labelH };
            float cw = std::min (W - 10.0f, 92.0f);
            chipR = { (W - cw) * 0.5f, H - chipH, cw, chipH };
        }
        void paint (juce::Graphics& g) override
        {
            auto& k = sk(); if (! def) return;
            g.setColour (k.text); g.setFont (font (11.5f, true));
            g.drawFittedText (def->name, labelR.toNearestInt(), side ? juce::Justification::centredLeft : juce::Justification::centred, 1, 0.8f);
            auto c = chipR; lcd (g, c, down (k.band, 0.10f));
            g.setColour (k.strong); g.setFont (font (12.5f, true));
            g.drawText (prm::format (*def, (float) s.getValue()), c, juce::Justification::centred);
        }

        struct KLAF : juce::LookAndFeel_V4
        {
            void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& sl) override
            {
                auto& k = sk();
                auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
                float d = r.getWidth(), ring = juce::jlimit (5.0f, 9.0f, d * 0.065f);
                auto rr = r.reduced (ring * 0.5f + 1); auto c = rr.getCentre(); float rx = rr.getWidth() * 0.5f, ry = rr.getHeight() * 0.5f;
                juce::PathStrokeType band (ring, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
                g.setColour (k.text.withAlpha (0.16f)); g.strokePath (squircleArc (c, rx, ry, a0, a1), band);
                double mn = sl.getMinimum(), mx = sl.getMaximum();
                float from = a0;
                if (mn < 0 && mx > 0) from = a0 + (a1 - a0) * (float) sl.valueToProportionOfLength (0.0);
                float to = a0 + (a1 - a0) * pos;
                if (std::abs (to - from) > 0.002f) { g.setColour (k.arc); g.strokePath (squircleArc (c, rx, ry, std::min (from, to), std::max (from, to)), band); }
                // skirt + cap with a light top-down gradient
                auto skirt = r.reduced (ring + d * 0.07f), cap = r.reduced (ring + d * 0.12f);
                fillGrad (g, squircle (skirt), skirt, down (k.body, 0.10f), 0.05f);
                fillGrad (g, squircle (cap), cap, k.body, 0.08f);
                auto pc = squirclePoint (cap.getCentre(), cap.getWidth() * 0.5f * 0.70f, cap.getHeight() * 0.5f * 0.70f, to);
                float ds = std::max (6.0f, d * 0.085f);
                g.setColour (k.mark); g.fillPath (squircle (juce::Rectangle<float> (ds, ds).withCentre (pc)));
            }
        };
        static inline KLAF knobLAF;
    };

    //==================================================================== hardware button with LED (or lit segment)
    struct FlatButton : juce::Button
    {
        bool accentWhenOn = false, ledStyle = true; float fontH = 11.5f;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
        explicit FlatButton (const juce::String& t = {}) : juce::Button (t) { setClickingTogglesState (true); }
        void bind (juce::AudioProcessorValueTreeState& st, const juce::String& id)
        {
            att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (st, id, *this);
            if (auto* d = prm::find (id)) setTooltip (d->tip);
        }
        void paintButton (juce::Graphics& g, bool over, bool down_) override
        {
            auto& k = sk(); auto r = getLocalBounds().toFloat();
            bool onS = getToggleState(); auto lit = accentWhenOn ? k.accent : k.arc;
            auto base = k.body;
            if (! ledStyle && onS) base = accentWhenOn ? k.accent : k.fill;
            if (over && ! (onS && ! ledStyle)) base = base.interpolatedWith (k.text, 0.06f);
            if (down_) base = down (base, 0.06f);
            fillGrad (g, squircleRect (r, 6), r, base, 0.07f);
            auto tr = r;
            if (ledStyle && getClickingTogglesState())
            {
                auto lr = juce::Rectangle<float> (9, 9).withCentre ({ r.getX() + 15, r.getCentreY() });
                led (g, lr, lit, onS, k.text.withAlpha (0.18f));
                tr = r.withTrimmedLeft (22).withTrimmedRight (6);
            }
            g.setColour (! ledStyle && onS ? k.onFill : (onS ? k.strong : k.text)); g.setFont (font (fontH, true));
            g.drawText (getButtonText(), tr, juce::Justification::centred);
        }
    };

    //==================================================================== segmented choice bound to a choice / int parameter
    struct Segmented : juce::Component, juce::SettableTooltipClient
    {
        juce::OwnedArray<FlatButton> bs; std::unique_ptr<juce::ParameterAttachment> att; int value = 0;
        std::function<void (int)> onChange; // for UI-only segmented (no parameter)
        Segmented() = default;
        void setItems (const juce::StringArray& items)
        {
            bs.clear();
            for (int i = 0; i < items.size(); ++i)
            {
                auto* b = bs.add (new FlatButton (items[i])); b->setClickingTogglesState (false); b->ledStyle = false;
                b->onClick = [this, i] { select (i, true); };
                addAndMakeVisible (b);
            }
            select (value, false); resized();
        }
        void bind (juce::AudioProcessorValueTreeState& st, const juce::String& id)
        {
            auto* p = st.getParameter (id);
            att = std::make_unique<juce::ParameterAttachment> (*p, [this] (float v) { select ((int) std::round (v), false); });
            att->sendInitialUpdate();
            if (auto* d = prm::find (id)) setTooltip (d->tip);
        }
        void select (int i, bool user)
        {
            value = juce::jlimit (0, std::max (0, bs.size() - 1), i);
            for (int k = 0; k < bs.size(); ++k) bs[k]->setToggleState (k == value, juce::dontSendNotification);
            if (user) { if (att) att->setValueAsCompleteGesture ((float) value); if (onChange) onChange (value); }
        }
        void resized() override
        {
            if (bs.isEmpty()) return;
            auto r = getLocalBounds(); bool vertical = getHeight() > getWidth();
            int n = bs.size(), gap = 4;
            for (int k = 0; k < n; ++k)
            {
                if (vertical) { int h = (r.getHeight() - gap * (n - 1)) / n; bs[k]->setBounds (r.getX(), r.getY() + k * (h + gap), r.getWidth(), h); }
                else          { int w = (r.getWidth() - gap * (n - 1)) / n;  bs[k]->setBounds (r.getX() + k * (w + gap), r.getY(), w, r.getHeight()); }
            }
        }
    };
}
