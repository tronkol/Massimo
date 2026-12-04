// MASSIMO — broadcast-style loudness chain
// All DSP modules. Header-only, no allocation in process().
#pragma once
#include <cmath>
#include <vector>
#include <array>
#include <atomic>
#include <algorithm>
#include <cstring>

namespace mx
{
    constexpr double kPi = 3.14159265358979323846;

    inline float dbToGain (float db)   { return std::pow (10.0f, db * 0.05f); }
    inline float gainToDb (float g)    { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }
    inline float clampf (float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
    inline double besselI0 (double x) { double s = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; }
    inline float msToCoef (float ms, double fs) { return ms <= 0.0f ? 0.0f : (float) std::exp (-1.0 / (0.001 * ms * fs)); }

    //==================================================================== atomics for the UI
    struct AtomicMax
    {
        std::atomic<float> v { -200.0f };
        void push (float x) noexcept { float c = v.load (std::memory_order_relaxed); while (x > c && ! v.compare_exchange_weak (c, x)) {} }
        float take (float reset = -200.0f) noexcept { return v.exchange (reset); }
    };
    struct AtomicVal
    {
        std::atomic<float> v { 0.0f };
        void set (float x) noexcept { v.store (x, std::memory_order_relaxed); }
        float get() const noexcept  { return v.load (std::memory_order_relaxed); }
    };

    //==================================================================== biquad
    struct BQ { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };

    inline BQ norm (double b0, double b1, double b2, double a0, double a1, double a2)
    { BQ c; c.b0 = b0 / a0; c.b1 = b1 / a0; c.b2 = b2 / a0; c.a1 = a1 / a0; c.a2 = a2 / a0; return c; }

    inline double prewarp (double fs, double f) { f = std::min (f, fs * 0.49); return 2.0 * kPi * f / fs; }

    inline BQ bqLP (double fs, double f, double q)
    { double w = prewarp (fs, f), cs = std::cos (w), al = std::sin (w) / (2 * q);
      return norm ((1 - cs) / 2, 1 - cs, (1 - cs) / 2, 1 + al, -2 * cs, 1 - al); }
    inline BQ bqHP (double fs, double f, double q)
    { double w = prewarp (fs, f), cs = std::cos (w), al = std::sin (w) / (2 * q);
      return norm ((1 + cs) / 2, -(1 + cs), (1 + cs) / 2, 1 + al, -2 * cs, 1 - al); }
    inline BQ bqAP (double fs, double f, double q)
    { double w = prewarp (fs, f), cs = std::cos (w), al = std::sin (w) / (2 * q);
      return norm (1 - al, -2 * cs, 1 + al, 1 + al, -2 * cs, 1 - al); }
    inline BQ bqPeak (double fs, double f, double q, double db)
    { double A = std::pow (10.0, db / 40.0), w = prewarp (fs, f), cs = std::cos (w), al = std::sin (w) / (2 * q);
      return norm (1 + al * A, -2 * cs, 1 - al * A, 1 + al / A, -2 * cs, 1 - al / A); }
    inline BQ bqLowShelf (double fs, double f, double db, double S = 0.8)
    { double A = std::pow (10.0, db / 40.0), w = prewarp (fs, f), cs = std::cos (w), sn = std::sin (w);
      double al = sn / 2 * std::sqrt ((A + 1 / A) * (1 / S - 1) + 2), sa = 2 * std::sqrt (A) * al;
      return norm (A * ((A + 1) - (A - 1) * cs + sa), 2 * A * ((A - 1) - (A + 1) * cs), A * ((A + 1) - (A - 1) * cs - sa),
                   (A + 1) + (A - 1) * cs + sa, -2 * ((A - 1) + (A + 1) * cs), (A + 1) + (A - 1) * cs - sa); }
    inline BQ bqHighShelf (double fs, double f, double db, double S = 0.8)
    { double A = std::pow (10.0, db / 40.0), w = prewarp (fs, f), cs = std::cos (w), sn = std::sin (w);
      double al = sn / 2 * std::sqrt ((A + 1 / A) * (1 / S - 1) + 2), sa = 2 * std::sqrt (A) * al;
      return norm (A * ((A + 1) + (A - 1) * cs + sa), -2 * A * ((A - 1) + (A + 1) * cs), A * ((A + 1) + (A - 1) * cs - sa),
                   (A + 1) - (A - 1) * cs + sa, 2 * ((A - 1) - (A + 1) * cs), (A + 1) - (A - 1) * cs - sa); }

    // magnitude (dB) of a biquad at frequency f — for UI curves
    inline double bqMagDb (const BQ& c, double fs, double f)
    {
        double w = 2 * kPi * f / fs, cw = std::cos (w), sw = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
        double nr = c.b0 + c.b1 * cw + c.b2 * c2, ni = -(c.b1 * sw + c.b2 * s2);
        double dr = 1 + c.a1 * cw + c.a2 * c2,   di = -(c.a1 * sw + c.a2 * s2);
        return 10 * std::log10 ((nr * nr + ni * ni) / std::max (1e-30, dr * dr + di * di));
    }

    struct BQS
    {
        double z1 = 0, z2 = 0;
        inline float p (const BQ& c, float xf) noexcept
        { double x = xf, y = c.b0 * x + z1; z1 = c.b1 * x - c.a1 * y + z2; z2 = c.b2 * x - c.a2 * y; return (float) y; }
        void reset() { z1 = z2 = 0; }
    };

    //==================================================================== Linkwitz-Riley 4 split (one channel)
    struct LR4
    {
        BQ lp, hp; BQS l1, l2, h1, h2;
        void set (double fs, double f) { lp = bqLP (fs, f, 0.70710678); hp = bqHP (fs, f, 0.70710678); }
        inline void split (float x, float& lo, float& hi) noexcept { lo = l2.p (lp, l1.p (lp, x)); hi = h2.p (hp, h1.p (hp, x)); }
        inline float lowOnly (float x) noexcept  { return l2.p (lp, l1.p (lp, x)); }
        inline float highOnly (float x) noexcept { return h2.p (hp, h1.p (hp, x)); }
        void reset() { l1.reset(); l2.reset(); h1.reset(); h2.reset(); }
    };
    // all-pass that matches LR4 (LP+HP) phase
    struct AP2 { BQ c; BQS s; void set (double fs, double f) { c = bqAP (fs, f, 0.70710678); } inline float p (float x) noexcept { return s.p (c, x); } void reset() { s.reset(); } };

    //==================================================================== lookahead peak limiter core (one gain lane)
    // raw gain -> instant-attack/release env -> moving min (L) -> moving avg (L). Output never exceeds raw gain at the peak
    // when audio is delayed by L-1 samples.
    struct LookaheadGain
    {
        std::vector<float> minBuf; std::vector<int> dqIdx; std::vector<float> dqVal;
        int dqHead = 0, dqTail = 0, cap = 0, n = 0;
        std::vector<float> avgBuf; int avgPos = 0; double avgSum = 0; int L = 1, maxL = 1;
        float env = 1.0f; int hold = 1; // extra hold samples after the window

        void prepare (int maxLen)
        {
            maxL = std::max (1, maxLen); cap = maxL + 16;
            dqIdx.assign ((size_t) cap, 0); dqVal.assign ((size_t) cap, 1.0f);
            avgBuf.assign ((size_t) maxL, 1.0f);
            reset(); setLength (maxL);
        }
        void reset()
        {
            dqHead = dqTail = 0; n = 0; env = 1.0f;
            std::fill (avgBuf.begin(), avgBuf.end(), 1.0f); avgPos = 0; avgSum = (double) L;
        }
        void setLength (int len)
        {
            len = std::clamp (len, 1, maxL);
            if (len == L) return;
            L = len; std::fill (avgBuf.begin(), avgBuf.end(), 1.0f); avgPos = 0; avgSum = (double) L;
        }
        // relCoef: one-pole coefficient for recovery
        inline float process (float raw, float relCoef) noexcept
        {
            env = raw < env ? raw : raw + (env - raw) * relCoef;
            // moving min over last L values (monotonic deque, circular)
            while (dqTail != dqHead)
            {
                int last = (dqTail - 1 + cap) % cap;
                if (dqVal[(size_t) last] >= env) dqTail = last; else break;
            }
            dqIdx[(size_t) dqTail] = n; dqVal[(size_t) dqTail] = env; dqTail = (dqTail + 1) % cap;
            while (dqIdx[(size_t) dqHead] <= n - (L + hold)) dqHead = (dqHead + 1) % cap; // hold L+hold: gain stays flat around the peak
            float mn = dqVal[(size_t) dqHead];
            ++n; if (n > 1 << 29) { // rebase indices
                for (int i = dqHead; i != dqTail; i = (i + 1) % cap) dqIdx[(size_t) i] -= (1 << 28);
                n -= (1 << 28); }
            // moving average
            avgSum += (double) mn - (double) avgBuf[(size_t) avgPos];
            avgBuf[(size_t) avgPos] = mn; avgPos = (avgPos + 1) % L;
            return (float) (avgSum / (double) L);
        }
    };

    //==================================================================== simple delay line (stereo)
    struct Delay
    {
        std::vector<float> b[2]; int pos = 0, size = 1, d = 0;
        void prepare (int maxD) { size = std::max (1, maxD + 1); b[0].assign ((size_t) size, 0); b[1].assign ((size_t) size, 0); pos = 0; }
        void setDelay (int dd) { d = std::clamp (dd, 0, size - 1); }
        void reset() { std::fill (b[0].begin(), b[0].end(), 0.0f); std::fill (b[1].begin(), b[1].end(), 0.0f); }
        inline void process (float& l, float& r) noexcept
        {
            b[0][(size_t) pos] = l; b[1][(size_t) pos] = r;
            int rp = pos - d; if (rp < 0) rp += size;
            l = b[0][(size_t) rp]; r = b[1][(size_t) rp];
            pos = (pos + 1) % size;
        }
    };

    //==================================================================== 1. PHASE — adaptive phase rotator
    struct PhaseRotator
    {
        static constexpr int kCand = 4, kMaxStages = 8;
        double fs = 48000;
        BQ cf[kCand]; BQS st[kCand][2][kMaxStages];
        int stages = 4; float manualFreq = 200, q = 0.7f; bool autoMode = true;
        float candFreq[kCand] = { 0, 110, 190, 330 };
        int active = 2, target = 2; float xfade = 1.0f, xstep = 0.0f; int prevCand = 2;
        float winPeak[kCand] {}; int winCount = 0, winLen = 1; float hyst = 0.4f; int pending = -1;
        // meters
        float inPk = 0, outPk = 0;
        AtomicVal reduction, selected; AtomicMax posIn, negIn, posOut, negOut;

        void prepare (double sampleRate)
        {
            fs = sampleRate; winLen = (int) (0.35 * fs); xstep = (float) (1.0 / (0.04 * fs));
            for (auto& a : st) for (auto& b : a) for (auto& s : b) s.reset();
            update (true);
        }
        void setParams (bool isAuto, float freq, int nStages, float qq)
        {
            bool ch = (isAuto != autoMode) || std::abs (freq - manualFreq) > 0.01f || nStages != stages || std::abs (qq - q) > 1e-4f;
            autoMode = isAuto; manualFreq = freq; stages = std::clamp (nStages, 1, kMaxStages); q = qq;
            if (ch) update (false);
        }
        void update (bool hard)
        {
            for (int c = 1; c < kCand; ++c) cf[c] = bqAP (fs, autoMode ? candFreq[c] : manualFreq, q);
            if (! autoMode) { if (hard) { active = target = prevCand = 1; xfade = 1; } else if (active != 1) { prevCand = active; target = active = 1; xfade = 0; } }
        }
        inline float runCand (int c, int ch, float x) noexcept
        {
            if (c == 0) return x;
            for (int s = 0; s < stages; ++s) x = st[c][ch][s].p (cf[c], x);
            return x;
        }
        void process (float* L, float* R, int n) noexcept
        {
            for (int i = 0; i < n; ++i)
            {
                float l = L[i], r = R[i];
                float ol[kCand], orr[kCand];
                if (autoMode)
                {
                    for (int c = 0; c < kCand; ++c)
                    {
                        ol[c] = runCand (c, 0, l); orr[c] = runCand (c, 1, r);
                        float pk = std::max (std::abs (ol[c]), std::abs (orr[c]));
                        if (pk > winPeak[c]) winPeak[c] = pk;
                    }
                    if (++winCount >= winLen)
                    {
                        int best = active; float bp = winPeak[active];
                        for (int c = 0; c < kCand; ++c) if (winPeak[c] < bp * dbToGain (-hyst)) { bp = winPeak[c]; best = c; }
                        float red = gainToDb (winPeak[0] + 1e-9f) - gainToDb (winPeak[best] + 1e-9f);
                        if (winPeak[0] > 1e-5f) reduction.set (red);
                        if (best != active && best == pending && xfade >= 1.0f) { prevCand = active; active = best; xfade = 0.0f; pending = -1; }
                        else pending = (best != active) ? best : -1;
                        selected.set ((float) active);
                        for (auto& w : winPeak) w = 0; winCount = 0;
                    }
                }
                else
                {
                    ol[0] = l; orr[0] = r; ol[1] = runCand (1, 0, l); orr[1] = runCand (1, 1, r);
                    if (xfade < 1.0f && prevCand > 1) { ol[prevCand] = runCand (prevCand, 0, l); orr[prevCand] = runCand (prevCand, 1, r); }
                    float a = std::max (std::abs (l), std::abs (r)), b = std::max (std::abs (ol[1]), std::abs (orr[1]));
                    if (a > winPeak[0]) winPeak[0] = a; if (b > winPeak[1]) winPeak[1] = b;
                    if (++winCount >= winLen)
                    { if (winPeak[0] > 1e-5f) reduction.set (gainToDb (winPeak[0]) - gainToDb (winPeak[1] + 1e-9f)); selected.set (1); winPeak[0] = winPeak[1] = 0; winCount = 0; }
                }
                float yl, yr;
                if (xfade < 1.0f)
                {
                    float g = 0.5f - 0.5f * (float) std::cos (kPi * xfade);
                    yl = ol[prevCand] * (1 - g) + ol[active] * g; yr = orr[prevCand] * (1 - g) + orr[active] * g;
                    xfade = std::min (1.0f, xfade + xstep);
                }
                else { yl = ol[active]; yr = orr[active]; }
                posIn.push (std::max (l, r)); negIn.push (std::max (-l, -r));
                posOut.push (std::max (yl, yr)); negOut.push (std::max (-yl, -yr));
                L[i] = yl; R[i] = yr;
            }
        }
    };

    //==================================================================== 2. AGC — gated wideband (Optimod-style)
    struct AGC
    {
        double fs = 48000; float msq = 0, cMs = 0; float gainDb = 0, curG = 1, targetG = 1, gStep = 0;
        float target = -18, ratio = 6, maxBoost = 10, maxCut = 10, attackDbS = 6, releaseDbS = 2, gate = -45, idleRate = 0.0f;
        int ctl = 0, ctlLen = 32;
        AtomicVal level, gain, gated;
        void prepare (double sr) { fs = sr; ctlLen = std::max (16, (int) (fs / 1500)); reset(); }
        void reset() { msq = 0; gainDb = 0; curG = targetG = 1; gStep = 0; ctl = 0; }
        void setParams (float tgt, float rat, float boost, float cut, float atk, float rel, float gt, float window, float idle)
        { target = tgt; ratio = rat; maxBoost = boost; maxCut = cut; attackDbS = atk; releaseDbS = rel; gate = gt; cMs = msToCoef (window, fs); idleRate = idle; }
        void process (float* L, float* R, int n) noexcept
        {
            for (int i = 0; i < n; ++i)
            {
                float m = 0.5f * (L[i] * L[i] + R[i] * R[i]);
                msq = m + (msq - m) * cMs;
                if (++ctl >= ctlLen)
                {
                    ctl = 0;
                    float lvl = 10.0f * std::log10 (msq + 1e-12f) + 3.0f; // ~ dBFS of a sine-ish RMS
                    float dt = (float) ctlLen / (float) fs;
                    bool isGated = lvl < gate;
                    if (! isGated)
                    {
                        float slope = ratio >= 20.0f ? 1.0f : (1.0f - 1.0f / ratio);
                        float want = clampf ((target - lvl) * slope, -maxCut, maxBoost);
                        if (want < gainDb) gainDb = std::max (want, gainDb - attackDbS * dt);
                        else               gainDb = std::min (want, gainDb + releaseDbS * dt);
                    }
                    else if (idleRate > 0) // drift slowly back toward 0 dB when gated
                    {
                        float r = idleRate * dt; gainDb = gainDb > 0 ? std::max (0.0f, gainDb - r) : std::min (0.0f, gainDb + r);
                    }
                    level.set (lvl); gain.set (gainDb); gated.set (isGated ? 1.0f : 0.0f);
                    targetG = dbToGain (gainDb); gStep = (targetG - curG) / (float) ctlLen;
                }
                curG += gStep;
                L[i] *= curG; R[i] *= curG;
            }
        }
    };

    //==================================================================== 3. STEREO — width, mono bass, enhancer, side limiter
    struct Stereo
    {
        double fs = 48000; LR4 sideSplit; float monoFreq = 0; bool monoOn = false;
        float width = 1, enhance = 0, sideLimDb = 6, sideLim = 2;
        float eM = 0, eS = 0, cEnv = 0, gE = 1, cE = 0, pM = 0, pS = 0, cPkA = 0, cPkR = 0, gL = 1, cGL = 0;
        float corrNum = 0, corrDen1 = 0, corrDen2 = 0, cCorr = 0;
        AtomicVal corr, enhGain, sideGR, sideRatio;
        void prepare (double sr)
        {
            fs = sr; sideSplit.reset(); cEnv = msToCoef (60, fs); cE = msToCoef (250, fs);
            cPkA = msToCoef (0.5f, fs); cPkR = msToCoef (80, fs); cGL = msToCoef (30, fs); cCorr = msToCoef (300, fs);
        }
        void setParams (float w, float mono, float enh, float sideLimit)
        {
            width = w; enhance = enh; sideLimDb = sideLimit; sideLim = dbToGain (sideLimit);
            bool on = mono > 21.0f;
            if (on && std::abs (mono - monoFreq) > 0.01f) sideSplit.set (fs, mono);
            monoOn = on; monoFreq = mono;
        }
        void process (float* L, float* R, int n) noexcept
        {
            for (int i = 0; i < n; ++i)
            {
                float m = 0.5f * (L[i] + R[i]), s = 0.5f * (L[i] - R[i]);
                if (monoOn) s = sideSplit.highOnly (s);
                // enhancer (dynamic width toward ~-7 dB S/M)
                eM = m * m + (eM - m * m) * cEnv; eS = s * s + (eS - s * s) * cEnv;
                float want = 1.0f;
                if (enhance > 0 && eM > 1e-8f)
                {
                    float ratio = std::sqrt (eS / eM + 1e-12f);
                    want = clampf (0.45f / std::max (ratio, 1e-3f), 1.0f, 1.0f + 1.5f * enhance);
                }
                gE = want + (gE - want) * cE;
                s *= width * gE;
                // side limiter vs mid (peak envelopes)
                float am = std::abs (m), as = std::abs (s);
                pM = am > pM ? am + (pM - am) * cPkA : am + (pM - am) * cPkR;
                pS = as > pS ? as + (pS - as) * cPkA : as + (pS - as) * cPkR;
                float lim = 1.0f;
                if (sideLimDb < 5.9f && pS > 1e-6f) lim = std::min (1.0f, sideLim * (pM + 1e-4f) / pS);
                gL = lim < gL ? lim : lim + (gL - lim) * cGL;
                s *= gL;
                float l = m + s, r = m - s;
                corrNum = l * r + (corrNum - l * r) * cCorr; corrDen1 = l * l + (corrDen1 - l * l) * cCorr; corrDen2 = r * r + (corrDen2 - r * r) * cCorr;
                L[i] = l; R[i] = r;
            }
            float den = std::sqrt (corrDen1 * corrDen2);
            corr.set (den > 1e-9f ? corrNum / den : 1.0f);
            enhGain.set (gainToDb (gE)); sideGR.set (-gainToDb (gL));
            sideRatio.set (gainToDb (std::sqrt ((eS + 1e-12f) / (eM + 1e-12f))));
        }
    };

    //==================================================================== 4. EQ — broadcast EQ
    struct BroadcastEQ
    {
        double fs = 48000;
        struct P { float hp = 20, lowF = 100, lowG = 0, midF = 400, midG = 0, midQ = 0.8f, presF = 3500, presG = 0, airF = 12000, airG = 0; } p;
        BQ c[6]; BQS s[6][2]; bool hpOn = false;
        void prepare (double sr) { fs = sr; for (auto& a : s) for (auto& b : a) b.reset(); compute(); }
        void setParams (const P& np)
        {
            bool ch = std::memcmp (&np, &p, sizeof (P)) != 0; p = np; if (ch) compute();
        }
        void compute()
        {
            hpOn = p.hp > 20.5f;
            c[0] = bqHP (fs, std::max (10.0f, p.hp), 0.5411961); c[1] = bqHP (fs, std::max (10.0f, p.hp), 1.3065630);
            c[2] = bqLowShelf (fs, p.lowF, p.lowG);
            c[3] = bqPeak (fs, p.midF, p.midQ, p.midG);
            c[4] = bqPeak (fs, p.presF, 0.9, p.presG);
            c[5] = bqHighShelf (fs, p.airF, p.airG);
        }
        static BQ hpA (double fs, float f) { return bqHP (fs, std::max (10.0f, f), 0.5411961); }
        void process (float* L, float* R, int n) noexcept
        {
            for (int i = 0; i < n; ++i)
            {
                float l = L[i], r = R[i];
                int k0 = hpOn ? 0 : 2;
                for (int k = k0; k < 6; ++k) { l = s[k][0].p (c[k], l); r = s[k][1].p (c[k], r); }
                L[i] = l; R[i] = r;
            }
        }
        double magDb (double f) const
        {
            double m = 0; int k0 = hpOn ? 0 : 2;
            for (int k = k0; k < 6; ++k) m += bqMagDb (c[k], fs, f);
            return m;
        }
    };

    //==================================================================== 5. BASS — sub control + psychoacoustic harmonics
    struct Bass
    {
        double fs = 48000; LR4 split[2]; float freq = 0;
        BQ hHP, hLP, mHP; BQS sHP1, sHP2, sLP1, sLP2, sM;
        float thr = 1, rel = 0.99f, att = 0.9f, env = 0, gSub = 1, harm = 0, replace = 0, he = 0, heA = 0, heR = 0;
        AtomicVal subGR, harmLvl;
        void prepare (double sr) { fs = sr; freq = 0; att = msToCoef (4, fs); heA = msToCoef (1.5f, fs); heR = msToCoef (40, fs); env = 0; gSub = 1; }
        void setParams (float f, float thrDb, float tightMs, float harmonics, float rep)
        {
            if (std::abs (f - freq) > 0.01f)
            {
                freq = f; split[0].set (fs, f); split[1].set (fs, f);
                hHP = bqHP (fs, f, 0.7071); hLP = bqLP (fs, std::min (f * 4.5, fs * 0.45), 0.7071); mHP = bqHP (fs, f * 0.3, 0.7071);
            }
            thr = dbToGain (thrDb); rel = msToCoef (tightMs, fs); harm = harmonics; replace = rep;
        }
        void process (float* L, float* R, int n) noexcept
        {
            float hmax = 0;
            for (int i = 0; i < n; ++i)
            {
                float lo0, hi0, lo1, hi1;
                split[0].split (L[i], lo0, hi0); split[1].split (R[i], lo1, hi1);
                float pk = std::max (std::abs (lo0), std::abs (lo1));
                env = pk > env ? pk + (env - pk) * att : pk + (env - pk) * rel;
                // soft-knee sub limiter (3 dB knee)
                float g = 1.0f;
                if (env > thr * 0.7079f)
                {
                    float over = gainToDb (env / thr);
                    float grDb = over < 3.0f ? (over + 3.0f) * (over + 3.0f) / 12.0f : over;
                    g = dbToGain (-grDb);
                }
                gSub = g;
                float h = 0;
                if (harm > 0.0f)
                {
                    float m = sM.p (mHP, 0.5f * (lo0 + lo1));
                    float am = std::abs (m);
                    he = am > he ? am + (he - am) * heA : am + (he - am) * heR;
                    float u = clampf (m / (he + 1e-6f), -1.0f, 1.0f);
                    float t2 = 2 * u * u - 1, t3 = 4 * u * u * u - 3 * u, t4 = 8 * u * u * u * u - 8 * u * u + 1;
                    h = he * (0.55f * t2 + 0.35f * t3 + 0.15f * t4);
                    h = sHP2.p (hHP, sHP1.p (hHP, h)); h = sLP2.p (hLP, sLP1.p (hLP, h));
                    h *= harm * 1.4f * g;
                    hmax = std::max (hmax, std::abs (h));
                }
                float lowGain = g * dbToGain (-14.0f * replace * harm);
                L[i] = hi0 + lo0 * lowGain + h; R[i] = hi1 + lo1 * lowGain + h;
            }
            subGR.set (-gainToDb (gSub)); harmLvl.set (gainToDb (hmax + 1e-9f));
        }
    };

    //==================================================================== 6. DENSITY — upward compression with transient guard
    struct Density
    {
        double fs = 48000;
        float thr = -30, ratio = 2, maxUp = 6, guard = 0.7f, floorDb = -60, mix = 1;
        float ms = 0, cMs = 0, fast = 0, slow = 0, cFA = 0, cFR = 0, cSA = 0, cSR = 0, gDb = 0, cUp = 0, cDown = 0;
        AtomicVal upGain, transient, level;
        void prepare (double sr) { fs = sr; cFA = msToCoef (0.5f, fs); cFR = msToCoef (25, fs); cSA = msToCoef (15, fs); cSR = msToCoef (180, fs); cDown = msToCoef (3, fs); ms = fast = slow = gDb = 0; }
        void setParams (float t, float r, float mx, float speedMs, float g, float fl, float mixv)
        { thr = t; ratio = r; maxUp = mx; guard = g; floorDb = fl; mix = mixv; cMs = msToCoef (speedMs * 0.4f, fs); cUp = msToCoef (speedMs, fs); }
        void process (float* L, float* R, int n) noexcept
        {
            float tmax = 0, lv = -100;
            for (int i = 0; i < n; ++i)
            {
                float a = std::max (std::abs (L[i]), std::abs (R[i]));
                float sq = 0.5f * (L[i] * L[i] + R[i] * R[i]);
                ms = sq + (ms - sq) * cMs;
                fast = a > fast ? a + (fast - a) * cFA : a + (fast - a) * cFR;
                slow = a > slow ? a + (slow - a) * cSA : a + (slow - a) * cSR;
                float lvl = 10 * std::log10 (ms + 1e-12f) + 3.0f;
                float want = 0;
                if (lvl > floorDb && lvl < thr) want = std::min (maxUp, (thr - lvl) * (ratio - 1.0f) / ratio);
                // fade boost in above the floor over 6 dB
                if (lvl > floorDb) want *= clampf ((lvl - floorDb) / 6.0f, 0, 1);
                float t = clampf ((gainToDb (fast + 1e-9f) - gainToDb (slow + 1e-9f)) / 6.0f, 0.0f, 1.0f);
                want *= (1.0f - guard * t);
                gDb = want < gDb ? want + (gDb - want) * cDown : want + (gDb - want) * cUp;
                float g = 1.0f + (dbToGain (gDb) - 1.0f) * mix;
                L[i] *= g; R[i] *= g;
                tmax = std::max (tmax, t); lv = lvl;
            }
            upGain.set (gDb); transient.set (tmax); level.set (lv);
        }
    };

    //==================================================================== 7+8. MULTIBAND — 5-band compressor + band limiters
    struct Multiband
    {
        static constexpr int NB = 5;
        double fs = 48000;
        LR4 xo[4][2]; AP2 ap[4][NB][2]; // ap[k][band][ch] : compensation allpass for crossover k
        float xf[4] { 0, 0, 0, 0 };
        // comp
        struct Band { float thr = -20, ratio = 3, att = 10, rel = 150, gain = 0, cA = 0, cR = 0, env = 0, grDb = 0, avgGr = 0; };
        Band b[NB];
        float coupling = 0.3f, gate = -50, cDet = 0, autoMk = 1.0f, cAvg = 0; bool compOn = true;
        // band limiter
        bool limOn = true; float limThr[NB] { 0, 0, 0, 0, 0 }, limRel[NB] { 30, 30, 30, 30, 30 };
        LookaheadGain lg[NB]; float limRelC[NB] {}; int la = 48;
        std::vector<float> dl[NB][2]; int dpos = 0, dsize = 1;
        AtomicMax grComp[NB], grLim[NB], lvl[NB];

        void prepare (double sr, int lookaheadSamples)
        {
            fs = sr; la = std::max (1, lookaheadSamples);
            for (auto& x : xf) x = 0;
            for (int k = 0; k < NB; ++k) { lg[k].prepare (la); lg[k].setLength (la); dl[k][0].assign ((size_t) la + 1, 0); dl[k][1].assign ((size_t) la + 1, 0); b[k].env = 0; b[k].grDb = 0; }
            dsize = la; dpos = 0; cDet = msToCoef (5.0f, fs); cAvg = msToCoef (2500.0f, fs); for (auto& B : b) B.avgGr = 0;
        }
        int latency() const { return la - 1; }
        void setCrossovers (const float f[4])
        {
            for (int k = 0; k < 4; ++k)
                if (std::abs (f[k] - xf[k]) > 0.01f)
                {
                    xf[k] = f[k];
                    for (int c = 0; c < 2; ++c) { xo[k][c].set (fs, f[k]); for (int bb = 0; bb < NB; ++bb) ap[k][bb][c].set (fs, f[k]); }
                }
        }
        void setBand (int k, float thr, float ratio, float att, float rel, float gain, float lthr, float lrel)
        {
            auto& B = b[k]; B.thr = thr; B.ratio = ratio; B.att = att; B.rel = rel; B.gain = gain;
            B.cA = msToCoef (att, fs); B.cR = msToCoef (rel, fs);
            limThr[k] = lthr; limRel[k] = lrel; limRelC[k] = msToCoef (lrel, fs);
        }
        void setGlobal (bool cOn, bool lOn, float coup, float gt, float autoMakeup) { compOn = cOn; limOn = lOn; coupling = coup; gate = gt; autoMk = autoMakeup; }

        void process (float* L, float* R, int n) noexcept
        {
            for (int i = 0; i < n; ++i)
            {
                float band[NB][2];
                for (int c = 0; c < 2; ++c)
                {
                    float x = c == 0 ? L[i] : R[i], lo, hi;
                    xo[0][c].split (x, lo, hi); band[0][c] = lo;
                    xo[1][c].split (hi, lo, hi); band[1][c] = lo;
                    xo[2][c].split (hi, lo, hi); band[2][c] = lo;
                    xo[3][c].split (hi, lo, hi); band[3][c] = lo; band[4][c] = hi;
                    // phase compensation so the bands sum flat
                    band[0][c] = ap[3][0][c].p (ap[2][0][c].p (ap[1][0][c].p (band[0][c])));
                    band[1][c] = ap[3][1][c].p (ap[2][1][c].p (band[1][c]));
                    band[2][c] = ap[3][2][c].p (band[2][c]);
                }
                // compressor gain computers
                float want[NB]; float mean = 0;
                for (int k = 0; k < NB; ++k)
                {
                    auto& B = b[k];
                    float a = std::max (std::abs (band[k][0]), std::abs (band[k][1]));
                    float e2 = a * a;
                    B.env = e2 + (B.env - e2) * cDet;
                    float lv = 10 * std::log10 (B.env + 1e-12f) + 3.0f;
                    float over = lv - B.thr, gr = 0;
                    const float knee = 6.0f, slope = 1.0f - 1.0f / B.ratio;
                    if (over > knee * 0.5f) gr = over * slope;
                    else if (over > -knee * 0.5f) gr = slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2 * knee);
                    // gating: below gate, hold the current reduction instead of releasing
                    if (lv < gate && gr < B.grDb) gr = B.grDb;
                    want[k] = gr; mean += gr;
                }
                mean /= NB;
                float outL = 0, outR = 0;
                int rp = dpos - (la - 1); if (rp < 0) rp += dsize;
                for (int k = 0; k < NB; ++k)
                {
                    auto& B = b[k];
                    float w = (1 - coupling) * want[k] + coupling * mean;
                    B.grDb = w > B.grDb ? w + (B.grDb - w) * B.cA : w + (B.grDb - w) * B.cR;
                    // auto makeup: a slow average of the band's own reduction is given back, so the compressor
                    // shapes dynamics (density) without eating the drive
                    if (lvlOk (band[k])) B.avgGr = B.grDb + (B.avgGr - B.grDb) * cAvg;
                    float g = compOn ? dbToGain (B.gain - B.grDb + autoMk * 0.8f * B.avgGr) : 1.0f;
                    float l = band[k][0] * g, r = band[k][1] * g;
                    // band limiter (lookahead)
                    float pk = std::max (std::abs (l), std::abs (r)), raw = 1.0f, th = dbToGain (limThr[k]);
                    if (limOn && pk > th) raw = th / pk;
                    float lgain = lg[k].process (raw, limRelC[k]);
                    dl[k][0][(size_t) dpos] = l; dl[k][1][(size_t) dpos] = r;
                    float dlv = dl[k][0][(size_t) rp], drv = dl[k][1][(size_t) rp];
                    if (limOn) { dlv *= lgain; drv *= lgain; }
                    outL += dlv; outR += drv;
                    if ((i & 31) == 0) { grComp[k].push (compOn ? B.grDb : 0.0f); grLim[k].push (limOn ? -gainToDb (lgain) : 0.0f); lvl[k].push (gainToDb (pk + 1e-9f)); }
                }
                dpos = (dpos + 1) % dsize;
                L[i] = outL; R[i] = outR;
            }
        }
        static bool lvlOk (const float* x) noexcept { return std::abs (x[0]) + std::abs (x[1]) > 1.0e-4f; }
    };

