#include "PluginProcessor.h"
#include "PluginEditor.h"

JapanTimeProcessor::JapanTimeProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "JapanTime", createLayout())
{
    bypass       = parameters.getRawParameterValue ("bypass");
    distribution = parameters.getRawParameterValue ("distribution");
    wordClock    = parameters.getRawParameterValue ("wordclock");
    depth        = parameters.getRawParameterValue ("depth");
    noise        = parameters.getRawParameterValue ("noise");
    output       = parameters.getRawParameterValue ("output");
    delta        = parameters.getRawParameterValue ("delta");
    weight       = parameters.getRawParameterValue ("weight");
    focus        = parameters.getRawParameterValue ("focus");
    air          = parameters.getRawParameterValue ("air");
    share        = parameters.getRawParameterValue ("lrlock");
    clockDelta   = parameters.getRawParameterValue ("clockdelta");
    voicing      = parameters.getRawParameterValue ("voicing");
    otherSlot    = parameters.copyState();
    setLatencySamples (jt::ClockEngine::latency);   // some hosts ask before the first prepareToPlay
}

juce::AudioProcessorValueTreeState::ParameterLayout JapanTimeProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "distribution", 1 }, "W/C Distribution", true));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "wordclock", 1 }, "Word Clock",
        StringArray { "Follow Session", "44.1 kHz", "48 kHz", "88.2 kHz", "96 kHz", "176.4 kHz", "192 kHz" }, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "depth", 1 }, "Depth",
        NormalisableRange<float> (0.0f, 200.0f, 1.0f), 100.0f, AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "noise", 1 }, "Clock Noise",
        NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output",
        NormalisableRange<float> (-6.0f, 6.0f, 0.1f), 0.0f, AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "delta", 1 }, "Delta Listen", false));

    // Added in 1.1.
    auto percent = [&layout] (const char* id, const char* name, float maximum)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 2 }, name,
            NormalisableRange<float> (0.0f, maximum, maximum > 100.0f ? 1.0f : 0.1f), 100.0f, AudioParameterFloatAttributes().withLabel ("%")));
    };
    percent ("weight", "Weight", 200.0f);
    percent ("focus", "Focus", 200.0f);
    percent ("air", "Air", 200.0f);
    percent ("lrlock", "L/R Lock", 100.0f);
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "clockdelta", 2 }, "Clock Delta Listen", false));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "voicing", 2 }, "Voicing", StringArray { "1.0", "1.1" }, 1));
    return layout;
}

bool JapanTimeProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    return ! in.isDisabled() && in == layouts.getMainOutputChannelSet() && in.size() <= 16;
}

void JapanTimeProcessor::prepareToPlay (double sampleRate, int)
{
    // 352.8 and 384 kHz (DXD) light the top lamp of their family.
    static constexpr double rates[] { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 };
    int best = 0;
    if (sampleRate > 200000.0)
        best = std::fmod (sampleRate, 44100.0) < 1.0 ? 4 : 5;
    else
        for (int i = 1; i < 6; ++i)
            if (std::abs (rates[i] - sampleRate) < std::abs (rates[best] - sampleRate))
                best = i;
    sessionIndex = best;

    // Matching left/right speakers share an engine, so the image stages see real pairs in surround layouts too.
    using CS = juce::AudioChannelSet;
    static constexpr std::pair<CS::ChannelType, CS::ChannelType> pairs[] {
        { CS::left, CS::right }, { CS::leftSurround, CS::rightSurround }, { CS::leftCentre, CS::rightCentre },
        { CS::leftSurroundSide, CS::rightSurroundSide }, { CS::leftSurroundRear, CS::rightSurroundRear },
        { CS::topFrontLeft, CS::topFrontRight }, { CS::topRearLeft, CS::topRearRight },
        { CS::topSideLeft, CS::topSideRight }, { CS::wideLeft, CS::wideRight } };

    const auto set = getChannelLayoutOfBus (true, 0);
    std::vector<bool> used ((size_t) set.size(), false);
    groups.clear();

    auto add = [this] (int l, int r)
    {
        auto g = std::make_unique<Group>();
        g->left = l;
        g->right = r;
        groups.push_back (std::move (g));
    };
    for (const auto& [lt, rt] : pairs)
    {
        const int l = set.getChannelIndexForType (lt), r = set.getChannelIndexForType (rt);
        if (l >= 0 && r >= 0)
        {
            add (l, r);
            used[(size_t) l] = used[(size_t) r] = true;
        }
    }
    for (int c = 0; c < set.size(); ++c)
        if (! used[(size_t) c])
            add (c, -1);

    for (size_t i = 0; i < groups.size(); ++i)
        groups[i]->engine.prepare (sampleRate, i);

    expectedPosition = -1;
    wasPlaying = false;
    addedPower = peakHold = 0.0;
    setLatencySamples (jt::ClockEngine::latency);
}

void JapanTimeProcessor::reset()
{
    for (auto& g : groups)
        g->engine.reset();
}

int JapanTimeProcessor::activeRateIndex() const noexcept
{
    const int choice = juce::roundToInt (wordClock->load());
    return choice == 0 ? sessionIndex.load() : choice - 1;
}

