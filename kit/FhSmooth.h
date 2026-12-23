#pragma once
// Weiche Klanganzeigen (Spektrum, Absenkung) für alle FH-Plugins.
//
//   cubicAt      liest zwischen FFT-Bins mit einer weichen Kurve statt mit geraden Stücken (ohne Überschwingen)
//   gaussian     glättet über die Frequenzachse (Punkte liegen logarithmisch, sigma in Punkten)
//   peakAt       Pegel für einen Anzeigepunkt: in den Tiefen die weiche Kurve, sonst der höchste Bin im Bereich
//   approach     Zeitglättung unabhängig von der Bildrate
//   SmoothValues Werte einer Anzeige (Bins oder Punkte), die weich auf neue Messwerte zulaufen
//   addCurve     Pfad als weiche Kurve durch alle Punkte statt lineTo
//   FrameClock   Bildtakt des Monitors (höchstens etwa 72 Bilder/s) statt 30-Hz-Timer
//
// Der Rechenteil braucht nur die Standardbibliothek (auch für DSP und Tests), der Zeichenteil juce_gui_basics.

#include <algorithm>
#include <cmath>
#include <vector>

namespace pb::smooth
{
    /** Steigung an einem Stützpunkt aus den beiden Nachbar-Differenzen (Fritsch-Carlson): 0 an Spitzen und Tälern,
        sonst harmonisches Mittel. Die Kurve verlässt nie den Bereich der Nachbarwerte. */
    inline float slope (float d0, float d1) noexcept
    {
        return d0 * d1 <= 0.0f ? 0.0f : 2.0f * d0 * d1 / (d0 + d1);
    }

    /** Wert an der gebrochenen Position pos (0 .. n-1). */
    inline float cubicAt (const float* v, int n, float pos) noexcept
    {
        if (n < 2)
            return n == 1 ? v[0] : 0.0f;
        const int k = std::clamp ((int) pos, 0, n - 2);
        const float t = std::clamp (pos - (float) k, 0.0f, 1.0f);
        const float d = v[k + 1] - v[k];
        const float m0 = k > 0 ? slope (v[k] - v[k - 1], d) : 0.0f;
        const float m1 = k + 2 < n ? slope (d, v[k + 2] - v[k + 1]) : 0.0f;
        const float t2 = t * t, t3 = t2 * t;
        return v[k] + d * (3.0f * t2 - 2.0f * t3) + m0 * (t3 - 2.0f * t2 + t) + m1 * (t3 - t2);
    }

    /** Glockenförmige Glättung über benachbarte Punkte; tmp wird als Zwischenspeicher benutzt. */
    inline void gaussian (std::vector<float>& v, float sigma, std::vector<float>& tmp)
    {
        const int n = (int) v.size(), r = std::min (32, (int) std::ceil (3.0f * sigma));
        if (n < 2 || sigma <= 0.0f)
            return;
        float w[33], sum = 0.0f;
        for (int i = 0; i <= r; ++i)
        {
            w[i] = std::exp (-0.5f * (float) (i * i) / (sigma * sigma));
            sum += i == 0 ? w[i] : 2.0f * w[i];
        }
        tmp = v;
        for (int i = 0; i < n; ++i)
        {
            float a = w[0] * tmp[(size_t) i];
            for (int j = 1; j <= r; ++j)
                a += w[j] * (tmp[(size_t) std::max (0, i - j)] + tmp[(size_t) std::min (n - 1, i + j)]);
            v[(size_t) i] = a / sum;
        }
    }

    /** Anteil, um den ein Wert in dt Sekunden auf sein Ziel zugeht (Zeitkonstante in ms). */
    inline float approach (double dt, float ms) noexcept
    {
        return 1.0f - (float) std::exp (-1000.0 * dt / (double) ms);
    }

    /** Wert für einen Anzeigepunkt bei Bin-Position centre, der lo..hi abdeckt: weiche Kurve durch die Bins oder,
        wo mehrere Bins auf den Punkt fallen, der höchste davon. */
    inline float peakAt (const float* v, int n, float centre, float lo, float hi) noexcept
    {
        float m = cubicAt (v, n, std::clamp (centre, 0.0f, (float) (n - 1)));
        for (int k = std::max (0, (int) std::ceil (lo)), last = std::min (n - 1, (int) std::floor (hi)); k <= last; ++k)
            m = std::max (m, v[k]);
        return m;
    }

