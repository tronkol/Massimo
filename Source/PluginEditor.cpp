#include "PluginEditor.h"

using namespace ui;

static juce::PropertiesFile& settings()
{
    static juce::PropertiesFile::Options o = []
    {
        juce::PropertiesFile::Options x; x.applicationName = "MASSIMO"; x.filenameSuffix = ".settings";
        x.folderName = "MASSIMO"; x.osxLibrarySubFolder = "Application Support"; return x;
    }();
    static juce::PropertiesFile f (o);
    return f;
}

//==============================================================================
MassimoContent::MassimoContent (MassimoProcessor& p) : proc (p), data (p)
{
    setSkin (settings().getIntValue ("skin", 0));
    setLookAndFeel (&laf);

    for (int i = 0; i < (int) presets::list().size(); ++i) presetBox.addItem (presets::list()[(size_t) i].name, i + 1);
    presetBox.setTextWhenNothingSelected ("PRESET");
    presetBox.onChange = [this] { int i = presetBox.getSelectedId() - 1; if (i >= 0) presets::apply (proc.apvts, i); };
    presetBox.setTooltip ("Factory presets");
    addAndMakeVisible (presetBox);

    for (int i = 0; i < (int) ui::skins().size(); ++i) skinBox.addItem (ui::skins()[(size_t) i].name, i + 1);
    skinBox.setSelectedId (ui::skinIndex() + 1, juce::dontSendNotification);
    skinBox.onChange = [this] { setSkin (skinBox.getSelectedId() - 1); };
    skinBox.setTooltip ("Skin (remembered for every instance)");
    addAndMakeVisible (skinBox);

    addAndMakeVisible (holder);
    holder.setInterceptsMouseClicks (false, true);
    auto* chain = new pages::ChainPage (proc, data);
    chain->goToPage = [this] (int pg) { goTo (pg); };
    pageList.add (chain);
    pageList.add (new pages::PhasePage (proc, data));
    pageList.add (new pages::AgcPage (proc, data));
    pageList.add (new pages::StereoPage (proc, data));
    pageList.add (new pages::EqPage (proc, data));
    pageList.add (new pages::BassPage (proc, data));
    pageList.add (new pages::DensityPage (proc, data));
    auto* mbc = new pages::MbCompPage (proc, data); auto* mbl = new pages::MbLimitPage (proc, data);
    mbc->onBandChanged = [mbl] { mbl->syncBand(); }; mbl->onBandChanged = [mbc] { mbc->syncBand(); };
    pageList.add (mbc); pageList.add (mbl);
    pageList.add (new pages::HfPage (proc, data));
    pageList.add (new pages::LimiterPage (proc, data));
    pageList.add (new pages::OptimizePage (proc, data));
    for (auto* pg : pageList) holder.addAndMakeVisible (pg);

    deltaBtn.bind (proc.apvts, "delta"); deltaBtn.accentWhenOn = true; addAndMakeVisible (deltaBtn);
    matchBtn.bind (proc.apvts, "match"); matchBtn.accentWhenOn = true; addAndMakeVisible (matchBtn);

    current = juce::jlimit (0, pageList.size() - 1, settings().getIntValue ("page", 0));
    setSize (W, H);
    goTo (current, false);
}

MassimoContent::~MassimoContent() { setLookAndFeel (nullptr); }

void MassimoContent::setSkin (int s)
{
    ui::skinIndex() = juce::jlimit (0, (int) ui::skins().size() - 1, s);
    settings().setValue ("skin", ui::skinIndex()); settings().saveIfNeeded();
    laf.refresh();
    skinBox.setSelectedId (ui::skinIndex() + 1, juce::dontSendNotification);
    sendLookAndFeelChange();
    repaint();
    if (onSkinChanged) onSkinChanged (ui::skinIndex());
}

juce::Rectangle<int> MassimoContent::tabBounds (int i) const
{
    const int x0 = 16, w = (W - 32) / tabNames.size();
    return { x0 + i * w, kHeader, w, kTabs };
}

void MassimoContent::resized()
{
    presetBox.setBounds (W - 16 - 120 - 10 - 190, 13, 190, 34);
    skinBox.setBounds (W - 16 - 120, 13, 120, 34);
    const int pw = W - kMeters, ph = H - kHeader - kTabs - kFooter;
    holder.setBounds (0, kHeader + kTabs, pw, ph);
    for (int i = 0; i < pageList.size(); ++i) pageList[i]->setBounds (i * pw, 0, pw, ph);
    holder.setSize (pw, ph);
    for (int i = 0; i < pageList.size(); ++i) pageList[i]->setTopLeftPosition ((int) std::round (i * pw - curX), 0);
    deltaBtn.setBounds (W - 16 - 96 - 10 - 96, H - kFooter + 9, 96, 34);
    matchBtn.setBounds (W - 16 - 96, H - kFooter + 9, 96, 34);
}

