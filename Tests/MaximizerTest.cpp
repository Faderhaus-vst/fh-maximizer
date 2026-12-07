// Messprogramm für FH Maximizer - läuft im Release-CI, Release nur wenn alles grün ist.
#include "MaximizerDsp.h"
#include "PbTest.h"
#include <chrono>
#include <memory>

using namespace pbtest;
using Mode = MaximizerDsp::Mode;

namespace
{
    constexpr double sr = 48000.0;
    const char* modeName (int m)
    {
        static const char* names[] = { "Geringe Latenz", "Adaptiv 1", "Adaptiv 2", "Psychoakustisch", "Spektral", "Multiband" };
        return names[juce::jlimit (0, 5, m)];
    }

    /** True Peak nach ITU-R BS.1770-4 (4-fach mit dem Messfilter der Norm) - wie ein normgerechter Messer. */
    float normTruePeak (const Buffer& b, int start = 0)
    {
        float m = 0.0f;
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
        {
            const float* x = b.getReadPointer (ch);
            for (int n = juce::jmax (start, 11); n < b.getNumSamples(); ++n)
                m = juce::jmax (m, PeakInterpolator::normPeak (x + n - 11));
        }
        return m;
    }

    void run (MaximizerDsp& dsp, Buffer& b, const MaximizerDsp::Settings& s, int block = 480)
    {
        for (int pos = 0; pos < b.getNumSamples(); pos += block)
        {
            const int n = juce::jmin (block, b.getNumSamples() - pos);
            Buffer view (b.getArrayOfWritePointers(), b.getNumChannels(), pos, n);
            dsp.process (view, s);
        }
    }

    std::unique_ptr<MaximizerDsp> make (const MaximizerDsp::Settings& s, double rate = sr, int channels = 2)
    {
        auto d = std::make_unique<MaximizerDsp>();
        d->prepare (rate, 480, channels);
        Buffer warm (channels, 16);
        warm.clear();
        d->process (warm, s);
        d->reset();
        return d;
    }

    Buffer processed (const Buffer& in, const MaximizerDsp::Settings& s, double rate = sr)
    {
        auto d = make (s, rate, in.getNumChannels());
        Buffer b (in);
        run (*d, b, s);
        return b;
    }

    /** Musikähnliches Prüfsignal: Kick mit Bass, Snare-Rauschen, Hi-Hat, Akkord, hoher Ton bei fs/4 mit 45°. */
    Buffer program (double rate, double seconds, int seed = 1)
    {
        Buffer b (2, (int) (rate * seconds));
        juce::Random rng (seed);
        const double tau = juce::MathConstants<double>::twoPi;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = i / rate, beat = std::fmod (t, 0.5), off = std::fmod (t + 0.25, 0.5);
            const double kick = 0.8 * std::exp (-beat / 0.08) * std::sin (tau * (50.0 + 60.0 * std::exp (-beat / 0.02)) * beat);
            const double bass = 0.3 * std::sin (tau * 55.0 * t);
            const double snare = 0.35 * std::exp (-off / 0.05) * (rng.nextFloat() * 2.0 - 1.0);
            const double hat = 0.12 * std::exp (-std::fmod (t, 0.125) / 0.01) * (rng.nextFloat() * 2.0 - 1.0);
            const double chord = 0.12 * (std::sin (tau * 220.0 * t) + std::sin (tau * 277.2 * t) + std::sin (tau * 329.6 * t));
            const double high = 0.08 * std::sin (tau * rate * 0.25 * t + 0.785398);
            b.setSample (0, i, (float) (kick + bass + snare + hat + chord + high));
            b.setSample (1, i, (float) (kick + bass + 0.8 * snare + hat - chord * 0.7 - high));
        }
        return b;
    }

    MaximizerDsp::Settings withMode (int mode, float gain = 10.0f)
    {
        MaximizerDsp::Settings s;
        s.mode = mode;
        s.gainDb = gain;
        s.outputDb = -1.0f;
        return s;
    }

    /** Pegel (dB) des Unterschieds zweier Signale relativ zum ersten, ab 'start'. */
    float differenceDb (const Buffer& a, const Buffer& b, int start)
    {
        double sa = 0.0, sd = 0.0;
        for (int ch = 0; ch < a.getNumChannels(); ++ch)
            for (int i = start; i < a.getNumSamples(); ++i)
            {
                const double x = a.getSample (ch, i), d = x - b.getSample (ch, i);
                sa += x * x;
                sd += d * d;
            }
        return (float) (10.0 * std::log10 ((sd + 1.0e-30) / (sa + 1.0e-30)));
    }

    float rmsAll (const Buffer& b, int start)
    {
        double s = 0.0;
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = start; i < b.getNumSamples(); ++i)
                s += (double) b.getSample (ch, i) * b.getSample (ch, i);
        return (float) (10.0 * std::log10 (s / ((b.getNumSamples() - start) * b.getNumChannels()) + 1.0e-30));
    }

    /** Klirrfaktor einer Sinus-Grundwelle f (Oberwellen 2..8) in dB. */
    float thdDb (const Buffer& b, double f, int start, int length)
    {
        const float fund = magnitudeAt (b, f, sr, 0, start, length);
        double h = 0.0;
        for (int k = 2; k <= 8; ++k)
        {
            const float m = magnitudeAt (b, f * k, sr, 0, start, length);
            h += (double) m * m;
        }
        return (float) (10.0 * std::log10 (h / ((double) fund * fund + 1.0e-30) + 1.0e-30));
    }
}

