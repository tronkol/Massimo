#pragma once
#include "PluginProcessor.h"
#include "Pages.h"
#include "Presets.h"

class MassimoContent : public juce::Component
{
public:
    static constexpr int W = 1100, H = 700, kHeader = 60, kTabs = 38, kFooter = 52, kMeters = 104;
    explicit MassimoContent (MassimoProcessor&);
    ~MassimoContent() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick();
    void goTo (int page, bool animate = true);
    void setSkin (int s);
    int numPages() const { return pageList.size(); }
    void setFixedFrameTime (float s) { data.fixedDt = s; }
    std::function<void (int)> onSkinChanged;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    MassimoProcessor& proc;
    UiData data;
    ui::LAF laf;
    juce::ComboBox presetBox, skinBox;
    juce::Component holder;
    juce::OwnedArray<pages::Page> pageList;
    juce::StringArray tabNames { "CHAIN", "PHASE", "AGC", "STEREO", "EQ", "BASS", "DENSITY", "MB COMP", "MB LIMIT", "HF", "LIMITER", "OPTIMIZE" };
    const char* tabOn[12] { "", "on_phase", "on_agc", "on_stereo", "on_eq", "on_bass", "on_density", "on_mbc", "on_mbl", "on_hf", "on_lim", "op_on" };
    int current = 0, hoverTab = -1;
    double animStart = 0; float fromX = 0, toX = 0, curX = 0, barFrom = 0, barTo = 0, barX = 0; bool animating = false;
    ui::FlatButton deltaBtn { "DELTA" }, matchBtn { "MATCH" };

    juce::Rectangle<int> tabBounds (int i) const;
    void paintMeters (juce::Graphics&, juce::Rectangle<float>);
    void paintFooter (juce::Graphics&, juce::Rectangle<float>);
    void paintOnAir (juce::Graphics&, juce::Rectangle<float>);
    juce::Rectangle<float> onAirRect() const { return { 440, 9, 310, 42 }; }
};

class MassimoEditor : public juce::AudioProcessorEditor
{
public:
    explicit MassimoEditor (MassimoProcessor&);
    ~MassimoEditor() override;
    void resized() override;
    void paint (juce::Graphics&) override {}
    MassimoContent& getContent() { return content; }
    void tickForRender() { content.tick(); }
private:
    MassimoProcessor& proc;
    MassimoContent content;
    // repaint in sync with the display refresh (60/120 Hz on ProMotion): fluid analysers
    juce::VBlankAttachment vblank { this, [this] { content.tick(); } };
    juce::TooltipWindow tips { this, 700 };
};
