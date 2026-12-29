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

namespace jt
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
// Time error of an oscillator, in seconds, from its phase noise referred to 10 MHz.
// S_x(f) = 2 L(f) / (2 pi f0)^2, built from a white floor and three filtered noises.
struct OscillatorNoise
{
    static constexpr double f0 = 1.0e7;

    struct Profile
    {
        std::array<double, 3> cornerHz, levelDb;        // [0] rolls off at f^-4, the others at f^-2
        double floorDb;
    };

    //   DOCUMENTED  Everest 701: L(100 Hz) < -140 dBc/Hz, L(10 kHz) < -150 dBc/Hz
    //   INFERRED    L(10 Hz) ~ -130 dBc/Hz, L(1 Hz) ~ -105 dBc/Hz
    static constexpr Profile rubidium { { 0.4, 5.0, 220.0 }, { -88.0, -124.5, -141.5 }, -151.0 };

    //   INFERRED    a good audio crystal in the interface: steadier than rubidium at 10 kHz, looser below 10 Hz
    static constexpr Profile crystal  { { 0.6, 5.0, 150.0 }, { -70.0, -106.0, -138.0 }, -158.0 };

    void prepare (double sampleRate, uint64_t seed, const Profile& p)
    {
        rng.seed (seed);
        const double k = std::sqrt (sampleRate * 0.5);  // one-sided density d needs a deviation of d * sqrt (fs / 2)
        for (size_t i = 0; i < 3; ++i)
        {
            a[i] = 1.0 - std::exp (-2.0 * pi * p.cornerHz[i] / sampleRate);
            amp[i] = density (p.levelDb[i]) * k;
        }
        floorAmp = density (p.floorDb) * k;
        z.fill (0.0);
        z2 = 0.0;
    }

    double next()
    {
        z[0] += a[0] * (amp[0] * rng.gaussian() - z[0]);
        z2   += a[0] * (z[0] - z2);
        z[1] += a[1] * (amp[1] * rng.gaussian() - z[1]);
        z[2] += a[2] * (amp[2] * rng.gaussian() - z[2]);
        return z2 + z[1] + z[2] + floorAmp * rng.gaussian();
    }

    static double density (double dBcPerHz) { return std::sqrt (2.0 * std::pow (10.0, dBcPerHz * 0.1)) / (2.0 * pi * f0); }

private:
    std::array<double, 3> a {}, amp {}, z {};
    double z2 = 0.0, floorAmp = 0.0;
    Rng rng;
};

// The repeating ripple of a rubidium servo. The rate names the module:
//   70 Hz  SRS PRS10          152 Hz  Efratom LPRO         156 Hz  Microsemi SA.22c
//   127 Hz Efratom FRK        137 Hz  HP 5065A             417 Hz  FEI FE-5680A
// INFERRED  Abendrot names no module. Of these, only the PRS10 publishes the 701's own figures (below -140 dBc/Hz at
// 100 Hz and +/-5e-11 at shipment); the LPRO is specified no better than -130 dBc/Hz there. Hence 70 Hz, with a strong
// second harmonic at 140 Hz, where a locked servo's signal sits. Levels start at the PRS10's -130 dBc spur ceiling.
struct ServoRipple
{
    static constexpr double rateHz = 70.0;
    static constexpr std::array<double, 4> levelDb { -130.0, -132.0, -140.0, -144.0 };

    void prepare (double sampleRate)
    {
        step = 2.0 * pi * rateHz / sampleRate;
        phase = 0.0;
        for (size_t h = 0; h < levelDb.size(); ++h)     // dBc of one sideband to peak seconds
            amp[h] = 2.0 * std::pow (10.0, levelDb[h] * 0.05) / (2.0 * pi * OscillatorNoise::f0);
    }

    double next()
    {
        phase += step;
        if (phase > 2.0 * pi) phase -= 2.0 * pi;
        // Chebyshev recurrence: sin ((n + 1) p) = 2 cos p sin (n p) - sin ((n - 1) p)
        const double c = 2.0 * std::cos (phase);
        double previous = 0.0, current = std::sin (phase), sum = 0.0;
        for (double a : amp)
        {
            sum += a * current;
            const double following = c * current - previous;
            previous = current;
            current = following;
        }
        return sum;
    }

private:
    double step = 0.0, phase = 0.0;
    std::array<double, 4> amp {};
};

