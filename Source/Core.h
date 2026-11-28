// OutCold 808 Clear - core DSP (no JUCE dependency, so it can be tested on its own)
//
// One plugin, three ROLES - put a copy on each kind of track:
//
//   BASS  : sidechain = your 808. Finds the 808's note and cuts exactly that
//           frequency (and its 2nd harmonic) out of the bass while the 808 hits.
//   808   : sidechain = your kick. Ducks the 808 for a split second when the
//           kick lands, adds saturation so the 808 is heard on small speakers,
//           and reads the 808's own note so you can check it's in key.
//   OTHER : for pads, vocals, synths, FX. A steep low cut that clears room
//           for the 808 and bass.
//
// On every role: "Mono below" folds everything under ~120 Hz to mono so the
// sub stays tight on club systems.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <vector>

namespace clear
{
constexpr double kPi = 3.14159265358979323846;

inline float gainToDb (float g) { return 20.0f * std::log10 (std::max (g, 1.0e-5f)); }
inline float dbToGain (float d) { return std::pow (10.0f, d / 20.0f); }

//==============================================================================
// RBJ biquad, transposed direct form II, up to 2 channels.
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    std::array<float, 2> z1 {}, z2 {};

    void setPeak (double fs, double f, double q, double gainDb)
    {
        f = std::clamp (f, 10.0, fs * 0.45);
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w0 = 2.0 * kPi * f / fs, alpha = std::sin (w0) / (2.0 * q), c = std::cos (w0);
        const double a0 = 1.0 + alpha / A;
        set ((1.0 + alpha * A) / a0, (-2.0 * c) / a0, (1.0 - alpha * A) / a0, (-2.0 * c) / a0, (1.0 - alpha / A) / a0);
    }

    void setHighpass (double fs, double f, double q)
    {
        f = std::clamp (f, 10.0, fs * 0.45);
        const double w0 = 2.0 * kPi * f / fs, alpha = std::sin (w0) / (2.0 * q), c = std::cos (w0);
        const double a0 = 1.0 + alpha;
        set ((1.0 + c) / 2.0 / a0, -(1.0 + c) / a0, (1.0 + c) / 2.0 / a0, (-2.0 * c) / a0, (1.0 - alpha) / a0);
    }

    float process (float x, int ch) noexcept
    {
        const float y = b0 * x + z1[(size_t) ch];
        z1[(size_t) ch] = b1 * x - a1 * y + z2[(size_t) ch];
        z2[(size_t) ch] = b2 * x - a2 * y;
        return y;
    }

    void reset() { z1.fill (0); z2.fill (0); }

private:
    void set (double nb0, double nb1, double nb2, double na1, double na2)
    {
        b0 = (float) nb0; b1 = (float) nb1; b2 = (float) nb2; a1 = (float) na1; a2 = (float) na2;
    }
};

// 4th-order Butterworth high-pass (24 dB/oct) = two biquads
struct Highpass24
{
    Biquad s1, s2;
    void set (double fs, double f) { s1.setHighpass (fs, f, 0.5412); s2.setHighpass (fs, f, 1.3066); }
    float process (float x, int ch) noexcept { return s2.process (s1.process (x, ch), ch); }
    void reset() { s1.reset(); s2.reset(); }
};

//==============================================================================
// Small radix-2 FFT, magnitudes only. Buffers are preallocated in prepare().
class FFT
{
public:
    void prepare (int sizePow2)
    {
        n = sizePow2;
        data.assign ((size_t) n, {});
        twiddle.resize ((size_t) n / 2);
        for (int k = 0; k < n / 2; ++k)
            twiddle[(size_t) k] = std::polar (1.0f, (float) (-2.0 * kPi * k / n));
        rev.resize ((size_t) n);
        int bits = 0;
        while ((1 << bits) < n) ++bits;
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < bits; ++b)
                if (i & (1 << b)) r |= 1 << (bits - 1 - b);
            rev[(size_t) i] = r;
        }
    }

    int size() const { return n; }

    void magnitudes (const float* in, float* out)
    {
        for (int i = 0; i < n; ++i)
            data[(size_t) rev[(size_t) i]] = { in[i], 0.0f };

        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len / 2, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int j = 0; j < half; ++j)
                {
                    auto& a = data[(size_t) (i + j)];
                    auto& b = data[(size_t) (i + j + half)];
                    const auto t = twiddle[(size_t) (j * step)] * b;
                    b = a - t;
                    a = a + t;
                }
        }
        for (int i = 0; i < n / 2; ++i)
            out[i] = std::abs (data[(size_t) i]);
    }

