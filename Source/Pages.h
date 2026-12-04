#pragma once
#include "UiData.h"
#include "Widgets.h"

namespace pages
{
    using namespace ui;
    using R = juce::Rectangle<float>;

    //==================================================================== drawing helpers
    inline void panel (juce::Graphics& g, R r)
    {
        fillGrad (g, squircleRect (r, 8), r, sk().body, 0.035f);
    }
    // filled area with a vertical fade (strong at the top, light at the bottom)
    inline void fade (juce::Graphics& g, const juce::Path& p, juce::Colour c, float a)
    {
        auto b = p.getBounds();
        g.setGradientFill (juce::ColourGradient (c.withMultipliedAlpha (std::min (1.0f, a * 1.25f)), b.getX(), b.getY(), c.withMultipliedAlpha (a * 0.45f), b.getX(), b.getBottom(), false));
        g.fillPath (p);
    }
    inline juce::String U (const char* s) { return juce::String::fromUTF8 (s); }
    inline void textAt (juce::Graphics& g, const juce::String& t, R r, float h, bool bold, juce::Colour c, juce::Justification j = juce::Justification::centredLeft)
    { g.setColour (c); g.setFont (font (h, bold)); g.drawText (t, r, j, false); }
    inline void para (juce::Graphics& g, const juce::String& t, R r, juce::Colour c)
    { g.setColour (c); g.setFont (font (10.5f)); g.drawFittedText (t, r.toNearestInt(), juce::Justification::topLeft, 12, 1.0f); }