// An audio interface locked to word clock. Its loop follows the reference below the corner and leaves its own crystal in
// charge above it. The corner comes from RME's published SteadyClock figures (100 ns in gives 14 ns out at 50 Hz and
// 7.5 ns at 100 Hz, a first-order loop near 7 Hz). INFERRED for other interfaces: Merging publishes no loop figure.
struct InterfaceClock
{
    static constexpr double loopHz = 7.0;

    void prepare (double sampleRate, uint64_t seed = 0)
    {
        a = 1.0 - std::exp (-2.0 * pi * loopHz / sampleRate);
        z = 0.0;
        reference.prepare (sampleRate, 0x701 + 2 * seed, OscillatorNoise::rubidium);
        crystal.prepare (sampleRate, 0x4A90 + 2 * seed, OscillatorNoise::crystal);
        servo.prepare (sampleRate);
    }

    // locked: 1 follows the 701, 0 runs on the interface's own crystal.
    double next (double locked)
    {
        const double own = crystal.next();
        z += a * (reference.next() + servo.next() - own - z);
        return own + locked * z;
    }

private:
    OscillatorNoise reference, crystal;
    ServoRipple servo;
    double a = 0.0, z = 0.0;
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
// DESIGN: every number that shapes what you hear. All gains are in dB at a Depth of 100 %.
struct Voicing
{
    double attackRest, attackLift;                      // whole spectrum, moved together on attacks
    double airRest, airLift;                            // air band between and on its own onsets
    double detail;                                      // low-level detail
    double sideOpen, sideSpan, midFocus;                // phantom centre
    double bassSide;                                    // side level under 110 Hz
    double weightRest, weightLift;                      // kick and bass foundation, centre only
    double sideRest, sideLift;                          // side attacks: direct and discrete, dry between
    double sideMud;                                     // side level around 200 to 500 Hz
    double makeup;                                      // offsets the loudness the foundation adds
};

constexpr Voicing voicing10 { -0.17, 0.80, -0.35, 0.95, 0.9, 1.3, 2.0, 0.22, -2.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };
constexpr Voicing voicing11 { -0.30, 1.25, -0.40, 1.60, 1.2, 2.6, 3.2, 0.50, -3.6, 0.20, 1.90, -0.35, 2.40, -2.8, -0.56 };

struct Settings
{
    bool   power = true;            // off: a bit-exact, latency-matched pass-through
    bool   distribution = true;     // the W/C distr. switch
    int    rateIndex = 0;           // 0..5 = 44.1, 48, 88.2, 96, 176.4, 192
    double depth = 1.0;             // 0..2, scales every DESIGN stage
    double focus = 1.0;             // 0..2, phantom centre and room
    double weight = 1.0;            // 0..2, low end
    double air = 1.0;               // 0..2, air band and low-level detail
    double share = 1.0;             // 0..1, how much of the clock's error left and right have in common
    bool   original = false;        // the 1.0 voicing
    double noiseScale = 1.0;        // 1 = the literal phase noise of the reference
    double trim = 1.0;
    bool   delta = false;           // audition only what the plugin changes
    bool   clockDelta = false;      // audition only what the clock changes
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
        pair = pairIndex;
        startClockAt (0);                               // identical in every pair: one interface, one clock

        for (int b = 0; b < numBands; ++b)
            for (auto& f : bandFilter[(size_t) b])
                f.bandpass (bandHz[(size_t) b], 0.8, fs);

        weightFilter.bandpass (72.0, 0.7, fs);
        sideFilter.bandpass (2600.0, 0.40, fs);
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
        kickFastCoef = onePole (0.006, fs);
        kickSlowCoef = onePole (0.110, fs);
        kickAttCoef  = onePole (0.004, fs);
        kickRelCoef  = onePole (0.075, fs);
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
        weightFilter.reset(); sideFilter.reset();
        lfX.fill (0.0); lfY.fill (0.0);
        ll.fill (0.0); rr.fill (0.0); lr.fill (0.0);
        sideGain.fill (0.0); midGain.fill (0.0);
        fast = slow = airFast = airSlow = detailMid = detailLong = 0.0;
        attackGain = airGain = detailGain = 0.0;
        kickFast = kickSlow = weightGain = sideFast = sideSlow = sideDirect = 0.0;
        first = true;
    }

    // Restarts the clock from a timeline position, so every instance that starts playing there shares one clock and a
    // bounce repeats exactly.
    void startClockAt (int64_t position)
    {
        const uint64_t seed = (uint64_t) position;
        clock.prepare (fs, seed);
        local[0].prepare (fs, 0x1000 + 2 * (pair + 16 * seed), OscillatorNoise::crystal);
        local[1].prepare (fs, 0x1001 + 2 * (pair + 16 * seed), OscillatorNoise::crystal);
    }