void MassimoContent::goTo (int page, bool animate)
{
    page = juce::jlimit (0, pageList.size() - 1, page);
    const float pw = (float) (W - kMeters);
    current = page; settings().setValue ("page", page);
    if (auto* mb = dynamic_cast<pages::MbBase*> (pageList[page])) mb->syncBand();
    fromX = curX; toX = page * pw;
    barFrom = barX; barTo = (float) tabBounds (page).getX();
    if (! animate) { curX = toX; barX = barTo; animating = false; resized(); repaint(); return; }
    animStart = juce::Time::getMillisecondCounterHiRes(); animating = true;
}

void MassimoContent::tick()
{
    data.tick();
    if (animating)
    {
        double t = juce::jlimit (0.0, 1.0, (juce::Time::getMillisecondCounterHiRes() - animStart) / 600.0);
        float e = (float) ((1.0 - std::pow (2.0, -7.0 * t)) / (1.0 - std::pow (2.0, -7.0)));
        curX = fromX + (toX - fromX) * e; barX = barFrom + (barTo - barFrom) * e;
        if (t >= 1.0) { animating = false; curX = toX; barX = barTo; }
        const float pw = (float) (W - kMeters);
        for (int i = 0; i < pageList.size(); ++i) pageList[i]->setTopLeftPosition ((int) std::round (i * pw - curX), 0);
    }
    const float pw = (float) (W - kMeters);
    for (int i = 0; i < pageList.size(); ++i)
        if (std::abs (i * pw - curX) < pw) pageList[i]->tick();
    repaint (0, kHeader, W, kTabs);
    repaint (onAirRect().expanded (4).toNearestInt());
    repaint (W - kMeters, kHeader + kTabs, kMeters, H - kHeader - kTabs);
    repaint (0, H - kFooter, W, kFooter);
}

void MassimoContent::paint (juce::Graphics& g)
{
    auto& k = sk();
    g.fillAll (k.bg);
    // header: rack strip with a soft gradient
    fillGradRect (g, { 0, 0, (float) W, (float) kHeader }, k.band, 0.06f);
    wordmark (g, "MASSIMO", { 20, 17, 190, 26 }, k.strong);
    g.setColour (k.text); g.setFont (font (11, true));
    g.drawText ("BROADCAST LOUDNESS PROCESSOR", 226, 17, 230, 13, juce::Justification::centredLeft);
    g.setColour (k.text.withAlpha (0.65f)); g.setFont (font (11));
    g.drawText ("as loud as it gets, nothing broken", 226, 31, 230, 13, juce::Justification::centredLeft);
    paintOnAir (g, onAirRect());

    // tabs strip
    fillGradRect (g, { 0, (float) kHeader, (float) W, (float) kTabs }, down (k.band, 0.04f), 0.03f);
    for (int i = 0; i < tabNames.size(); ++i)
    {
        auto r = tabBounds (i).toFloat();
        bool sel = i == current;
        juce::String on = tabOn[i];
        float tw = juce::GlyphArrangement::getStringWidth (font (12, true), tabNames[i]);
        float lightW = on.isNotEmpty() ? 14.0f : 0.0f;
        float x0 = r.getCentreX() - (tw + lightW) * 0.5f;
        if (on.isNotEmpty())
            led (g, juce::Rectangle<float> (x0, r.getCentreY() - 4, 8, 8), k.arc, proc.pv (on.toRawUTF8()) > 0.5f, k.text.withAlpha (0.2f));
        g.setColour (sel ? k.strong : (hoverTab == i ? k.strong.withAlpha (0.85f) : k.text));
        g.setFont (font (12, true));
        g.drawText (tabNames[i], juce::Rectangle<float> (x0 + lightW, r.getY(), tw + 4, r.getHeight() - 2), juce::Justification::centredLeft);
    }
    {
        float w = (float) tabBounds (0).getWidth();
        g.setColour (k.strong); g.fillPath (squircleRect ({ barX + 12, (float) (kHeader + kTabs) - 4.0f, w - 24, LW + 0.6f }, 1.5f));
    }

    paintMeters (g, juce::Rectangle<float> ((float) (W - kMeters), (float) (kHeader + kTabs), (float) kMeters, (float) (H - kHeader - kTabs - kFooter)));
    paintFooter (g, juce::Rectangle<float> (0, (float) (H - kFooter), (float) W, (float) kFooter));
}