    /** Werte einer Anzeige, die weich auf ihr Ziel zulaufen. feed() bei neuen Messwerten, advance() je Bild. Bleiben
        neue Messwerte kurz aus (großer Host-Puffer), hält das letzte Ziel; danach fallen die Werte auf floor. */
    class SmoothValues
    {
    public:
        SmoothValues() = default;
        SmoothValues (int n, float floorValue) { reset (n, floorValue); }

        void reset (int n, float floorValue)
        {
            floor = floorValue;
            shown.assign ((size_t) n, floor);
            target.assign ((size_t) n, floor);
            idle = 0.0;
        }

        /** Neue Messwerte: valueAt (int i) liefert Wert i, sigma glättet über benachbarte Werte. */
        template <typename Fn>
        void feed (Fn&& valueAt, float sigma = 0.0f)
        {
            for (int i = 0; i < size(); ++i)
                target[(size_t) i] = valueAt (i);
            gaussian (target, sigma, scratch);
            idle = 0.0;
        }

        /** Ein Bild weiter (dt Sekunden). Liefert false, wenn sich nichts mehr bewegt. */
        bool advance (double dt, float riseMs, float fallMs)
        {
            if ((idle += dt) > 0.25)
                std::fill (target.begin(), target.end(), floor);
            const float up = approach (dt, riseMs), down = approach (dt, fallMs);
            float moved = 0.0f;
            for (size_t i = 0; i < shown.size(); ++i)
            {
                const float step = (target[i] - shown[i]) * (target[i] > shown[i] ? up : down);
                shown[i] += step;
                moved = std::max (moved, std::abs (step));
            }
            return moved > 0.002f;
        }

        /** Sofort auf den letzten Messwerten stehen (Öffnen des Editors, Vorschaubild). */
        void snap()                                   { shown = target; }

        int size() const noexcept                     { return (int) shown.size(); }
        const float* data() const noexcept            { return shown.data(); }
        float operator[] (size_t i) const noexcept    { return shown[i]; }

    private:
        std::vector<float> shown, target, scratch;
        float floor = 0.0f;
        double idle = 0.0;
    };
}

#if JUCE_MODULE_AVAILABLE_juce_gui_basics
#include <juce_gui_basics/juce_gui_basics.h>

namespace pb::smooth
{
    /** Hängt eine weiche Kurve durch alle Punkte (x steigend) an; beginnt mit startNewSubPath oder lineTo. */
    inline void addCurve (juce::Path& path, const std::vector<juce::Point<float>>& p, bool startNew = true)
    {
        const size_t n = p.size();
        if (n == 0)
            return;
        if (startNew) path.startNewSubPath (p[0]); else path.lineTo (p[0]);

        const auto rise = [&p] (size_t i) { return (p[i + 1].y - p[i].y) / std::max (1.0e-4f, p[i + 1].x - p[i].x); };
        float m0 = n > 1 ? rise (0) : 0.0f;
        for (size_t i = 0; i + 1 < n; ++i)
        {
            const float m1 = i + 2 < n ? slope (rise (i), rise (i + 1)) : rise (i);
            const float h = (p[i + 1].x - p[i].x) / 3.0f;
            path.cubicTo (p[i].x + h, p[i].y + m0 * h, p[i + 1].x - h, p[i + 1].y - m1 * h, p[i + 1].x, p[i + 1].y);
            m0 = m1;
        }
    }

    /** Ruft onFrame (Sekunden seit dem letzten Bild) im Takt des Monitors auf, bei schnellen Monitoren nur jedes
        zweite oder dritte Bild. Läuft nur, solange die Komponente sichtbar ist. */
    class FrameClock
    {
    public:
        FrameClock (juce::Component& c, std::function<void (double)> onFrame)
            : callback (std::move (onFrame)), vblank (&c, [this] (double now) { frame (now); }) {}

    private:
        void frame (double now)
        {
            const double dt = now - last;
            if (last > 0.0 && dt >= 0.0 && dt < 1.0 / 75.0)
                return;
            const bool first = last <= 0.0 || dt < 0.0;
            last = now;
            callback (first ? 1.0 / 60.0 : std::min (dt, 0.1));
        }

        std::function<void (double)> callback;
        double last = 0.0;
        juce::VBlankAttachment vblank;
    };
}
#endif