    // right may be null for a single channel.
    template <typename Sample>
    void process (Sample* left, Sample* right, int numSamples, const Settings& s)
    {
        setRate (s.rateIndex);

        v = s.original ? voicing10 : voicing11;

        const double powerT = s.power ? 1.0 : 0.0, distT = s.distribution ? 1.0 : 0.0;
        const double clockDeltaT = s.clockDelta ? 1.0 : 0.0, deltaT = s.delta || s.clockDelta ? 1.0 : 0.0;
        if (first)
        {
            first = false;
            power = powerT; dist = distT; delta = deltaT; depth = s.depth; trim = s.trim; noise = s.noiseScale;
            clockDelta = clockDeltaT; focus = s.focus; weight = s.weight; air = s.air; share = s.share;
        }

        for (int i = 0; i < numSamples; ++i)
        {
            glide (power, powerT); glide (dist, distT); glide (delta, deltaT);
            glide (depth, s.depth); glide (trim, s.trim); glide (noise, s.noiseScale);
            glide (clockDelta, clockDeltaT); glide (focus, s.focus); glide (weight, s.weight);
            glide (air, s.air); glide (share, s.share);

            const double inL = (double) left[i], inR = right != nullptr ? (double) right[i] : inL;

            // Locked to the 701 when distributed; otherwise the interface runs on its own crystal.
            const double c = clock.next (dist), k = noise * fs;
            double tL = 0.0, tR = 0.0;
            if (power > 0.0)
            {
                tL = tR = c * k;
                if (share < 1.0)
                {
                    const double own = std::sqrt (1.0 - share * share);
                    tL = (share * c + own * local[0].next()) * k;
                    tR = (share * c + own * local[1].next()) * k;
                }
            }

            double dryL, dryR;
            double l = retimer[0].process (inL, tL, dryL);
            double r = dryL;
            if (right != nullptr) r = retimer[1].process (inR, tR, dryR);
            else { r = l; dryR = dryL; }

            const double timedL = l, timedR = r;
            voice (l, r, right != nullptr);

            if (power == 0.0 && delta == 0.0)
            {
                left[i] = (Sample) dryL;
                if (right != nullptr) right[i] = (Sample) dryR;
                continue;
            }

            const double wetL = dryL + power * (l * trim - dryL), wetR = dryR + power * (r * trim - dryR);
            const double diffL = power * (l + clockDelta * (timedL - l) - dryL);
            const double diffR = power * (r + clockDelta * (timedR - r) - dryR);
            addedEnergy += diffL * diffL + diffR * diffR;
            left[i] = (Sample) (wetL + delta * (diffL - wetL));
            if (right != nullptr) right[i] = (Sample) (wetR + delta * (diffR - wetR));
        }
    }

    /** Energy of everything added since the last call, summed over both channels. */
    double takeAddedEnergy() { const double e = addedEnergy; addedEnergy = 0.0; return e; }

private:
    static constexpr std::array<double, numBands> bandHz { 220.0, 520.0, 1200.0, 2800.0, 6200.0, 12500.0 };

    static constexpr std::array<double, numBands> mudShape { 1.0, 0.6, 0.0, 0.0, 0.0, 0.0 };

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
        const double attackT = v.attackRest + v.attackLift * onset;
        attackGain += (attackT > attackGain ? attCoef : relCoef) * (attackT - attackGain);

        // Haze: the air band breathes in with its own onsets and settles slightly between them.
        const double al = airFilter[0].process (l), ar = airFilter[1].process (r), ae = al * al + ar * ar;
        airFast += fastCoef * (ae - airFast);
        airSlow += slowCoef * (ae - airSlow);
        const double airOnset = smoothstep (1.5, 8.0, 10.0 * std::log10 ((airFast + 1.0e-14) / (airSlow + 1.0e-14)));
        const double airT = v.airRest + v.airLift * airOnset;
        airGain += (airT > airGain ? attCoef : relCoef) * (airT - airGain);

