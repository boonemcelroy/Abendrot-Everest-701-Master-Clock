#include "PluginEditor.h"
#include "PatchLayout.h"
#include <BinaryData.h>

namespace
{
constexpr float powerX = -161.0f, distributionX = -121.0f, selectorX = 133.0f;
constexpr float lampX[] { 152.5f, 171.5f, 190.5f };
constexpr float lampY[] { 5.0f, -7.5f };
const char* const rateNames[] { "44.1 kHz", "48 kHz", "88.2 kHz", "96 kHz", "176.4 kHz", "192 kHz" };

juce::Image loadImage (const juce::String& name)
{
    int size = 0;
    if (auto* data = BinaryData::getNamedResource ((name + "_png").toRawUTF8(), size))
        return juce::ImageCache::getFromMemory (data, size);
    jassertfalse;
    return {};
}

double now() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }
const juce::Colour ink { 0xffd9dbe2 }, vermilion { 0xffd2452f };
}

// ---------------------------------------------------------------------------------------------------------------------
JapanTimeEditor::HotSpot::HotSpot (const juce::String& title, const juce::String& tip) : juce::Button (title)
{
    setTitle (title);
    setTooltip (tip);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setMouseClickGrabsKeyboardFocus (false);        // the focus outline is for keyboard users only
}

void JapanTimeEditor::HotSpot::paintButton (juce::Graphics& g, bool, bool)
{
    if (hasKeyboardFocus (false))
    {
        g.setColour (ink.withAlpha (0.45f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.5f), 4.0f, 1.0f);
    }
}

void JapanTimeEditor::HotSpot::clicked (const juce::ModifierKeys&)
{
    if (action)
        action (getMouseXYRelative().y < getHeight() / 2);
}

// ---------------------------------------------------------------------------------------------------------------------
JapanTimeEditor::Theme::Theme()
    : face (juce::Typeface::createSystemTypefaceFor (BinaryData::ShipporiMinchoSubset_ttf, BinaryData::ShipporiMinchoSubset_ttfSize))
{
    setColour (juce::Slider::textBoxTextColourId, ink);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, ink);
    setColour (juce::TextEditor::textColourId, ink);
    setColour (juce::TextEditor::highlightColourId, vermilion.withAlpha (0.5f));
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff17181c));
    setColour (juce::TooltipWindow::textColourId, ink);
    setColour (juce::TooltipWindow::outlineColourId, juce::Colour (0xff3a3c44));
}

juce::Font JapanTimeEditor::Theme::getLabelFont (juce::Label&)
{
    return juce::Font (juce::FontOptions (face).withHeight (15.0f * scale));
}

void JapanTimeEditor::Theme::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                              juce::Slider::SliderStyle, juce::Slider&)
{
    const float cy = (float) y + (float) h * 0.5f, t = 2.0f * scale;
    g.setColour (juce::Colour (0xff08090b));
    g.fillRoundedRectangle ((float) x, cy - t, (float) w, 2.0f * t, t);
    g.setColour (vermilion.withAlpha (0.85f));
    g.fillRoundedRectangle ((float) x, cy - t * 0.5f, pos - (float) x, t, t * 0.5f);
    g.setColour (ink);
    g.fillEllipse (juce::Rectangle<float> (11.0f * scale, 11.0f * scale).withCentre ({ pos, cy }));
}

void JapanTimeEditor::Theme::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (b.getToggleState() ? vermilion.withAlpha (0.8f) : juce::Colour (0xff0c0d10));
    g.fillRoundedRectangle (r, 4.0f * scale);
    g.setColour (ink.withAlpha (over ? 0.6f : 0.25f));
    g.drawRoundedRectangle (r, 4.0f * scale, 1.0f);
}

void JapanTimeEditor::Theme::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setColour (ink);
    g.setFont (juce::Font (juce::FontOptions (face).withHeight (14.0f * scale)));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, false);
}

// ---------------------------------------------------------------------------------------------------------------------
JapanTimeEditor::Drawer::Control::Control (Drawer& owner, JapanTimeProcessor& p, const char* id, const juce::String& name,
                                           const juce::String& suffix, const juce::String& tip)
    : attachment (p.parameters, id, slider)
{
    slider.setSliderStyle (juce::Slider::LinearHorizontal);
    slider.setTextValueSuffix (suffix);
    slider.setTitle (name);
    slider.setTooltip (tip);
    label.setText (name, juce::dontSendNotification);
    label.setInterceptsMouseClicks (false, false);
    label.setMinimumHorizontalScale (0.8f);
    owner.addAndMakeVisible (slider);
    owner.addAndMakeVisible (label);
}