    inline void freqGrid (juce::Graphics& g, R r, float fLo = 20, float fHi = 20000, bool labels = true)
    {
        auto& k = sk();
        const float fs[] = { 30, 50, 100, 200, 500, 1000, 2000, 5000, 10000 };
        for (float f : fs)
        {
            if (f <= fLo || f >= fHi) continue;
            float x = r.getX() + r.getWidth() * std::log (f / fLo) / std::log (fHi / fLo);
            g.setColour (k.text.withAlpha (0.07f)); vline (g, x, r.getY(), r.getBottom());
            if (labels) textAt (g, f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f), { x + 3, r.getBottom() - 16, 40, 12 }, 9.5f, true, k.text.withAlpha (0.55f));
        }
    }
    inline void dbGrid (juce::Graphics& g, R r, float top, float bottom, float step, bool labels = true, const char* suffix = "")
    {
        auto& k = sk();
        for (float v = std::ceil (bottom / step) * step; v <= top + 0.01f; v += step)
        {
            float y = juce::jmap (v, bottom, top, r.getBottom(), r.getY());
            g.setColour (k.text.withAlpha (0.07f)); hline (g, y, r.getX(), r.getRight());
            if (labels && y > r.getY() + 8 && y < r.getBottom() - 8)
                textAt (g, juce::String ((int) v) + suffix, { r.getRight() - 46, y - 12, 42, 11 }, 9.5f, true, k.text.withAlpha (0.5f), juce::Justification::centredRight);
        }
    }
    inline juce::Path histPath (const Hist& h, R r, float lo, float hi, bool closedTop = false, bool closedBottom = false)
    {
        juce::Path p; int n = h.size();
        auto y = [&] (float v) { return juce::jmap (juce::jlimit (std::min (lo, hi), std::max (lo, hi), v), lo, hi, r.getBottom(), r.getY()); };
        for (int i = 0; i < n; ++i)
        {
            float x = r.getX() + r.getWidth() * (float) i / (float) (n - 1), yy = y (h.at (i));
            if (i == 0) { if (closedBottom) { p.startNewSubPath (x, r.getBottom()); p.lineTo (x, yy); } else if (closedTop) { p.startNewSubPath (x, r.getY()); p.lineTo (x, yy); } else p.startNewSubPath (x, yy); }
            else p.lineTo (x, yy);
        }
        if (closedBottom) { p.lineTo (r.getRight(), r.getBottom()); p.closeSubPath(); }
        if (closedTop)    { p.lineTo (r.getRight(), r.getY()); p.closeSubPath(); }
        return p;
    }
    inline void readout (juce::Graphics& g, R r, const juce::String& label, const juce::String& value, juce::Colour vc)
    {
        auto& k = sk();
        textAt (g, label, r.removeFromTop (13), 9.5f, true, k.text.withAlpha (0.7f));
        textAt (g, value, r, 20, true, vc);
    }
    inline void node (juce::Graphics& g, juce::Point<float> c, int num, bool active)
    {
        auto& k = sk(); R r (c.x - 9, c.y - 9, 18, 18);
        if (num <= 0) r = r.reduced (3);
        g.setColour (active ? k.curve : k.body); g.fillPath (squircle (r));
        g.setColour (k.curve); g.strokePath (squircle (r), stroke());
        if (num > 0) textAt (g, juce::String (num), r, 10, true, active ? k.body : k.curve, juce::Justification::centred);
    }
    inline void hbar (juce::Graphics& g, R r, float frac, juce::Colour c)
    {
        g.setColour (sk().text.withAlpha (0.10f)); g.fillPath (squircleRect (r, 3));
        if (frac > 0.001f) { auto f = r.withWidth (std::max (4.0f, r.getWidth() * juce::jlimit (0.0f, 1.0f, frac))); fillGrad (g, squircleRect (f, 3), f, c, 0.10f); }
    }
    inline juce::String dbs (float v, int dec = 1) { if (std::abs (v) < 0.05f) v = 0.0f; return (v > 0.0f ? "+" : "") + juce::String (v, dec); }

    //==================================================================== base page
    struct Page : juce::Component
    {
        MassimoProcessor& p; UiData& d; juce::AudioProcessorValueTreeState& st;
        juce::String onId; FlatButton onBtn { "ON" };
        juce::OwnedArray<Knob> knobs; std::vector<juce::Component*> leftExtras;
        
        struct Disp : juce::Component
        {
            Page& pg; explicit Disp (Page& x) : pg (x) {}
            void paint (juce::Graphics& g) override { pg.paintDisplay (g, getLocalBounds().toFloat()); }
            void mouseDown (const juce::MouseEvent& e) override { pg.dispDown (e); }
            void mouseDrag (const juce::MouseEvent& e) override { pg.dispDrag (e); }
            void mouseUp (const juce::MouseEvent& e) override { pg.dispUp (e); }
            void mouseDoubleClick (const juce::MouseEvent& e) override { pg.dispDouble (e); }
            void mouseMove (const juce::MouseEvent& e) override { pg.dispMove (e); }
            void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { pg.dispWheel (e, w); }
        } disp { *this };

        Page (MassimoProcessor& pr, UiData& dd, const char* on) : p (pr), d (dd), st (pr.apvts), onId (on)
        {
            addAndMakeVisible (disp);
            if (onId.isNotEmpty()) { onBtn.bind (st, onId); addAndMakeVisible (onBtn); onBtn.setTooltip ("Module on/off"); }
        }
        Knob* addKnob (const juce::String& id) { auto* k = knobs.add (new Knob()); k->bind (st, id); addAndMakeVisible (k); return k; }
        void addLeft (juce::Component& c) { leftExtras.push_back (&c); addAndMakeVisible (c); }

        virtual void paintDisplay (juce::Graphics&, R) = 0;
        virtual void dispDown (const juce::MouseEvent&) {}
        virtual void dispDrag (const juce::MouseEvent&) {}
        virtual void dispUp (const juce::MouseEvent&) {}
        virtual void dispDouble (const juce::MouseEvent&) {}
        virtual void dispMove (const juce::MouseEvent&) {}
        virtual void dispWheel (const juce::MouseEvent&, const juce::MouseWheelDetails&) {}
        virtual void layoutLeft (juce::Rectangle<int> r)
        {
            if (onId.isNotEmpty()) { onBtn.setBounds (r.removeFromTop (34)); r.removeFromTop (10); }
            for (auto* c : leftExtras) { c->setBounds (r.removeFromTop (34)); r.removeFromTop (10); }
        }
        virtual void tick() { disp.repaint(); }

        void resized() override
        {
            auto b = getLocalBounds();
            disp.setBounds (14, 10, b.getWidth() - 28, kDispH);
            auto ctrl = ctrlRect().reduced (12, 12);
            layoutLeft (ctrl.removeFromLeft (leftW()).withTrimmedTop (6));
            ctrl.removeFromLeft (12);
            int n = knobs.size(); if (n == 0) return;
            // knobs share the whole strip: no empty gaps, size follows the room.
            // Many knobs -> two rows with the label beside the dial, so the dials stay big.
            const int rows = n >= 8 ? 2 : 1, perRow = (n + rows - 1) / rows;
            const float cw = (float) ctrl.getWidth() / (float) perRow, rh = (float) ctrl.getHeight() / (float) rows;
            for (int i = 0; i < n; ++i)
            {
                int row = i / perRow, col = i % perRow;
                int inRow = row == rows - 1 ? n - perRow * (rows - 1) : perRow;
                float off = (perRow - inRow) * cw * 0.5f; // centre a shorter last row
                knobs[i]->side = rows > 1;
                knobs[i]->setBounds (juce::Rectangle<float> (ctrl.getX() + off + col * cw, ctrl.getY() + row * rh, cw, rh).reduced (rows > 1 ? 4.0f : 0.0f, rows > 1 ? 2.0f : 0.0f).toNearestInt());
            }
        }
        static constexpr int kDispH = 300;
        juce::Rectangle<int> ctrlRect() const { return { 14, kDispH + 20, getWidth() - 28, getHeight() - kDispH - 30 }; }
        virtual int leftW() const { return 108; }
        void paint (juce::Graphics& g) override
        {
            auto r = ctrlRect().toFloat();
            fillGrad (g, squircleRect (r, 8), r, sk().band, 0.05f);
            // groove behind the left column (module switch area)
            auto l = r.reduced (12, 12).removeFromLeft ((float) leftW());
            g.setColour (sk().text.withAlpha (0.05f)); g.fillPath (squircleRect (l.expanded (6, 6), 6));
        }
        void setParam (const juce::String& id, float v)
        {
            if (auto* pp = st.getParameter (id)) pp->setValueNotifyingHost (pp->convertTo0to1 (v));
        }
        void gesture (const juce::String& id, bool begin)
        {
            if (auto* pp = st.getParameter (id)) { if (begin) pp->beginChangeGesture(); else pp->endChangeGesture(); }
        }
        float val (const char* id) const { return p.pv (id); }
    };

    //==================================================================== 0 CHAIN
    struct ChainPage : Page
    {
        std::function<void (int)> goToPage;
        FlatButton autoBtn { "AUTO DRIVE" };
        struct Mod { const char* name; const char* on; int page; };
        std::vector<Mod> mods { { "PHASE", "on_phase", 1 }, { "AGC", "on_agc", 2 }, { "STEREO", "on_stereo", 3 }, { "EQ", "on_eq", 4 }, { "BASS", "on_bass", 5 },
                                { "DENSITY", "on_density", 6 }, { "DRIVE", "", 11 }, { "MB COMP", "on_mbc", 7 }, { "MB LIMIT", "on_mbl", 8 }, { "HF", "on_hf", 9 }, { "LIMITER", "on_lim", 10 } };
        std::vector<R> boxes; int hover = -1;

        ChainPage (MassimoProcessor& pr, UiData& dd) : Page (pr, dd, "")
        {
            for (auto id : { "in_gain", "drive", "lim_ceil", "out_gain", "op_target" }) addKnob (id);
            autoBtn.bind (st, "op_on"); addLeft (autoBtn);
        }
        juce::String modValue (int i)
        {
            switch (i)
            {
                case 0: return dbs (-std::max (0.0f, d.hPhRed.last())) + " pk";
                case 1: return dbs (d.hAgcGain.last()) + " dB";
                case 2: return "r " + juce::String (d.hCorr.last(), 2);
                case 3: { float m = 0; for (auto id : { "eq_lowg", "eq_midg", "eq_presg", "eq_airg" }) m = std::max (m, std::abs (val (id))); return m < 0.05f ? juce::String ("flat") : U ("±") + juce::String (m, 1) + " dB"; }
                case 4: return dbs (-d.hSubGR.last()) + " dB";
                case 5: return dbs (d.hDnUp.last()) + " dB";
                case 6: return val ("on_lim") > 0.5f ? dbs (d.rdDrive) + " dB" : juce::String ("BYPASS");
                case 7: { float m = 0; for (auto v : d.mbComp) m = std::max (m, v); return dbs (-m) + " dB"; }
                case 8: { float m = 0; for (auto v : d.mbLim) m = std::max (m, v); return dbs (-m) + " dB"; }
                case 9: return dbs (-d.hHfGR.last()) + " dB";
                case 10: return dbs (-d.limGR) + " dB";
            }
            return {};
        }
        void paintDisplay (juce::Graphics& g, R r) override
        {
            auto& k = sk(); panel (g, r);
            auto top = r.removeFromTop (112).reduced (14, 10);
            textAt (g, "SIGNAL CHAIN", top.removeFromTop (14), 9.5f, true, k.text.withAlpha (0.7f));
            top.removeFromTop (8);
            const int n = (int) mods.size(); const float arrow = 12.0f;
            float bw = (top.getWidth() - arrow * (n - 1)) / (float) n;
            boxes.clear();
            for (int i = 0; i < n; ++i)
            {
                R b (top.getX() + i * (bw + arrow), top.getY(), bw, top.getHeight() - 4);
                boxes.push_back (b);
                bool isDrive = mods[(size_t) i].on[0] == 0;
                bool onS = isDrive ? true : val (mods[(size_t) i].on) > 0.5f;
                if (onS) fillGrad (g, squircleRect (b, 8), b, isDrive ? k.accent : k.fill, 0.10f);
                else { g.setColour (k.text.withAlpha (0.08f)); g.fillPath (squircleRect (b, 8)); }
                if (! isDrive) led (g, juce::Rectangle<float> (7, 7).withCentre ({ b.getRight() - 11, b.getY() + 11 }), k.onFill, onS, k.text.withAlpha (0.2f));
                if (hover == i) { g.setColour (k.text.withAlpha (0.10f)); g.fillPath (squircleRect (b, 8)); }
                auto tc = onS ? k.onFill : k.text.withAlpha (0.6f);
                textAt (g, mods[(size_t) i].name, b.withHeight (b.getHeight() * 0.55f).withTrimmedTop (6), 10.5f, true, tc, juce::Justification::centred);
                textAt (g, onS ? modValue (i) : juce::String ("OFF"), b.withTrimmedTop (b.getHeight() * 0.5f).withTrimmedBottom (8), 10.5f, false, tc, juce::Justification::centred);
                if (i < n - 1)
                {
                    float y = b.getCentreY(), x0 = b.getRight() + 2, x1 = b.getRight() + arrow - 2;
                    juce::Path a; a.startNewSubPath (x0, y); a.lineTo (x1, y); a.startNewSubPath (x1 - 3, y - 3); a.lineTo (x1, y); a.lineTo (x1 - 3, y + 3);
                    g.setColour (k.text.withAlpha (0.5f)); g.strokePath (a, stroke());
                }
            }
            // loudness history
            auto h = r.reduced (14, 6).withTrimmedBottom (8);
            auto ro = h.removeFromRight (170);
            textAt (g, "LOUDNESS  (IN MOMENTARY / OUT SHORT-TERM)", h.removeFromTop (16), 9.5f, true, k.text.withAlpha (0.7f));
            dbGrid (g, h, -2, -38, 6, true, "");
            fade (g, histPath (d.hLufsInM, h, -38, -2, false, true), k.specIn, 0.55f);
            if (val ("op_on") > 0.5f)
            {
                float y = juce::jmap (val ("op_target"), -38.0f, -2.0f, h.getBottom(), h.getY());
                g.setColour (k.accent.withAlpha (0.8f)); hline (g, y, h.getX(), h.getRight());
            }
            g.setColour (k.curve); g.strokePath (histPath (d.hLufsS, h, -38, -2), stroke());
            ro.removeFromLeft (20); ro.removeFromTop (4);
            readout (g, ro.removeFromTop (40), "OUT SHORT-TERM", d.rdLufsS > -99 ? juce::String (d.rdLufsS, 1) + " LUFS" : juce::String (U ("—")), k.strong);
            readout (g, ro.removeFromTop (40), "OUT INTEGRATED", d.rdLufsI > -99 ? juce::String (d.rdLufsI, 1) + " LUFS" : juce::String (U ("—")), k.strong);
            float gain = (d.rdLufsS > -99 && d.hLufsInM.last() > -99) ? d.rdLufsS - d.hLufsInM.last() : 0.0f;
            readout (g, ro.removeFromTop (40), "LOUDER BY", dbs (gain) + " LU", k.curve);
            readout (g, ro.removeFromTop (40), "TRUE PEAK MAX", juce::String (p.tpMax.get(), 1) + " dBTP", p.tpMax.get() > val ("lim_ceil") + 0.05f ? k.hot : k.strong);
        }
        int hit (juce::Point<float> pt) { for (size_t i = 0; i < boxes.size(); ++i) if (boxes[i].contains (pt)) return (int) i; return -1; }
        void dispMove (const juce::MouseEvent& e) override { int h = hit (e.position); if (h != hover) { hover = h; disp.repaint(); } }
        void dispDown (const juce::MouseEvent& e) override
        {
            int i = hit (e.position); if (i < 0) return;
            if (e.getNumberOfClicks() > 1) return;
            auto on = mods[(size_t) i].on;
            if (on[0] == 0 || e.mods.isCommandDown() || e.mods.isAltDown()) { if (goToPage) goToPage (mods[(size_t) i].page); return; }
            if (auto* pp = st.getParameter (on)) { pp->beginChangeGesture(); pp->setValueNotifyingHost (pp->getValue() > 0.5f ? 0.0f : 1.0f); pp->endChangeGesture(); }
        }
        void dispDouble (const juce::MouseEvent& e) override
        {
            int i = hit (e.position); if (i < 0) return;
            auto on = mods[(size_t) i].on; // undo the toggle of the first click, then navigate
            if (on[0] != 0) if (auto* pp = st.getParameter (on)) { pp->beginChangeGesture(); pp->setValueNotifyingHost (pp->getValue() > 0.5f ? 0.0f : 1.0f); pp->endChangeGesture(); }
            if (goToPage) goToPage (mods[(size_t) i].page);
        }
    };

    //==================================================================== 1 PHASE
    struct PhasePage : Page
    {
        Segmented mode;
        PhasePage (MassimoProcessor& pr, UiData& dd) : Page (pr, dd, "on_phase")
        {
            mode.setItems ({ "AUTO", "MAN" }); mode.bind (st, "ph_mode"); addLeft (mode);
            for (auto id : { "ph_freq", "ph_stages", "ph_q" }) addKnob (id);
        }
        void paintDisplay (juce::Graphics& g, R r) override
        {
            auto& k = sk(); panel (g, r);
            auto in = r.reduced (14, 12);
            auto side = in.removeFromRight (250); in.removeFromRight (14);
            textAt (g, "PEAK WINDOW  (BEFORE / AFTER ROTATION)", in.removeFromTop (16), 9.5f, true, k.text.withAlpha (0.7f));
            float mx = 1e-4f; for (int i = 0; i < UiData::scopeLen; ++i) mx = std::max ({ mx, std::abs (d.scIn[(size_t) i]), std::abs (d.scOut[(size_t) i]) });
            float sc = (in.getHeight() * 0.46f) / mx, cy = in.getCentreY();
            g.setColour (k.text.withAlpha (0.10f)); hline (g, cy, in.getX(), in.getRight());
            auto wave = [&] (const std::vector<float>& v, juce::Path& pth)
            {
                for (int i = 0; i < UiData::scopeLen; ++i)
                {
                    float x = in.getX() + in.getWidth() * (float) i / (UiData::scopeLen - 1), y = cy - v[(size_t) i] * sc;
                    if (i == 0) pth.startNewSubPath (x, y); else pth.lineTo (x, y);
                }
            };
            juce::Path a, b; wave (d.scIn, a); wave (d.scOut, b);
            g.setColour (k.specIn); g.strokePath (a, stroke());
            g.setColour (k.curve); g.strokePath (b, stroke());
            auto peakLines = [&] (const std::vector<float>& v, juce::Colour c, bool dashed)
            {
                float hi = 0, lo = 0; for (auto x : v) { hi = std::max (hi, x); lo = std::min (lo, x); }
                for (float yv : { hi, lo })
                {
                    float y = cy - yv * sc; g.setColour (c);
                    if (dashed) { line (g, juce::Line<float> { in.getX(), y, in.getRight(), y }); }
                    else hline (g, y, in.getX(), in.getRight());
                }
            };
            peakLines (d.scIn, k.specIn, true); peakLines (d.scOut, k.curve, false);

            // side panel
            auto s = side;
            bool isAuto = val ("ph_mode") < 0.5f;
            textAt (g, isAuto ? "CANDIDATES" : "MANUAL", s.removeFromTop (16), 9.5f, true, k.text.withAlpha (0.7f));
            int sel = (int) p.phase.selected.get();
            juce::StringArray names; if (isAuto) names = { "OFF", "110 Hz", "190 Hz", "330 Hz" }; else names = { "OFF", prm::format (*prm::find ("ph_freq"), val ("ph_freq")) };
            auto row = s.removeFromTop (26); float cw = (row.getWidth() - 6.0f * (names.size() - 1)) / names.size();
            for (int i = 0; i < names.size(); ++i)
            {
                R c (row.getX() + i * (cw + 6), row.getY(), cw, row.getHeight());
                bool on = (i == sel) && val ("on_phase") > 0.5f;
                if (on) fillGrad (g, squircleRect (c, 6), c, k.fill, 0.10f);
                else { g.setColour (k.text.withAlpha (0.08f)); g.fillPath (squircleRect (c, 6)); }
                textAt (g, names[i], c, 10.5f, true, on ? k.onFill : k.text, juce::Justification::centred);
            }
            s.removeFromTop (14);
            float red = std::max (0.0f, d.rdPhRed);
            readout (g, s.removeFromTop (46), "PEAK REDUCTION", juce::String (red, 2) + " dB", k.curve);
            s.removeFromTop (6);
            textAt (g, U ("ASYMMETRY  (+ PEAK / − PEAK)"), s.removeFromTop (16), 9.5f, true, k.text.withAlpha (0.7f));
            auto bar = [&] (const juce::String& lbl, float lin, juce::Colour c)
            {
                auto rr = s.removeFromTop (20); textAt (g, lbl, rr.removeFromLeft (64), 10, true, k.text);
                float db = juce::Decibels::gainToDecibels (std::max (lin, 1e-6f), -60.0f);
                hbar (g, rr.reduced (0, 5).withTrimmedRight (52), (db + 30.0f) / 30.0f, c);
                textAt (g, juce::String (db, 1), rr.removeFromRight (48), 10, false, k.strong, juce::Justification::centredRight);
                s.removeFromTop (2);
            };
            bar ("IN  +", d.phPosIn, k.specIn); bar (U ("IN  −"), d.phNegIn, k.specIn);
            bar ("OUT +", d.phPosOut, k.curve); bar (U ("OUT −"), d.phNegOut, k.curve);
            s.removeFromTop (6);
            auto hr = s; g.setColour (k.text.withAlpha (0.06f)); g.fillPath (squircleRect (hr, 3));
            g.setColour (k.curve); g.strokePath (histPath (d.hPhRed, hr.reduced (2), 0, 3), stroke());
            textAt (g, "REDUCTION HISTORY", hr.reduced (6, 4).removeFromTop (12), 9, true, k.text.withAlpha (0.6f));
        }
    };

    //==================================================================== 2 AGC
    struct AgcPage : Page
    {
        AgcPage (MassimoProcessor& pr, UiData& dd) : Page (pr, dd, "on_agc")
        { for (auto id : { "agc_target", "agc_ratio", "agc_boost", "agc_cut", "agc_att", "agc_rel", "agc_gate", "agc_window", "agc_idle" }) addKnob (id); }
        void paintDisplay (juce::Graphics& g, R r) override
        {
            auto& k = sk(); panel (g, r);
            auto in = r.reduced (14, 12); auto ro = in.removeFromRight (150); in.removeFromRight (12);
            textAt (g, U ("LEVEL (FILLED) · GAIN (LINE) · GATED (SHADE)"), in.removeFromTop (16), 9.5f, true, k.text.withAlpha (0.7f));
            // gated shading
            int n = d.hAgcGate.size();
            for (int i = 0; i < n; ++i)
                if (d.hAgcGate.at (i) > 0.5f)
                { float x = in.getX() + in.getWidth() * (float) i / (n - 1); g.setColour (k.text.withAlpha (0.06f)); g.fillRect (x, in.getY(), in.getWidth() / (n - 1) + 1, in.getHeight()); }
            dbGrid (g, in, 0, -72, 12, true);
            fade (g, histPath (d.hAgcLvl, in, -72, 0, false, true), k.specIn, 0.6f);
            auto refLine = [&] (float v, juce::Colour c, const char* t)
            {
                float y = juce::jmap (v, -72.0f, 0.0f, in.getBottom(), in.getY()); g.setColour (c); line (g, juce::Line<float> { in.getX(), y, in.getRight(), y });
                textAt (g, t, { in.getX() + 6, y - 13, 120, 12 }, 9.5f, true, c);
            };
            refLine (val ("agc_target"), k.accent, "TARGET"); refLine (val ("agc_gate"), k.text.withAlpha (0.6f), "GATE");
            // gain on its own ±20 dB axis (centre line)
            g.setColour (k.curve); g.strokePath (histPath (d.hAgcGain, in, -24, 24), stroke());
            g.setColour (k.curve.withAlpha (0.25f)); hline (g, in.getCentreY(), in.getX(), in.getRight());
            ro.removeFromTop (16);
            readout (g, ro.removeFromTop (46), "LEVEL", juce::String (d.hAgcLvl.last(), 1) + " dB", k.strong);
            readout (g, ro.removeFromTop (46), "GAIN", dbs (d.hAgcGain.last()) + " dB", k.curve);
            readout (g, ro.removeFromTop (46), "STATE", val ("on_agc") < 0.5f ? juce::String ("OFF") : d.hAgcGate.last() > 0.5f ? juce::String ("GATED") : juce::String ("RIDING"), d.hAgcGate.last() > 0.5f ? k.accent : k.strong);
            para (g, "Slow, gated wideband AGC as in broadcast processors: it rides the level before everything else so the following stages always work in the same range.", ro.withTrimmedTop (8), k.text.withAlpha (0.75f));
        }
    };

    //==================================================================== 3 STEREO
    struct StereoPage : Page
    {
        juce::Image trail; R lastSq; float gonioScale = 1.0f;
        void tick() override
        {
            // goniometer with phosphor persistence: old dots fade out, new ones are drawn on top
            if (! lastSq.isEmpty())
            {
                int W = (int) (lastSq.getWidth() * 2), H = (int) (lastSq.getHeight() * 2);
                if (! trail.isValid() || trail.getWidth() != W || trail.getHeight() != H) trail = juce::Image (juce::Image::ARGB, W, H, true);
                trail.multiplyAllAlphas (1.0f - d.coef (0.09f));
                const int N = 1024; float mxv = 1e-3f;
                for (int i = d.rout.size() - N; i < d.rout.size(); ++i) mxv = std::max ({ mxv, std::abs (d.rout.L (i)), std::abs (d.rout.R (i)) });
                d.ballistic (gonioScale, (float) W * 0.5f / (mxv * 1.414f), 0.6f, 0.15f);
                juce::Graphics tg (trail);
                tg.setColour (sk().curve.withAlpha (0.45f));
                for (int i = d.rout.size() - N; i < d.rout.size(); ++i)
                {
                    float l = d.rout.L (i), rr = d.rout.R (i), m = (l + rr) * 0.7071f, sd = (l - rr) * 0.7071f;
                    tg.fillRect (W * 0.5f - sd * gonioScale - 1.4f, H * 0.5f - m * gonioScale - 1.4f, 2.8f, 2.8f);
                }
            }
            Page::tick();
        }
        StereoPage (MassimoProcessor& pr, UiData& dd) : Page (pr, dd, "on_stereo")
        { for (auto id : { "st_width", "st_mono", "st_enh", "st_sidelim" }) addKnob (id); }
        void paintDisplay (juce::Graphics& g, R r) override
        {
            auto& k = sk(); panel (g, r);
            auto in = r.reduced (14, 12);
            auto sq = in.removeFromLeft (in.getHeight()).reduced (8);
            in.removeFromLeft (20);
            // goniometer (M up, S sideways)
            g.setColour (k.text.withAlpha (0.08f));
            line (g, { sq.getCentreX(), sq.getY(), sq.getCentreX(), sq.getBottom() }); line (g, { sq.getX(), sq.getCentreY(), sq.getRight(), sq.getCentreY() });
            line (g, { sq.getX(), sq.getY(), sq.getRight(), sq.getBottom() }); line (g, { sq.getRight(), sq.getY(), sq.getX(), sq.getBottom() });
            textAt (g, "M", { sq.getCentreX() + 4, sq.getY(), 20, 12 }, 9.5f, true, k.text.withAlpha (0.6f));
            textAt (g, "L", { sq.getX(), sq.getY(), 20, 12 }, 9.5f, true, k.text.withAlpha (0.6f));
            textAt (g, "R", { sq.getRight() - 12, sq.getY(), 20, 12 }, 9.5f, true, k.text.withAlpha (0.6f));
            lastSq = sq;
            if (trail.isValid()) g.drawImage (trail, sq, juce::RectanglePlacement::stretchToFit);
            auto right = in;
            textAt (g, "CORRELATION", right.removeFromTop (16), 9.5f, true, k.text.withAlpha (0.7f));
            auto ch = right.removeFromTop (130);
            g.setColour (k.text.withAlpha (0.06f)); g.fillPath (squircleRect (ch, 3));
            g.setColour (k.text.withAlpha (0.15f)); hline (g, ch.getCentreY(), ch.getX(), ch.getRight());
            g.setColour (k.curve); g.strokePath (histPath (d.hCorr, ch.reduced (2), -1, 1), stroke());
            textAt (g, "+1", ch.reduced (6, 2).removeFromTop (12), 9, true, k.text.withAlpha (0.6f));
            textAt (g, U ("−1"), ch.reduced (6, 2).removeFromBottom (12), 9, true, k.text.withAlpha (0.6f));
            right.removeFromTop (14);
            auto row = right.removeFromTop (48); float w = row.getWidth() / 4.0f;
            readout (g, row.removeFromLeft (w), "CORRELATION", juce::String (d.rdCorr, 2), d.hCorr.last() < 0 ? k.hot : k.strong);
            readout (g, row.removeFromLeft (w), "S / M", juce::String (p.stereo.sideRatio.get(), 1) + " dB", k.strong);
            readout (g, row.removeFromLeft (w), "ENHANCE", dbs (d.hEnh.last()) + " dB", k.curve);
            readout (g, row.removeFromLeft (w), "SIDE LIMIT", dbs (-d.hSideGR.last()) + " dB", d.hSideGR.last() > 0.1f ? k.hot : k.strong);
            right.removeFromTop (8);
            para (g, "Out-of-phase peaks cost headroom and vanish in mono. Mono bass and the side limiter give that headroom back to the limiter; the enhancer only widens when the image is narrow.", right, k.text.withAlpha (0.75f));
        }
    };

    //==================================================================== 4 EQ
    struct EqPage : Page
    {
        int drag = -1;
        EqPage (MassimoProcessor& pr, UiData& dd) : Page (pr, dd, "on_eq")
        { for (auto id : { "eq_hp", "eq_lowf", "eq_lowg", "eq_midf", "eq_midg", "eq_midq", "eq_presf", "eq_presg", "eq_airf", "eq_airg" }) addKnob (id); }
        R plot;
        struct N { const char* f; const char* g; };
        std::array<N, 5> nodes { { { "eq_hp", "" }, { "eq_lowf", "eq_lowg" }, { "eq_midf", "eq_midg" }, { "eq_presf", "eq_presg" }, { "eq_airf", "eq_airg" } } };
        float gy (float db) const { return juce::jmap (db, -15.0f, 15.0f, plot.getBottom(), plot.getY()); }
        juce::Point<float> nodePos (int i) const
        {
            float f = val (nodes[(size_t) i].f), gdb = nodes[(size_t) i].g[0] ? val (nodes[(size_t) i].g) : (float) p.eq.magDb (std::max (20.0f, f));
            return { plot.getX() + UiData::fToX (std::max (20.0f, f), plot.getWidth()), gy (gdb) };
        }
        void paintDisplay (juce::Graphics& g, R r) override
        {
            auto& k = sk(); panel (g, r);
            plot = r.reduced (14, 12);
            freqGrid (g, plot); dbGrid (g, plot, 15, -15, 5, true);
            fade (g, d.specPath (d.specIn, plot, -10, -100), k.specIn, 0.5f);
            g.setColour (k.specOut.withAlpha (0.55f)); g.strokePath (d.specPath (d.specOut, plot, -10, -100, false), stroke());
            juce::Path c;
            for (int x = 0; x <= (int) plot.getWidth(); x += 2)
            {
                float f = UiData::xToF ((float) x, plot.getWidth()), y = gy ((float) p.eq.magDb (f));
                if (x == 0) c.startNewSubPath (plot.getX(), y); else c.lineTo (plot.getX() + (float) x, y);
            }
            g.setColour (val ("on_eq") > 0.5f ? k.curve : k.text.withAlpha (0.4f)); g.strokePath (c, stroke());
            for (int i = 0; i < 5; ++i) node (g, nodePos (i), i + 1, i == drag);
            textAt (g, U ("BROADCAST EQ  ·  drag nodes, wheel on 3 = Q"), plot.reduced (6, 4).removeFromTop (14), 9.5f, true, k.text.withAlpha (0.7f));
        }
        void dispDown (const juce::MouseEvent& e) override
        {
            drag = -1; float best = 16;
            for (int i = 0; i < 5; ++i) { float dd = nodePos (i).getDistanceFrom (e.position); if (dd < best) { best = dd; drag = i; } }
            if (drag >= 0) { gesture (nodes[(size_t) drag].f, true); if (nodes[(size_t) drag].g[0]) gesture (nodes[(size_t) drag].g, true); }
        }
        void dispDrag (const juce::MouseEvent& e) override
        {
            if (drag < 0) return;
            float f = UiData::xToF (e.position.x - plot.getX(), plot.getWidth());
            setParam (nodes[(size_t) drag].f, f);
            if (nodes[(size_t) drag].g[0]) setParam (nodes[(size_t) drag].g, juce::jmap (e.position.y, plot.getBottom(), plot.getY(), -15.0f, 15.0f));
            disp.repaint();
        }
        void dispUp (const juce::MouseEvent&) override
        {
            if (drag >= 0) { gesture (nodes[(size_t) drag].f, false); if (nodes[(size_t) drag].g[0]) gesture (nodes[(size_t) drag].g, false); }
            drag = -1; disp.repaint();
        }
        void dispDouble (const juce::MouseEvent& e) override
        {
            for (int i = 1; i < 5; ++i) if (nodePos (i).getDistanceFrom (e.position) < 14) { gesture (nodes[(size_t) i].g, true); setParam (nodes[(size_t) i].g, 0); gesture (nodes[(size_t) i].g, false); }
        }
        void dispWheel (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
        {
            if (nodePos (2).getDistanceFrom (e.position) < 20) { gesture ("eq_midq", true); setParam ("eq_midq", juce::jlimit (0.3f, 4.0f, val ("eq_midq") * (w.deltaY > 0 ? 1.1f : 0.9f))); gesture ("eq_midq", false); }
        }
    };

    //==================================================================== 5 BASS
    struct BassPage : Page
    {
        bool dragF = false;
        BassPage (MassimoProcessor& pr, UiData& dd) : Page (pr, dd, "on_bass")
        { for (auto id : { "bs_freq", "bs_thr", "bs_tight", "bs_harm", "bs_rep" }) addKnob (id); }
        R plot;
        float fx (float f) const { return plot.getX() + plot.getWidth() * std::log (f / 20.0f) / std::log (50.0f); }
        void paintDisplay (juce::Graphics& g, R r) override
        {
            auto& k = sk(); panel (g, r);
            auto in = r.reduced (14, 12); auto ro = in.removeFromRight (230); in.removeFromRight (14);
            plot = in;
            freqGrid (g, plot, 20, 1000); dbGrid (g, plot, -10, -80, 10, true);
            fade (g, d.specPath (d.specIn, plot, -10, -80, true, 20, 1000), k.specIn, 0.5f);
            g.setColour (k.specOut); g.strokePath (d.specPath (d.specOut, plot, -10, -80, false, 20, 1000), stroke());
            float f = val ("bs_freq"), x = fx (f);
            g.setColour (k.accent.withAlpha (0.12f)); g.fillRect (R (plot.getX(), plot.getY(), x - plot.getX(), plot.getHeight()));
            g.setColour (k.accent); vline (g, x, plot.getY(), plot.getBottom());
            if (val ("bs_harm") > 0.5f)
            { g.setColour (k.curve.withAlpha (0.10f)); g.fillRect (R (x, plot.getY(), fx (std::min (1000.0f, f * 4.5f)) - x, plot.getHeight())); }
            textAt (g, "SUB  " + prm::format (*prm::find ("bs_freq"), f), { x + 6, plot.getY() + 4, 120, 12 }, 9.5f, true, k.accent);
            if (val ("bs_harm") > 0.5f) textAt (g, "HARMONICS", { x + 6, plot.getY() + 18, 120, 12 }, 9.5f, true, k.curve);
            textAt (g, U ("LOW END  20 Hz – 1 kHz"), plot.reduced (6, 4).removeFromTop (14).withTrimmedLeft (plot.getWidth() * 0.5f), 9.5f, true, k.text.withAlpha (0.7f), juce::Justification::centredRight);
            ro.removeFromTop (4);
            readout (g, ro.removeFromTop (46), "SUB REDUCTION", dbs (-d.hSubGR.last()) + " dB", k.strong);
            float hl = p.bass.harmLvl.get();
            readout (g, ro.removeFromTop (46), "HARMONICS", val ("bs_harm") > 0.5f && hl > -90 ? juce::String (hl, 1) + " dBFS" : juce::String ("OFF"), k.curve);
            auto hr = ro.removeFromTop (110);
            g.setColour (k.text.withAlpha (0.06f)); g.fillPath (squircleRect (hr, 3));
            fade (g, histPath (d.hSubGR, hr.reduced (2), 12, 0, true, false), k.accent, 1.0f);
            textAt (g, U ("SUB GR (0–12 dB)"), hr.reduced (6, 4).removeFromBottom (12), 9, true, k.text.withAlpha (0.6f));
            ro.removeFromTop (8);
            para (g, "The sub is what eats a limiter's headroom. Ceiling it here, and optionally trading part of it for harmonics the ear hears as the same bass, leaves room for loudness.", ro, k.text.withAlpha (0.75f));
        }
        void dispDown (const juce::MouseEvent& e) override { dragF = std::abs (e.position.x - fx (val ("bs_freq"))) < 10 && plot.contains (e.position); if (dragF) gesture ("bs_freq", true); }
        void dispDrag (const juce::MouseEvent& e) override
        { if (! dragF) return; float f = 20.0f * std::pow (50.0f, (e.position.x - plot.getX()) / plot.getWidth()); setParam ("bs_freq", f); disp.repaint(); }
        void dispUp (const juce::MouseEvent&) override { if (dragF) gesture ("bs_freq", false); dragF = false; }
    };

    //==================================================================== 6 DENSITY
    struct DensityPage : Page
    {
        DensityPage (MassimoProcessor& pr, UiData& dd) : Page (pr, dd, "on_density")
        { for (auto id : { "dn_thr", "dn_ratio", "dn_max", "dn_speed", "dn_guard", "dn_floor", "dn_mix" }) addKnob (id); }
        void paintDisplay (juce::Graphics& g, R r) override
        {
            auto& k = sk(); panel (g, r);
            auto in = r.reduced (14, 12);
            auto sq = in.removeFromLeft (in.getHeight()); in.removeFromLeft (18);
            // transfer curve -80..0
            auto tr = sq.reduced (4);
            auto X = [&] (float db) { return juce::jmap (db, -80.0f, 0.0f, tr.getX(), tr.getRight()); };
            auto Y = [&] (float db) { return juce::jmap (db, -80.0f, 0.0f, tr.getBottom(), tr.getY()); };
            for (int v = -80; v <= 0; v += 10) { g.setColour (k.text.withAlpha (0.07f)); vline (g, X ((float) v), tr.getY(), tr.getBottom()); hline (g, Y ((float) v), tr.getX(), tr.getRight()); }
            g.setColour (k.text.withAlpha (0.25f)); line (g, { X (-80), Y (-80), X (0), Y (0) });
            float thr = val ("dn_thr"), ratio = val ("dn_ratio"), mxu = val ("dn_max"), fl = val ("dn_floor"), mix = val ("dn_mix") * 0.01f;
            juce::Path c;
            for (int i = 0; i <= 160; ++i)
            {
                float in_ = -80.0f + 80.0f * i / 160.0f, up = 0;
                if (in_ > fl && in_ < thr) up = std::min (mxu, (thr - in_) * (ratio - 1) / ratio) * juce::jlimit (0.0f, 1.0f, (in_ - fl) / 6.0f);
                float out = in_ + juce::Decibels::gainToDecibels (1.0f + (juce::Decibels::decibelsToGain (up) - 1.0f) * mix);
                if (i == 0) c.startNewSubPath (X (in_), Y (out)); else c.lineTo (X (in_), Y (out));
            }
            g.setColour (k.curve); g.strokePath (c, stroke());
            float lv = juce::jlimit (-80.0f, 0.0f, d.hDnLvl.last());
            node (g, { X (lv), Y (lv + d.hDnUp.last()) }, 0, true);
            textAt (g, "TRANSFER", tr.reduced (6, 4).removeFromTop (12), 9.5f, true, k.text.withAlpha (0.7f));
            textAt (g, "FLOOR", { X (fl) + 3, tr.getBottom() - 14, 60, 12 }, 9, true, k.text.withAlpha (0.6f));
            g.setColour (k.text.withAlpha (0.25f)); vline (g, X (fl), tr.getY(), tr.getBottom());
            g.setColour (k.accent.withAlpha (0.7f)); vline (g, X (thr), tr.getY(), tr.getBottom());
            // history
            auto h = in; auto ro = h.removeFromRight (140); h.removeFromRight (10);
            textAt (g, U ("LEVEL · LIFT (LINE) · TRANSIENTS (TICKS)"), h.removeFromTop (16), 9.5f, true, k.text.withAlpha (0.7f));
            dbGrid (g, h, 0, -72, 12, true);
            fade (g, histPath (d.hDnLvl, h, -72, 0, false, true), k.specIn, 0.55f);
            int n = d.hDnTr.size();
            for (int i = 0; i < n; ++i) if (d.hDnTr.at (i) > 0.4f) { float x = h.getX() + h.getWidth() * i / (n - 1); g.setColour (k.accent.withAlpha (d.hDnTr.at (i))); vline (g, x, h.getBottom() - 10, h.getBottom()); }
            g.setColour (k.curve); g.strokePath (histPath (d.hDnUp, h, 0, 12), stroke());
            ro.removeFromTop (16);
            readout (g, ro.removeFromTop (46), "LIFT", dbs (d.hDnUp.last()) + " dB", k.curve);
            readout (g, ro.removeFromTop (46), "LEVEL", juce::String (d.hDnLvl.last(), 1) + " dB", k.strong);
            para (g, "Lifts the quiet, sustained parts. Attacks are skipped, so RMS goes up while peaks stay put.", ro.withTrimmedTop (6), k.text.withAlpha (0.75f));
        }
    };

    //==================================================================== 7/8 MULTIBAND base
    struct MbBase : Page
    {
        Segmented band; bool limiterView; int dragXo = -1;
        std::function<void()> onBandChanged;
        R plot;
        MbBase (MassimoProcessor& pr, UiData& dd, const char* on, bool lim) : Page (pr, dd, on), limiterView (lim)
        {
            band.setItems ({ "1", "2", "3", "4", "5" }); band.setTooltip ("Band to edit");
            band.onChange = [this] (int b) { d.mbBand = b; rebind(); if (onBandChanged) onBandChanged(); };
            addAndMakeVisible (band);
        }
        virtual void rebind() = 0;
        int leftW() const override { return 200; }
        void layoutLeft (juce::Rectangle<int> r) override
        {
            onBtn.setBounds (r.removeFromTop (34)); r.removeFromTop (12);
            r.removeFromTop (16);
            band.setBounds (r.removeFromTop (40));
        }
        void paint (juce::Graphics& g) override
        {
            Page::paint (g);
            textAt (g, "BAND", R ((float) band.getX(), (float) band.getY() - 17, 80, 14), 11.5f, true, sk().text);
        }
        void syncBand() { band.select (d.mbBand, false); rebind(); }
        float xo (int i) const { return val (i == 0 ? "xo1" : i == 1 ? "xo2" : i == 2 ? "xo3" : "xo4"); }
        float X (float f) const { return plot.getX() + UiData::fToX (f, plot.getWidth()); }
        void paintDisplay (juce::Graphics& g, R r) override
        {
            auto& k = sk(); panel (g, r);
            plot = r.reduced (14, 12);
            freqGrid (g, plot);
            fade (g, d.specPath (d.specIn, plot, -10, -100), k.specIn, 0.45f);
            g.setColour (k.specOut.withAlpha (0.7f)); g.strokePath (d.specPath (d.specOut, plot, -10, -100, false), stroke());
            float edges[6] = { 20, xo (0), xo (1), xo (2), xo (3), 20000 };
            for (int b = 0; b < 5; ++b)
            {
                R br (X (edges[b]), plot.getY(), X (edges[b + 1]) - X (edges[b]), plot.getHeight());
                if (b == d.mbBand) { g.setColour (k.curve.withAlpha (0.08f)); g.fillRect (br); }
                float gr = limiterView ? d.mbLim[b] : d.mbComp[b];
                float hgt = juce::jmap (std::min (gr, 18.0f), 0.0f, 18.0f, 0.0f, plot.getHeight() * 0.7f);
                auto bar = br.withSizeKeepingCentre (std::min (34.0f, br.getWidth() * 0.4f), hgt).withY (plot.getY() + 22);
                g.setColour (limiterView ? k.hot.withAlpha (0.8f) : k.gr.withAlpha (0.8f));
                if (hgt > 0.5f) g.fillPath (squircleRect (bar, 3));
                auto tr = R (br.getX(), plot.getY() + 4, br.getWidth(), 14);
                textAt (g, juce::String (b + 1) + "   " + juce::String (-gr, 1) + " dB", tr, 10, true, b == d.mbBand ? k.strong : k.text, juce::Justification::centred);
                auto bid = [&] (const char* post) { return val (prm::bandId ("mb", b, post).toRawUTF8()); };
                juce::String sub = limiterView ? "CEIL " + juce::String (bid ("lthr"), 1) : "THR " + juce::String (bid ("thr"), 0) + "  " + juce::String (bid ("ratio"), 1) + ":1";
                textAt (g, sub, R (br.getX(), plot.getBottom() - 32, br.getWidth(), 12), 9.5f, true, k.text.withAlpha (0.7f), juce::Justification::centred);
            }
            for (int i = 0; i < 4; ++i)
            {
                float x = X (xo (i));
                g.setColour (dragXo == i ? k.accent : k.text.withAlpha (0.45f)); vline (g, x, plot.getY(), plot.getBottom());
                R h (x - 7, plot.getCentreY() - 7, 14, 14); g.setColour (k.body); g.fillPath (squircle (h));
                g.setColour (dragXo == i ? k.accent : k.text.withAlpha (0.6f)); g.strokePath (squircle (h), stroke());
            }
        }
        void dispDown (const juce::MouseEvent& e) override
        {
            dragXo = -1;
            for (int i = 0; i < 4; ++i) if (std::abs (e.position.x - X (xo (i))) < 8) { dragXo = i; gesture ("xo" + juce::String (i + 1), true); return; }
            float edges[6] = { 20, xo (0), xo (1), xo (2), xo (3), 20000 };
            for (int b = 0; b < 5; ++b) if (e.position.x >= X (edges[b]) && e.position.x < X (edges[b + 1])) { band.select (b, true); }
        }
        void dispDrag (const juce::MouseEvent& e) override
        { if (dragXo < 0) return; setParam ("xo" + juce::String (dragXo + 1), UiData::xToF (e.position.x - plot.getX(), plot.getWidth())); disp.repaint(); }
        void dispUp (const juce::MouseEvent&) override { if (dragXo >= 0) gesture ("xo" + juce::String (dragXo + 1), false); dragXo = -1; }
    };

    struct MbCompPage : MbBase
    {
        Knob *kThr, *kRatio, *kAtt, *kRel, *kGain;
        MbCompPage (MassimoProcessor& pr, UiData& dd) : MbBase (pr, dd, "on_mbc", false)
        {
            kThr = addKnob (prm::bandId ("mb", 0, "thr")); kRatio = addKnob (prm::bandId ("mb", 0, "ratio")); kAtt = addKnob (prm::bandId ("mb", 0, "att"));
            kRel = addKnob (prm::bandId ("mb", 0, "rel")); kGain = addKnob (prm::bandId ("mb", 0, "gain"));
            addKnob ("mb_coup"); addKnob ("mb_auto"); addKnob ("mb_gate");
        }
        void rebind() override
        {
            int b = d.mbBand;
            kThr->bind (st, prm::bandId ("mb", b, "thr")); kRatio->bind (st, prm::bandId ("mb", b, "ratio")); kAtt->bind (st, prm::bandId ("mb", b, "att"));
            kRel->bind (st, prm::bandId ("mb", b, "rel")); kGain->bind (st, prm::bandId ("mb", b, "gain"));
            disp.repaint();
        }
    };
    struct MbLimitPage : MbBase
    {
        Knob *kC, *kR;
        MbLimitPage (MassimoProcessor& pr, UiData& dd) : MbBase (pr, dd, "on_mbl", true)
        {
            kC = addKnob (prm::bandId ("mb", 0, "lthr")); kR = addKnob (prm::bandId ("mb", 0, "lrel"));
            for (auto id : { "xo1", "xo2", "xo3", "xo4" }) addKnob (id);
        }
        void rebind() override { int b = d.mbBand; kC->bind (st, prm::bandId ("mb", b, "lthr")); kR->bind (st, prm::bandId ("mb", b, "lrel")); disp.repaint(); }
    };

    //==================================================================== 9 HF
    struct HfPage : Page
    {
        bool dragF = false; R plot;
        HfPage (MassimoProcessor& pr, UiData& dd) : Page (pr, dd, "on_hf")
        { for (auto id : { "hf_freq", "hf_thr", "hf_ratio", "hf_rel", "hf_cut" }) addKnob (id); }
        void paintDisplay (juce::Graphics& g, R r) override
        {
            auto& k = sk(); panel (g, r);
            auto in = r.reduced (14, 12); auto ro = in.removeFromRight (260); in.removeFromRight (14);
            plot = in;
            freqGrid (g, plot); dbGrid (g, plot, -10, -100, 15, false);
            fade (g, d.specPath (d.specIn, plot, -10, -100), k.specIn, 0.5f);
            g.setColour (k.specOut); g.strokePath (d.specPath (d.specOut, plot, -10, -100, false), stroke());
            float x = plot.getX() + UiData::fToX (val ("hf_freq"), plot.getWidth());
            g.setColour (k.accent.withAlpha (0.12f)); g.fillRect (R (x, plot.getY(), plot.getRight() - x, plot.getHeight()));
            g.setColour (k.accent); vline (g, x, plot.getY(), plot.getBottom());
            textAt (g, "HF BAND", { x + 6, plot.getY() + 4, 80, 12 }, 9.5f, true, k.accent);
            textAt (g, U ("HF/FULL (DIFF) · THRESHOLD · GR"), ro.removeFromTop (16), 9.5f, true, k.text.withAlpha (0.7f));
            auto h1 = ro.removeFromTop (120);
            g.setColour (k.text.withAlpha (0.06f)); g.fillPath (squircleRect (h1, 3));
            g.setColour (k.specIn); g.strokePath (histPath (d.hHfDiff, h1.reduced (2), -40, 0), stroke());
            float ty = juce::jmap (val ("hf_thr"), -40.0f, 0.0f, h1.getBottom() - 2, h1.getY() + 2); g.setColour (k.accent); line (g, juce::Line<float> { h1.getX(), ty, h1.getRight(), ty });
            fade (g, histPath (d.hHfGR, h1.reduced (2), 18, 0, true, false), k.hot, 1.0f);
            ro.removeFromTop (12);
            auto row = ro.removeFromTop (48);
            readout (g, row.removeFromLeft (row.getWidth() * 0.5f), "HF REDUCTION", dbs (-d.hHfGR.last()) + " dB", d.hHfGR.last() > 0.1f ? k.hot : k.strong);
            readout (g, row, "HF vs FULL", juce::String (d.hHfDiff.last(), 1) + " dB", k.strong);
            ro.removeFromTop (6);
            para (g, "Cymbals and esses hit the limiter first. Taming them relative to the whole mix, not absolutely, keeps the top open and gives the limiter less to grab.", ro, k.text.withAlpha (0.75f));
        }
        void dispDown (const juce::MouseEvent& e) override
        { dragF = plot.contains (e.position) && std::abs (e.position.x - (plot.getX() + UiData::fToX (val ("hf_freq"), plot.getWidth()))) < 10; if (dragF) gesture ("hf_freq", true); }
        void dispDrag (const juce::MouseEvent& e) override { if (dragF) { setParam ("hf_freq", UiData::xToF (e.position.x - plot.getX(), plot.getWidth())); disp.repaint(); } }
        void dispUp (const juce::MouseEvent&) override { if (dragF) gesture ("hf_freq", false); dragF = false; }
    };

    //==================================================================== 10 LIMITER
    struct LimiterPage : Page
    {
        FlatButton tp { "TRUE PEAK" };
        LimiterPage (MassimoProcessor& pr, UiData& dd) : Page (pr, dd, "on_lim")
        {
            tp.bind (st, "lim_tp"); addLeft (tp);
            for (auto id : { "lim_ceil", "lim_look", "lim_rel", "lim_auto", "lim_link" }) addKnob (id);
        }
        void paintDisplay (juce::Graphics& g, R r) override
        {
            auto& k = sk(); panel (g, r);
            auto in = r.reduced (14, 12); auto ro = in.removeFromRight (170); in.removeFromRight (12);
            textAt (g, U ("OUTPUT PEAK (FILLED) · GAIN REDUCTION (FROM TOP)"), in.removeFromTop (16), 9.5f, true, k.text.withAlpha (0.7f));
            dbGrid (g, in, 0, -30, 3, true);
            fade (g, histPath (d.hOutPk, in, -30, 0, false, true), k.specIn, 0.65f);
            float cy = juce::jmap (val ("lim_ceil") + val ("out_gain"), -30.0f, 0.0f, in.getBottom(), in.getY());
            g.setColour (k.accent); hline (g, cy, in.getX(), in.getRight());
            textAt (g, "CEILING", { in.getX() + 6, cy + 2, 80, 12 }, 9.5f, true, k.accent);
            fade (g, histPath (d.hLimGR, in, 30, 0, true, false), k.hot, 0.85f);
            ro.removeFromTop (16);
            readout (g, ro.removeFromTop (46), "GAIN REDUCTION", dbs (-d.rdLimGR) + " dB", k.hot);
            readout (g, ro.removeFromTop (46), "AVERAGE GR", dbs (-d.rdAvgGR) + " dB", k.strong);
            readout (g, ro.removeFromTop (46), "TRUE PEAK MAX", juce::String (p.tpMax.get(), 2) + " dBTP", p.tpMax.get() > val ("lim_ceil") + 0.05f ? k.hot : k.strong);
            readout (g, ro.removeFromTop (46), "LATENCY", juce::String ((double) p.getLatencySamples() * 1000.0 / p.getFs(), 1) + " ms", k.strong);
        }
    };

    //==================================================================== 11 OPTIMIZE
    struct OptimizePage : Page
    {
        FlatButton on { "AUTO DRIVE" }, reset { "RESET" };
        OptimizePage (MassimoProcessor& pr, UiData& dd) : Page (pr, dd, "")
        {
            on.bind (st, "op_on"); addLeft (on);
            reset.setClickingTogglesState (false); reset.setTooltip ("Reset integrated loudness and true-peak max");
            reset.onClick = [this] { p.resetLoudness = true; }; addLeft (reset);
            for (auto id : { "op_target", "op_speed", "op_max", "op_budget" }) addKnob (id);
        }
        void paintDisplay (juce::Graphics& g, R r) override
        {
            auto& k = sk(); panel (g, r);
            auto in = r.reduced (14, 12);
            auto left = in.removeFromLeft (290); in.removeFromLeft (16);
            auto lufs = [] (float v) { return v > -99 ? juce::String (v, 1) : juce::String (U ("—")); };
            auto grid = left.removeFromTop (150);
            auto cell = [&] (int i) { float w = grid.getWidth() / 2.0f, h = grid.getHeight() / 3.0f; return R (grid.getX() + (i % 2) * w, grid.getY() + (i / 2) * h, w, h); };
            readout (g, cell (0), "MOMENTARY", lufs (d.rdLufsM) + " LUFS", k.strong);
            readout (g, cell (1), "SHORT-TERM", lufs (d.rdLufsS) + " LUFS", k.curve);
            readout (g, cell (2), "INTEGRATED", lufs (d.rdLufsI) + " LUFS", k.strong);
            readout (g, cell (3), "TRUE PEAK MAX", juce::String (p.tpMax.get(), 1) + " dBTP", k.strong);
            readout (g, cell (4), "PLR", d.rdLufsI > -99 ? juce::String (p.tpMax.get() - d.rdLufsI, 1) + " LU" : juce::String (U ("—")), k.strong);
            readout (g, cell (5), "AUTO DRIVE", dbs (d.rdAuto) + " dB", val ("op_on") > 0.5f ? k.accent : k.text.withAlpha (0.5f));
            left.removeFromTop (10);
            textAt (g, "DAMAGE BUDGET  (AVERAGE LIMITER GR)", left.removeFromTop (14), 9.5f, true, k.text.withAlpha (0.7f));
            float bud = val ("op_budget"), used = d.rdAvgGR;
            hbar (g, left.removeFromTop (12), used / std::max (0.5f, bud), used > bud ? k.hot : k.curve);
            textAt (g, juce::String (used, 1) + " / " + juce::String (bud, 1) + " dB", left.removeFromTop (18), 10.5f, true, k.strong);
            left.removeFromTop (6);
            para (g, "AUTO DRIVE pushes the drive until short-term loudness reaches the target, but backs off the moment the limiter works harder than the budget. It never chases silence or fades.", left, k.text.withAlpha (0.75f));
            // history
            textAt (g, U ("SHORT-TERM LOUDNESS · TARGET · AUTO DRIVE (LINE, 0–24 dB)"), in.removeFromTop (16), 9.5f, true, k.text.withAlpha (0.7f));
            dbGrid (g, in, -2, -32, 3, true);
            float t = val ("op_target");
            float y0 = juce::jmap (t + 1.0f, -32.0f, -2.0f, in.getBottom(), in.getY()), y1 = juce::jmap (t - 1.0f, -32.0f, -2.0f, in.getBottom(), in.getY());
            g.setColour (k.accent.withAlpha (0.12f)); g.fillRect (R (in.getX(), y0, in.getWidth(), y1 - y0));
            g.setColour (k.accent); hline (g, ((y0 + y1) * 0.5f), in.getX(), in.getRight());
            fade (g, histPath (d.hLufsS, in, -32, -2, false, true), k.curve, 0.25f);
            g.setColour (k.curve); g.strokePath (histPath (d.hLufsS, in, -32, -2), stroke());
            g.setColour (k.strong.withAlpha (0.8f)); g.strokePath (histPath (d.hAuto, in, 0, 24), stroke());
        }
    };
}