    //==================================================================== 9. HF — dynamic high frequency control
    struct HFControl
    {
        double fs = 48000; LR4 sp[2]; float freq = 0;
        float thr = -12, ratio = 4, maxCut = 9, eH = 0, eF = 0, cA = 0, cR = 0, grDb = 0, cG = 0;
        AtomicVal gr, diff;
        void prepare (double sr) { fs = sr; freq = 0; cA = msToCoef (2, fs); eH = eF = 0; grDb = 0; }
        void setParams (float f, float t, float r, float relMs, float cut)
        {
            if (std::abs (f - freq) > 0.01f) { freq = f; sp[0].set (fs, f); sp[1].set (fs, f); }
            thr = t; ratio = r; maxCut = cut; cR = msToCoef (relMs, fs); cG = msToCoef (relMs * 0.5f, fs);
        }
        void process (float* L, float* R, int n) noexcept
        {
            float d = -60;
            for (int i = 0; i < n; ++i)
            {
                float lo0, hi0, lo1, hi1; sp[0].split (L[i], lo0, hi0); sp[1].split (R[i], lo1, hi1);
                float h2 = 0.5f * (hi0 * hi0 + hi1 * hi1), f2 = 0.5f * (L[i] * L[i] + R[i] * R[i]);
                eH = h2 > eH ? h2 + (eH - h2) * cA : h2 + (eH - h2) * cR;
                eF = f2 > eF ? f2 + (eF - f2) * cA : f2 + (eF - f2) * cR;
                d = 10 * std::log10 ((eH + 1e-12f) / (eF + 1e-12f));
                float over = d - thr, want = 0;
                if (over > 0 && eF > 1e-7f) want = std::min (maxCut, over * (1 - 1 / ratio));
                grDb = want > grDb ? want : want + (grDb - want) * cG;
                float g = dbToGain (-grDb);
                L[i] = lo0 + hi0 * g; R[i] = lo1 + hi1 * g;
            }
            gr.set (grDb); diff.set (d);
        }
    };

