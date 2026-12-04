#pragma once
#include "Params.h"

namespace presets
{
    struct Preset { const char* name; std::vector<std::pair<const char*, float>> v; };

    inline const std::vector<Preset>& list()
    {
        static std::vector<Preset> p = {
            { "DEFAULT", { { "drive", 4 } } },
            { "TRANSPARENT", { { "drive", 2 }, { "on_density", 0 }, { "mb_coup", 70 }, { "lim_rel", 120 }, { "lim_auto", 80 }, { "on_hf", 0 },
                               { "mb1_ratio", 2 }, { "mb2_ratio", 2 }, { "mb3_ratio", 2 }, { "mb4_ratio", 2 }, { "mb5_ratio", 2 } } },
            { "LOUD MASTER", { { "drive", 8 }, { "dn_max", 5 }, { "mb_coup", 50 }, { "lim_rel", 70 }, { "lim_auto", 70 }, { "bs_thr", -7 } } },
            { "MAXIMUM", { { "drive", 12 }, { "dn_max", 7 }, { "dn_thr", -24 }, { "mb_coup", 35 }, { "bs_thr", -9 }, { "bs_harm", 25 }, { "bs_rep", 40 },
                           { "st_sidelim", -2 }, { "hf_thr", -14 }, { "lim_rel", 50 }, { "lim_auto", 80 }, { "lim_look", 3 },
                           { "mb1_lthr", -3 }, { "mb2_lthr", -2 }, { "mb3_lthr", -1.5f }, { "mb4_lthr", -2 }, { "mb5_lthr", -3 } } },
            { "AUTO -9 LUFS", { { "op_on", 1 }, { "op_target", -9 }, { "op_budget", 3 }, { "drive", 2 } } },
            { "AUTO -14 LUFS", { { "op_on", 1 }, { "op_target", -14 }, { "op_budget", 1.5f }, { "drive", 0 }, { "on_density", 0 } } },
            { "FM BROADCAST", { { "on_agc", 1 }, { "drive", 10 }, { "st_enh", 40 }, { "eq_lowg", 2 }, { "eq_presg", 1.5f }, { "dn_max", 6 },
                                { "mb_coup", 25 }, { "hf_thr", -10 }, { "hf_cut", 9 }, { "lim_rel", 40 }, { "lim_auto", 50 } } },
            { "HIP HOP", { { "drive", 9 }, { "bs_freq", 80 }, { "bs_thr", -8 }, { "bs_harm", 35 }, { "bs_rep", 35 }, { "st_mono", 140 },
                           { "mb1_ratio", 2.5f }, { "mb1_att", 40 }, { "dn_guard", 90 }, { "lim_rel", 60 } } },
            { "VOCAL", { { "drive", 6 }, { "st_mono", 20 }, { "eq_hp", 70 }, { "on_bass", 0 }, { "hf_freq", 5500 }, { "hf_thr", -10 }, { "hf_cut", 8 },
                         { "dn_thr", -32 }, { "dn_max", 6 }, { "mb_coup", 55 }, { "lim_rel", 90 } } },
            { "DENSE POP", { { "drive", 10 }, { "dn_max", 8 }, { "dn_thr", -22 }, { "dn_ratio", 2.5f }, { "eq_airg", 1.5f }, { "mb_coup", 40 },
                             { "lim_auto", 75 }, { "st_enh", 20 } } },
        };
        return p;
    }

    inline void apply (juce::AudioProcessorValueTreeState& s, int idx)
    {
        if (idx < 0 || idx >= (int) list().size()) return;
        for (auto& d : prm::defs())
            if (auto* p = s.getParameter (d.id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (d.def)); p->endChangeGesture(); }
        for (auto& kv : list()[(size_t) idx].v)
            if (auto* p = s.getParameter (kv.first)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (kv.second)); p->endChangeGesture(); }
    }
}
