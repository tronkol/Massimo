#pragma once
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"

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

    // phase scope (frozen around the loudest recent peak)
    static constexpr int scopeLen = 1024;
    std::vector<float> scIn = std::vector<float> (scopeLen), scOut = std::vector<float> (scopeLen);
    int scopeTimer = 0;
    float phPosIn = -100, phNegIn = -100, phPosOut = -100, phNegOut = -100;

    // histories (one value per frame)
    Hist hLufsS, hLufsInM, hAuto { 420, 0 }, hAvgGR { 420, 0 }, hAgcLvl, hAgcGain { 420, 0 }, hAgcGate { 420, 0 },
         hDnLvl, hDnUp { 420, 0 }, hDnTr { 420, 0 }, hCorr { 420, 1 }, hSideGR { 420, 0 }, hEnh { 420, 0 },
         hHfGR { 420, 0 }, hHfDiff, hLimGR { 420, 0 }, hOutPk, hSubGR { 420, 0 }, hPhRed { 420, 0 };
    float mbComp[5] {}, mbLim[5] {}, mbLvl[5] { -100, -100, -100, -100, -100 };
    float inPk = -100, outPk = -100, limGR = 0, inHold = -100, outHold = -100; int inHoldT = 0, outHoldT = 0;
    int mbBand = 0; // selected band in the MB pages (UI only)
    int frame = 0;

    explicit UiData (MassimoProcessor& pr) : p (pr)
    {
        win.resize (fftSize); work.resize (fftSize * 2);
        for (int i = 0; i < fftSize; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (fftSize - 1));
    }

    void spectrum (const Ring& rg, std::vector<float>& dst, float decay)
    {
        std::fill (work.begin(), work.end(), 0.0f);
        int n0 = rg.size() - fftSize;
        for (int i = 0; i < fftSize; ++i) work[(size_t) i] = 0.5f * (rg.L (n0 + i) + rg.R (n0 + i)) * win[(size_t) i];
        fft.performFrequencyOnlyForwardTransform (work.data(), true);
        const float norm = 2.0f / (fftSize * 0.5f);
        for (int b = 0; b < nBins; ++b)
        {
            float db = juce::Decibels::gainToDecibels (work[(size_t) b] * norm + 1e-9f, -140.0f);
            // pink-ish tilt (+4.5 dB/oct around 1k) so music looks flat
            float f = (float) b * (float) p.getFs() / fftSize;
            if (f > 1) db += 4.5f * std::log2 (f / 1000.0f);
            auto& d = dst[(size_t) b]; d = db > d ? db : std::max (db, d - decay);
        }
    }

    void tick()
    {
        ++frame;
        p.fifoIn.pull ([this] (const float* a, const float* b, int n) { rin.push (a, b, n); });
        p.fifoOut.pull ([this] (const float* a, const float* b, int n) { rout.push (a, b, n); });
        p.fifoPhIn.pull ([this] (const float* a, const float* b, int n) { rphIn.push (a, b, n); });
        p.fifoPhOut.pull ([this] (const float* a, const float* b, int n) { rphOut.push (a, b, n); });
        spectrum (rin, specIn, 1.6f); spectrum (rout, specOut, 1.6f);

        // phase scope: freeze a window around the biggest recent peak every ~0.5 s
        if (++scopeTimer >= 30)
        {
            scopeTimer = 0;
            int n = rphIn.size(), best = n / 2; float bv = 0;
            for (int i = scopeLen; i < n - scopeLen; ++i) { float a = std::abs (rphIn.L (i)); if (a > bv) { bv = a; best = i; } }
            int s0 = best - scopeLen / 2;
            for (int i = 0; i < scopeLen; ++i) { scIn[(size_t) i] = rphIn.L (s0 + i); scOut[(size_t) i] = rphOut.L (s0 + i); }
        }
        phPosIn = p.phase.posIn.take(); phNegIn = p.phase.negIn.take(); phPosOut = p.phase.posOut.take(); phNegOut = p.phase.negOut.take();

        hLufsS.push (p.lufsS.get()); hLufsInM.push (p.inLufsM.get()); hAuto.push (p.autoDrive.get()); hAvgGR.push (p.avgGR.get());
        hAgcLvl.push (p.agc.level.get()); hAgcGain.push (p.agc.gain.get()); hAgcGate.push (p.agc.gated.get());
        hDnLvl.push (p.density.level.get()); hDnUp.push (p.density.upGain.get()); hDnTr.push (p.density.transient.get());
        hCorr.push (p.stereo.corr.get()); hSideGR.push (p.stereo.sideGR.get()); hEnh.push (p.stereo.enhGain.get());
        hHfGR.push (p.hf.gr.get()); hHfDiff.push (p.hf.diff.get()); hSubGR.push (p.bass.subGR.get()); hPhRed.push (p.phase.reduction.get());
        float lg = std::max (0.0f, p.lim.gr.take (0.0f)); limGR = std::max (lg, limGR - 0.8f); hLimGR.push (lg);
        for (int b = 0; b < 5; ++b)
        {
            float c = std::max (0.0f, p.mb.grComp[b].take (0.0f)), l = std::max (0.0f, p.mb.grLim[b].take (0.0f)), v = p.mb.lvl[b].take();
            mbComp[b] = std::max (c, mbComp[b] - 0.6f); mbLim[b] = std::max (l, mbLim[b] - 0.8f); mbLvl[b] = std::max (v, mbLvl[b] - 1.2f);
        }
        float ip = p.inPeak.take(), op = p.outPeak.take();
        inPk = std::max (ip, inPk - 1.0f); outPk = std::max (op, outPk - 1.0f); hOutPk.push (op);
        if (ip >= inHold) { inHold = ip; inHoldT = 90; } else if (--inHoldT < 0) inHold = std::max (ip, inHold - 0.5f);
        if (op >= outHold) { outHold = op; outHoldT = 90; } else if (--outHoldT < 0) outHold = std::max (op, outHold - 0.5f);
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
