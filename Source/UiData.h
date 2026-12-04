#pragma once
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"
#include <unordered_map>

// Everything the displays need, pulled from the processor once per frame on the message thread.
struct Hist
{
    std::vector<float> v; int pos = 0;
    explicit Hist (int n = 420, float init = -100.0f) : v ((size_t) n, init) {}
    void push (float x) { v[(size_t) pos] = x; pos = (pos + 1) % (int) v.size(); }
    int size() const { return (int) v.size(); }
    float at (int i) const { return v[(size_t) ((pos + i) % (int) v.size())]; } // 0 = oldest
    float last() const { return v[(size_t) ((pos - 1 + (int) v.size()) % (int) v.size())]; }
    void fill (float x) { std::fill (v.begin(), v.end(), x); }
};

struct Ring
{
    std::vector<float> l, r; int pos = 0;
    explicit Ring (int n) : l ((size_t) n), r ((size_t) n) {}
    int size() const { return (int) l.size(); }
    void push (const float* a, const float* b, int n)
    { for (int i = 0; i < n; ++i) { l[(size_t) pos] = a[i]; r[(size_t) pos] = b[i]; pos = (pos + 1) % size(); } }
    float L (int i) const { return l[(size_t) ((pos + i) % size())]; } // 0 = oldest
    float R (int i) const { return r[(size_t) ((pos + i) % size())]; }
};

struct UiData
{
    static constexpr int fftOrder = 12, fftSize = 1 << fftOrder, nBins = fftSize / 2;
    MassimoProcessor& p;
    juce::dsp::FFT fft { fftOrder };
    std::vector<float> win, work;
    Ring rin { 8192 }, rout { 8192 }, rphIn { 16384 }, rphOut { 16384 };
    std::vector<float> specIn = std::vector<float> (nBins, -120.0f), specOut = std::vector<float> (nBins, -120.0f);

    // phase scope: a window around the loudest recent peak, morphed smoothly frame to frame
    static constexpr int scopeLen = 1024;
    std::vector<float> scIn = std::vector<float> (scopeLen), scOut = std::vector<float> (scopeLen);
    float phPosIn = 0, phNegIn = 0, phPosOut = 0, phNegOut = 0;

    // histories (one smoothed value per frame)
    Hist hLufsS, hLufsInM, hAuto { 420, 0 }, hAvgGR { 420, 0 }, hAgcLvl, hAgcGain { 420, 0 }, hAgcGate { 420, 0 },
         hDnLvl, hDnUp { 420, 0 }, hDnTr { 420, 0 }, hCorr { 420, 1 }, hSideGR { 420, 0 }, hEnh { 420, 0 },
         hHfGR { 420, 0 }, hHfDiff, hLimGR { 420, 0 }, hOutPk, hSubGR { 420, 0 }, hPhRed { 420, 0 };
    float mbComp[5] {}, mbLim[5] {}, mbLvl[5] { -100, -100, -100, -100, -100 };
    float inPk = -100, outPk = -100, limGR = 0, inHold = -100, outHold = -100; float inHoldT = 0, outHoldT = 0;
    // smoothed readouts (numbers don't jump)
    float rdLufsS = -100, rdLufsM = -100, rdLufsI = -100, rdAuto = 0, rdAvgGR = 0, rdDrive = 0, rdLimGR = 0, rdPhRed = 0, rdCorr = 1;
    double lastT = 0; float dt = 1.0f / 60.0f, fixedDt = 0.0f; // fixedDt: offline renders
    std::unordered_map<const void*, float> st; // per-history smoothing state
    float latestLimGR = 0, latestOutPk = -100;
    int mbBand = 0; // selected band in the MB pages (UI only)
    int frame = 0;

    explicit UiData (MassimoProcessor& pr) : p (pr)
    {
        win.resize (fftSize); work.resize (fftSize * 2);
        for (int i = 0; i < fftSize; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (fftSize - 1));
    }

    // frame-rate independent one-pole: tau in seconds (separate up/down)
    float coef (float tau) const { return 1.0f - std::exp (-dt / std::max (1.0e-3f, tau)); }
    void ballistic (float& v, float target, float tauUp, float tauDown) { v += (target - v) * coef (target > v ? tauUp : tauDown); }
    void pushS (Hist& h, float x, float tau = 0.06f)
    {
        auto it = st.find (&h); if (it == st.end()) it = st.emplace (&h, x).first;
        it->second += (x - it->second) * coef (tau); h.push (it->second);
    }