int main()
{
    Report r ("FH Maximizer");

    //--- Grundlagen ---------------------------------------------------------------------
    std::printf ("Grundlagen\n");
    for (int m = 0; m < MaximizerDsp::numModes; ++m)
    {
        auto s = withMode (m, 12.0f);
        auto x = silence (1.0, sr);
        auto y = processed (x, s);
        r.check (peak (y) < 1.0e-6f, juce::String ("Stille bleibt still (") + modeName (m) + ")");
    }

    // unter der Ceiling: sauber durch (keine Regelung, kein Klirr - auch tiefe Frequenzen)
    {
        float worst = -300.0f, worstGain = 0.0f;
        for (int m = 0; m < MaximizerDsp::numModes; ++m)
            for (double f : { 31.5, 63.0, 1000.0 })
            {
                auto s = withMode (m, 3.0f);
                auto x = sine (f, 3.0, sr, 0.126f);   // -18 dBFS
                auto y = processed (x, s);
                worst = juce::jmax (worst, thdDb (y, f, 48000, 96000));
                worstGain = juce::jmax (worstGain, std::abs (rmsDb (y, 48000) - rmsDb (x, 48000) - 3.0f));
            }
        r.check (worst < -80.0f && worstGain < 0.05f, "unter der Ceiling unverändert (+3 dB Gain, 31,5 Hz..1 kHz, alle Modi): Klirr höchstens "
                                                          + fmt (worst, 1) + " dB, Pegelfehler " + fmt (worstGain, 3) + " dB");
    }

    //--- Latenz je Modus: Impuls rein, Position raus = gemeldete Latenz ------------------
    std::printf ("\nLatenz je Modus (48 kHz)\n");
    for (int tp = 0; tp < 2; ++tp)
        for (int m = 0; m < MaximizerDsp::numModes; ++m)
        {
            auto s = withMode (m, 0.0f);
            s.truePeak = tp == 1;
            s.outputDb = 0.0f;
            auto d = make (s);
            Buffer x (2, 4096);
            x.clear();
            x.setSample (0, 1000, 0.25f);
            x.setSample (1, 1000, 0.25f);
            run (*d, x, s);
            const int found = indexOfPeak (x) - 1000;
            const int reported = d->getLatencySamples();
            r.check (found == reported && reported == d->latencyFor (s),
                     juce::String (modeName (m)) + (tp ? ", True Peak" : ", Sample Peak") + ": gemessen " + juce::String (found)
                         + ", gemeldet " + juce::String (reported) + " Samples (" + fmt ((float) reported / 48.0f, 2) + " ms)");
        }

    //--- Ceiling und True Peak halten -----------------------------------------------------
    std::printf ("\nCeiling / True Peak\n");
    {
        const auto prog = program (sr, 4.0, 3);
        int samplePeakFails = 0, truePeakFails = 0, cases = 0;
        float worstSp = -100.0f, worstTp = -100.0f;
        for (int m = 0; m < MaximizerDsp::numModes; ++m)
            for (float gain : { 6.0f, 14.0f, 24.0f })
                for (float ceil : { -1.0f, -0.1f, -6.0f })
                    for (int tp = 0; tp < 2; ++tp)
                        for (float character : { 0.0f, 5.0f, 10.0f })
                        {
                            auto s = withMode (m, gain);
                            s.outputDb = ceil;
                            s.truePeak = tp == 1;
                            s.character = character;
                            s.psyStyle = (int) (gain) % 4;
                            s.specStyle = (int) (gain) % 3;
                            auto y = processed (prog, s);
                            const int start = 2000;
                            const float sp = peakDb (y, start);
                            ++cases;
                            if (sp > ceil + 0.001f) ++samplePeakFails;
                            worstSp = juce::jmax (worstSp, sp - ceil);
                            if (tp == 1)
                            {
                                const float t = toDb (normTruePeak (y, start));
                                if (t > ceil + 0.01f) ++truePeakFails;
                                worstTp = juce::jmax (worstTp, t - ceil);
                            }
                        }
        r.check (samplePeakFails == 0, "Sample Peak nie über der Ceiling (" + juce::String (cases) + " Fälle, alle Modi, Gain bis 24 dB), "
                                           + "höchster Wert " + fmt (worstSp, 3) + " dB zur Ceiling");
        r.check (truePeakFails == 0, "True Peak (BS.1770-4) nie über der Ceiling (+0,01 dB Toleranz), höchster Wert "
                                         + fmt (worstTp, 3) + " dB zur Ceiling");
    }
    {
        // mit allen Vorstufen voll aufgedreht, dazu Rauschen bis Nyquist
        auto x = noise (3.0, sr, 0.9f, 2, 11);
        int fails = 0;
        float worst = -100.0f;
        for (int m = 0; m < MaximizerDsp::numModes; ++m)
        {
            auto s = withMode (m, 18.0f);
            s.upwardDb = 12.0f;
            s.softClip = 1.0f;
            s.clipStyle = 2;
            s.transient = 1.0f;
            s.independenceTransient = 1.0f;
            s.independenceSustain = 1.0f;
            auto y = processed (x, s);
            const float t = toDb (normTruePeak (y, 2000)) - s.outputDb;
            worst = juce::jmax (worst, t);
            if (t > 0.01f || ! allFinite (y)) ++fails;
        }
        r.check (fails == 0, "Rauschen + alle Vorstufen voll + Stereo unabhängig: True Peak hält, höchster Wert " + fmt (worst, 3) + " dB");
    }

    //--- Modi unterscheiden sich messbar ------------------------------------------------------
    std::printf ("\nModi unterscheiden sich\n");
    {
        const auto prog = program (sr, 4.0, 5);
        std::vector<Buffer> outs;
        std::vector<float> loud;
        for (int m = 0; m < MaximizerDsp::numModes; ++m)
        {
            outs.push_back (processed (prog, withMode (m, 12.0f)));
            loud.push_back (rmsAll (outs.back(), 24000));
        }
        float closest = 100.0f;
        juce::String pair;
        for (int a = 0; a < MaximizerDsp::numModes; ++a)
            for (int b = a + 1; b < MaximizerDsp::numModes; ++b)
            {
                // auf gleiche Latenz bringen: Ausgänge vergleichen, die Latenzen sind verschieden -> verschieben
                MaximizerDsp::Settings sa = withMode (a), sb = withMode (b);
                auto da = make (sa), db = make (sb);
                const int la = da->latencyFor (sa), lb = db->latencyFor (sb);
                Buffer A (2, outs[(size_t) a].getNumSamples() - 600), B (2, A.getNumSamples());
                for (int ch = 0; ch < 2; ++ch)
                {
                    A.copyFrom (ch, 0, outs[(size_t) a], ch, la, A.getNumSamples());
                    B.copyFrom (ch, 0, outs[(size_t) b], ch, lb, B.getNumSamples());
                }
                const float d = differenceDb (A, B, 24000);
                if (d < closest) { closest = d; pair = juce::String (modeName (a)) + " / " + modeName (b); }
            }
        r.check (closest > -40.0f, "alle 15 Paare verschieden: kleinster Unterschied " + fmt (closest, 1) + " dB (" + pair + ")");
        for (int m = 0; m < MaximizerDsp::numModes; ++m)
            std::printf ("        %-16s RMS %6.2f dBFS\n", modeName (m), loud[(size_t) m]);
        float maxOther = -100.0f;
        for (int m = 0; m < MaximizerDsp::numModes; ++m)
            if (m != (int) Mode::psychoacoustic)
                maxOther = juce::jmax (maxOther, loud[(size_t) m]);
        r.check (loud[(size_t) Mode::psychoacoustic] > maxOther + 0.2f,
                 "Psychoakustisch am lautesten: " + fmt (loud[(size_t) Mode::psychoacoustic]) + " gegen " + fmt (maxOther) + " dBFS");
    }
    {
        // Bassverzerrung: 40-Hz-Sinus 10 dB über die Ceiling getrieben
        auto x = sine (40.0, 2.0, sr, 0.5f);
        float thd[MaximizerDsp::numModes];
        for (int m = 0; m < MaximizerDsp::numModes; ++m)
        {
            auto s = withMode (m, 10.0f);
            auto y = processed (x, s);
            thd[m] = thdDb (y, 40.0, 48000, 48000);
            std::printf ("        %-16s Klirr 40 Hz %6.1f dB\n", modeName (m), thd[m]);
        }
        r.check (thd[(int) Mode::adaptive1] < thd[(int) Mode::lowLatency] - 6.0f,
                 "Adaptiv 1 verzerrt Bass weniger als Geringe Latenz (" + fmt (thd[1], 1) + " gegen " + fmt (thd[0], 1) + " dB)");
        r.check (thd[(int) Mode::adaptive1] < -30.0f, "Adaptiv 1: 40-Hz-Klirr unter -30 dB (" + fmt (thd[1], 1) + " dB)");
    }
    {
        // Transienten: Klick auf einem Ton - Adaptiv 2 senkt kürzer ab als Adaptiv 1
        Buffer x (2, (int) sr * 2);
        for (int i = 0; i < x.getNumSamples(); ++i)
        {
            const double t = i / sr, k = std::fmod (t, 0.25);
            const float v = (float) (0.2 * std::sin (juce::MathConstants<double>::twoPi * 330.0 * t)
                                     + 0.9 * std::exp (-k / 0.004) * std::sin (juce::MathConstants<double>::twoPi * 2500.0 * k));
            x.setSample (0, i, v);
            x.setSample (1, i, v);
        }
        // gemessen: Ton zwischen den Anschlägen (30..200 ms danach, Klick dann abgeklungen) und kurz davor (3 ms,
        // Lookahead duckt dort schon) - Adaptiv 2 setzt später ein und lässt schneller los
        float between[2], before[2];
        for (int k = 0; k < 2; ++k)
        {
            auto s = withMode (k == 0 ? (int) Mode::adaptive1 : (int) Mode::adaptive2, 8.0f);
            auto d = make (s);
            Buffer y (x);
            run (*d, y, s);
            const int lat = d->getLatencySamples();
            double sb = 0.0, sp = 0.0;
            int nb = 0, np = 0;
            for (int click = 2; click < 8; ++click)
            {
                const int c0 = (int) (click * 0.25 * sr) + lat;
                for (int i = c0 + (int) (0.03 * sr); i < c0 + (int) (0.2 * sr); ++i, ++nb)
                    sb += (double) y.getSample (0, i) * y.getSample (0, i);
                for (int i = c0 - (int) (0.003 * sr); i < c0; ++i, ++np)
                    sp += (double) y.getSample (0, i) * y.getSample (0, i);
            }
            between[k] = (float) (10.0 * std::log10 (sb / nb));
            before[k] = (float) (10.0 * std::log10 (sp / np));
        }
        r.check (between[1] > between[0] + 0.1f && before[1] > before[0],
                 "Adaptiv 2 schärfer: Ton zwischen Anschlägen " + fmt (between[1] - between[0]) + " dB, direkt davor "
                     + fmt (before[1] - before[0]) + " dB weniger abgesenkt als Adaptiv 1");
    }
    {
        // Spektral: lauter Bass treibt die Spitzen, ein leiser 5-kHz-Ton daneben soll kaum leiser werden
        Buffer x (2, (int) sr * 3);
        for (int i = 0; i < x.getNumSamples(); ++i)
        {
            const double t = i / sr;
            const float v = (float) (0.8 * std::sin (juce::MathConstants<double>::twoPi * 50.0 * t)
                                     + 0.05 * std::sin (juce::MathConstants<double>::twoPi * 5000.0 * t));
            x.setSample (0, i, v);
            x.setSample (1, i, v);
        }
        const float ref = toDb (magnitudeAt (x, 5000.0, sr, 0, 48000, 96000)) + 8.0f;   // nach 8 dB Gain
        float drop[MaximizerDsp::numModes];
        for (int m = 0; m < MaximizerDsp::numModes; ++m)
        {
            auto y = processed (x, withMode (m, 8.0f));
            drop[m] = ref - toDb (magnitudeAt (y, 5000.0, sr, 0, 48000, 96000));
            std::printf ("        %-16s 5-kHz-Ton %5.2f dB leiser\n", modeName (m), drop[m]);
        }
        r.check (drop[(int) Mode::spectral] < 1.0f && drop[(int) Mode::spectral] < drop[(int) Mode::adaptive1] - 3.0f,
                 "Spektral senkt nur das Band, das die Spitze macht: Höhen " + fmt (drop[4]) + " dB statt " + fmt (drop[1]) + " dB");
        r.check (drop[(int) Mode::multiband] < drop[(int) Mode::adaptive1] - 3.0f,
                 "Multiband ebenso: Höhen " + fmt (drop[5]) + " dB leiser");
    }
    {
        // Stile messbar verschieden (Psycho 4, Spektral 3)
        const auto prog = program (sr, 3.0, 9);
        float closest = 100.0f;
        for (int group = 0; group < 2; ++group)
        {
            const int count = group == 0 ? 4 : 3;
            std::vector<Buffer> outs;
            for (int k = 0; k < count; ++k)
            {
                auto s = withMode (group == 0 ? (int) Mode::psychoacoustic : (int) Mode::spectral, 12.0f);
                (group == 0 ? s.psyStyle : s.specStyle) = k;
                outs.push_back (processed (prog, s));
            }
            for (int a = 0; a < count; ++a)
                for (int b = a + 1; b < count; ++b)
                    closest = juce::jmin (closest, differenceDb (outs[(size_t) a], outs[(size_t) b], 24000));
        }
        r.check (closest > -40.0f, "Stile verschieden (Psycho 4, Spektral 3): kleinster Unterschied " + fmt (closest, 1) + " dB");
    }
    {
        // Character: 0 schnell (viel Klirr), 10 langsam
        auto x = sine (100.0, 2.0, sr, 0.5f);
        auto s0 = withMode ((int) Mode::lowLatency, 10.0f), s10 = s0;
        s0.character = 0.0f;
        s10.character = 10.0f;
        const float t0 = thdDb (processed (x, s0), 100.0, 48000, 48000), t10 = thdDb (processed (x, s10), 100.0, 48000, 48000);
        r.check (t0 > t10 + 10.0f, "Character 0 clippt, 10 ist langsam: Klirr " + fmt (t0, 1) + " gegen " + fmt (t10, 1) + " dB");
    }

    //--- Vorstufen ------------------------------------------------------------------------------
    std::printf ("\nVorstufen\n");
    {
        // Upward pegelgleich: lautes Signal bleibt gleich, leises steigt um den eingestellten Betrag
        for (float amount : { 4.0f, 8.0f, 12.0f })
        {
            auto s = withMode ((int) Mode::adaptive1, 0.0f);
            s.outputDb = 0.0f;
            auto s0 = s;
            s.upwardDb = amount;
            auto loud = sine (1000.0, 2.0, sr, 0.79f);   // -2 dBFS
            const float l0 = rmsDb (processed (loud, s0), 48000), l1 = rmsDb (processed (loud, s), 48000);
            auto quiet = sine (1000.0, 2.0, sr, 0.01f);  // -40 dBFS
            const float q0 = rmsDb (processed (quiet, s0), 48000), q1 = rmsDb (processed (quiet, s), 48000);
            r.check (near (l1, l0, 0.1f) && near (q1 - q0, amount, 0.5f),
                     "Upward " + fmt (amount, 0) + " dB: laut (-2 dBFS) " + fmt (l1 - l0) + " dB, leise (-40 dBFS) +" + fmt (q1 - q0) + " dB");
        }
        auto s = withMode ((int) Mode::adaptive1, 0.0f);
        s.upwardDb = 12.0f;
        auto hiss = noise (2.0, sr, 0.0001f);   // -80 dBFS
        const float h0 = rmsDb (hiss, 48000), h1 = rmsDb (processed (hiss, s), 48000);
        r.check (h1 - h0 < 0.5f, "Upward hebt Rauschen unter -70 dBFS nicht an (" + fmt (h1 - h0) + " dB)");
    }
    {
        // Soft Clip: Spitzen werden kleiner und es entstehen Oberwellen (Heavy > Light), ohne Aliasing-Müll
        auto x = sine (1000.0, 1.0, sr, 0.9f);
        float thd[3];
        for (int st = 0; st < 3; ++st)
        {
            auto s = withMode ((int) Mode::adaptive1, 0.0f);
            s.outputDb = 0.0f;
            s.softClip = 1.0f;
            s.clipStyle = st;
            thd[st] = thdDb (processed (x, s), 1000.0, 12000, 24000);
        }
        r.check (thd[2] > thd[1] && thd[1] > thd[0] && thd[0] > -60.0f,
                 "Soft Clip Light/Moderate/Heavy: Klirr " + fmt (thd[0], 1) + " / " + fmt (thd[1], 1) + " / " + fmt (thd[2], 1) + " dB");
        auto s = withMode ((int) Mode::adaptive1, 0.0f);
        s.outputDb = 0.0f;
        auto y0 = processed (x, s);
        r.check (peakDb (y0, 4000) > -1.0f, "Soft Clip 0 %: Ton unverändert (" + fmt (peakDb (y0, 4000)) + " dBFS)");
        // Aliasing: 7 kHz stark geclippt, Spiegelfrequenzen (48 - 3*7 = 27 -> 21 kHz usw.) klein
        auto hi = sine (7000.0, 1.0, sr, 0.9f);
        s.softClip = 1.0f;
        s.clipStyle = 2;
        auto yh = processed (hi, s);
        const float fund = toDb (magnitudeAt (yh, 7000.0, sr, 0, 12000, 24000));
        const float alias = toDb (juce::jmax (magnitudeAt (yh, 48000.0 - 35000.0, sr, 0, 12000, 24000),   // 5. Oberwelle gespiegelt: 13 kHz
                                              magnitudeAt (yh, 49000.0 - 48000.0, sr, 0, 12000, 24000))); // 7. Oberwelle: 1 kHz
        r.check (alias - fund < -50.0f, "Soft Clip 4x Oversampling: Spiegelfrequenzen " + fmt (alias - fund, 1) + " dB unter dem Ton");
    }
    {
        // Transient Emphasis: Anschläge lauter (Crest steigt), Dauerton unverändert
        Buffer x (2, (int) sr * 2);
        for (int i = 0; i < x.getNumSamples(); ++i)
        {
            const double t = i / sr, k = std::fmod (t, 0.25);
            const float v = (float) (0.1 * std::sin (juce::MathConstants<double>::twoPi * 200.0 * t)
                                     + 0.3 * std::exp (-k / 0.01) * std::sin (juce::MathConstants<double>::twoPi * 1500.0 * k));
            x.setSample (0, i, v);
            x.setSample (1, i, v);
        }
        auto s = withMode ((int) Mode::adaptive1, 0.0f);
        s.outputDb = 0.0f;
        auto s1 = s;
        s1.transient = 1.0f;
        const auto a = processed (x, s), b = processed (x, s1);
        const float ca = peakDb (a, 24000) - rmsAll (a, 24000), cb = peakDb (b, 24000) - rmsAll (b, 24000);
        r.check (cb > ca + 1.0f, "Transient Emphasis 100 %: Crest " + fmt (cb) + " gegen " + fmt (ca) + " dB");
        auto tone = sine (440.0, 2.0, sr, 0.2f);
        r.check (near (rmsDb (processed (tone, s1), 48000), rmsDb (tone, 48000), 0.1f), "Transient Emphasis lässt Dauerton gleich");
    }

    //--- Stereo Independence und Delta -------------------------------------------------------------
    std::printf ("\nStereo, Delta, Lernen\n");
    {
        // lauter Kanal links, leiser rechts: verlinkt wird rechts mit abgesenkt, unabhängig nicht
        Buffer x (2, (int) sr * 2);
        for (int i = 0; i < x.getNumSamples(); ++i)
        {
            const float v = (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * i / sr);
            x.setSample (0, i, 0.9f * v);
            x.setSample (1, i, 0.2f * v);
        }
        auto s = withMode ((int) Mode::adaptive1, 6.0f);
        auto linked = processed (x, s);
        s.independenceTransient = 1.0f;
        s.independenceSustain = 1.0f;
        auto free = processed (x, s);
        const float rl = rmsDb (linked, 48000, -1, 1), rf = rmsDb (free, 48000, -1, 1);
        r.check (rf > rl + 4.0f, "Stereo Independence 100 %: leiser Kanal " + fmt (rf - rl, 1) + " dB weniger abgesenkt");
        // getrennt: links laute Anschläge, rechts ein leiser Dauerton
        Buffer c (2, (int) sr * 2);
        for (int i = 0; i < c.getNumSamples(); ++i)
        {
            const double t = i / sr, k = std::fmod (t, 0.25);
            c.setSample (0, i, (float) (0.9 * std::exp (-k / 0.01) * std::sin (juce::MathConstants<double>::twoPi * 1500.0 * k)));
            c.setSample (1, i, (float) (0.25 * std::sin (juce::MathConstants<double>::twoPi * 220.0 * t)));
        }
        float lvl[4];
        const float settings[4][2] = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 } };
        for (int k = 0; k < 4; ++k)
        {
            auto sk = withMode ((int) Mode::adaptive1, 8.0f);
            sk.independenceTransient = settings[k][0];
            sk.independenceSustain = settings[k][1];
            lvl[k] = rmsDb (processed (c, sk), 48000, -1, 1);
        }
        r.check (lvl[1] > lvl[0] + 0.05f && lvl[2] > lvl[0] + 0.05f && lvl[3] > lvl[1] + 0.05f && lvl[3] > lvl[2] + 0.05f,
                 "Transient und Sustain getrennt: Dauerton neben Anschlägen verlinkt " + fmt (lvl[0]) + ", nur Transient "
                     + fmt (lvl[1]) + ", nur Sustain " + fmt (lvl[2]) + ", beide " + fmt (lvl[3]) + " dBFS");
    }
    for (int m = 0; m < MaximizerDsp::numModes; ++m)
    {
        // Delta: Ausgang + Referenz = normaler Ausgang; ohne Bearbeitung ist Delta still
        auto prog = program (sr, 2.0, 2);
        auto s = withMode (m, 10.0f);
        s.upwardDb = 4.0f;
        s.softClip = 0.5f;
        s.transient = 0.5f;
        auto normal = processed (prog, s);
        s.delta = true;
        auto delta = processed (prog, s);
        // normal - delta = Referenz = Eingang x Gain, um die Latenz verschoben (ohne Transient Emphasis: s.transient = 0 oben nicht,
        // daher hier zweiter Lauf ohne Transienten für den exakten Vergleich)
        s.transient = 0.0f;
        s.delta = false;
        auto normal2 = processed (prog, s);
        s.delta = true;
        auto delta2 = processed (prog, s);
        const int lat = make (s)->latencyFor (s);
        const float g = juce::Decibels::decibelsToGain (s.gainDb);
        double err = 0.0, sig = 0.0;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 24000; i < prog.getNumSamples(); ++i)
            {
                const double refV = g * prog.getSample (ch, i - lat);
                const double e = normal2.getSample (ch, i) - delta2.getSample (ch, i) - refV;
                err += e * e;
                sig += refV * refV;
            }
        const float errDb = (float) (10.0 * std::log10 (err / sig + 1.0e-30));
        r.check (errDb < -50.0f && allFinite (delta) && rmsDb (delta, 24000) > -60.0f,
                 juce::String ("Delta ") + modeName (m) + ": Ausgang - Delta = Eingang x Gain bis auf " + fmt (errDb, 1)
                     + " dB (Soft-Clip-Filter), Änderung " + fmt (rmsDb (delta, 24000), 1) + " dBFS");
    }
    {
        auto quiet = sine (1000.0, 2.0, sr, 0.05f);
        auto s = withMode ((int) Mode::adaptive1, 0.0f);
        s.delta = true;
        auto y = processed (quiet, s);
        r.check (peakDb (y, 24000) < -80.0f, "Delta ohne Bearbeitung (leiser Ton, alles aus): still (" + fmt (peakDb (y, 24000), 1) + " dBFS)");
    }
    {
        // Lernen: 1 kHz bei -20 dBFS Spitze auf beiden Kanälen = -20 LUFS -> Gain für -14 LUFS = 6 dB
        auto s = withMode ((int) Mode::adaptive1, 0.0f);
        auto d = make (s);
        d->startLearning (5.0);
        auto x = sine (1000.0, 6.0, sr, 0.1f);
        run (*d, x, s);
        const bool done = d->learnState.load() == MaximizerDsp::learnDone;
        const float g = MaximizerDsp::gainForTarget (d->learnedLufs.load(), -14.0f);
        r.check (done && near (d->learnedLufs.load(), -20.0f, 0.2f) && near (g, 6.0f, 0.2f),
                 "Lernen: gemessen " + fmt (d->learnedLufs.load(), 2) + " LUFS -> Gain " + fmt (g, 2) + " dB für -14 LUFS");
    }

    //--- Robustheit -------------------------------------------------------------------------------
    std::printf ("\nRobustheit\n");
    {
        int bad = 0;
        for (int m = 0; m < MaximizerDsp::numModes; ++m)
        {
            auto s = withMode (m, 24.0f);
            s.upwardDb = 12.0f;
            s.softClip = 1.0f;
            s.transient = 1.0f;
            Buffer x (2, (int) sr);
            juce::Random rng (m);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < x.getNumSamples(); ++i)
                    x.setSample (ch, i, (i / 1000) % 3 == 0 ? 0.0f : (rng.nextFloat() * 2.0f - 1.0f) * 8.0f);   // +18 dBFS, Lücken
            auto y = processed (x, s);
            if (! allFinite (y) || peakDb (y, 2000) > s.outputDb + 0.01f) ++bad;
            auto dc = Buffer (2, 48000);
            for (int ch = 0; ch < 2; ++ch) juce::FloatVectorOperations::fill (dc.getWritePointer (ch), 1.0f, 48000);
            auto yd = processed (dc, s);
            if (! allFinite (yd)) ++bad;
        }
        r.check (bad == 0, "Extremsignal (+18 dBFS, Lücken, Gleichspannung): keine NaN, Ceiling hält");
    }
    {
        // Parameter springen lassen: keine Knackser über dem Signalsprung hinaus
        auto x = sine (220.0, 3.0, sr, 0.5f);
        auto s = withMode ((int) Mode::adaptive1, 6.0f);
        auto d = make (s);
        for (int pos = 0, k = 0; pos < x.getNumSamples(); pos += 480, ++k)
        {
            s.gainDb = (k / 20) % 2 ? 14.0f : 2.0f;
            s.outputDb = (k / 15) % 2 ? -1.0f : -4.0f;
            s.softClip = (k / 25) % 2 ? 1.0f : 0.0f;
            s.upwardDb = (k / 30) % 2 ? 8.0f : 0.0f;
            s.character = (float) ((k / 10) % 11);
            Buffer view (x.getArrayOfWritePointers(), 2, pos, juce::jmin (480, x.getNumSamples() - pos));
            d->process (view, s);
        }
        const float step = maxStep (x);
        r.check (step < 0.12f && allFinite (x), "Parametersprünge: größter Schritt " + fmt (step, 3) + " (Sinus selbst bis 0,029 je Sample bei 0 dBFS)");
    }
    {
        // Mono, 44,1 und 96 kHz
        for (double rate : { 44100.0, 96000.0 })
        {
            auto s = withMode ((int) Mode::spectral, 12.0f);
            auto prog = program (rate, 2.0, 4);
            auto y = processed (prog, s, rate);
            r.check (allFinite (y) && toDb (normTruePeak (y, 4000)) <= s.outputDb + 0.01f,
                     "Spektral bei " + fmt ((float) rate / 1000.0f, 1) + " kHz: True Peak hält");
        }
        Buffer mono (1, (int) sr * 2);
        auto prog = program (sr, 2.0, 4);
        mono.copyFrom (0, 0, prog, 0, 0, mono.getNumSamples());
        auto s = withMode ((int) Mode::adaptive2, 12.0f);
        auto y = processed (mono, s);
        r.check (allFinite (y) && peakDb (y, 2000) <= s.outputDb + 0.001f, "Mono: Ceiling hält");
    }

    //--- Rechenlast je Modus (nur Bericht) -------------------------------------------------------------
    std::printf ("\nRechenlast je Modus (10 s Stereo, 48 kHz, Block 480, alle Vorstufen an)\n");
    {
        auto prog = program (sr, 10.0, 8);
        for (int m = 0; m < MaximizerDsp::numModes; ++m)
        {
            auto s = withMode (m, 12.0f);
            s.upwardDb = 4.0f;
            s.softClip = 0.5f;
            s.transient = 0.3f;
            auto d = make (s);
            Buffer y (prog);
            const auto t0 = std::chrono::steady_clock::now();
            run (*d, y, s);
            const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            std::printf ("        %-16s %6.2f %% eines Kerns (%5.0fx Echtzeit)\n", modeName (m), secs / 10.0 * 100.0, 10.0 / secs);
        }
    }

    return r.finish();
}