private:
    int n = 0;
    std::vector<std::complex<float>> data, twiddle;
    std::vector<int> rev;
};

//==============================================================================
// Finds the fundamental of an 808 (28-220 Hz) with an FFT peak search.
class PitchDetector
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        winLen = 1;
        while (winLen < (int) (fs * 0.09)) winLen <<= 1; // ~90 ms window
        fft.prepare (winLen * 2);                         // zero padded x2
        hop = winLen / 4;
        fifo.assign ((size_t) winLen, 0.0f);
        fftIn.assign ((size_t) winLen * 2, 0.0f);
        mags.assign ((size_t) winLen, 0.0f);
        window.resize ((size_t) winLen);
        for (int i = 0; i < winLen; ++i)
            window[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * kPi * i / (winLen - 1)));
        reset();
    }

    void reset()
    {
        std::fill (fifo.begin(), fifo.end(), 0.0f);
        pos = count = 0;
        hz = 0.0f;
    }

    // gateOpen: only analyse while the sound is actually playing
    void push (float x, bool gateOpen)
    {
        fifo[(size_t) pos] = x;
        pos = (pos + 1) % winLen;
        if (++count >= hop)
        {
            count = 0;
            if (gateOpen) analyse();
        }
    }

    float lastHz() const { return hz; }

private:
    void analyse()
    {
        for (int i = 0; i < winLen; ++i)
            fftIn[(size_t) i] = fifo[(size_t) ((pos + i) % winLen)] * window[(size_t) i];
        std::fill (fftIn.begin() + winLen, fftIn.end(), 0.0f);
        fft.magnitudes (fftIn.data(), mags.data());

        const double binHz = fs / fft.size();
        const int lo = std::max (2, (int) (28.0 / binHz));
        const int hi = std::min ((int) mags.size() - 2, (int) (220.0 / binHz) + 1);
        auto isPeak = [this] (int b) { return mags[(size_t) b] >= mags[(size_t) b - 1] && mags[(size_t) b] >= mags[(size_t) b + 1]; };

        int best = -1; float bestMag = 0.0f;
        for (int b = lo; b <= hi; ++b)
            if (mags[(size_t) b] > bestMag && isPeak (b)) { bestMag = mags[(size_t) b]; best = b; }
        if (best < 0) return;

        // If there's a strong peak at half this frequency, that's the real fundamental.
        const int halfBin = (int) std::lround (best / 2.0);
        if (halfBin >= lo)
            for (int b = halfBin - 1; b <= halfBin + 1; ++b)
                if (mags[(size_t) b] > bestMag * 0.5f && isPeak (b)) { best = b; break; }

        const float l = std::log (mags[(size_t) best - 1] + 1e-9f);
        const float m = std::log (mags[(size_t) best] + 1e-9f);
        const float r = std::log (mags[(size_t) best + 1] + 1e-9f);
        const float denom = l - 2.0f * m + r;
        const float offs = std::abs (denom) > 1e-9f ? 0.5f * (l - r) / denom : 0.0f;
        hz = (float) (((double) best + (double) std::clamp (offs, -0.5f, 0.5f)) * binHz);
    }

    double fs = 44100.0;
    int winLen = 4096, hop = 1024, pos = 0, count = 0;
    std::vector<float> fifo, fftIn, mags, window;
    FFT fft;
    float hz = 0.0f;
};

//==============================================================================
// Level of the low end of a signal (low-passed at 150 Hz, peak follower).
struct LowEnvelope
{
    float lpCoef = 0, lp1 = 0, lp2 = 0, env = 0;
    void prepare (double fs) { lpCoef = (float) (1.0 - std::exp (-2.0 * kPi * 150.0 / fs)); reset(); }
    void reset() { lp1 = lp2 = env = 0.0f; }
    float process (float x, float att, float rel)
    {
        lp1 += lpCoef * (x - lp1);
        lp2 += lpCoef * (lp1 - lp2);
        const float r = std::abs (lp2) * 1.414f;
        env += (r > env ? att : rel) * (r - env);
        return env;
    }
    float db() const { return gainToDb (env); }
};