    void spectrum (const Ring& rg, std::vector<float>& dst)
    {
        std::fill (work.begin(), work.end(), 0.0f);
        int n0 = rg.size() - fftSize;
        for (int i = 0; i < fftSize; ++i) work[(size_t) i] = 0.5f * (rg.L (n0 + i) + rg.R (n0 + i)) * win[(size_t) i];
        fft.performFrequencyOnlyForwardTransform (work.data(), true);
        const float norm = 2.0f / (fftSize * 0.5f), aUp = coef (0.035f), aDown = coef (0.30f);
        for (int b = 0; b < nBins; ++b)
        {
            float db = juce::Decibels::gainToDecibels (work[(size_t) b] * norm + 1e-9f, -140.0f);
            float f = (float) b * (float) p.getFs() / fftSize;
            if (f > 1) db += 4.5f * std::log2 (f / 1000.0f); // pink tilt so music looks flat
            auto& d = dst[(size_t) b]; d += (db - d) * (db > d ? aUp : aDown);
        }
    }

    void tick()
    {
        ++frame;
        double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        dt = fixedDt > 0 ? fixedDt : (lastT > 0 ? (float) juce::jlimit (1.0 / 240.0, 0.1, now - lastT) : 1.0f / 60.0f); lastT = now;

        p.fifoIn.pull ([this] (const float* a, const float* b, int n) { rin.push (a, b, n); });
        p.fifoOut.pull ([this] (const float* a, const float* b, int n) { rout.push (a, b, n); });
        p.fifoPhIn.pull ([this] (const float* a, const float* b, int n) { rphIn.push (a, b, n); });
        p.fifoPhOut.pull ([this] (const float* a, const float* b, int n) { rphOut.push (a, b, n); });
        spectrum (rin, specIn); spectrum (rout, specOut);

        // phase scope: centre on the loudest peak of the last ~90 ms, morph toward it (no jumps)
        {
            int n = rphIn.size(), look = 4096, best = n - scopeLen; float bv = -1;
            for (int i = n - look - scopeLen / 2; i < n - scopeLen / 2; ++i) { float a = std::abs (rphIn.L (i)); if (a > bv) { bv = a; best = i; } }
            int s0 = best - scopeLen / 2; float a = coef (0.09f);
            for (int i = 0; i < scopeLen; ++i)
            {
                scIn[(size_t) i]  += (rphIn.L (s0 + i)  - scIn[(size_t) i])  * a;
                scOut[(size_t) i] += (rphOut.L (s0 + i) - scOut[(size_t) i]) * a;
            }
        }
        // the processor resets these on read: a frame without new audio returns the sentinel -> keep the old value
        auto takeLin = [] (mx::AtomicMax& m, float& v, float tauUp, float tauDn, UiData& u)
        { float x = m.take (-1.0f); if (x >= 0.0f) u.ballistic (v, x, tauUp, tauDn); };
        takeLin (p.phase.posIn, phPosIn, 0.03f, 0.6f, *this); takeLin (p.phase.negIn, phNegIn, 0.03f, 0.6f, *this);
        takeLin (p.phase.posOut, phPosOut, 0.03f, 0.6f, *this); takeLin (p.phase.negOut, phNegOut, 0.03f, 0.6f, *this);

        pushS (hLufsS, p.lufsS.get(), 0.15f); pushS (hLufsInM, p.inLufsM.get(), 0.12f); pushS (hAuto, p.autoDrive.get(), 0.2f); pushS (hAvgGR, p.avgGR.get(), 0.2f);
        pushS (hAgcLvl, p.agc.level.get()); pushS (hAgcGain, p.agc.gain.get()); pushS (hAgcGate, p.agc.gated.get(), 0.1f);
        pushS (hDnLvl, p.density.level.get()); pushS (hDnUp, p.density.upGain.get()); pushS (hDnTr, p.density.transient.get(), 0.03f);
        pushS (hCorr, p.stereo.corr.get(), 0.1f); pushS (hSideGR, p.stereo.sideGR.get()); pushS (hEnh, p.stereo.enhGain.get());
        pushS (hHfGR, p.hf.gr.get(), 0.04f); pushS (hHfDiff, p.hf.diff.get()); pushS (hSubGR, p.bass.subGR.get(), 0.04f); pushS (hPhRed, p.phase.reduction.get(), 0.25f);

        { float x = p.lim.gr.take (-1.0f); if (x >= 0.0f) latestLimGR = x; }
        ballistic (limGR, latestLimGR, 0.01f, 0.25f); pushS (hLimGR, latestLimGR, 0.025f);
        for (int b = 0; b < 5; ++b)
        {
            float c = p.mb.grComp[b].take (-1.0f), l = p.mb.grLim[b].take (-1.0f), v = p.mb.lvl[b].take (-500.0f);
            if (c >= 0) ballistic (mbComp[b], c, 0.02f, 0.30f);
            if (l >= 0) ballistic (mbLim[b], l, 0.01f, 0.25f);
            if (v > -400) ballistic (mbLvl[b], v, 0.02f, 0.4f);
        }
        float ip = p.inPeak.take (-500.0f), op = p.outPeak.take (-500.0f);
        if (op > -400) latestOutPk = op;
        if (ip > -400) ballistic (inPk, ip, 0.01f, 0.35f);
        ballistic (outPk, latestOutPk, 0.01f, 0.35f); pushS (hOutPk, latestOutPk, 0.02f);
        auto hold = [this] (float v, float& h, float& t) { if (v >= h) { h = v; t = 1.5f; } else if ((t -= dt) < 0) ballistic (h, v, 0.01f, 0.6f); };
        hold (inPk, inHold, inHoldT); hold (outPk, outHold, outHoldT);

        // readouts
        auto rd = [this] (float& v, float x, float tau) { if (v < -99 || x < -99) v = x; else v += (x - v) * coef (tau); };
        rd (rdLufsS, p.lufsS.get(), 0.25f); rd (rdLufsM, p.lufsM.get(), 0.15f); rd (rdLufsI, p.lufsI.get(), 0.3f);
        rd (rdAuto, p.autoDrive.get(), 0.25f); rd (rdAvgGR, p.avgGR.get(), 0.3f); rd (rdDrive, p.effDrive.get(), 0.2f);
        rd (rdLimGR, limGR, 0.12f); rd (rdPhRed, p.phase.reduction.get(), 0.3f); rd (rdCorr, p.stereo.corr.get(), 0.2f);
    }

