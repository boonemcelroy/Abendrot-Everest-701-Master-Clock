#pragma once

#include "PluginProcessor.h"

/** The rendered rack panel. Every state of a lamp or switch is its own Cycles render, blended over the base image. */
class JapanTimeEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit JapanTimeEditor (JapanTimeProcessor&);
    ~JapanTimeEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;

private:
    /** An invisible, focusable click area laid over a control on the panel. */
    struct HotSpot final : public juce::Button
    {
        HotSpot (const juce::String& title, const juce::String& tip);
        void paintButton (juce::Graphics&, bool, bool) override;
        void clicked (const juce::ModifierKeys&) override;
        std::function<void (bool upperHalf)> action;
    };

    struct Theme final : public juce::LookAndFeel_V4
    {
        Theme();
        juce::Font getLabelFont (juce::Label&) override;
        void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
        juce::Typeface::Ptr face;
        float scale = 1.0f;
    };

    /** Settings the hardware panel has no control for. Opened by clicking the emblem; sits over the lid. */
    struct Drawer final : public juce::Component
    {
        explicit Drawer (JapanTimeProcessor&);
        void paint (juce::Graphics&) override;
        void resized() override;
        void refresh();

        struct Control
        {
            Control (Drawer&, JapanTimeProcessor&, const char* id, const juce::String& name, const juce::String& suffix, const juce::String& tip);
            juce::Slider slider;
            juce::Label label;
            juce::AudioProcessorValueTreeState::SliderAttachment attachment;
        };

        JapanTimeProcessor& processor;
        std::vector<std::unique_ptr<Control>> controls;
        juce::Label readout;
        juce::TextButton slotA { "A" }, slotB { "B" }, copy { "Copy" }, follow { "Follow" };
        juce::TextButton original { "1.0 voice" }, delta { "Delta" }, clockDelta { "Clock only" }, init { "Init" };
        juce::AudioProcessorValueTreeState::ButtonAttachment deltaA, clockDeltaA;
    };

    void timerCallback() override;
    void toggle (const char* parameterId);
    void selectRate (int choice);
    void stepRate (int direction);
    void drawPatch (juce::Graphics&, const juce::String& name, float alpha);
    juce::Rectangle<float> panel() const;
    juce::Rectangle<float> patchArea (const juce::String& name) const;
    juce::Rectangle<int> panelArea (float xMm, float yMm, float wMm, float hMm) const;

    JapanTimeProcessor& processor;
    Theme theme;
    juce::Image base;
    std::map<juce::String, juce::Image> images;

    HotSpot power, distribution, selector, emblem;
    std::vector<std::unique_ptr<HotSpot>> lamps;
    Drawer drawer;
    juce::TooltipWindow tooltips { this, 700 };

    std::map<juce::String, float> level;
    int shownRate = -1, selectorThrow = 0, drawerTick = 0;
    double relockUntil = 0.0, throwUntil = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (JapanTimeEditor)
};