template <typename Sample>
void JapanTimeProcessor::render (juce::AudioBuffer<Sample>& buffer, bool forceBypass)
{
    juce::ScopedNoDenormals noDenormals;

    jt::Settings s;
    s.power        = ! forceBypass && bypass->load() < 0.5f;
    s.distribution = distribution->load() > 0.5f;
    s.rateIndex    = activeRateIndex();
    s.depth        = depth->load() * 0.01;
    s.noiseScale   = jt::dbToGain (noise->load());
    s.trim         = jt::dbToGain (output->load());
    s.delta        = s.power && delta->load() > 0.5f;
    s.clockDelta   = s.power && clockDelta->load() > 0.5f;
    s.weight       = weight->load() * 0.01;
    s.focus        = focus->load() * 0.01;
    s.air          = air->load() * 0.01;
    s.share        = share->load() * 0.01;
    s.original     = voicing->load() < 0.5f;

    const int numSamples = buffer.getNumSamples();
    if (numSamples == 0)
        return;

    // Every instance restarts its clock from the timeline position where playback starts or jumps.
    if (auto* head = getPlayHead())
        if (const auto info = head->getPosition())
            if (const auto position = info->getTimeInSamples())
            {
                const bool playing = info->getIsPlaying();
                if (playing && (! wasPlaying || *position != expectedPosition))
                    for (auto& g : groups)
                        g->engine.startClockAt (*position);
                wasPlaying = playing;
                expectedPosition = *position + numSamples;
            }

    double energy = 0.0, peak = 0.0;
    for (auto& g : groups)
        if (juce::jmax (g->left, g->right) < buffer.getNumChannels())
        {
            g->engine.process (buffer.getWritePointer (g->left),
                               g->right >= 0 ? buffer.getWritePointer (g->right) : nullptr,
                               numSamples, s);
            energy += g->engine.takeAddedEnergy();
            peak = juce::jmax (peak, (double) buffer.getMagnitude (g->left, 0, numSamples),
                               g->right >= 0 ? (double) buffer.getMagnitude (g->right, 0, numSamples) : 0.0);
        }

    const double seconds = numSamples / juce::jmax (1.0, getSampleRate());
    addedPower += (1.0 - std::exp (-seconds / 0.4)) * (energy / (numSamples * juce::jmax (1, buffer.getNumChannels())) - addedPower);
    peakHold = juce::jmax (peak, peakHold * std::exp (-seconds / 1.5));
    addedDb = (float) (10.0 * std::log10 (addedPower + 1.0e-20));
    peakDb  = (float) (20.0 * std::log10 (peakHold + 1.0e-10));
}

void JapanTimeProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)          { render (b, false); }
void JapanTimeProcessor::processBlock (juce::AudioBuffer<double>& b, juce::MidiBuffer&)         { render (b, false); }
void JapanTimeProcessor::processBlockBypassed (juce::AudioBuffer<float>& b, juce::MidiBuffer&)  { render (b, true); }
void JapanTimeProcessor::processBlockBypassed (juce::AudioBuffer<double>& b, juce::MidiBuffer&) { render (b, true); }

void JapanTimeProcessor::getStateInformation (juce::MemoryBlock& data)
{
    if (auto xml = parameters.copyState().createXml())
    {
        xml->setAttribute ("slot", slot);
        if (auto other = otherSlot.createXml())
            xml->createNewChildElement ("OTHER")->addChildElement (other.release());
        copyXmlToBinary (*xml, data);
    }
}

void JapanTimeProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (parameters.state.getType()))
        {
            slot = juce::jlimit (0, 1, xml->getIntAttribute ("slot", 0));
            juce::ValueTree saved;
            if (auto* other = xml->getChildByName ("OTHER"))
            {
                if (auto* tree = other->getFirstChildElement())
                    saved = juce::ValueTree::fromXml (*tree);
                xml->removeChildElement (other, true);
            }

            auto state = juce::ValueTree::fromXml (*xml);
            state.removeProperty ("slot", nullptr);

            // A session saved by 1.0 keeps the 1.0 sound.
            const bool from10 = ! state.getChildWithProperty ("id", "voicing").isValid();
            parameters.replaceState (state);
            if (from10)
            {
                for (const char* id : { "weight", "focus", "air", "lrlock", "clockdelta" })
                {
                    auto* p = parameters.getParameter (id);
                    p->setValueNotifyingHost (p->getDefaultValue());
                }
                parameters.getParameter ("voicing")->setValueNotifyingHost (0.0f);
            }
            otherSlot = saved.isValid() ? saved : parameters.copyState();
        }
}

void JapanTimeProcessor::selectSlot (int newSlot)
{
    if (newSlot == slot)
        return;
    auto current = parameters.copyState();
    parameters.replaceState (otherSlot.createCopy());
    otherSlot = current;
    slot = newSlot;
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

void JapanTimeProcessor::initialise()
{
    for (auto* p : getParameters())
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getDefaultValue());
        p->endChangeGesture();
    }
}

void JapanTimeProcessor::copyToOtherSlot()
{
    otherSlot = parameters.copyState();
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

juce::AudioProcessorEditor* JapanTimeProcessor::createEditor() { return new JapanTimeEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new JapanTimeProcessor(); }