JapanTimeEditor::Drawer::Drawer (JapanTimeProcessor& p)
    : processor (p), deltaA (p.parameters, "delta", delta), clockDeltaA (p.parameters, "clockdelta", clockDelta)
{
    auto add = [this, &p] (const char* id, const char* name, const char* suffix, const char* tip)
    {
        controls.push_back (std::make_unique<Control> (*this, p, id, name, suffix, tip));
    };
    add ("depth",  "Depth",    " %",  "The whole effect. 100 % is the voiced setting.");
    add ("weight", "Weight",   " %",  "Low end: how hard kick and bass land.");
    add ("focus",  "Focus",    " %",  "A firm centre, and sides that are clean and direct. Needs W/C distr. on.");
    add ("air",    "Air",      " %",  "Top end and low-level detail.");
    add ("lrlock", "L/R lock", " %",  "How much of the clock's error left and right share. One interface on one clock is 100 %.");
    add ("noise",  "Noise",    " dB", "0 dB is the real phase noise, which is inaudible. Raise it to inspect the clock itself.");
    add ("output", "Output",   " dB", "Output trim.");

    readout.setInterceptsMouseClicks (false, false);
    readout.setMinimumHorizontalScale (0.7f);
    addAndMakeVisible (readout);

    for (auto* b : { &slotA, &slotB, &copy, &follow, &original, &delta, &clockDelta, &init })
        addAndMakeVisible (*b);
    delta.setClickingTogglesState (true);
    clockDelta.setClickingTogglesState (true);
    slotA.onClick = [this] { processor.selectSlot (0); refresh(); };
    slotB.onClick = [this] { processor.selectSlot (1); refresh(); };
    copy.onClick  = [this] { processor.copyToOtherSlot(); };
    original.onClick = [this]
    {
        auto* v = processor.parameters.getParameter ("voicing");
        v->beginChangeGesture();
        v->setValueNotifyingHost (v->getValue() > 0.5f ? 0.0f : 1.0f);
        v->endChangeGesture();
        refresh();
    };
    init.onClick = [this] { processor.initialise(); refresh(); };
    init.setTooltip ("Return every setting to the closest estimate of a 701.");
    slotA.setTooltip ("Setting A.");
    slotB.setTooltip ("Setting B.");
    copy.setTooltip ("Copy this setting over the other one.");
    follow.setTooltip ("Return the word clock to the session's sample rate.");
    original.setTooltip ("Use the voicing from version 1.0.");
    delta.setTooltip ("Hear only what the plugin changes.");
    clockDelta.setTooltip ("Hear only what the clock changes. Silent at the real noise level.");
    refresh();
}

void JapanTimeEditor::Drawer::refresh()
{
    slotA.setToggleState (processor.activeSlot() == 0, juce::dontSendNotification);
    slotB.setToggleState (processor.activeSlot() == 1, juce::dontSendNotification);
    original.setToggleState (processor.parameters.getRawParameterValue ("voicing")->load() < 0.5f, juce::dontSendNotification);
    follow.setToggleState (processor.parameters.getRawParameterValue ("wordclock")->load() < 0.5f, juce::dontSendNotification);

    auto show = [] (float db) { return db < -150.0f ? juce::String ("off") : juce::String (db, 1); };
    readout.setText ("Added " + show (processor.addedLevel()) + "   Peak " + show (processor.outputPeak()), juce::dontSendNotification);
}

void JapanTimeEditor::Drawer::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colour (0xf0121317));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (ink.withAlpha (0.18f));
    g.drawRoundedRectangle (r, 8.0f, 1.0f);
}

