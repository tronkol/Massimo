// Headless test + screenshot tool (Linux build only, not part of the plugin)
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/PluginEditor.h"
#include <random>

static void makeMusic (juce::AudioBuffer<float>& b, double fs, float seconds)
{
    const int N = (int) (fs * seconds); b.setSize (2, N); b.clear();
    std::mt19937 rng (7); std::normal_distribution<float> nd (0, 1);
    const double bpm = 96, beat = 60.0 / bpm;
    const double bassNotes[4] = { 55.0, 41.2, 49.0, 36.7 };
    const double chord[4][3] = { { 220, 261.6, 329.6 }, { 174.6, 220, 261.6 }, { 196, 246.9, 293.7 }, { 146.8, 174.6, 220 } };
    mx::BQ hatHP = mx::bqHP (fs, 7000, 0.7), hatLP = mx::bqLP (fs, 13000, 0.7), snBP = mx::bqPeak (fs, 1800, 0.7, 9), snLP = mx::bqLP (fs, 9000, 0.7);
    mx::BQS s1, s2, s3, s4; mx::BQ f1 = mx::bqPeak (fs, 700, 4, 14), f2 = mx::bqPeak (fs, 1200, 5, 10), f3 = mx::bqPeak (fs, 2600, 6, 8); mx::BQS v1, v2, v3;
    double vph = 0;
    for (int i = 0; i < N; ++i)
    {
        double t = i / fs; int bar = (int) (t / (4 * beat)) % 4; double inBeat = std::fmod (t, beat); int beatN = (int) (t / beat);
        bool chorus = t > seconds * 0.45;
        float sect = chorus ? 1.0f : 0.45f;
        // kick
        float kick = 0; if (beatN % 2 == 0 || chorus) { double kt = inBeat; kick = (float) (0.85 * std::sin (2 * mx::kPi * (45 * kt + 90 / 30.0 * (1 - std::exp (-30 * kt)))) * std::exp (-kt * 7)); }
        // bass (sine + 2nd harmonic)
        double bf = bassNotes[bar]; float bass = (float) (0.30 * std::sin (2 * mx::kPi * bf * t) + 0.08 * std::sin (2 * mx::kPi * 2 * bf * t)) * (float) (0.6 + 0.4 * std::exp (-inBeat * 3));
        // snare on 2 and 4
        float sn = 0; if (beatN % 2 == 1) { double st = inBeat; float nz = nd (rng); sn = s4.p (snLP, s3.p (snBP, nz)) * (float) (0.22 * std::exp (-st * 22)) + (float) (0.2 * std::sin (2 * mx::kPi * 190 * st) * std::exp (-st * 30)); }
        // hats (eighths)
        float hat = 0; { double ht = std::fmod (t, beat * 0.5); float nz = nd (rng); hat = s2.p (hatLP, s1.p (hatHP, nz)) * (float) (0.16 * std::exp (-ht * 45)); }
        // chords: band-limited saws
        float ch = 0; for (int k = 0; k < 3; ++k) for (int h = 1; h <= 12; ++h) { double f = chord[bar][k] * h; if (f > 9000) break; ch += (float) (std::sin (2 * mx::kPi * f * t + k) / h); }
        ch *= 0.035f;
        // "voice": asymmetric glottal pulse through formants
        double vf = 196 * (1 + 0.01 * std::sin (2 * mx::kPi * 5 * t)); vph += vf / fs; if (vph > 1) vph -= 1;
        float pulse = (float) (vph < 0.4 ? std::sin (mx::kPi * vph / 0.4) : 0.0) - 0.25f;
        float voice = v3.p (f3, v2.p (f2, v1.p (f1, pulse))) * 0.06f * (float) (0.5 + 0.5 * std::sin (2 * mx::kPi * 0.5 * t)) * (chorus ? 1.0f : 0.7f);
        float l = kick + bass + sn * 0.9f + hat * 0.6f + ch * sect + voice, r = kick + bass + sn * 1.1f + hat * 1.0f + ch * sect * 0.85f + voice;
        b.setSample (0, i, l * 0.55f * (chorus ? 1.0f : 0.6f)); b.setSample (1, i, r * 0.55f * (chorus ? 1.0f : 0.6f));
    }
}

static void writeWav (const juce::File& f, const juce::AudioBuffer<float>& b, double fs)
{
    f.deleteFile(); juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 2, 32, {}, 0));
    if (w) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