        // Low-level detail: lifts what sits 15 to 40 dB under the programme, never the noise floor.
        const double dl = detailFilter[0].process (l), dr = detailFilter[1].process (r), de = dl * dl + dr * dr;
        detailMid  += midCoef  * (de - detailMid);
        detailLong += longCoef * (de - detailLong);
        const double under = 10.0 * std::log10 ((detailLong + 1.0e-12) / (detailMid + 1.0e-12));
        const double alive = smoothstep (-78.0, -62.0, 10.0 * std::log10 (detailMid + 1.0e-12));
        const double detailT = v.detail * smoothstep (6.0, 22.0, under) * (1.0 - smoothstep (36.0, 48.0, under)) * alive;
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
                sideGain[b] += gainCoef * ((v.sideOpen - v.sideSpan * centred + v.sideMud * mudShape[b]) - sideGain[b]);
                midGain[b]  += gainCoef * ((v.midFocus * centred) - midGain[b]);
                dS += bs * linear (sideGain[b] * dist * focus);
                dM += bm * linear (midGain[b] * dist * focus);
            }
            dS += bassSide[1].process (bassSide[0].process (sd)) * linear (v.bassSide * dist * focus);

            // Direct sides: their attacks step forward and what hangs between them steps back.
            if (v.sideLift > 0.0)
            {
                const double as = sideFilter.process (sd), aE = as * as;
                sideFast += fastCoef * (aE - sideFast);
                sideSlow += slowCoef * (aE - sideSlow);
                const double hit = smoothstep (1.0, 8.0, 10.0 * std::log10 ((sideFast + 1.0e-13) / (sideSlow + 1.0e-13)));
                const double t = v.sideRest + v.sideLift * hit;
                sideDirect += (t > sideDirect ? attCoef : relCoef) * (t - sideDirect);
                dS += as * linear (sideDirect * dist * focus);
            }
        }

        // Foundation: the centre's low end lands harder and is let go between notes.
        if (v.weightLift > 0.0)
        {
            const double w = weightFilter.process (stereo ? 0.5 * (l + r) : l), wE = w * w;
            kickFast += kickFastCoef * (wE - kickFast);
            kickSlow += kickSlowCoef * (wE - kickSlow);
            const double hit = smoothstep (0.5, 5.0, 10.0 * std::log10 ((kickFast + 1.0e-12) / (kickSlow + 1.0e-12)));
            const double t = v.weightRest + v.weightLift * hit;
            weightGain += (t > weightGain ? kickAttCoef : kickRelCoef) * (t - weightGain);
            dM += w * linear (weightGain * weight);
        }

        const double ga = linear (attackGain), gh = linear (airGain * air), gd = linear (detailGain * air);
        const double lfDepth = depth * weight, level = linear (v.makeup * weight);
        l += lfDepth * lf[0] + x0[0] * ga + al * gh + dl * gd + dM + dS + x0[0] * level;
        r += lfDepth * lf[1] + x0[1] * ga + ar * gh + dr * gd + dM - dS + x0[1] * level;
    }

    // dB (scaled by depth) to a linear delta; 0.11513 = ln(10)/20.
    double linear (double db) const { const double x = db * depth * 0.1151292546; return x + 0.5 * x * x; }

    double fs = 48000.0;
    uint64_t pair = 0;
    int currentRate = -1;
    bool first = true;

    InterfaceClock clock;
    OscillatorNoise local[2];
    Voicing v = voicing11;
    Retimer retimer[2];
    std::array<std::array<Biquad, 2>, numBands> bandFilter;
    Biquad detailFilter[2], airFilter[2];
    Biquad weightFilter, sideFilter;
    OnePoleLP bassSide[2];

    double lfB0 = 1, lfB1 = 0, lfA1 = 0;
    std::array<double, 2> lfX {}, lfY {};
    std::array<double, numBands> ll {}, rr {}, lr {}, sideGain {}, midGain {};
    double fast = 0, slow = 0, airFast = 0, airSlow = 0, detailMid = 0, detailLong = 0;
    double attackGain = 0, airGain = 0, detailGain = 0;
    double kickFast = 0, kickSlow = 0, weightGain = 0, sideFast = 0, sideSlow = 0, sideDirect = 0;
    double kickFastCoef = 0, kickSlowCoef = 0, kickAttCoef = 0, kickRelCoef = 0, addedEnergy = 0;
    double fastCoef = 0, slowCoef = 0, attCoef = 0, relCoef = 0;
    double cohCoef = 0, gainCoef = 0, longCoef = 0, midCoef = 0, fadeCoef = 0;
    double power = 1, dist = 1, delta = 0, depth = 1, trim = 1, noise = 1;
    double clockDelta = 0, focus = 1, weight = 1, air = 1, share = 1;
};
} // namespace jt
