#include "PluginProcessor.h"
#include "PluginEditor.h"

MassimoProcessor::MassimoProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MASSIMO", prm::layout())
{
    for (auto& d : prm::defs()) raw[d.id.toRawUTF8()] = apvts.getRawParameterValue (d.id);
    const char* posts[7] = { "thr", "ratio", "att", "rel", "gain", "lthr", "lrel" };
    for (int b = 0; b < 5; ++b) for (int k = 0; k < 7; ++k) mbP[b][k] = apvts.getRawParameterValue (prm::bandId ("mb", b, posts[k]));
}

bool MassimoProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto o = l.getMainOutputChannelSet();
    if (o != juce::AudioChannelSet::stereo() && o != juce::AudioChannelSet::mono()) return false;
    return l.getMainInputChannelSet() == o;
}

void MassimoProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    fs = sampleRate;
    phase.prepare (fs); agc.prepare (fs); stereo.prepare (fs); eq.prepare (fs); bass.prepare (fs); density.prepare (fs);
    mb.prepare (fs, std::max (2, (int) std::round (0.0015 * fs)));
    hf.prepare (fs);
    lim.prepare (fs, (int) std::ceil (0.005 * fs) + 1);
    tpMeter.prepare (fs, 4); tpMeter.setParams (0, 0.1f, 10, 0, 1, true);
    luOut.prepare (fs); luIn.prepare (fs); opt.reset();
    xoCache = { 0, 0, 0, 0 };

    latencyTotal = mb.latency() + lim.latency();
    dryDelay.prepare (latencyTotal + 8); dryDelay.setDelay (latencyTotal);
    bypassDelay.prepare (latencyTotal + 8); bypassDelay.setDelay (latencyTotal);
    mbBypass.prepare (mb.latency() + 4); mbBypass.setDelay (mb.latency());
    limBypass.prepare (lim.latency() + 4); limBypass.setDelay (lim.latency());
    setLatencySamples (latencyTotal);

    dryBuf.setSize (2, std::max (samplesPerBlock, 64)); work.setSize (2, std::max (samplesPerBlock, 64));
    for (auto* s : { &sIn, &sDrive, &sOut }) s->reset (fs, 0.03);
    sMatch.reset (fs, 0.5);
    sIn.setCurrentAndTargetValue (mx::dbToGain (p ("in_gain")));
    sDrive.setCurrentAndTargetValue (on ("on_lim") ? mx::dbToGain (p ("drive")) : 1.0f);
    sOut.setCurrentAndTargetValue (mx::dbToGain (p ("out_gain")));
    sMatch.setCurrentAndTargetValue (1.0f);
    updateParams();
}

void MassimoProcessor::updateParams()
{
    phase.setParams ((int) std::round (p ("ph_mode")) == 0, p ("ph_freq"), (int) std::round (p ("ph_stages")), p ("ph_q"));
    agc.setParams (p ("agc_target"), p ("agc_ratio"), p ("agc_boost"), p ("agc_cut"), p ("agc_att"), p ("agc_rel"), p ("agc_gate"), p ("agc_window"), p ("agc_idle"));
    stereo.setParams (p ("st_width") * 0.01f, p ("st_mono"), p ("st_enh") * 0.01f, p ("st_sidelim"));
    mx::BroadcastEQ::P e;
    e.hp = p ("eq_hp"); e.lowF = p ("eq_lowf"); e.lowG = p ("eq_lowg"); e.midF = p ("eq_midf"); e.midG = p ("eq_midg"); e.midQ = p ("eq_midq");
    e.presF = p ("eq_presf"); e.presG = p ("eq_presg"); e.airF = p ("eq_airf"); e.airG = p ("eq_airg");
    eq.setParams (e);
    bass.setParams (p ("bs_freq"), p ("bs_thr"), p ("bs_tight"), p ("bs_harm") * 0.01f, p ("bs_rep") * 0.01f);
    density.setParams (p ("dn_thr"), p ("dn_ratio"), p ("dn_max"), p ("dn_speed"), p ("dn_guard") * 0.01f, p ("dn_floor"), p ("dn_mix") * 0.01f);

    // crossovers must stay ordered
    float xo[4] = { p ("xo1"), p ("xo2"), p ("xo3"), p ("xo4") };
    for (int k = 1; k < 4; ++k) xo[k] = std::max (xo[k], xo[k - 1] * 1.25f);
    mb.setCrossovers (xo);
    for (int b = 0; b < 5; ++b)
    {
        auto g = [&] (int k) { return mbP[b][k]->load(); };
        mb.setBand (b, g (0), g (1), g (2), g (3), g (4), g (5), g (6));
    }
    mb.setGlobal (on ("on_mbc"), on ("on_mbl"), p ("mb_coup") * 0.01f, p ("mb_gate"), p ("mb_auto") * 0.01f);
    hf.setParams (p ("hf_freq"), p ("hf_thr"), p ("hf_ratio"), p ("hf_rel"), p ("hf_cut"));
    lim.setParams (p ("lim_ceil"), p ("lim_look"), p ("lim_rel"), p ("lim_auto") * 0.01f, p ("lim_link") * 0.01f, on ("lim_tp"));
    opt.on = on ("op_on") && on ("on_lim"); // no limiter = nothing to drive into opt.target = p ("op_target"); opt.speed = p ("op_speed"); opt.maxDrive = p ("op_max"); opt.budget = p ("op_budget");
}

void MassimoProcessor::processBlockBypassed (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    const int n = buf.getNumSamples(); const bool st = buf.getNumChannels() > 1;
    float* L = buf.getWritePointer (0); float* R = st ? buf.getWritePointer (1) : nullptr;
    for (int i = 0; i < n; ++i) { float l = L[i], r = st ? R[i] : L[i]; bypassDelay.process (l, r); L[i] = l; if (st) R[i] = r; }
}