void JapanTimeEditor::Drawer::resized()
{
    auto area = getLocalBounds().reduced (getWidth() / 70, getHeight() / 9);
    auto buttons = area.removeFromRight (area.getWidth() / 4);
    area.removeFromRight (getWidth() / 80);

    const int rowHeight = area.getHeight() / 2;
    juce::TextButton* grid[2][4] { { &slotA, &slotB, &copy, &follow }, { &original, &delta, &clockDelta, &init } };
    for (auto& line : grid)
    {
        auto row = buttons.removeFromTop (rowHeight);
        const int width = row.getWidth() / 4;
        for (int i = 0; i < 4; ++i)
            line[i]->setBounds (row.removeFromLeft (width).reduced (2, juce::jmax (2, rowHeight / 8)));
    }

    const int width = area.getWidth() / 4;
    for (int i = 0; i < 8; ++i)
    {
        auto cell = juce::Rectangle<int> (area.getX() + (i % 4) * width, area.getY() + (i / 4) * rowHeight, width, rowHeight).reduced (width / 40, 0);
        if (i == 7)
        {
            readout.setBounds (cell);
            break;
        }
        auto& c = *controls[(size_t) i];
        c.label.setBounds (cell.removeFromLeft (cell.getWidth() * 29 / 100));
        c.slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, cell.getWidth() * 36 / 100, rowHeight);
        c.slider.setBounds (cell);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
JapanTimeEditor::JapanTimeEditor (JapanTimeProcessor& p)
    : AudioProcessorEditor (p), processor (p), base (loadImage ("base")),
      power ("Power", "Power. Off passes the input through untouched."),
      distribution ("W/C distribution", "On: both channels share one word clock and the phantom centre stage is active."),
      selector ("Word clock selector", "Step the word clock up or down."),
      emblem ("Settings", "Show or hide the settings."),
      drawer (p)
{
    setLookAndFeel (&theme);
    for (const auto& patch : PatchLayout::patches)
    {
        images[patch.name] = loadImage (patch.name);
        level[patch.name] = 0.0f;
    }

    power.action        = [this] (bool) { toggle ("bypass"); };
    distribution.action = [this] (bool) { toggle ("distribution"); };
    selector.action     = [this] (bool up) { stepRate (up ? 1 : -1); };
    emblem.action       = [this] (bool) { drawer.setVisible (! drawer.isVisible()); };
    drawer.follow.onClick = [this] { selectRate (0); };

    for (auto* h : { &power, &distribution, &selector, &emblem })
        addAndMakeVisible (*h);
    for (int i = 0; i < 6; ++i)
    {
        auto lamp = std::make_unique<HotSpot> (rateNames[i], juce::String ("Select ") + rateNames[i]);
        lamp->action = [this, i] (bool) { selectRate (i + 1); };
        addAndMakeVisible (*lamp);
        lamps.push_back (std::move (lamp));
    }
    addChildComponent (drawer);

    shownRate = processor.activeRateIndex();
    relockUntil = now() + 1.6;

    const double ratio = (double) PatchLayout::baseWidth / PatchLayout::baseHeight;
    setResizable (true, true);
    setResizeLimits (720, juce::roundToInt (720 / ratio), PatchLayout::baseWidth, PatchLayout::baseHeight);
    getConstrainer()->setFixedAspectRatio (ratio);
    setSize (1200, juce::roundToInt (1200 / ratio));
    startTimerHz (30);
}

// The panel is a still image, so it needs no GPU. The software renderer draws the same on every Windows machine,
// remote desktops and older graphics drivers included.
void JapanTimeEditor::parentHierarchyChanged()
{
   #if JUCE_WINDOWS
    if (auto* peer = getPeer())
    {
        const auto engines = peer->getAvailableRenderingEngines();
        for (int i = 0; i < engines.size(); ++i)
            if (engines[i].containsIgnoreCase ("software") && peer->getCurrentRenderingEngine() != i)
                peer->setCurrentRenderingEngine (i);
    }
   #endif
}

JapanTimeEditor::~JapanTimeEditor() { setLookAndFeel (nullptr); }

void JapanTimeEditor::toggle (const char* parameterId)
{
    auto* p = processor.parameters.getParameter (parameterId);
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
    p->endChangeGesture();
}

void JapanTimeEditor::selectRate (int choice)
{
    auto* p = processor.parameters.getParameter ("wordclock");
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 ((float) choice));
    p->endChangeGesture();
}

void JapanTimeEditor::stepRate (int direction)
{
    selectorThrow = direction;
    throwUntil = now() + 0.18;
    selectRate (juce::jlimit (0, 5, processor.activeRateIndex() + direction) + 1);
}