    // helpers for displays
    static float fToX (float f, float w) { return w * std::log (f / 20.0f) / std::log (1000.0f); }
    static float xToF (float x, float w) { return 20.0f * std::pow (1000.0f, x / w); }
    float binAt (const std::vector<float>& s, float f) const
    {
        float b = f * fftSize / (float) p.getFs(); int i = (int) b; float fr = b - (float) i;
        if (i < 1) return s[1]; if (i >= nBins - 1) return s[(size_t) nBins - 1];
        return s[(size_t) i] * (1 - fr) + s[(size_t) i + 1] * fr;
    }
    juce::Path specPath (const std::vector<float>& s, juce::Rectangle<float> r, float top = 0, float bottom = -90, bool closed = true, float fLo = 20, float fHi = 20000) const
    {
        juce::Path pth; const int W = (int) r.getWidth();
        auto dbToY = [&] (float db) { return juce::jmap (juce::jlimit (bottom, top, db), bottom, top, r.getBottom(), r.getY()); };
        for (int x = 0; x <= W; x += 2)
        {
            // 1/6-octave smoothing: calmer, broadcast-analyser look
            float fc = fLo * std::pow (fHi / fLo, (float) x / (float) W);
            float b0 = fc * 0.9439f * fftSize / (float) p.getFs(), b1 = fc * 1.0595f * fftSize / (float) p.getFs();
            float v;
            if (b1 - b0 < 2.0f) v = 0.5f * (binAt (s, fc * 0.9439f) + binAt (s, fc * 1.0595f));
            else { double acc = 0; int nb = 0; for (int b = (int) b0; b <= (int) b1 && b < nBins; ++b) { acc += s[(size_t) b]; ++nb; } v = nb ? (float) (acc / nb) : -200.0f; }
            float y = dbToY (v);
            if (x == 0) { if (closed) { pth.startNewSubPath (r.getX(), r.getBottom()); pth.lineTo (r.getX(), y); } else pth.startNewSubPath (r.getX(), y); }
            else pth.lineTo (r.getX() + (float) x, y);
        }
        if (closed) { pth.lineTo (r.getRight(), r.getBottom()); pth.closeSubPath(); }
        return pth;
    }
};