void MassimoContent::paintMeters (juce::Graphics& g, juce::Rectangle<float> r)
{
    auto& k = sk();
    r = r.reduced (6, 10).withTrimmedRight (8);
    auto panelR = r; fillGrad (g, squircleRect (panelR, 8), panelR, k.band, 0.05f);
    r = r.reduced (6, 10);
    auto lab = r.removeFromTop (16); auto val = r.removeFromBottom (24); r.removeFromBottom (6); r.removeFromTop (4);
    float w = r.getWidth() / 3.0f;
    const char* names[3] = { "IN", "GR", "OUT" };
    const int nSeg = 42; const float gap = 2.0f, segH = (r.getHeight() - gap * (nSeg - 1)) / nSeg;
    for (int i = 0; i < 3; ++i)
    {
        auto col = juce::Rectangle<float> (r.getX() + i * w, r.getY(), w, r.getHeight());
        auto bar = col.withSizeKeepingCentre (std::min (14.0f, w - 8), col.getHeight());
        g.setColour (k.text); g.setFont (font (10.5f, true));
        g.drawText (names[i], juce::Rectangle<float> (col.getX() - 4, lab.getY(), col.getWidth() + 8, lab.getHeight()), juce::Justification::centred);
        float lit; int holdSeg = -1; juce::String txt;
        if (i == 1) { lit = juce::jlimit (0.0f, 1.0f, data.limGR / 18.0f); txt = pages::dbs (-data.limGR); }
        else
        {
            float v = i == 0 ? data.inPk : data.outPk, hold = i == 0 ? data.inHold : data.outHold;
            auto fr = [] (float db) { return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 63.0f); };
            lit = fr (v); holdSeg = (int) std::round (fr (hold) * nSeg) - 1;
            txt = hold > -99 ? juce::String (hold, 1) : juce::String ("-inf");
        }
        int nLit = (int) std::round (lit * nSeg);
        for (int sgi = 0; sgi < nSeg; ++sgi)
        {
            // GR fills from the top, IN/OUT from the bottom
            int idx = i == 1 ? nSeg - 1 - sgi : sgi;
            float y = bar.getBottom() - (idx + 1) * segH - idx * gap;
            juce::Rectangle<float> sr (bar.getX(), y, bar.getWidth(), segH);
            bool on = sgi < nLit || (i != 1 && sgi == holdSeg);
            float frac = (float) sgi / nSeg;
            juce::Colour c = i == 1 ? k.hot : (i == 0 ? k.specIn.interpolatedWith (k.strong, 0.45f) : (frac > 0.93f ? k.hot : frac > 0.82f ? k.accent : k.curve));
            if (i == 0 && frac > 0.93f) c = k.hot;
            g.setColour (on ? c : k.text.withAlpha (0.08f));
            g.fillRoundedRectangle (sr, 1.5f);
        }
        auto vr = juce::Rectangle<float> (col.getX() + 1, val.getY(), col.getWidth() - 2, val.getHeight());
        lcd (g, vr, k.body);
        g.setColour (k.strong); g.setFont (font (10.5f, true));
        g.drawText (txt, vr, juce::Justification::centred);
    }
}

void MassimoContent::paintOnAir (juce::Graphics& g, juce::Rectangle<float> r)
{
    // broadcast-style loudness display: big short-term value + bar against the target
    auto& k = sk();
    lcd (g, r, down (k.band, 0.10f));
    auto in = r.reduced (12, 6);
    float st = proc.lufsS.get();
    bool live = st > -70;
    led (g, juce::Rectangle<float> (9, 9).withCentre ({ in.getX() + 5, in.getCentreY() }), k.hot, live, k.text.withAlpha (0.2f));
    in.removeFromLeft (18);
    g.setColour (k.text); g.setFont (font (10, true));
    g.drawText (live ? "ON AIR" : "IDLE", in.removeFromLeft (48), juce::Justification::centredLeft);
    auto num = in.removeFromLeft (96);
    g.setColour (k.strong); g.setFont (font (22, true));
    g.drawText (live ? juce::String (st, 1) : juce::String ("--.-"), num, juce::Justification::centredRight);
    g.setColour (k.text); g.setFont (font (10, true));
    g.drawText ("LUFS S", in.removeFromLeft (52).withTrimmedLeft (6), juce::Justification::centredLeft);
    // bar: -24 .. -4 with the target marked
    auto bar = in.withSizeKeepingCentre (in.getWidth(), 10);
    const int n = 20; float gw = 2.0f, sw = (bar.getWidth() - gw * (n - 1)) / n;
    float tgt = proc.pv ("op_target");
    for (int i = 0; i < n; ++i)
    {
        float v = -24.0f + 20.0f * (i + 0.5f) / n;
        bool on = live && st >= v;
        juce::Rectangle<float> sr (bar.getX() + i * (sw + gw), bar.getY(), sw, bar.getHeight());
        g.setColour (on ? (v > tgt + 1 ? k.hot : std::abs (v - tgt) <= 1 ? k.accent : k.curve) : k.text.withAlpha (0.10f));
        g.fillRoundedRectangle (sr, 1.5f);
    }
    float tx = bar.getX() + bar.getWidth() * (tgt + 24.0f) / 20.0f;
    g.setColour (k.strong); g.fillRect (juce::Rectangle<float> (tx - LW * 0.5f, bar.getY() - 4, LW, bar.getHeight() + 8));
}

