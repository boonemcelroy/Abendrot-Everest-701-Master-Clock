// Japan Time: the signal path. Plain C++17 with no framework dependency, so it can be tested on its own.
//
//   DOCUMENTED  published for the Abendrot Everest 701
//   INFERRED    typical of the same class of rubidium oscillator; not published for the 701
//   DESIGN      a voicing decision made for this plugin; not a circuit recreation
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace jt10
{
constexpr double pi = 3.14159265358979323846;

inline double dbToGain (double db)   { return std::pow (10.0, db * 0.05); }
inline double onePole (double seconds, double fs) { return 1.0 - std::exp (-1.0 / (std::max (1.0e-6, seconds) * fs)); }
inline double smoothstep (double a, double b, double x)
{
    const double t = std::clamp ((x - a) / (b - a), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

// ---------------------------------------------------------------------------------------------------------------------
struct Rng
{
    uint64_t s = 0x9E3779B97F4A7C15ull;
    double spare = 0.0;
    bool hasSpare = false;

    void seed (uint64_t v) { s = v * 0x9E3779B97F4A7C15ull + 0xD1B54A32D192ED03ull; hasSpare = false; }

    double uniform()
    {
        s += 0x9E3779B97F4A7C15ull;
        uint64_t z = s;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        z ^= z >> 31;
        return ((double) (z >> 11) + 0.5) * (1.0 / 9007199254740992.0);
    }

    double gaussian()
    {
        if (hasSpare) { hasSpare = false; return spare; }
        const double r = std::sqrt (-2.0 * std::log (uniform()));
        const double a = 2.0 * pi * uniform();
        spare = r * std::sin (a);
        hasSpare = true;
        return r * std::cos (a);
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// Time error of a 10 MHz rubidium reference, in seconds.
//   DOCUMENTED  L(100 Hz) < -140 dBc/Hz, L(10 kHz) < -150 dBc/Hz
//   INFERRED    L(10 Hz) ~ -130 dBc/Hz, L(1 Hz) ~ -105 dBc/Hz
// S_x(f) = 2 L(f) / (2 pi f0)^2, built from a white floor and three filtered noises.
struct RubidiumNoise
{
    static constexpr double f0 = 1.0e7;

    void prepare (double sampleRate, uint64_t seed)
    {
        rng.seed (seed);
        for (int i = 0; i < 3; ++i)
            a[(size_t) i] = 1.0 - std::exp (-2.0 * pi * corner[(size_t) i] / sampleRate);

        // One-sided density d (s/rtHz) needs a per-sample standard deviation of d * sqrt (fs / 2).
        const double k = std::sqrt (sampleRate * 0.5);
        for (int i = 0; i < 3; ++i)
            amp[(size_t) i] = density (level[(size_t) i]) * k;
        floorAmp = density (-151.0) * k;
        z.fill (0.0);
        z2 = 0.0;
    }

    double next()
    {
        z[0] += a[0] * (amp[0] * rng.gaussian() - z[0]);
        z2   += a[0] * (z[0] - z2);                                  // f^-4 wander
        z[1] += a[1] * (amp[1] * rng.gaussian() - z[1]);             // f^-2
        z[2] += a[2] * (amp[2] * rng.gaussian() - z[2]);
        return z2 + z[1] + z[2] + floorAmp * rng.gaussian();
    }

    static double density (double dBcPerHz) { return std::sqrt (2.0 * std::pow (10.0, dBcPerHz * 0.1)) / (2.0 * pi * f0); }

private:
    static constexpr std::array<double, 3> corner { 0.4, 5.0, 220.0 };
    static constexpr std::array<double, 3> level  { -88.0, -124.5, -141.5 };
    std::array<double, 3> a {}, amp {}, z {};
    double z2 = 0.0, floorAmp = 0.0;
    Rng rng;
};

// ---------------------------------------------------------------------------------------------------------------------
// Re-times the signal by tau(t):  y = x + tau x' + tau^2/2 x''.  Exactly transparent (a pure delay) when tau is zero.
struct Retimer
{
    static constexpr int half = 32;
    static constexpr int length = 2 * half + 1;

    Retimer()
    {
        const double beta = 9.0, norm = bessel0 (beta);
        for (int n = -half; n <= half; ++n)
        {
            const double r = (double) n / (half + 1);
            const double w = bessel0 (beta * std::sqrt (1.0 - r * r)) / norm;
            const double sign = (n & 1) ? -1.0 : 1.0;
            d1[(size_t) (n + half)] = n == 0 ? 0.0 : w * sign / n;
            d2[(size_t) (n + half)] = n == 0 ? -pi * pi / 3.0 : -2.0 * w * sign / ((double) n * n);
        }
        reset();
    }

    void reset() { buf.fill (0.0); pos = 0; }

    double process (double x, double tauSamples, double& dry)
    {
        pos = pos == 0 ? length - 1 : pos - 1;
        buf[(size_t) pos] = buf[(size_t) (pos + length)] = x;
        const double* h = buf.data() + pos;             // h[0] is newest
        dry = h[half];

        if (tauSamples == 0.0)
            return dry;

        double a = 0.0;
        for (int k = 0; k < length; ++k)
            a += d1[(size_t) k] * h[k];                 // h[k] = x[centre + half - k]

        double y = dry + tauSamples * a;
        if (std::abs (tauSamples) > 1.0e-5)
        {
            double b = 0.0;
            for (int k = 0; k < length; ++k)
                b += d2[(size_t) k] * h[k];
            y += 0.5 * tauSamples * tauSamples * b;
        }
        return y;
    }

private:
    static double bessel0 (double x)
    {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 40; ++k) { term *= (x / (2.0 * k)) * (x / (2.0 * k)); sum += term; }
        return sum;
    }

    std::array<double, length> d1 {}, d2 {};
    std::array<double, 2 * length> buf {};
    int pos = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
struct Biquad
{
    double b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0.0; }

    void bandpass (double f, double q, double fs)
    {
        const double w = 2.0 * pi * std::min (f, 0.45 * fs) / fs, al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
        b0 = al / a0; b1 = 0.0; b2 = -al / a0; a1 = -2.0 * std::cos (w) / a0; a2 = (1.0 - al) / a0;
    }

    double process (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

struct OnePoleLP
{
    double g = 0, z = 0;
    void set (double f, double fs) { const double t = std::tan (pi * std::min (f, 0.45 * fs) / fs); g = t / (1.0 + t); }
    double process (double x) { const double v = (x - z) * g, y = v + z; z = y + v; return y; }
    void reset() { z = 0.0; }
};

// ---------------------------------------------------------------------------------------------------------------------
struct Settings
{
    bool   power = true;            // off: a bit-exact, latency-matched pass-through
    bool   distribution = true;     // the W/C distr. switch
    int    rateIndex = 0;           // 0..5 = 44.1, 48, 88.2, 96, 176.4, 192
    double depth = 1.0;             // 0..2, scales every DESIGN stage
    double noiseScale = 1.0;        // 1 = the literal phase noise of the reference
    double trim = 1.0;
    bool   delta = false;           // audition only what the plugin changes
};

// Handles one channel, or one left/right pair.
class ClockEngine
{
public:
    static constexpr int latency = Retimer::half;
    static constexpr int numBands = 6;

    void prepare (double sampleRate, uint64_t pairIndex)
    {
        fs = sampleRate;
        common.prepare (fs, 0x701);                     // every pair hangs off the same reference
        local[0].prepare (fs, 0x1000 + 2 * pairIndex);
        local[1].prepare (fs, 0x1001 + 2 * pairIndex);

        for (int b = 0; b < numBands; ++b)
            for (auto& f : bandFilter[(size_t) b])
                f.bandpass (bandHz[(size_t) b], 0.8, fs);

        for (auto& f : detailFilter) f.bandpass (1500.0, 0.42, fs);
        for (auto& f : bassSide)     f.set (110.0, fs);

        // DESIGN: undoes the phase lead of one 2.4 Hz AC-coupling pole down to 0.9 Hz.
        const double wz = std::tan (pi * 2.4 / fs), wp = std::tan (pi * 0.9 / fs);
        lfB0 = (1.0 + wz) / (1.0 + wp); lfB1 = (wz - 1.0) / (1.0 + wp); lfA1 = (wp - 1.0) / (1.0 + wp);

        cohCoef  = onePole (0.180, fs);
        gainCoef = onePole (0.060, fs);
        longCoef = onePole (2.500, fs);
        midCoef  = onePole (0.060, fs);
        fadeCoef = onePole (0.012, fs);
        currentRate = -1;
        reset();
    }

    void reset()
    {
        for (auto& r : retimer) r.reset();
        for (auto& b : bandFilter) for (auto& f : b) f.reset();
        for (auto& f : detailFilter) f.reset();
        for (auto& f : bassSide) f.reset();
        for (auto& f : airFilter) f.reset();
        lfX.fill (0.0); lfY.fill (0.0);
        ll.fill (0.0); rr.fill (0.0); lr.fill (0.0);
        sideGain.fill (0.0); midGain.fill (0.0);
        fast = slow = airFast = airSlow = detailMid = detailLong = 0.0;
        attackGain = airGain = detailGain = 0.0;
        first = true;
    }

    // right may be null for a single channel.
    template <typename Sample>
    void process (Sample* left, Sample* right, int numSamples, const Settings& s)
    {
        setRate (s.rateIndex);

        const double powerT = s.power ? 1.0 : 0.0, distT = s.distribution ? 1.0 : 0.0, deltaT = s.delta ? 1.0 : 0.0;
        if (first)
        {
            first = false;
            power = powerT; dist = distT; delta = deltaT; depth = s.depth; trim = s.trim; noise = s.noiseScale;
        }

        for (int i = 0; i < numSamples; ++i)
        {
            glide (power, powerT); glide (dist, distT); glide (delta, deltaT);
            glide (depth, s.depth); glide (trim, s.trim); glide (noise, s.noiseScale);

            const double inL = (double) left[i], inR = right != nullptr ? (double) right[i] : inL;

            // Common word clock when distributed; otherwise each channel drifts on its own.
            const double c = common.next(), k = noise * fs;
            const double nl = local[0].next(), nr = local[1].next();
            double dryL, dryR;
            const double tL = power > 0.0 ? (dist * c + (1.0 - dist) * nl) * k : 0.0;
            const double tR = power > 0.0 ? (dist * c + (1.0 - dist) * nr) * k : 0.0;
            double l = retimer[0].process (inL, tL, dryL);
            double r = dryL;
            if (right != nullptr) r = retimer[1].process (inR, tR, dryR);
            else { r = l; dryR = dryL; }

            voice (l, r, right != nullptr);

            if (power == 0.0 && delta == 0.0)
            {
                left[i] = (Sample) dryL;
                if (right != nullptr) right[i] = (Sample) dryR;
                continue;
            }

            const double wetL = dryL + power * (l * trim - dryL), wetR = dryR + power * (r * trim - dryR);
            const double diffL = power * (l - dryL), diffR = power * (r - dryR);
            left[i] = (Sample) (wetL + delta * (diffL - wetL));
            if (right != nullptr) right[i] = (Sample) (wetR + delta * (diffR - wetR));
        }
    }

private:
    static constexpr std::array<double, numBands> bandHz { 220.0, 520.0, 1200.0, 2800.0, 6200.0, 12500.0 };

    static void glideTo (double& v, double target, double coef)
    {
        v += coef * (target - v);
        if (std::abs (target - v) < 1.0e-6) v = target;
    }
    void glide (double& v, double target) const { glideTo (v, target, fadeCoef); }

    // DESIGN: the selected word clock sets how fast the detectors resolve and where the air band sits.
    void setRate (int index)
    {
        if (index == currentRate) return;
        currentRate = index;
        static constexpr double rates[] { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 };
        const double q = std::log2 (rates[std::clamp (index, 0, 5)] / 44100.0);      // 0 .. 2.12
        const double speed = std::pow (2.0, -0.5 * q);
        fastCoef = onePole (0.0022 * speed, fs);
        slowCoef = onePole (0.045, fs);
        attCoef  = onePole (0.0012 * speed, fs);
        relCoef  = onePole (0.030, fs);
        for (auto& f : airFilter) f.bandpass (8000.0 + 2300.0 * q, 0.6, fs);
    }

    void voice (double& l, double& r, bool stereo)
    {
        // Low-frequency phase restoration.
        const double x0[2] { l, r };
        double lf[2];
        for (size_t c = 0; c < 2; ++c)
        {
            lfY[c] = lfB0 * x0[c] + lfB1 * lfX[c] - lfA1 * lfY[c];
            lfX[c] = x0[c];
            lf[c] = lfY[c] - x0[c];
        }

        // Attack alignment: one detector moves the whole spectrum at the same instant.
        const double e = l * l + r * r;
        fast += fastCoef * (e - fast);
        slow += slowCoef * (e - slow);
        const double onset = smoothstep (1.5, 9.0, 10.0 * std::log10 ((fast + 1.0e-12) / (slow + 1.0e-12)));
        const double attackT = -0.17 + 0.80 * onset;
        attackGain += (attackT > attackGain ? attCoef : relCoef) * (attackT - attackGain);

        // Haze: the air band breathes in with its own onsets and settles slightly between them.
        const double al = airFilter[0].process (l), ar = airFilter[1].process (r), ae = al * al + ar * ar;
        airFast += fastCoef * (ae - airFast);
        airSlow += slowCoef * (ae - airSlow);
        const double airOnset = smoothstep (1.5, 8.0, 10.0 * std::log10 ((airFast + 1.0e-14) / (airSlow + 1.0e-14)));
        const double airT = -0.35 + 0.95 * airOnset;
        airGain += (airT > airGain ? attCoef : relCoef) * (airT - airGain);

        // Low-level detail: lifts what sits 15 to 40 dB under the programme, never the noise floor.
        const double dl = detailFilter[0].process (l), dr = detailFilter[1].process (r), de = dl * dl + dr * dr;
        detailMid  += midCoef  * (de - detailMid);
        detailLong += longCoef * (de - detailLong);
        const double under = 10.0 * std::log10 ((detailLong + 1.0e-12) / (detailMid + 1.0e-12));
        const double alive = smoothstep (-78.0, -62.0, 10.0 * std::log10 (detailMid + 1.0e-12));
        const double detailT = 0.9 * smoothstep (6.0, 22.0, under) * (1.0 - smoothstep (36.0, 48.0, under)) * alive;
        detailGain += gainCoef * (detailT - detailGain);

        // Phantom centre: per band, coherent content gathers to the middle and decorrelated content opens out.
        double dM = 0.0, dS = 0.0;
        if (stereo)
        {
            const double m = 0.5 * (l + r), sd = 0.5 * (l - r);
            for (size_t b = 0; b < (size_t) numBands; ++b)
            {
                const double bm = bandFilter[b][0].process (m), bs = bandFilter[b][1].process (sd);
                const double bl = bm + bs, br = bm - bs;
                ll[b] += cohCoef * (bl * bl - ll[b]);
                rr[b] += cohCoef * (br * br - rr[b]);
                lr[b] += cohCoef * (bl * br - lr[b]);
                const double coh = lr[b] / std::sqrt (ll[b] * rr[b] + 1.0e-20);
                const double centred = smoothstep (0.35, 0.97, coh);
                sideGain[b] += gainCoef * ((1.3 - 2.0 * centred) - sideGain[b]);
                midGain[b]  += gainCoef * ((0.22 * centred) - midGain[b]);
                dS += bs * linear (sideGain[b] * dist);
                dM += bm * linear (midGain[b] * dist);
            }
            dS += bassSide[1].process (bassSide[0].process (sd)) * linear (-2.0 * dist);
        }

        const double ga = linear (attackGain), gh = linear (airGain), gd = linear (detailGain);
        l += depth * lf[0] + x0[0] * ga + al * gh + dl * gd + dM + dS;
        r += depth * lf[1] + x0[1] * ga + ar * gh + dr * gd + dM - dS;
    }

    // dB (scaled by depth) to a linear delta; 0.11513 = ln(10)/20.
    double linear (double db) const { const double v = db * depth * 0.1151292546; return v + 0.5 * v * v; }

    double fs = 48000.0;
    int currentRate = -1;
    bool first = true;

    RubidiumNoise common, local[2];
    Retimer retimer[2];
    std::array<std::array<Biquad, 2>, numBands> bandFilter;
    Biquad detailFilter[2], airFilter[2];
    OnePoleLP bassSide[2];

    double lfB0 = 1, lfB1 = 0, lfA1 = 0;
    std::array<double, 2> lfX {}, lfY {};
    std::array<double, numBands> ll {}, rr {}, lr {}, sideGain {}, midGain {};
    double fast = 0, slow = 0, airFast = 0, airSlow = 0, detailMid = 0, detailLong = 0;
    double attackGain = 0, airGain = 0, detailGain = 0;
    double fastCoef = 0, slowCoef = 0, attCoef = 0, relCoef = 0;
    double cohCoef = 0, gainCoef = 0, longCoef = 0, midCoef = 0, fadeCoef = 0;
    double power = 1, dist = 1, delta = 0, depth = 1, trim = 1, noise = 1;
};
} // namespace jt10