//==============================================================================
enum class Role { Bass = 0, Eight08 = 1, Other = 2 };

struct Params
{
    Role  role      = Role::Bass;

    // sidechain response (Bass + 808 roles)
    float threshDb  = -30.0f;
    float attackMs  = 3.0f;
    float releaseMs = 150.0f;

    // Bass role
    float depthDb   = 9.0f;
    float q         = 2.0f;
    bool  autoFreq  = true;
    float manualHz  = 55.0f;
    bool  harmonic  = true;

    // 808 role
    float duckDb    = 6.0f;   // how far the 808 dips when the kick hits
    float duckRelMs = 90.0f;  // how fast the 808 comes back after the kick
    float drive     = 0.3f;   // 0..1 saturation

    // Other role
    float lowCutHz  = 100.0f;

    // all roles
    bool  monoOn    = true;
    float monoHz    = 120.0f;
};

class Engine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        detector.prepare (fs);
        scEnv.prepare (fs);
        ownEnv.prepare (fs);
        freqGlide = (float) (1.0 - std::exp (-(double) kSub / (fs * 0.015)));
        powCoef   = (float) (1.0 - std::exp (-(double) kSub / (fs * 0.15)));
        reset();
    }

    void reset()
    {
        detector.reset(); scEnv.reset(); ownEnv.reset();
        currentHz = 0.0f; duckGain = 1.0f; inPow = outPow = 1e-6f;
        fundamental.reset(); second.reset(); lowCut.reset(); sideHp.reset();
        detected.store (0.0f); amountDb.store (0.0f); level.store (-100.0f);
    }

    // main: the track's audio (processed in place). sc: sidechain (may have 0 channels).
    void process (float* const* main, int numMain, const float* const* sc, int numSc,
                  int numSamples, const Params& p)
    {
        numMain = std::min (numMain, 2);
        const float att = coefFor (p.attackMs);
        const float rel = coefFor (p.role == Role::Eight08 ? p.duckRelMs : p.releaseMs);
        const float invSc = numSc > 0 ? 1.0f / (float) numSc : 0.0f;
        const float invMain = numMain > 0 ? 1.0f / (float) numMain : 0.0f;

        if (p.role != lastRole) { reset(); lastRole = p.role; }

        lowCut.set (fs, p.lowCutHz);
        sideHp.set (fs, p.monoHz);

        for (int start = 0; start < numSamples; start += kSub)
        {
            const int n = std::min (kSub, numSamples - start);

            // ---- listen ----
            for (int i = 0; i < n; ++i)
            {
                float s = 0.0f;
                for (int c = 0; c < numSc; ++c) s += sc[c][start + i];
                s *= invSc;
                scEnv.process (s, att, rel);

                if (p.role == Role::Bass)
                {
                    detector.push (s, scEnv.db() > p.threshDb - 6.0f);     // the 808 is on the sidechain
                }
                else if (p.role == Role::Eight08)
                {
                    float m = 0.0f;
                    for (int c = 0; c < numMain; ++c) m += main[c][start + i];
                    m *= invMain;
                    ownEnv.process (m, 0.5f, 0.001f);
                    detector.push (m, ownEnv.db() > -45.0f);               // the 808 is this track
                }
            }

            const float scDb = scEnv.db();
            const float sc01 = std::clamp ((scDb - p.threshDb) / 12.0f, 0.0f, 1.0f);

            // ---- process ----
            if (p.role == Role::Bass)
            {
                const float cutDb = p.depthDb * sc01;
                float hz = p.manualHz;
                const float target = detector.lastHz();
                if (p.autoFreq && target > 0.0f)
                {
                    currentHz = currentHz <= 0.0f ? target : currentHz + freqGlide * (target - currentHz);
                    hz = currentHz;
                }
                fundamental.setPeak (fs, hz, p.q, -cutDb);
                second.setPeak (fs, hz * 2.0, p.q, p.harmonic ? -cutDb * 0.5 : 0.0);

                for (int c = 0; c < numMain; ++c)
                {
                    float* d = main[c] + start;
                    for (int i = 0; i < n; ++i)
                        d[i] = second.process (fundamental.process (d[i], c), c);
                }
                amountDb.store (cutDb);
                detected.store (p.autoFreq ? (target > 0 ? hz : 0.0f) : p.manualHz);
                level.store (scDb);
            }
            else if (p.role == Role::Eight08)
            {
                // saturation with automatic level matching
                const bool sat = p.drive > 0.001f;
                const float g = 1.0f + p.drive * 11.0f;
                const float makeup = std::clamp (std::sqrt (inPow / std::max (outPow, 1e-9f)), 0.1f, 4.0f);

                // duck: ramp across the sub-block so it never clicks
                const float targetDuck = dbToGain (-p.duckDb * sc01);
                const float step = (targetDuck - duckGain) / (float) n;

                float pin = 0.0f, pout = 0.0f;
                for (int i = 0; i < n; ++i)
                {
                    const float gNow = duckGain + step * (float) (i + 1);
                    for (int c = 0; c < numMain; ++c)
                    {
                        float& x = main[c][start + i];
                        float y = x;
                        if (sat)
                        {
                            pin += x * x;
                            y = std::tanh (g * x);
                            pout += y * y;
                            y *= makeup;
                        }
                        x = y * gNow;
                    }
                }
                duckGain = targetDuck;
                if (sat)
                {
                    inPow  += powCoef * (pin  - inPow);
                    outPow += powCoef * (pout - outPow);
                }

                amountDb.store (-gainToDb (targetDuck));
                detected.store (detector.lastHz());
                level.store (scDb);
            }
            else // Other: steep low cut
            {
                for (int c = 0; c < numMain; ++c)
                {
                    float* d = main[c] + start;
                    for (int i = 0; i < n; ++i)
                        d[i] = lowCut.process (d[i], c);
                }
                amountDb.store (0.0f);
                detected.store (0.0f);
                level.store (scDb);
            }

            // ---- mono below X Hz (all roles): keep side signal only above monoHz ----
            if (p.monoOn && numMain == 2)
            {
                float* l = main[0] + start;
                float* r = main[1] + start;
                for (int i = 0; i < n; ++i)
                {
                    const float mid  = 0.5f * (l[i] + r[i]);
                    const float side = sideHp.process (0.5f * (l[i] - r[i]), 0);
                    l[i] = mid + side;
                    r[i] = mid - side;
                }
            }
        }
    }

    // For the GUI (read from any thread)
    std::atomic<float> detected { 0.0f }, amountDb { 0.0f }, level { -100.0f };

