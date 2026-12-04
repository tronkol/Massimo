#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Dsp.h"
#include "Params.h"

// Lock-free stereo sample FIFO for the displays
struct ScopeFifo
{
    static constexpr int N = 1 << 15;
    juce::AbstractFifo fifo { N };
    std::vector<float> l = std::vector<float> (N), r = std::vector<float> (N);
    void push (const float* a, const float* b, int n) noexcept
    {
        int s1, n1, s2, n2; fifo.prepareToWrite (n, s1, n1, s2, n2);
        if (n1 > 0) { std::memcpy (&l[(size_t) s1], a, sizeof (float) * (size_t) n1); std::memcpy (&r[(size_t) s1], b, sizeof (float) * (size_t) n1); }
        if (n2 > 0) { std::memcpy (&l[(size_t) s2], a + n1, sizeof (float) * (size_t) n2); std::memcpy (&r[(size_t) s2], b + n1, sizeof (float) * (size_t) n2); }
        fifo.finishedWrite (n1 + n2);
    }
    // pulls everything available into the caller's ring (keeps last `cap` samples)
    template <typename Fn> void pull (Fn&& fn)
    {
        int n = fifo.getNumReady(); if (n <= 0) return;
        int s1, n1, s2, n2; fifo.prepareToRead (n, s1, n1, s2, n2);
        if (n1 > 0) fn (&l[(size_t) s1], &r[(size_t) s1], n1);
        if (n2 > 0) fn (&l[(size_t) s2], &r[(size_t) s2], n2);
        fifo.finishedRead (n1 + n2);
    }
};

class MassimoProcessor : public juce::AudioProcessor
{
public:
    MassimoProcessor();
    ~MassimoProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "MASSIMO"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    double getFs() const { return fs; }

    // ---- DSP (public so the UI can read meters / curves)
    mx::PhaseRotator phase; mx::AGC agc; mx::Stereo stereo; mx::BroadcastEQ eq; mx::Bass bass; mx::Density density;
    mx::Multiband mb; mx::HFControl hf; mx::TruePeakLimiter lim; mx::Optimizer opt;
    mx::Loudness luOut, luIn;

    // ---- meters
    mx::AtomicMax inPeak, outPeak, outTP;
    mx::AtomicVal effDrive, lufsM, lufsS, lufsI, autoDrive, avgGR, matchGain, inLufsM, tpMax;
    std::atomic<bool> resetLoudness { false };
    ScopeFifo fifoIn, fifoOut, fifoPhIn, fifoPhOut;

    // generic float param access
    float pv (const char* id) const { auto it = raw.find (id); return it != raw.end() ? it->second->load() : 0.0f; }

private:
    double fs = 48000;
    struct StrLess { bool operator() (const char* a, const char* b) const { return std::strcmp (a, b) < 0; } };
    std::map<const char*, std::atomic<float>*, StrLess> raw; // keys point into prm::defs() (static), lookup never allocates
    std::atomic<float>* mbP[5][7] {};
    juce::AudioBuffer<float> dryBuf, work;
    mx::Delay dryDelay, mbBypass, limBypass, bypassDelay;
    mx::TruePeakLimiter tpMeter; // detector only
    juce::SmoothedValue<float> sIn, sDrive, sOut, sMatch;
    float tpRunMax = -100.0f;
    int latencyTotal = 0;
    std::array<float, 4> xoCache {};

    float p (const char* id) const { return raw.at (id)->load(); }
    bool on (const char* id) const { return raw.at (id)->load() > 0.5f; }
    void updateParams();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MassimoProcessor)
};
