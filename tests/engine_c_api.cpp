// Exposes the engine to measure_engine.py:  g++ -O2 -std=c++17 -shared -fPIC engine_c_api.cpp -o libengine.so
#include "../Source/ClockEngine.h"
#include "ClockEngine_1_0.h"
#include <memory>

extern "C" void jt_process (double* l, double* r, int n, double fs, int power, int dist, int rate, double depth, double noise,
                            double trim, int delta, double focus, double weight, double air, double share, int original)
{
    auto e = std::make_unique<jt::ClockEngine>();
    e->prepare (fs, 0);
    jt::Settings s;
    s.power = power != 0; s.distribution = dist != 0; s.rateIndex = rate;
    s.depth = depth; s.noiseScale = noise; s.trim = trim;
    s.delta = delta == 1; s.clockDelta = delta == 2;
    s.focus = focus; s.weight = weight; s.air = air; s.share = share; s.original = original != 0;
    for (int i = 0; i < n; i += 512)
        e->process (l + i, r != nullptr ? r + i : nullptr, std::min (512, n - i), s);
}

// The engine exactly as released in 1.0, for checking that old sessions keep their sound.
extern "C" void jt_process_1_0 (double* l, double* r, int n, double fs, int dist, int rate, double depth, double noise)
{
    auto e = std::make_unique<jt10::ClockEngine>();
    e->prepare (fs, 0);
    jt10::Settings s;
    s.distribution = dist != 0; s.rateIndex = rate; s.depth = depth; s.noiseScale = noise;
    for (int i = 0; i < n; i += 512)
        e->process (l + i, r != nullptr ? r + i : nullptr, std::min (512, n - i), s);
}

// which: 0 = the 701 reference, 1 = the interface's crystal, 2 = the interface locked to the 701
extern "C" void jt_noise (double* out, int n, double fs, int which)
{
    jt::OscillatorNoise g;
    g.prepare (fs, 1, which == 0 ? jt::OscillatorNoise::rubidium : jt::OscillatorNoise::crystal);
    jt::InterfaceClock c;
    c.prepare (fs);
    for (int i = 0; i < n; ++i) out[i] = which == 2 ? c.next (1.0) : g.next();
}