void MassimoContent::paintFooter (juce::Graphics& g, juce::Rectangle<float> r)
{
    auto& k = sk();
    fillGradRect (g, r, k.band, 0.06f);
    auto x = r.reduced (16, 9);
    auto item = [&] (const juce::String& lbl, const juce::String& v, juce::Colour c, float w)
    {
        auto c1 = x.removeFromLeft (w); x.removeFromLeft (8);
        lcd (g, c1, down (k.band, 0.08f));
        auto in = c1.reduced (10, 0);
        g.setColour (k.text); g.setFont (font (9.5f, true)); g.drawText (lbl, in.removeFromTop (c1.getHeight() * 0.5f).withTrimmedTop (2), juce::Justification::bottomLeft);
        g.setColour (c); g.setFont (font (12.5f, true)); g.drawText (v, in.withTrimmedBottom (2), juce::Justification::topLeft);
    };
    auto lu = [] (float v) { return v > -99 ? juce::String (v, 1) : juce::String (juce::String::fromUTF8 ("—")); };
    item ("MOMENTARY", lu (proc.lufsM.get()) + " LUFS", k.strong, 112);
    item ("SHORT-TERM", lu (proc.lufsS.get()) + " LUFS", k.curve, 112);
    item ("INTEGRATED", lu (proc.lufsI.get()) + " LUFS", k.strong, 112);
    item ("TRUE PEAK", juce::String (proc.tpMax.get(), 1) + " dBTP", proc.tpMax.get() > proc.pv ("lim_ceil") + 0.05f ? k.hot : k.strong, 104);
    item ("DRIVE", proc.pv ("on_lim") > 0.5f ? pages::dbs (proc.effDrive.get()) + " dB" : juce::String ("BYPASS"), proc.pv ("on_lim") > 0.5f ? k.strong : k.text.withAlpha (0.5f), 94);
    item ("AUTO", proc.pv ("op_on") > 0.5f ? pages::dbs (proc.autoDrive.get()) + " dB" : juce::String ("OFF"), proc.pv ("op_on") > 0.5f ? k.accent : k.text.withAlpha (0.5f), 94);
    item ("MATCH", proc.pv ("match") > 0.5f ? pages::dbs (proc.matchGain.get()) + " dB" : juce::String ("OFF"), proc.pv ("match") > 0.5f ? k.accent : k.text.withAlpha (0.5f), 94);
}

void MassimoContent::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < tabNames.size(); ++i)
        if (tabBounds (i).contains (e.getPosition())) { goTo (i); return; }
}

void MassimoContent::mouseMove (const juce::MouseEvent& e)
{
    int h = -1;
    for (int i = 0; i < tabNames.size(); ++i) if (tabBounds (i).contains (e.getPosition())) h = i;
    if (h != hoverTab) { hoverTab = h; repaint (0, kHeader, W, kTabs); }
}

//==============================================================================
MassimoEditor::MassimoEditor (MassimoProcessor& p) : AudioProcessorEditor (p), proc (p), content (p)
{
    addAndMakeVisible (content);
    setResizable (true, true);
    const double ratio = (double) MassimoContent::W / MassimoContent::H;
    setResizeLimits ((int) (MassimoContent::W * 0.6), (int) (MassimoContent::H * 0.6), MassimoContent::W * 2, MassimoContent::H * 2);
    getConstrainer()->setFixedAspectRatio (ratio);
    double sc = settings().getDoubleValue ("scale", 1.0);
    setSize ((int) (MassimoContent::W * sc), (int) (MassimoContent::H * sc));
    startTimerHz (60);
}

MassimoEditor::~MassimoEditor() { stopTimer(); }

void MassimoEditor::resized()
{
    float sc = (float) getWidth() / (float) MassimoContent::W;
    content.setTransform (juce::AffineTransform::scale (sc));
    content.setBounds (0, 0, MassimoContent::W, MassimoContent::H);
    settings().setValue ("scale", (double) sc);
}

juce::AudioProcessorEditor* MassimoProcessor::createEditor() { return new MassimoEditor (*this); }
