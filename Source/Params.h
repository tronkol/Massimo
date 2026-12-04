#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

// Parameter table shared by the processor and the editor.
namespace prm
{
    enum class Unit { dB, Hz, ms, pct, ratio, x, dBs, lufs, none };

    struct Def
    {
        juce::String id, name;
        float lo, hi, def, centre; // centre: value placed at the middle of the knob (log-ish skew); 0 = linear
        Unit unit;
        bool isBool = false, isInt = false;
        juce::StringArray choices = {};
        juce::String tip = {};
    };

    inline juce::String bandId (const char* pre, int b, const char* post) { return juce::String (pre) + juce::String (b + 1) + "_" + post; }

    inline const std::vector<Def>& defs()
    {
        static std::vector<Def> d = []
        {
            std::vector<Def> v;
            auto F = [&v] (const char* id, const char* nm, float lo, float hi, float def, float c, Unit u, const char* tip)
            { Def x; x.id = id; x.name = nm; x.lo = lo; x.hi = hi; x.def = def; x.centre = c; x.unit = u; x.tip = tip; v.push_back (x); };
            auto B = [&v] (const char* id, const char* nm, bool def, const char* tip)
            { Def x; x.id = id; x.name = nm; x.lo = 0; x.hi = 1; x.def = def ? 1.0f : 0.0f; x.centre = 0; x.unit = Unit::none; x.isBool = true; x.tip = tip; v.push_back (x); };
            auto C = [&v] (const char* id, const char* nm, juce::StringArray ch, int def, const char* tip)
            { Def x; x.id = id; x.name = nm; x.lo = 0; x.hi = (float) ch.size() - 1; x.def = (float) def; x.centre = 0; x.unit = Unit::none; x.choices = ch; x.tip = tip; v.push_back (x); };
            auto I = [&v] (const char* id, const char* nm, int lo, int hi, int def, const char* tip)
            { Def x; x.id = id; x.name = nm; x.lo = (float) lo; x.hi = (float) hi; x.def = (float) def; x.centre = 0; x.unit = Unit::x; x.isInt = true; x.tip = tip; v.push_back (x); };

            // ---------------- CHAIN
            F ("in_gain",  "INPUT",  -24, 24, 0, 0, Unit::dB, "Input gain before the whole chain");
            F ("drive",    "DRIVE",  0, 24, 0, 0, Unit::dB, "How hard the signal is pushed into multiband and limiter. Works only with the LIMITER on");
            F ("out_gain", "OUTPUT", -24, 12, 0, 0, Unit::dB, "Final output gain (after the limiter)");
            B ("delta", "DELTA", false, "Listen to what MASSIMO removes/adds (output minus input)");
            B ("match", "MATCH", false, "Equal-loudness monitor: output is turned down to the input loudness so you judge quality, not volume");
            B ("on_phase", "PHASE", true, "Adaptive phase rotator on/off");
            B ("on_agc", "AGC", false, "Gated AGC on/off");
            B ("on_stereo", "STEREO", true, "Stereo processing on/off");
            B ("on_eq", "EQ", true, "Broadcast EQ on/off");
            B ("on_bass", "BASS", true, "Sub control / psychoacoustic bass on/off");
            B ("on_density", "DENSITY", true, "Upward density on/off");
            B ("on_mbc", "MB COMP", true, "5-band compressor on/off");
            B ("on_mbl", "MB LIMIT", true, "Band limiters on/off");
            B ("on_hf", "HF", true, "HF control on/off");
            B ("on_lim", "LIMITER", true, "Final true-peak limiter on/off");

            // ---------------- PHASE
            C ("ph_mode", "MODE", { "AUTO", "MANUAL" }, 0, "AUTO picks the rotation that gives the lowest peaks every ~0.35 s");
            F ("ph_freq", "FREQ", 50, 600, 200, 180, Unit::Hz, "Manual rotation frequency");
            I ("ph_stages", "STAGES", 1, 8, 4, "Number of all-pass sections (more = stronger rotation)");
            F ("ph_q", "Q", 0.3f, 1.5f, 0.7f, 0, Unit::x, "All-pass Q");

            // ---------------- AGC
            F ("agc_target", "TARGET", -30, -6, -16, 0, Unit::dB, "RMS level the AGC rides toward");
            F ("agc_ratio",  "RATIO", 1, 20, 8, 4, Unit::ratio, "How strongly the AGC corrects (20 = infinite)");
            F ("agc_boost",  "MAX UP", 0, 20, 8, 0, Unit::dB, "Maximum gain the AGC may add");
            F ("agc_cut",    "MAX DOWN", 0, 20, 10, 0, Unit::dB, "Maximum gain the AGC may remove");
            F ("agc_att",    "ATTACK", 0.5f, 20, 4, 4, Unit::dBs, "Speed of gain reduction (dB per second)");
            F ("agc_rel",    "RELEASE", 0.2f, 10, 1.5f, 1.5f, Unit::dBs, "Speed of gain recovery (dB per second)");
            F ("agc_gate",   "GATE", -70, -20, -45, 0, Unit::dB, "Below this level the AGC freezes (no noise pumping)");
            F ("agc_window", "WINDOW", 50, 2000, 400, 400, Unit::ms, "RMS integration time of the detector");
            F ("agc_idle",   "IDLE", 0, 3, 0.3f, 0, Unit::dBs, "While gated, gain drifts back to 0 dB at this rate");

            // ---------------- STEREO
            F ("st_width",   "WIDTH", 0, 200, 100, 0, Unit::pct, "Stereo width");
            F ("st_mono",    "MONO BASS", 20, 300, 110, 100, Unit::Hz, "Side below this frequency is removed (20 = off)");
            F ("st_enh",     "ENHANCE", 0, 100, 0, 0, Unit::pct, "Broadcast stereo enhancer: lifts the side only when the image is narrow");
            F ("st_sidelim", "SIDE LIMIT", -12, 6, 0, 0, Unit::dB, "Side may not exceed mid by more than this (6 = off). Out-of-phase peaks waste headroom");

            // ---------------- EQ
            F ("eq_hp",   "HPF",      20, 200, 25, 50, Unit::Hz, "24 dB/oct high-pass (20 = off)");
            F ("eq_lowf", "LOW FREQ", 30, 300, 80, 90, Unit::Hz, "Low shelf frequency");
            F ("eq_lowg", "LOW",      -12, 12, 0, 0, Unit::dB, "Low shelf gain");
            F ("eq_midf", "MID FREQ", 150, 3000, 350, 600, Unit::Hz, "Mid bell frequency");
            F ("eq_midg", "MID",      -12, 12, 0, 0, Unit::dB, "Mid bell gain");
            F ("eq_midq", "MID Q",    0.3f, 4, 0.8f, 1, Unit::x, "Mid bell bandwidth");
            F ("eq_presf","PRES FREQ",1000, 9000, 3500, 3000, Unit::Hz, "Presence bell frequency");
            F ("eq_presg","PRESENCE", -12, 12, 0, 0, Unit::dB, "Presence gain (the ear is most sensitive here)");
            F ("eq_airf", "AIR FREQ", 5000, 20000, 12000, 10000, Unit::Hz, "Air shelf frequency");
            F ("eq_airg", "AIR",      -12, 12, 0, 0, Unit::dB, "Air shelf gain");

            // ---------------- BASS
            F ("bs_freq",  "FREQ", 40, 160, 90, 80, Unit::Hz, "Split frequency of the sub band");
            F ("bs_thr",   "SUB CEIL", -30, 0, -6, 0, Unit::dB, "Sub band peak ceiling: the sub stops eating the limiter's headroom");
            F ("bs_tight", "TIGHT", 20, 400, 120, 100, Unit::ms, "Release of the sub limiter (short = tighter)");
            F ("bs_harm",  "HARMONICS", 0, 100, 0, 0, Unit::pct, "Psychoacoustic bass: adds harmonics so the bass is heard with less energy");
            F ("bs_rep",   "REPLACE", 0, 100, 30, 0, Unit::pct, "How much real sub is traded for harmonics (frees headroom)");

            // ---------------- DENSITY
            F ("dn_thr",   "THRESHOLD", -60, -6, -28, 0, Unit::dB, "Below this level quiet parts are lifted");
            F ("dn_ratio", "RATIO", 1, 4, 1.8f, 0, Unit::ratio, "Upward ratio");
            F ("dn_max",   "MAX UP", 0, 12, 4, 0, Unit::dB, "Maximum lift");
            F ("dn_speed", "SPEED", 20, 1000, 250, 200, Unit::ms, "Detector and recovery time");
            F ("dn_guard", "GUARD", 0, 100, 80, 0, Unit::pct, "Transient guard: no lift on attacks, so peaks stay where they are");
            F ("dn_floor", "FLOOR", -90, -30, -60, 0, Unit::dB, "Nothing below this is lifted (noise, tails)");
            F ("dn_mix",   "MIX", 0, 100, 100, 0, Unit::pct, "Amount");

            // ---------------- MULTIBAND
            F ("xo1", "XO 1", 40, 300, 120, 110, Unit::Hz, "Crossover 1");
            F ("xo2", "XO 2", 200, 1200, 420, 450, Unit::Hz, "Crossover 2");
            F ("xo3", "XO 3", 800, 5000, 2000, 2000, Unit::Hz, "Crossover 3");
            F ("xo4", "XO 4", 3000, 14000, 6500, 6500, Unit::Hz, "Crossover 4");
            const float atk[5] = { 30, 15, 8, 4, 2 }, rel[5] = { 300, 200, 150, 100, 70 }, lrel[5] = { 60, 40, 25, 15, 10 }, thr[5] = { -16, -18, -20, -22, -24 };
            for (int b = 0; b < 5; ++b)
            {
                auto mk = [&] (const char* post, const char* nm, float lo, float hi, float def, float c, Unit u, const char* tip)
                { Def x; x.id = bandId ("mb", b, post); x.name = nm; x.lo = lo; x.hi = hi; x.def = def; x.centre = c; x.unit = u; x.tip = tip; v.push_back (x); };
                mk ("thr", "THRESHOLD", -40, 0, thr[b], 0, Unit::dB, "Band compressor threshold");
                mk ("ratio", "RATIO", 1, 20, 3, 4, Unit::ratio, "Band compressor ratio");
                mk ("att", "ATTACK", 0.5f, 200, atk[b], 15, Unit::ms, "Band attack");
                mk ("rel", "RELEASE", 10, 2000, rel[b], 200, Unit::ms, "Band release");
                mk ("gain", "GAIN", -12, 12, 0, 0, Unit::dB, "Band output gain");
                mk ("lthr", "CEILING", -24, 0, -1, 0, Unit::dB, "Band limiter ceiling (lookahead)");
                mk ("lrel", "LIM REL", 2, 300, lrel[b], 30, Unit::ms, "Band limiter release");
            }
            F ("mb_coup", "COUPLING", 0, 100, 40, 0, Unit::pct, "Links the bands' gain changes: keeps the spectral balance stable");
            F ("mb_auto", "AUTO GAIN", 0, 100, 100, 0, Unit::pct, "Gives back the band's average reduction: the compressor adds density instead of eating the drive");
            F ("mb_gate", "GATE", -80, -20, -50, 0, Unit::dB, "Below this a band holds its gain instead of releasing (no noise swell)");

            // ---------------- HF
            F ("hf_freq",  "FREQ", 2000, 14000, 5000, 5000, Unit::Hz, "Start of the controlled HF band");
            F ("hf_thr",   "THRESHOLD", -30, 0, -12, 0, Unit::dB, "HF level relative to full band before control starts");
            F ("hf_ratio", "RATIO", 1, 20, 3, 4, Unit::ratio, "Control ratio");
            F ("hf_rel",   "RELEASE", 5, 500, 60, 60, Unit::ms, "Release");
            F ("hf_cut",   "MAX CUT", 0, 18, 6, 0, Unit::dB, "Maximum HF reduction");

            // ---------------- LIMITER
            F ("lim_ceil", "CEILING", -12, 0, -1, 0, Unit::dB, "Output ceiling (dBTP with TRUE PEAK on)");
            F ("lim_look", "LOOKAHEAD", 0.5f, 5, 2, 0, Unit::ms, "Lookahead (longer = smoother gain)");
            F ("lim_rel",  "RELEASE", 5, 800, 80, 80, Unit::ms, "Base release");
            F ("lim_auto", "AUTO REL", 0, 100, 60, 0, Unit::pct, "Program-dependent release: longer under sustained limiting, short on single peaks");
            F ("lim_link", "LINK", 0, 100, 100, 0, Unit::pct, "Stereo link");
            B ("lim_tp", "TRUE PEAK", true, "Inter-sample peak detection (8x)");

            // ---------------- OPTIMIZE
            B ("op_on",     "AUTO DRIVE", false, "Closed loop: adds drive until the target is reached or the damage budget is used");
            F ("op_target", "TARGET", -24, -4, -9, 0, Unit::lufs, "Short-term loudness target");
            F ("op_speed",  "SPEED", 0.1f, 4, 1, 1, Unit::dBs, "How fast auto drive moves");
            F ("op_max",    "MAX DRIVE", 0, 24, 15, 0, Unit::dB, "Most auto drive allowed");
            F ("op_budget", "BUDGET", 0.5f, 12, 3, 3, Unit::dB, "Damage budget: average limiter reduction allowed");
            return v;
        }();
        return d;
    }