void JapanTimeEditor::timerCallback()
{
    const bool on = processor.parameters.getRawParameterValue ("bypass")->load() < 0.5f;
    const bool wc = processor.parameters.getRawParameterValue ("distribution")->load() > 0.5f;
    const int rate = processor.activeRateIndex();
    const double t = now();

    if (rate != shownRate || (on && level["power_on"] == 0.0f))
    {
        shownRate = rate;
        relockUntil = t + 1.6;
    }

    // Lock blinks quickly while settling and slowly when the chosen word clock differs from the session.
    bool lock = on;
    if (t < relockUntil)
        lock = on && std::fmod (t, 0.4) < 0.2;
    else if (rate != processor.sessionRateIndex())
        lock = on && std::fmod (t, 1.6) < 1.0;

    if (drawer.isVisible() && ++drawerTick % 5 == 0)
        drawer.refresh();

    const int thrown = t < throwUntil ? selectorThrow : 0;

    std::map<juce::String, float> target;
    target["power_on"]   = on ? 1.0f : 0.0f;
    target["wc_on_lit"]  = wc && on ? 1.0f : 0.0f;
    target["wc_on_dark"] = wc ? 1.0f : 0.0f;
    target["lock_on"]    = lock ? 1.0f : 0.0f;
    target["sel_up"]     = thrown > 0 ? 1.0f : 0.0f;
    target["sel_down"]   = thrown < 0 ? 1.0f : 0.0f;
    for (int i = 0; i < 6; ++i)
        target["rate_" + juce::String (i)] = on && rate == i ? 1.0f : 0.0f;

    for (auto& [name, value] : target)
    {
        auto& v = level[name];
        if (v != value)
        {
            v = std::abs (value - v) < 0.12f ? value : v + (value - v) * 0.6f;
            repaint (patchArea (name).getSmallestIntegerContainer().expanded (1));
        }
    }
}

// The panel keeps its proportions even if a host forces an odd window size.
juce::Rectangle<float> JapanTimeEditor::panel() const
{
    const juce::Rectangle<float> image (0.0f, 0.0f, (float) PatchLayout::baseWidth, (float) PatchLayout::baseHeight);
    return juce::RectanglePlacement (juce::RectanglePlacement::centred).appliedTo (image, getLocalBounds().toFloat());
}

juce::Rectangle<float> JapanTimeEditor::patchArea (const juce::String& name) const
{
    const auto view = panel();
    const float s = view.getWidth() / (float) PatchLayout::baseWidth;
    for (const auto& p : PatchLayout::patches)
        if (name == p.name)
            return juce::Rectangle<float> ((float) p.x, (float) p.y, (float) p.w, (float) p.h) * s + view.getPosition();
    return {};
}

void JapanTimeEditor::drawPatch (juce::Graphics& g, const juce::String& name, float alpha)
{
    if (alpha <= 0.0f)
        return;
    g.setOpacity (alpha);
    g.drawImage (images[name], patchArea (name));
    g.setOpacity (1.0f);
}

void JapanTimeEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1c1d21));
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (base, panel());
    for (const char* name : { "power_on", "wc_on_dark", "wc_on_lit", "lock_on", "sel_up", "sel_down" })
        drawPatch (g, name, level[name]);
    for (int i = 0; i < 6; ++i)
        drawPatch (g, "rate_" + juce::String (i), level["rate_" + juce::String (i)]);
}

juce::Rectangle<int> JapanTimeEditor::panelArea (float x, float y, float w, float h) const
{
    const auto view = panel();
    const float s = view.getWidth() / (float) PatchLayout::baseWidth * (float) PatchLayout::pxPerMm;
    const float cx = view.getCentreX() + x * s;
    const float cy = view.getCentreY() + ((float) PatchLayout::viewCentreYmm - y) * s;
    return juce::Rectangle<float> (w * s, h * s).withCentre ({ cx, cy }).toNearestInt();
}

void JapanTimeEditor::resized()
{
    theme.scale = panel().getWidth() / 1200.0f;
    power.setBounds        (panelArea (powerX, 0.0f, 20.0f, 32.0f));
    distribution.setBounds (panelArea (distributionX, 0.0f, 20.0f, 32.0f));
    selector.setBounds     (panelArea (selectorX, -1.5f, 15.0f, 28.0f));
    emblem.setBounds       (panelArea (0.0f, 12.0f, 26.0f, 16.0f));
    for (int i = 0; i < 6; ++i)
        lamps[(size_t) i]->setBounds (panelArea (lampX[i / 2], lampY[i % 2] + (i % 2 == 0 ? 2.5f : -2.5f), 17.0f, 11.0f));
    drawer.setBounds (panelArea (0.0f, 69.0f, 452.0f, 42.0f));
    drawer.sendLookAndFeelChange();
    repaint();
}
