// Kopie aus PB Limiter 2 (Source/Loudness.h) - dort kanonisch, hier unverändert übernommen.
#pragma once

// Lautheit nach ITU-R BS.1770-4 / EBU R128: K-Filter, Momentary (400 ms), Short-Term (3 s), Integriert mit
// absolutem (-70 LUFS) und relativem Gate (-10 LU). Läuft im Audio-Thread; Werte für die Anzeige als Atomics.

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <vector>
#include <cmath>

class LoudnessMeter
{
public:
    static constexpr float silentLufs = -100.0f;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        designKFilter();
        hop = juce::jmax (1, (int) std::lround (fs * 0.1));   // 100 ms Teilblöcke, Gating-Blöcke 400 ms mit 75 % Überlappung
        reset();
    }

    void reset()
    {
        for (auto& c : state)
            c = {};
        subBlocks.fill (0.0);
        subCount = 0;
        subWrite = 0;
        acc = 0.0;
        accN = 0;
        resetIntegrated();
        momentary.store (silentLufs);
        shortTerm.store (silentLufs);
    }

    /** Integrierten Wert neu beginnen (aus dem Editor: requestReset(), wirkt im nächsten Block). */
    void requestReset() noexcept { resetRequested.store (true); }

    void process (const float* const* channels, int numChannels, int numSamples) noexcept
    {
        if (resetRequested.exchange (false))
            resetIntegrated();

        numChannels = juce::jmin (2, numChannels);
        for (int i = 0; i < numSamples; ++i)
        {
            double sum = 0.0;
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const double y = filter (state[(size_t) ch], (double) channels[ch][i]);
                sum += y * y;   // Kanalgewicht 1 für L und R
            }
            acc += sum;
            if (++accN == hop)
                finishSubBlock();
        }
    }

    std::atomic<float> momentary { silentLufs }, shortTerm { silentLufs }, integrated { silentLufs };

    static float toLufs (double meanSquare) noexcept
    {
        return meanSquare > 1.0e-20 ? (float) (-0.691 + 10.0 * std::log10 (meanSquare)) : silentLufs;
    }

private:
    struct Biquad { double b0, b1, b2, a1, a2; };
    struct ChannelState { double s1a = 0, s2a = 0, s1b = 0, s2b = 0; };

    void designKFilter()
    {
        // Stufe 1: Hochton-Shelf (Kopfeffekt), Stufe 2: Hochpass (RLB). Formeln für beliebige Abtastraten.
        {
            const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
            const double K = std::tan (juce::MathConstants<double>::pi * f0 / fs);
            const double Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
            const double a0 = 1.0 + K / Q + K * K;
            shelf = { (Vh + Vb * K / Q + K * K) / a0, 2.0 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0,
                      2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0 };
        }
        {
            const double f0 = 38.13547087602444, Q = 0.5003270373238773;
            const double K = std::tan (juce::MathConstants<double>::pi * f0 / fs);
            const double a0 = 1.0 + K / Q + K * K;
            highpass = { 1.0, -2.0, 1.0, 2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0 };
        }
    }

    double filter (ChannelState& s, double x) const noexcept
    {
        // transponierte Direktform II
        const double y1 = shelf.b0 * x + s.s1a;
        s.s1a = shelf.b1 * x - shelf.a1 * y1 + s.s2a;
        s.s2a = shelf.b2 * x - shelf.a2 * y1;
        const double y2 = highpass.b0 * y1 + s.s1b;
        s.s1b = highpass.b1 * y1 - highpass.a1 * y2 + s.s2b;
        s.s2b = highpass.b2 * y1 - highpass.a2 * y2;
        return y2;
    }

    void finishSubBlock() noexcept
    {
        subBlocks[(size_t) subWrite] = acc / (double) hop;
        subWrite = (subWrite + 1) % (int) subBlocks.size();
        subCount = juce::jmin (subCount + 1, (int) subBlocks.size());
        acc = 0.0;
        accN = 0;

        const auto meanOf = [this] (int count)
        {
            double s = 0.0;
            for (int k = 1; k <= count; ++k)
                s += subBlocks[(size_t) ((subWrite - k + (int) subBlocks.size()) % (int) subBlocks.size())];
            return s / (double) count;   // fehlende Teilblöcke zählen als Stille
        };

        const double m = meanOf (4);
        momentary.store (toLufs (m));
        shortTerm.store (toLufs (meanOf (30)));

        if (subCount >= 4)   // vollständiger 400-ms-Block -> Gating
        {
            const float l = toLufs (m);
            if (l > -70.0f)
            {
                const int bin = juce::jlimit (0, numBins - 1, (int) ((l - binFloor) / binWidth));
                binEnergy[(size_t) bin] += m;
                ++binCount[(size_t) bin];
                updateIntegrated();
            }
        }
    }

    void updateIntegrated() noexcept
    {
        double e = 0.0;
        juce::int64 n = 0;
        for (int b = 0; b < numBins; ++b)
        {
            e += binEnergy[(size_t) b];
            n += binCount[(size_t) b];
        }
        if (n == 0)
            return;

        const float relGate = toLufs (e / (double) n) - 10.0f;
        double eg = 0.0;
        juce::int64 ng = 0;
        for (int b = 0; b < numBins; ++b)
        {
            // Blöcke direkt über dem relativen Gate: Bin-Unterkante gegen das Gate (0,05 LU Raster)
            if (binFloor + (float) b * binWidth + binWidth > relGate)
            {
                eg += binEnergy[(size_t) b];
                ng += binCount[(size_t) b];
            }
        }
        integrated.store (ng > 0 ? toLufs (eg / (double) ng) : silentLufs);
    }

    void resetIntegrated() noexcept
    {
        std::fill (binEnergy.begin(), binEnergy.end(), 0.0);
        std::fill (binCount.begin(), binCount.end(), (juce::int64) 0);
        integrated.store (silentLufs);
    }

    static constexpr float binFloor = -70.0f, binWidth = 0.05f;
    static constexpr int numBins = 1700;   // -70 .. +15 LUFS

    double fs = 48000.0;
    Biquad shelf {}, highpass {};
    std::array<ChannelState, 2> state;
    std::array<double, 30> subBlocks {};
    int subCount = 0, subWrite = 0, hop = 4800, accN = 0;
    double acc = 0.0;
    std::array<double, numBins> binEnergy {};
    std::array<juce::int64, numBins> binCount {};
    std::atomic<bool> resetRequested { false };
};