    inline const Def* find (const juce::String& id)
    {
        for (auto& d : defs()) if (d.id == id) return &d;
        return nullptr;
    }

    inline juce::NormalisableRange<float> range (const Def& d)
    {
        if (d.isInt || ! d.choices.isEmpty()) return { d.lo, d.hi, 1.0f };
        juce::NormalisableRange<float> r (d.lo, d.hi);
        if (d.centre > d.lo && d.centre < d.hi) r.setSkewForCentre (d.centre);
        return r;
    }

    inline juce::String format (const Def& d, float v)
    {
        if (d.isBool) return v > 0.5f ? "ON" : "OFF";
        if (! d.choices.isEmpty()) return d.choices[juce::jlimit (0, d.choices.size() - 1, (int) std::round (v))];
        switch (d.unit)
        {
            case Unit::dB:    return (v > 0.04f ? "+" : "") + juce::String (v, std::abs (v) < 10 ? 1 : 0) + " dB";
            case Unit::Hz:    return v >= 1000 ? juce::String (v / 1000.0f, v >= 10000 ? 1 : 2) + " kHz" : juce::String ((int) std::round (v)) + " Hz";
            case Unit::ms:    return juce::String (v, v < 10 ? 1 : 0) + " ms";
            case Unit::pct:   return juce::String ((int) std::round (v)) + " %";
            case Unit::ratio: return v >= 19.95f ? juce::String ("INF") : juce::String (v, 1) + ":1";
            case Unit::dBs:   return juce::String (v, v < 10 ? 1 : 0) + " dB/s";
            case Unit::lufs:  return juce::String (v, 1) + " LUFS";
            case Unit::x:     return d.isInt ? juce::String ((int) std::round (v)) : juce::String (v, 2);
            default: break;
        }
        return juce::String (v, 2);
    }

    inline juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout L;
        for (auto& d : defs())
        {
            if (d.isBool)
                L.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { d.id, 1 }, d.name, d.def > 0.5f));
            else if (! d.choices.isEmpty())
                L.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { d.id, 1 }, d.name, d.choices, (int) d.def));
            else
            {
                const Def* dp = &d;
                L.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { d.id, 1 }, d.name, range (d), d.def,
                    juce::AudioParameterFloatAttributes().withStringFromValueFunction ([dp] (float v, int) { return format (*dp, v); })));
            }
        }
        return L;
    }
}