    //==================================================================== 10. LIMITER — true-peak lookahead with program-dependent release
    struct TruePeakLimiter
    {
        static constexpr int OS = 8, TAPS = 48, D = TAPS / 2, H = 8; // D: detection delay, H: flat-gain hold around peaks
        double fs = 48000; float w[OS][TAPS]; std::vector<float> hist[2]; int hpos = 0;
        LookaheadGain lg[2]; Delay audio, pad; int maxL = 2, L = 2;
        float ceil = 0.98f, rel = 60, autoAmt = 0.5f, link = 1.0f; bool tp = true;
        float sustain = 0, cSus = 0;
        AtomicMax gr; float grAcc = 0; int grN = 0;

        void prepare (double sr, int maxLook)
        {
            fs = sr; maxL = std::max (2, maxLook);
            // weights to estimate the signal at (n - D + p/OS) from the last TAPS samples (windowed sinc)
            for (int p = 0; p < OS; ++p)
            {
                double sum = 0;
                for (int t = 0; t < TAPS; ++t)
                {
                    double x = (double) (TAPS - 1 - D - t) + (double) p / OS;
                    double sn = std::abs (x) < 1e-9 ? 1.0 : std::sin (kPi * x) / (kPi * x);
                    double r = clampf ((float) (x / (D + 0.5)), -1, 1), win = besselI0 (7.0 * std::sqrt (1.0 - r * r)) / besselI0 (7.0); // Kaiser
                    w[p][t] = (float) (sn * win); sum += sn * win;
                }
                for (int t = 0; t < TAPS; ++t) w[p][t] = (float) (w[p][t] / sum);
            }
            hist[0].assign (TAPS * 2, 0); hist[1].assign (TAPS * 2, 0); hpos = 0;
            lg[0].prepare (maxL); lg[1].prepare (maxL); lg[0].hold = lg[1].hold = H;
            audio.prepare (maxL + D + H + 4); pad.prepare (maxL + 4);
            cSus = msToCoef (1500, fs); sustain = 0; L = -1; setLook (maxL);
        }
        int latency() const { return D + maxL - 1 + H / 2; }
        void setLook (int len)
        {
            len = std::clamp (len, 2, maxL); if (len == L) return; L = len;
            lg[0].setLength (L); lg[1].setLength (L); audio.setDelay (D + L - 1 + H / 2); pad.setDelay (maxL - L);
        }
        void setParams (float ceilDb, float lookMs, float relMs, float autoRel, float lnk, bool truePeak)
        {
            ceil = dbToGain (ceilDb - (truePeak ? 0.05f : 0.0f)); rel = relMs; autoAmt = autoRel; link = lnk; tp = truePeak;
            setLook ((int) std::round (lookMs * 0.001 * fs));
        }
        inline float detect (int ch, float x) noexcept
        {
            auto& h = hist[ch];
            h[(size_t) hpos] = x; h[(size_t) (hpos + TAPS)] = x;  // mirrored ring
            const float* base = &h[(size_t) (hpos + 1)];         // base[0] oldest .. base[TAPS-1] newest
            float pk = std::abs (base[TAPS - 1 - D]);
            if (tp)
                for (int p = 1; p < OS; ++p)
                {
                    float acc = 0; for (int t = 0; t < TAPS; ++t) acc += base[t] * w[p][t];
                    pk = std::max (pk, std::abs (acc));
                }
            return pk;
        }
        void process (float* Lc, float* Rc, int n) noexcept
        {
            float sustainedDb = -gainToDb (std::max (1e-6f, 1.0f - sustain));
            float relEff = rel * (1.0f + autoAmt * 4.0f * clampf (sustainedDb / 4.0f, 0, 1));
            float rc = msToCoef (relEff, fs);
            for (int i = 0; i < n; ++i)
            {
                float pl = detect (0, Lc[i]), pr = detect (1, Rc[i]);
                hpos = (hpos + 1) % TAPS;
                float gl = pl > ceil ? ceil / pl : 1.0f, gr2 = pr > ceil ? ceil / pr : 1.0f;
                float gm = std::min (gl, gr2);
                gl = link * gm + (1 - link) * gl; gr2 = link * gm + (1 - link) * gr2;
                float ol = lg[0].process (gl, rc), orr = lg[1].process (gr2, rc);
                float l = Lc[i], r = Rc[i]; audio.process (l, r);
                l *= ol; r *= orr;
                const float hard = ceil * 1.0035f; // safety only, never reached in normal use
                l = clampf (l, -hard, hard); r = clampf (r, -hard, hard);
                pad.process (l, r);
                Lc[i] = l; Rc[i] = r;
                float g = std::min (ol, orr), red = 1.0f - g;
                sustain = red + (sustain - red) * cSus;
                float grDb = -gainToDb (g);
                if ((i & 15) == 0) gr.push (grDb);
                grAcc += grDb; ++grN;
            }
        }
        float takeAvgGR() { float v = grN ? grAcc / (float) grN : 0.0f; grAcc = 0; grN = 0; return v; }
    };

