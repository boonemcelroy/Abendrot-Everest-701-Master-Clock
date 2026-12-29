// Opens the plugin, checks latency, bypass and state, then opens and closes the editor repeatedly while audio runs.
#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>
#include <thread>

struct App final : juce::JUCEApplication
{
    const juce::String getApplicationName() override { return "JtHost"; }
    const juce::String getApplicationVersion() override { return "1"; }

    int failures = 0;
    void check (const char* name, bool ok, const juce::String& info = {})
    {
        std::cout << (ok ? "PASS " : "FAIL ") << name << " " << info << std::endl;
        failures += ok ? 0 : 1;
    }

    void initialise (const juce::String&) override { juce::MessageManager::callAsync ([this] { run(); setApplicationReturnValue (failures); quit(); }); }
    void shutdown() override {}

    void run()
    {
        juce::VST3PluginFormat format;
        juce::OwnedArray<juce::PluginDescription> found;
        format.findAllTypesForFile (found, getCommandLineParameterArray()[0].unquoted());
        check ("scan", found.size() == 1);
        if (found.isEmpty()) return;

        juce::String error;
        auto p = format.createInstanceFromDescription (*found[0], 96000.0, 256, error);
        check ("load", p != nullptr, error);
        if (p == nullptr) return;

        for (double fs : { 44100.0, 96000.0, 192000.0, 352800.0, 384000.0 })
        {
            p->releaseResources();
            p->setProcessingPrecision (juce::AudioProcessor::singlePrecision);
            p->setRateAndBufferSizeDetails (fs, 256);
            p->prepareToPlay (fs, 256);
            const int lat = p->getLatencySamples();
            check ("latency", lat == 32, juce::String (lat) + " at " + juce::String (fs));

            for (bool bypassed : { true, false })
            {
                p->getBypassParameter()->setValueNotifyingHost (bypassed ? 1.0f : 0.0f);
                p->reset();
                juce::Random r (1);
                std::vector<float> in, out;
                juce::MidiBuffer midi;
                juce::AudioBuffer<float> b (2, 256);
                for (int k = 0; k < 400; ++k)
                {
                    for (int i = 0; i < 256; ++i)
                    {
                        b.setSample (0, i, r.nextFloat() * 0.5f - 0.25f);
                        b.setSample (1, i, r.nextFloat() * 0.5f - 0.25f);
                        in.push_back (b.getSample (0, i));
                    }
                    p->processBlock (b, midi);
                    for (int i = 0; i < 256; ++i) out.push_back (b.getSample (0, i));
                }
                double err = 0, ref = 0;
                for (size_t i = 20000; i + 32 < in.size(); ++i)
                {
                    err += juce::square ((double) out[i + 32] - in[i]);
                    ref += juce::square ((double) in[i]);
                }
                const double d = 10.0 * std::log10 (err / ref + 1e-30);
                check (bypassed ? "bypass is bit-exact" : "active", bypassed ? err == 0.0 : d > -45.0 && d < -10.0,
                       juce::String (d, 2) + " dB");
            }
        }

        juce::MemoryBlock state;
        auto* depth = p->getParameters()[3];
        depth->setValueNotifyingHost (0.8f);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        p->getStateInformation (state);
        depth->setValueNotifyingHost (0.1f);
        p->setStateInformation (state.getData(), (int) state.getSize());
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        check ("state recall", std::abs (depth->getValue() - 0.8f) < 0.01f, juce::String (depth->getValue()));

        // Two instances with different histories share one clock once the transport starts.
        {
            struct Head final : juce::AudioPlayHead
            {
                juce::int64 position = 0; bool playing = false;
                juce::Optional<PositionInfo> getPosition() const override
                {
                    PositionInfo i; i.setTimeInSamples (position); i.setIsPlaying (playing); return i;
                }
            } head;
            std::unique_ptr<juce::AudioPluginInstance> pair[2];
            for (int n = 0; n < 2; ++n)
            {
                pair[n] = format.createInstanceFromDescription (*found[0], 48000.0, 256, error);
                pair[n]->setPlayHead (&head);
                pair[n]->prepareToPlay (48000.0, 256);
                for (auto* q : pair[n]->getParameters())
                    if (q->getName (64) == "Clock Noise") q->setValueNotifyingHost (1.0f);
                    else if (q->getName (64) == "Depth")  q->setValueNotifyingHost (0.0f);
            }
            juce::AudioBuffer<float> b[2] { { 2, 256 }, { 2, 256 } };
            juce::MidiBuffer m;
            auto play = [&] (int n, juce::int64 t) { for (int i = 0; i < 256; ++i) for (int c = 0; c < 2; ++c) b[n].setSample (c, i, 0.5f * std::sin (0.9f * (float) ((t + i) % 48000))); pair[n]->processBlock (b[n], m); };
            for (int k = 0; k < 300; ++k) play (0, 0);          // only the first one has been running
            for (int k = 0; k < 100; ++k) { play (0, 0); play (1, 0); }
            auto difference = [&] { float d = 0; for (int i = 0; i < 256; ++i) d = juce::jmax (d, std::abs (b[0].getSample (0, i) - b[1].getSample (0, i))); return d; };
            const float before = difference();
            head.playing = true;
            for (int k = 0; k < 200; ++k) { head.position = 480000 + 256 * k; play (0, head.position); play (1, head.position); }
            check ("instances share one clock", before > 1.0e-6f && difference() == 0.0f, "difference " + juce::String (before, 7) + " stopped, " + juce::String (difference(), 7) + " playing");
        }

        std::atomic<bool> stop { false };
        std::atomic<int> blocks { 0 };
        std::thread audio ([&]
        {
            juce::AudioBuffer<float> b (2, 256);
            juce::MidiBuffer m;
            while (! stop) { b.clear(); p->processBlock (b, m); ++blocks; juce::Thread::sleep (1); }
        });
        for (int i = 0; i < 12; ++i)
        {
            std::unique_ptr<juce::AudioProcessorEditor> e (p->createEditorIfNeeded());
            if (e == nullptr) { check ("editor", false); break; }
            e->setVisible (true);
            e->addToDesktop (juce::ComponentPeer::windowHasTitleBar);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (350);
            if (i % 3 == 1) { e->setSize (e->getWidth() * 3 / 4, e->getHeight() * 3 / 4); juce::MessageManager::getInstance()->runDispatchLoopUntil (150); }
            if (i == 11) check ("editor size", e->getWidth() > 600, juce::String (e->getWidth()) + "x" + juce::String (e->getHeight()));
        }
        stop = true;
        audio.join();
        check ("editor opened and closed 12 times during playback", blocks > 100, juce::String (blocks.load()) + " blocks");
        p->releaseResources();
    }
};
START_JUCE_APPLICATION (App)