private:
    static constexpr int kSub = 32;
    float coefFor (float ms) const { return (float) (1.0 - std::exp (-1.0 / (fs * ms * 0.001))); }

    double fs = 44100.0;
    Role lastRole = Role::Bass;
    PitchDetector detector;
    LowEnvelope scEnv, ownEnv;
    float freqGlide = 0.1f, currentHz = 0.0f;
    float duckGain = 1.0f, inPow = 1e-6f, outPow = 1e-6f, powCoef = 0.01f;
    Biquad fundamental, second;
    Highpass24 lowCut, sideHp;
};

//==============================================================================
// Key check helpers (used by the screen)
struct NoteInfo { int midi = -1; float cents = 0.0f; };

inline NoteInfo noteFromHz (float hz)
{
    NoteInfo n;
    if (hz <= 0.0f) return n;
    const double exact = 69.0 + 12.0 * std::log2 (hz / 440.0);
    n.midi = (int) std::lround (exact);
    n.cents = (float) ((exact - n.midi) * 100.0);
    return n;
}

// key: 0=C..11=B, minor: natural minor scale
inline bool noteInKey (int midi, int key, bool minor)
{
    static const int major[] = { 0, 2, 4, 5, 7, 9, 11 };
    static const int minr[]  = { 0, 2, 3, 5, 7, 8, 10 };
    const int pc = (((midi - key) % 12) + 12) % 12;
    for (int iv : (minor ? minr : major))
        if (iv == pc) return true;
    return false;
}

} // namespace clear