void MassimoProcessor::processBlock (juce::AudioBuffer<float>& host, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int total = host.getNumSamples();
    const bool stereoIO = host.getNumChannels() > 1;
    if (dryBuf.getNumSamples() < total) dryBuf.setSize (2, total, false, false, true);
    if (work.getNumSamples() < total) work.setSize (2, total, false, false, true);
    work.copyFrom (0, 0, host, 0, 0, total); work.copyFrom (1, 0, host, stereoIO ? 1 : 0, 0, total);
    if (resetLoudness.exchange (false)) { luOut.resetIntegrated(); tpRunMax = -100.0f; }

    float* L = work.getWritePointer (0); float* R = work.getWritePointer (1);
    float* dL = dryBuf.getWritePointer (0); float* dR = dryBuf.getWritePointer (1);

    for (int pos = 0; pos < total; pos += 64)
    {
        const int n = std::min (64, total - pos);
        float* l = L + pos; float* r = R + pos; float* dl = dL + pos; float* dr = dR + pos;
        updateParams();

        // ---------------- input
        sIn.setTargetValue (mx::dbToGain (p ("in_gain")));
        float ipk = 0;
        for (int i = 0; i < n; ++i) { float g = sIn.getNextValue(); l[i] *= g; r[i] *= g; ipk = std::max ({ ipk, std::abs (l[i]), std::abs (r[i]) }); dl[i] = l[i]; dr[i] = r[i]; }
        inPeak.push (mx::gainToDb (ipk + 1e-9f));
        fifoIn.push (l, r, n);
        luIn.process (l, r, n);

        // ---------------- chain
        fifoPhIn.push (l, r, n);
        if (on ("on_phase"))  phase.process (l, r, n);
        fifoPhOut.push (l, r, n);
        if (on ("on_agc"))    agc.process (l, r, n);
        if (on ("on_stereo")) stereo.process (l, r, n);
        if (on ("on_eq"))     eq.process (l, r, n);
        if (on ("on_bass"))   bass.process (l, r, n);
        if (on ("on_density")) density.process (l, r, n);

        // DRIVE (manual + auto) only exists to push into the limiter: with the limiter off it is unity,
        // so switching everything off gives back exactly the input level
        const float driveDb = on ("on_lim") ? p ("drive") + opt.autoDb : 0.0f;
        effDrive.set (driveDb);
        sDrive.setTargetValue (mx::dbToGain (driveDb));
        for (int i = 0; i < n; ++i) { float g = sDrive.getNextValue(); l[i] *= g; r[i] *= g; }

        if (on ("on_mbc") || on ("on_mbl")) mb.process (l, r, n);
        else for (int i = 0; i < n; ++i) mbBypass.process (l[i], r[i]);
        if (on ("on_hf"))  hf.process (l, r, n);
        if (on ("on_lim")) lim.process (l, r, n);
        else for (int i = 0; i < n; ++i) limBypass.process (l[i], r[i]);

        // ---------------- loudness + optimizer
        luOut.process (l, r, n);
        if (luOut.newBlock)
        {
            luOut.newBlock = false;
            float gr = lim.takeAvgGR();
            opt.step (luOut.shortTerm, luOut.momentary, gr);
            lufsM.set (luOut.momentary); lufsS.set (luOut.shortTerm); lufsI.set (luOut.integrated());
            autoDrive.set (opt.autoDb); avgGR.set (opt.grSmooth); inLufsM.set (luIn.momentary);
            // equal-loudness monitor gain
            float mg = 1.0f;
            if (on ("match") && luIn.momentary > -60.0f && luOut.momentary > -60.0f) mg = mx::dbToGain (mx::clampf (luIn.momentary - luOut.momentary, -30, 6));
            sMatch.setTargetValue (on ("match") ? mg : 1.0f);
            matchGain.set (mx::gainToDb (sMatch.getTargetValue()));
        }
        // true peak meter of the output (pre output gain)
        float tp = 0;
        for (int i = 0; i < n; ++i)
        {
            float a = tpMeter.detect (0, l[i]), b = tpMeter.detect (1, r[i]);
            tpMeter.hpos = (tpMeter.hpos + 1) % mx::TruePeakLimiter::TAPS;
            tp = std::max ({ tp, a, b });
        }
        float tpdb = mx::gainToDb (tp + 1e-9f); outTP.push (tpdb);
        if (tpdb > tpRunMax) tpRunMax = tpdb;
        tpMax.set (tpRunMax);

        // ---------------- output stage
        sOut.setTargetValue (mx::dbToGain (p ("out_gain")));
        const bool delta = on ("delta");
        float opk = 0;
        for (int i = 0; i < n; ++i)
        {
            float g = sOut.getNextValue() * sMatch.getNextValue();
            float a = dl[i], b = dr[i]; dryDelay.process (a, b);
            float yl = l[i], yr = r[i];
            if (delta) { yl -= a; yr -= b; }
            yl *= g; yr *= g;
            l[i] = yl; r[i] = yr; opk = std::max ({ opk, std::abs (yl), std::abs (yr) });
        }
        outPeak.push (mx::gainToDb (opk + 1e-9f));
        fifoOut.push (l, r, n);
    }

    if (stereoIO) { host.copyFrom (0, 0, work, 0, 0, total); host.copyFrom (1, 0, work, 1, 0, total); }
    else { host.copyFrom (0, 0, work, 0, 0, total); host.addFrom (0, 0, work, 1, 0, total); host.applyGain (0, 0, total, 0.5f); }
    for (int c = 2; c < host.getNumChannels(); ++c) host.clear (c, 0, total);
}

void MassimoProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void MassimoProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MassimoProcessor(); }
