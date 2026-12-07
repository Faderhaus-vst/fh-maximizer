// Kopie aus PB Limiter 2 (Source/TruePeak.h) - dort kanonisch, hier unverändert übernommen.
#pragma once

// Spitzenwert zwischen den Samples (True Peak): bandbegrenzte Rekonstruktion mit gefensterter sinc,
// mehrphasig ausgewertet. Für jedes Intervall [n, n+1] liefert push() den größten Betrag darin.
//
//   PeakInterpolator tp;
//   tp.prepare (16, 16, true);       // 16 Phasen, 2*16 Stützstellen, Spitze parabolisch verfeinern
//   float p = tp.push (x);           // Spitze im Intervall [m - H, m - H + 1] (H = halfTaps)
//
// Verzögerung: Das Ergebnis gehört zum Intervall, das H Samples vor dem gerade geschobenen beginnt.

#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <cmath>

class PeakInterpolator
{
public:
    /** phases: Teilpunkte je Intervall (1 = nur Samples). halfTaps: Stützstellen je Seite. refine: Spitze zwischen
        den Teilpunkten mit einer Parabel durch die drei höchsten Nachbarn schätzen (genauer bei wenigen Phasen). */
    /** withNorm: zusätzlich die vier Teilpunkte des Messfilters aus ITU-R BS.1770-4 (Anhang 2) auswerten.
        So liegt der Wert nie unter dem, was ein normgerechter True-Peak-Messer anzeigt. Braucht halfTaps >= 6. */
    void prepare (int phases, int halfTaps, bool refinePeak, bool withNorm = false)
    {
        P = juce::jmax (1, phases);
        H = juce::jmax (withNorm ? 6 : 1, halfTaps);
        refine = refinePeak;
        norm = withNorm;
        const int taps = 2 * H;
        coeffs.assign ((size_t) (P * taps), 0.0f);

        // Kaiser-Fenster über die 2H Stützstellen, Abstand zum Teilpunkt t = j/P
        const double beta = 8.0;
        const auto bessel = [] (double x)
        {
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 40; ++k)
            {
                term *= (x / (2.0 * k)) * (x / (2.0 * k));
                sum += term;
            }
            return sum;
        };
        const double norm = bessel (beta);

        for (int j = 1; j < P; ++j)
        {
            const double t = (double) j / P;
            double sum = 0.0;
            for (int k = 0; k < taps; ++k)
            {
                const double offset = (double) (k - H + 1) - t;          // Stützstelle n + (k - H + 1)
                const double sinc = std::abs (offset) < 1.0e-12 ? 1.0
                                                                : std::sin (juce::MathConstants<double>::pi * offset)
                                                                      / (juce::MathConstants<double>::pi * offset);
                const double r = offset / (double) H;                    // -1..1 über das Fenster
                const double w = std::abs (r) >= 1.0 ? 0.0 : bessel (beta * std::sqrt (1.0 - r * r)) / norm;
                coeffs[(size_t) (j * taps + k)] = (float) (sinc * w);
                sum += sinc * w;
            }
            for (int k = 0; k < taps; ++k)   // Gleichanteil exakt durchlassen
                coeffs[(size_t) (j * taps + k)] = (float) (coeffs[(size_t) (j * taps + k)] / sum);
        }

        history.assign ((size_t) (2 * taps), 0.0f);
        values.assign ((size_t) P + 1, 0.0f);
        reset();
    }

    void reset()
    {
        std::fill (history.begin(), history.end(), 0.0f);
        pos = 0;
    }

    int getDelay() const noexcept { return H; }

    /** Neues Sample hinein; Rückgabe: größter Betrag im Intervall [m - H, m - H + 1]. */
    float push (float x) noexcept
    {
        const int taps = 2 * H;
        history[(size_t) pos] = x;
        history[(size_t) (pos + taps)] = x;
        pos = (pos + 1) % taps;
        const float* w = history.data() + pos;   // w[0..taps-1]: älteste .. neueste; Intervall beginnt bei w[H-1]

        const float a = w[H - 1], b = w[H];
        if (P == 1)
            return juce::jmax (std::abs (a), std::abs (b), norm ? normPeak (w + (H - 6)) : 0.0f);

        values[0] = a;
        values[(size_t) P] = b;
        int best = std::abs (a) >= std::abs (b) ? 0 : P;
        float bestAbs = std::abs (values[(size_t) best]);

        for (int j = 1; j < P; ++j)
        {
            const float* c = coeffs.data() + (size_t) (j * taps);
            float v = 0.0f;
            for (int k = 0; k < taps; ++k)
                v += c[k] * w[k];
            values[(size_t) j] = v;
            if (std::abs (v) > bestAbs)
            {
                bestAbs = std::abs (v);
                best = j;
            }
        }

        if (refine && best > 0 && best < P)
        {
            const float y0 = values[(size_t) best - 1], y1 = values[(size_t) best], y2 = values[(size_t) best + 1];
            const float den = y0 - 2.0f * y1 + y2;
            if (std::abs (den) > 1.0e-12f)
            {
                const float top = y1 - (y0 - y2) * (y0 - y2) / (8.0f * den);
                bestAbs = juce::jmax (bestAbs, std::abs (top));
            }
        }

        if (norm)
            bestAbs = juce::jmax (bestAbs, normPeak (w + (H - 6)));
        return bestAbs;
    }

    /** Messfilter BS.1770-4: 4 Phasen à 12 Koeffizienten. w[0..11] = x[n-11] .. x[n] (älteste zuerst);
        die Teilpunkte liegen im Intervall [w[5], w[6]]. */
    static float normPeak (const float* w) noexcept
    {
        static constexpr float h[4][12] = {
            {  0.0017089843750f,  0.0109863281250f, -0.0196533203125f,  0.0332031250000f, -0.0594482421875f,  0.1373291015625f,
               0.9721679687500f, -0.1022949218750f,  0.0476074218750f, -0.0266113281250f,  0.0148925781250f, -0.0083007812500f },
            { -0.0291748046875f,  0.0292968750000f, -0.0517578125000f,  0.0891113281250f, -0.1665039062500f,  0.4650878906250f,
               0.7797851562500f, -0.2003173828125f,  0.1015625000000f, -0.0582275390625f,  0.0330810546875f, -0.0189208984375f },
            { -0.0189208984375f,  0.0330810546875f, -0.0582275390625f,  0.1015625000000f, -0.2003173828125f,  0.7797851562500f,
               0.4650878906250f, -0.1665039062500f,  0.0891113281250f, -0.0517578125000f,  0.0292968750000f, -0.0291748046875f },
            { -0.0083007812500f,  0.0148925781250f, -0.0266113281250f,  0.0476074218750f, -0.1022949218750f,  0.9721679687500f,
               0.1373291015625f, -0.0594482421875f,  0.0332031250000f, -0.0196533203125f,  0.0109863281250f,  0.0017089843750f } };

        float m = 0.0f;
        for (int p = 0; p < 4; ++p)
        {
            float v = 0.0f;
            for (int k = 0; k < 12; ++k)
                v += h[p][k] * w[11 - k];   // Tabelle als FIR: h[k] gehört zu x[n-k]
            m = juce::jmax (m, std::abs (v));
        }
        return m;
    }

private:
    int P = 1, H = 1, pos = 0;
    bool refine = false, norm = false;
    std::vector<float> coeffs, history, values;
};