    //==================================================================== LOUDNESS (BS.1770 / R128)
    struct Loudness
    {
        double fs = 48000; BQ pre, rlb; BQS s1[2], s2[2];
        double blockSum = 0; int blockN = 0, blockLen = 4800;
        float blocks[30] {}; int bpos = 0, bcount = 0; // 100 ms energies (per-sample mean)
        // integrated histogram
        static constexpr int HB = 800; double hE[HB] {}; long long hC[HB] {};
        float momentary = -100, shortTerm = -100;
        bool newBlock = false;
        void prepare (double sr)
        {
            fs = sr; blockLen = (int) std::round (0.1 * fs);
            double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196, K = std::tan (kPi * f0 / fs);
            double Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416), a0 = 1 + K / Q + K * K;
            pre.b0 = (Vh + Vb * K / Q + K * K) / a0; pre.b1 = 2 * (K * K - Vh) / a0; pre.b2 = (Vh - Vb * K / Q + K * K) / a0;
            pre.a1 = 2 * (K * K - 1) / a0; pre.a2 = (1 - K / Q + K * K) / a0;
            f0 = 38.13547087602444; Q = 0.5003270373238773; K = std::tan (kPi * f0 / fs);
            double d = 1 + K / Q + K * K;
            rlb.b0 = 1; rlb.b1 = -2; rlb.b2 = 1; rlb.a1 = 2 * (K * K - 1) / d; rlb.a2 = (1 - K / Q + K * K) / d;
            resetAll();
        }
        void resetAll() { for (auto& s : s1) s.reset(); for (auto& s : s2) s.reset(); blockSum = 0; blockN = 0; bpos = bcount = 0; resetIntegrated(); momentary = shortTerm = -100; }
        void resetIntegrated() { std::fill (std::begin (hE), std::end (hE), 0.0); std::fill (std::begin (hC), std::end (hC), 0LL); }
        static float energyToLufs (double e) { return e <= 1e-20 ? -100.0f : (float) (-0.691 + 10 * std::log10 (e)); }
        void process (const float* L, const float* R, int n) noexcept
        {
            for (int i = 0; i < n; ++i)
            {
                float a = s2[0].p (rlb, s1[0].p (pre, L[i])), b = s2[1].p (rlb, s1[1].p (pre, R[i]));
                blockSum += (double) a * a + (double) b * b;
                if (++blockN >= blockLen)
                {
                    blocks[bpos] = (float) (blockSum / blockN); bpos = (bpos + 1) % 30; bcount = std::min (bcount + 1, 30);
                    blockSum = 0; blockN = 0; newBlock = true;
                    double m = 0; int nm = std::min (bcount, 4); for (int k = 0; k < nm; ++k) m += blocks[(bpos - 1 - k + 30) % 30];
                    double em = nm ? m / 4.0 : 0; momentary = energyToLufs (em);
                    double s = 0; for (int k = 0; k < bcount; ++k) s += blocks[(bpos - 1 - k + 30) % 30];
                    shortTerm = energyToLufs (s / 30.0);
                    if (bcount >= 4 && momentary > -70.0f)
                    {
                        int idx = std::clamp ((int) ((momentary + 70.0f) * 10.0f), 0, HB - 1);
                        hE[idx] += em; hC[idx] += 1;
                    }
                }
            }
        }
        float integrated() const
        {
            double e = 0; long long c = 0;
            for (int k = 0; k < HB; ++k) { e += hE[k]; c += hC[k]; }
            if (c == 0) return -100.0f;
            float rel = energyToLufs (e / (double) c) - 10.0f;
            int start = std::clamp ((int) std::ceil ((rel + 70.0f) * 10.0f), 0, HB);
            e = 0; c = 0; for (int k = start; k < HB; ++k) { e += hE[k]; c += hC[k]; }
            return c ? energyToLufs (e / (double) c) : -100.0f;
        }
    };

    //==================================================================== 11. OPTIMIZE — closed loop drive toward a loudness target
    struct Optimizer
    {
        float autoDb = 0, target = -9, speed = 1, maxDrive = 12, budget = 3; bool on = false;
        float grSmooth = 0;
        void reset() { autoDb = 0; grSmooth = 0; }
        // called every 100 ms block
        void step (float shortTerm, float momentary, float avgLimiterGR)
        {
            grSmooth += (avgLimiterGR - grSmooth) * 0.15f;
            if (! on) { autoDb += (0.0f - autoDb) * 0.2f; return; }
            if (momentary < -45.0f || shortTerm < -60.0f) return; // gated: silence/fade, hold
            float err = target - shortTerm, dt = 0.1f, rate = speed * dt;
            if (grSmooth > budget) autoDb -= rate * clampf ((grSmooth - budget) / 1.5f, 0.2f, 1.0f);
            else if (err > 0.2f)   autoDb += std::min (rate, err * 0.5f) * clampf ((budget - grSmooth) / 1.0f, 0.0f, 1.0f);
            else if (err < -0.2f)  autoDb -= std::min (rate, -err * 0.5f);
            autoDb = clampf (autoDb, -6.0f, maxDrive);
        }
    };
}
