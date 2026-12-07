#pragma once

// PB Kit: Messwerkzeuge für die Testprogramme der PB-Plugins (laufen im Release-CI).
// Prüft die DSP-Klasse direkt - ohne Host, ohne Editor.
//
//   pbtest::Report r ("PB Gain");
//   auto x = pbtest::sine (1000.0, 1.0, 48000.0, 0.5f);
//   dsp.process (x);
//   r.check (pbtest::near (pbtest::peakDb (x), -6.0f - 6.0f, 0.1f), "Gain -6 dB");
//   return r.finish();

#include <juce_audio_basics/juce_audio_basics.h>
#include <cstdio>

#ifdef _WIN32
extern "C" __declspec (dllimport) int __stdcall SetConsoleOutputCP (unsigned int);   // Umlaute in der Konsole
#endif

namespace pbtest
{
    using Buffer = juce::AudioBuffer<float>;

    struct Report
    {
        explicit Report (const juce::String& pluginName)
        {
           #ifdef _WIN32
            SetConsoleOutputCP (65001);
           #endif
            std::printf ("%s - Messprogramm\n\n", pluginName.toRawUTF8());
        }

        bool check (bool ok, const juce::String& what)
        {
            std::printf ("  [%s] %s\n", ok ? " OK " : "FAIL", what.toRawUTF8());
            failures += ok ? 0 : 1;
            return ok;
        }

        int finish() const
        {
            std::printf ("\n%s\n", failures == 0 ? "ALLE PRUEFUNGEN BESTANDEN" : (juce::String (failures) + " PRUEFUNG(EN) FEHLGESCHLAGEN").toRawUTF8());
            return failures == 0 ? 0 : 1;
        }

        int failures = 0;
    };

    //--- Signale ----------------------------------------------------------------------
    inline Buffer silence (double seconds, double sr, int channels = 2)
    {
        Buffer b (channels, juce::jmax (1, (int) (seconds * sr)));
        b.clear();
        return b;
    }

    inline Buffer sine (double hz, double seconds, double sr, float amplitude = 0.5f, int channels = 2)
    {
        auto b = silence (seconds, sr, channels);
        for (int ch = 0; ch < channels; ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.setSample (ch, i, amplitude * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / sr));
        return b;
    }

    inline Buffer noise (double seconds, double sr, float amplitude = 0.5f, int channels = 2, int seed = 1)
    {
        juce::Random rng (seed);
        auto b = silence (seconds, sr, channels);
        for (int ch = 0; ch < channels; ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.setSample (ch, i, amplitude * (rng.nextFloat() * 2.0f - 1.0f));
        return b;
    }

    /** Einzelner Impuls an Position 'at'. */
    inline Buffer impulse (int length, int at = 0, int channels = 2)
    {
        Buffer b (channels, length);
        b.clear();
        for (int ch = 0; ch < channels; ++ch)
            b.setSample (ch, at, 1.0f);
        return b;
    }

    //--- Messen -----------------------------------------------------------------------
    inline float toDb (float gain) { return juce::Decibels::gainToDecibels (gain, -150.0f); }

    inline float peak (const Buffer& b, int start = 0, int length = -1, int channel = -1)
    {
        length = length < 0 ? b.getNumSamples() - start : length;
        float m = 0.0f;
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            if (channel < 0 || ch == channel)
                m = juce::jmax (m, b.getMagnitude (ch, start, length));
        return m;
    }

    inline float peakDb (const Buffer& b, int start = 0, int length = -1) { return toDb (peak (b, start, length)); }

    inline float rms (const Buffer& b, int start = 0, int length = -1, int channel = 0)
    {
        length = length < 0 ? b.getNumSamples() - start : length;
        return b.getRMSLevel (channel, start, length);
    }

    inline float rmsDb (const Buffer& b, int start = 0, int length = -1, int channel = 0) { return toDb (rms (b, start, length, channel)); }

    /** Pegel einer einzelnen Frequenz (Goertzel), als Amplitude. Gut für Frequenzgänge von Filtern/EQs. */
    inline float magnitudeAt (const Buffer& b, double hz, double sr, int channel = 0, int start = 0, int length = -1)
    {
        length = length < 0 ? b.getNumSamples() - start : length;
        const double w = juce::MathConstants<double>::twoPi * hz / sr, coeff = 2.0 * std::cos (w);
        double s1 = 0.0, s2 = 0.0;
        const auto* x = b.getReadPointer (channel, start);
        for (int i = 0; i < length; ++i)
        {
            const double s = x[i] + coeff * s1 - s2;
            s2 = s1;
            s1 = s;
        }
        const double power = s1 * s1 + s2 * s2 - coeff * s1 * s2;
        return (float) (2.0 * std::sqrt (juce::jmax (0.0, power)) / length);
    }

    /** Position des größten Ausschlags (z.B. Latenz: Impuls rein, wo kommt er raus?). */
    inline int indexOfPeak (const Buffer& b, int channel = 0)
    {
        int best = 0;
        float m = -1.0f;
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (std::abs (b.getSample (channel, i)) > m)
            {
                m = std::abs (b.getSample (channel, i));
                best = i;
            }
        return best;
    }

    /** Größter Sprung zwischen zwei Samples - zeigt Knackser bei Parameteränderungen. */
    inline float maxStep (const Buffer& b, int channel = 0)
    {
        float m = 0.0f;
        for (int i = 1; i < b.getNumSamples(); ++i)
            m = juce::jmax (m, std::abs (b.getSample (channel, i) - b.getSample (channel, i - 1)));
        return m;
    }

    inline bool allFinite (const Buffer& b)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                if (! std::isfinite (b.getSample (ch, i)))
                    return false;
        return true;
    }

    inline bool near (float value, float expected, float tolerance) { return std::abs (value - expected) <= tolerance; }

    inline juce::String fmt (float v, int decimals = 2) { return juce::String (v, decimals); }
}