static void setP (MassimoProcessor& p, const char* id, float v) { if (auto* x = p.apvts.getParameter (id)) x->setValueNotifyingHost (x->convertTo0to1 (v)); }

static juce::AudioBuffer<float> run (MassimoProcessor& p, const juce::AudioBuffer<float>& in, MassimoContent* ui = nullptr)
{
    juce::AudioBuffer<float> out (in); juce::MidiBuffer m;
    const int bs = 512; int sinceTick = 0;
    for (int pos = 0; pos < out.getNumSamples(); pos += bs)
    {
        int n = std::min (bs, out.getNumSamples() - pos);
        juce::AudioBuffer<float> blk (out.getArrayOfWritePointers(), 2, pos, n);
        p.processBlock (blk, m);
        sinceTick += n; if (ui && sinceTick >= 800) { sinceTick = 0; ui->tick(); }
    }
    return out;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String mode = argc > 1 ? argv[1] : "test";
    const double fs = 48000; const juce::File dir = juce::File::getCurrentWorkingDirectory();
    juce::AudioBuffer<float> music; makeMusic (music, fs, 16.0f);

    if (mode == "test")
    {
        writeWav (dir.getChildFile ("in.wav"), music, fs);
        { // null test: everything off
            MassimoProcessor p; p.prepareToPlay (fs, 512);
            for (auto id : { "on_phase", "on_agc", "on_stereo", "on_eq", "on_bass", "on_density", "on_mbc", "on_mbl", "on_hf", "on_lim" }) setP (p, id, 0);
            setP (p, "drive", 12); setP (p, "op_on", 1); p.prepareToPlay (fs, 512);
            auto o = run (p, music); int lat = p.getLatencySamples(); float mx = 0;
            for (int c = 0; c < 2; ++c) for (int i = lat; i < o.getNumSamples(); ++i) mx = std::max (mx, std::abs (o.getSample (c, i) - music.getSample (c, i - lat)));
            std::printf ("NULL all-off: latency %d samples (%.2f ms), max diff %.3g\n", lat, lat * 1000.0 / fs, mx);
            // multiband with comp+limit off but split active -> allpass, check magnitude via energy
        }
        const char* names[] = { "default", "maximum", "auto-9" };
        for (int pr = 0; pr < 3; ++pr)
        {
            MassimoProcessor p; p.prepareToPlay (fs, 512);
            if (pr == 1) presets::apply (p.apvts, 3);
            if (pr == 2) presets::apply (p.apvts, 4);
            p.prepareToPlay (fs, 512);
            // run twice so the AGC/optimizer settle, measure second pass
            run (p, music); p.luOut.resetIntegrated(); auto o = run (p, music);
            mx::Loudness li, lo; li.prepare (fs); lo.prepare (fs);
            li.process (music.getReadPointer (0), music.getReadPointer (1), music.getNumSamples());
            lo.process (o.getReadPointer (0), o.getReadPointer (1), o.getNumSamples());
            std::printf ("%-8s in %.2f LUFS -> out %.2f LUFS (+%.2f LU), tpMax(meter) %.2f, autoDrive %.2f, avgGR %.2f\n", names[pr],
                         li.integrated(), lo.integrated(), lo.integrated() - li.integrated(), p.tpMax.get(), p.autoDrive.get(), p.avgGR.get());
            writeWav (dir.getChildFile (juce::String ("out_") + names[pr] + ".wav"), o, fs);
        }
        { // CPU
            MassimoProcessor p; p.prepareToPlay (fs, 512); presets::apply (p.apvts, 3); setP (p, "bs_harm", 40); setP (p, "on_agc", 1);
            auto t0 = juce::Time::getMillisecondCounterHiRes(); run (p, music); auto t1 = juce::Time::getMillisecondCounterHiRes();
            std::printf ("CPU: 16 s of audio in %.0f ms (%.1f%% of one core)\n", t1 - t0, (t1 - t0) / 160.0);
        }
        return 0;
    }

    if (mode == "debug")
    {
        auto pth = ui::squircleRect ({ 10, 10, 100, 50 }, 8); auto b = pth.getBounds();
        std::printf ("bounds %f %f %f %f empty %d\n", b.getX(), b.getY(), b.getWidth(), b.getHeight(), (int) pth.isEmpty());
        juce::Path::Iterator it (pth); int n = 0; while (it.next() && n < 30) { std::printf ("%d %.2f %.2f\n", (int) it.elementType, it.x1, it.y1); n++; }
        auto names = juce::Font::findAllTypefaceNames(); for (auto& nm : names) std::printf ("font: %s\n", nm.toRawUTF8());
        return 0;
    }
    if (mode == "anim") // frames of a page while audio plays (fluidity check)
    {
        int page = argc > 2 ? juce::String (argv[2]).getIntValue() : 1, skin = argc > 3 ? juce::String (argv[3]).getIntValue() : 0;
        MassimoProcessor p; p.prepareToPlay (fs, 512); presets::apply (p.apvts, 2); setP (p, "st_enh", 30); p.prepareToPlay (fs, 512);
        MassimoEditor ed (p); auto& c = ed.getContent(); c.setFixedFrameTime (1.0f / 60.0f); c.setSkin (skin); c.goTo (page, false);
        juce::AudioBuffer<float> warm (2, (int) (fs * 8)); for (int ch = 0; ch < 2; ++ch) warm.copyFrom (ch, 0, music, ch, (int) (fs * 4), warm.getNumSamples());
        run (p, warm, &c);
        juce::MidiBuffer m; int pos = (int) (fs * 12);
        for (int f = 0; f < 90; ++f)
        {
            juce::AudioBuffer<float> blk (2, 800); for (int ch = 0; ch < 2; ++ch) blk.copyFrom (ch, 0, music, ch, pos, 800); pos += 800;
            p.processBlock (blk, m); c.tick();
            if (f % 2 == 0)
            {
                auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 0.6f);
                auto fl = juce::File::getCurrentWorkingDirectory().getChildFile ("anim_" + juce::String (f / 2).paddedLeft ('0', 3) + ".png");
                fl.deleteFile(); juce::FileOutputStream os (fl); juce::PNGImageFormat png; png.writeImageToStream (img, os);
            }
        }
        return 0;
    }
    if (mode == "stages")
    {
        const char* mods[] = { "none", "on_phase", "on_stereo", "on_eq", "on_bass", "on_density", "on_mbc", "on_mbl", "on_hf" };
        for (auto m : mods)
        {
            MassimoProcessor p; p.prepareToPlay (fs, 512); setP (p, "drive", 14);
            if (juce::String (m) != "none") setP (p, m, 0);
            p.prepareToPlay (fs, 512);
            auto o = run (p, music);
            mx::Loudness lo; lo.prepare (fs); lo.process (o.getReadPointer (0) + (int) (fs * 11), o.getReadPointer (1) + (int) (fs * 11), (int) (fs * 4));
            std::printf ("drive 14, %-11s off: chorus %.2f LUFS, limiter avgGR %.2f\n", m, lo.integrated(), p.avgGR.get());
        }
        return 0;
    }

    if (mode == "shots")
    {
        juce::StringArray skinsToShoot; for (int i = 2; i < argc; ++i) skinsToShoot.add (argv[i]);
        if (skinsToShoot.isEmpty()) skinsToShoot.add ("0");
        MassimoProcessor p; p.prepareToPlay (fs, 512);
        presets::apply (p.apvts, 2);
        setP (p, "bs_harm", 30); setP (p, "on_agc", 1); setP (p, "st_enh", 30); setP (p, "eq_lowg", 1.5f); setP (p, "eq_presg", 1.0f); setP (p, "eq_airg", 2.0f); setP (p, "eq_midg", -1.5f);
        setP (p, "op_on", 1); setP (p, "op_target", -9);
        p.prepareToPlay (fs, 512);
        MassimoEditor ed (p); auto& c = ed.getContent(); c.setFixedFrameTime (1.0f / 60.0f);
        run (p, music, &c);
        for (auto& s : skinsToShoot)
        {
            c.setSkin (s.getIntValue());
            for (int pg = 0; pg < c.numPages(); ++pg)
            {
                if (pg == 7 || pg == 8) {} // band 2 selected below
                c.goTo (pg, false);
                juce::AudioBuffer<float> chunk (2, (int) (fs * 1.5));
                int off = (int) (fs * 9.0);
                for (int ch = 0; ch < 2; ++ch) chunk.copyFrom (ch, 0, music, ch, off, chunk.getNumSamples());
                run (p, chunk, &c);
                auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.5f);
                auto f = dir.getChildFile ("shot_" + juce::String (ui::skins()[(size_t) s.getIntValue()].name) + "_" + juce::String (pg).paddedLeft ('0', 2) + ".png");
                f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat png; png.writeImageToStream (img, os);
            }
        }
        return 0;
    }
    return 0;
}
