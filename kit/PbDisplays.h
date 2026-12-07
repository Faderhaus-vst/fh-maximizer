#pragma once

// PB Kit: gemeinsame Anzeigen der Dynamik- und Filter-Plugins (Kit-Lücke #34). Ersetzen die je Repo kopierten
// Source/HistoryDisplay.h (Compressor, De-Esser, Dynamics, Gate, Leveler, Limiter, Transient Shaper, Vintage Comp,
// Vintage Limiter) und Source/ResponseDisplay.h (EQ, Tape, Vintage EQ, Comb/Ladder/Nonlinear/Formant Filter, Filter).
// API-gleich mit den lokalen Fassungen, aber im Namensraum pb: Umstellen = `#include "HistoryDisplay.h"` durch
// `#include "PbDisplays.h"` ersetzen, `HistoryDisplay` -> `pb::HistoryDisplay` (bzw. `using HistoryDisplay = pb::HistoryDisplay;`).
// Farben nur aus dem Alu-Theme oder der Plugin-Farbe pc.
//
//   pb::HistoryDisplay  Pegelverlauf der letzten 6 s (Schema §6.6, §6.11, Tabelle 7a)
//     levels: Eingang als Referenz, Ausgang in pc; Absenkung als GR-Meter direkt rechts neben dem Verlauf (pc von oben,
//             Hold-Strich an der größten Absenkung der letzten 1,5 s), Skala rechts daneben in Beträgen (GR-Meter und
//             Pegelachse teilen die Skala: gainRangeDb = -floorDb). Ohne GR-Meter (showMeter = false) steht die
//             Pegelskala mit echtem Minus rechts neben dem Verlauf.
//             look: area  = Eingang Fläche weiß 8 %, Ausgang Fläche pc 22 % + Linie (Compressor, Limiter, Dynamics)
//                   lines = Eingang Linie weiß 30 %, Ausgang Linie pc, Legende EIN/AUS oben links (Leveler)
//                   gate  = offene Abschnitte Fläche pc 8 %, Signal dort pc, sonst weiß 30 % (Gate)
//             Linien für Schwellen (gestrichelt 5/4, zum Ziehen wenn setDb gesetzt); Beschriftung nach lineLabels:
//                   boxed  = mit Grund in Muldenfarbe, untergeordnete Linien darunter (Dynamics-Familie, Standard)
//                   plain  = ohne Grund, über der Linie, ganz oben darunter (Compressor, De-Esser, Vintage Comp)
//                   merged = wie plain, dicht beieinander liegende Linien in einer Zeile "A · B" in pc (Vintage Limiter)
//     gain:   Verstärkung +/- gainRangeDb um die Mitte (Transient Shaper), Hüllkurve des Eingangs weiß 7 %,
//             oben links GAIN-VERLAUF in pc, unten links SIGNAL in scale.
//     recent(k) liefert die letzten Frames (z.B. pb::MeterPanel::setLevelsFromHistory), onFrame nach jedem Frame.
//
//   pb::ResponseDisplay  Frequenzgang der aktuellen Einstellung (20 Hz ... 20 kHz)
//     EQ-Fassung:     ResponseDisplay (state, dbAt, rangeDb, gridStepDb, handles = {})   ±rangeDb, Fläche bis 0 dB
//     Filter-Fassung: ResponseDisplay (state, dbAt, minDb, maxDb, gridStepDb, label = {}, handles = {})
//                     Fläche nach unten, Statuszeile oben links (rechts steht die dB-Skala, Schema 7a), overlay.

#include "PbPlugin.h"
#include <functional>
#include <vector>

namespace pb
{
    class HistoryDisplay : public Display,
                           public juce::SettableTooltipClient,
                           private juce::Timer
    {
    public:
        struct Frame
        {
            float inDb = -100.0f, outDb = -100.0f, gainDb = 0.0f;   // gainDb: Absenkung (>= 0) bzw. Verstärkung (+/-)
        };

        enum class Mode { levels, gain };
        enum class Look { area, lines, gate };
        enum class LineLabels { boxed, plain, merged };

        struct Line
        {
            juce::String label;
            std::function<float()> db;
            std::function<void (float)> setDb;   // leer = nur anzeigen
            bool subdued = false;
        };

        explicit HistoryDisplay (std::function<Frame()> pollFrame, Mode m = Mode::levels)
            : poll (std::move (pollFrame)), mode (m)
        {
            frames.resize (numFrames);
            startTimerHz (30);
        }

        ~HistoryDisplay() override { stopTimer(); }

        float floorDb = -60.0f;       // unterer Rand der Pegelachse
        float gainRangeDb = 60.0f;    // levels: Absenkung über die volle Meterhöhe; gain: +/- über die halbe Höhe
        bool showMeter = true;        // levels: GR-Meter rechts
        Look look = Look::area;
        LineLabels lineLabels = LineLabels::boxed;
        std::vector<Line> lines;
        std::function<void()> onFrame;   // nach jedem neuen Frame (z.B. Meter-Panel)

        /** Vorbelegen (z.B. Editor-Bild: echter DSP-Lauf mit einem Testsignal). */
        void fill (const std::vector<Frame>& f)
        {
            for (auto& x : f)
                push (x);
            repaint();
        }

        /** Frame k Bilder vor dem neuesten (0 = neuester). */
        const Frame& recent (int k) const { return at (numFrames - 1 - juce::jlimit (0, numFrames - 1, k)); }

        void paintBackground (juce::Graphics& g, juce::Rectangle<float>, const ds::AluTheme& t, juce::Colour pc) override
        {
            const auto plot = plotArea();
            g.setFont (ds::alu::scaleFont());

            if (mode == Mode::levels)
            {
                // Raster alle 12 dB; Skala rechts (mit GR-Meter: daneben, Beträge wie die Absenkung)
                const bool meter = showMeter;
                const float labelX = meter ? meterArea().getRight() + 6.0f : plot.getRight() + 6.0f;
                for (float db = 0.0f; db > floorDb + 1.0f; db -= 12.0f)
                {
                    const float y = yForLevel (db);
                    g.setColour (db == 0.0f ? t.gridStrong : t.grid);
                    g.fillRect (juce::Rectangle<float> (plot.getX(), y, plot.getWidth(), 1.0f));
                    g.setColour (t.scale);
                    const auto text = meter ? juce::String (juce::roundToInt (-db))
                                            : ds::alu::withRealMinus (juce::String (juce::roundToInt (db)));
                    g.drawText (text, juce::Rectangle<float> (labelX, y - 6.0f, 26.0f, 13.0f), juce::Justification::centredLeft);
                }

                if (meter)
                {
                    g.setFont (ds::alu::font (10.0f));
                    g.setColour (t.scale);
                    g.drawText ("GR", meterArea().withY (plot.getY() - 2.0f).withHeight (12.0f).expanded (8.0f, 0.0f),
                                juce::Justification::centred);
                }

                if (look == Look::lines)
                {
                    // Legende EIN (wie die Eingangslinie) / AUS (pc)
                    g.setFont (ds::alu::font (11.0f, ds::Weight::semiBold, true));
                    const auto inText = ds::alu::upper (tr ("kit.history.in"));
                    const auto outText = ds::alu::upper (tr ("kit.history.out"));
                    const float x = plot.getX() + 8.0f, y = plot.getY() + 2.0f;
                    const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), inText);
                    g.setColour (t.scale);
                    g.drawText (inText, juce::Rectangle<float> (x, y, w + 2.0f, 13.0f), juce::Justification::centredLeft);
                    g.setColour (pc);
                    g.drawText (outText, juce::Rectangle<float> (x + w + 10.0f, y, 120.0f, 13.0f), juce::Justification::centredLeft);
                }
            }
            else
            {
                // Verstärkung +/- gainRangeDb: Mitte kräftig, halbe und volle Strecke fein
                for (float f : { 1.0f, 0.5f, 0.0f, -0.5f, -1.0f })
                {
                    const float y = plot.getCentreY() - f * plot.getHeight() * 0.5f;
                    g.setColour (f == 0.0f ? t.gridStrong : t.grid);
                    g.fillRect (juce::Rectangle<float> (plot.getX(), y, plot.getWidth(), 1.0f));
                    const float db = f * gainRangeDb;
                    g.setColour (t.scale);
                    g.drawText (ds::alu::withRealMinus ((db > 0.0f ? "+" : "") + juce::String (juce::roundToInt (db))),
                                juce::Rectangle<float> (plot.getRight() + 4.0f, y - 6.0f, 26.0f, 13.0f), juce::Justification::centredRight);
                }

                g.setFont (ds::alu::font (11.0f, ds::Weight::semiBold, true));
                g.setColour (pc);
                g.drawText (ds::alu::upper (tr ("kit.history.gain")),
                            juce::Rectangle<float> (plot.getX() + 8.0f, plot.getY() - 4.0f, 200.0f, 13.0f), juce::Justification::centredLeft);
                g.setColour (t.scale);
                g.drawText (ds::alu::upper (tr ("kit.history.signal")),
                            juce::Rectangle<float> (plot.getX() + 8.0f, plot.getBottom() - 9.0f, 200.0f, 13.0f), juce::Justification::centredLeft);
            }
        }

        void paintContent (juce::Graphics& g, juce::Rectangle<float>, const ds::AluTheme& t, juce::Colour pc) override
        {
            const auto plot = plotArea();
            const float dx = plot.getWidth() / (float) (numFrames - 1);
            const auto xAt = [&] (int k) { return plot.getX() + (float) k * dx; };

            {
                juce::Graphics::ScopedSaveState s (g);
                g.reduceClipRegion (plot.withTrimmedTop (-2.0f).toNearestInt());

                if (mode == Mode::levels && look != Look::area)
                    paintLines (g, t, pc, plot, dx);
                else
                {
                    // Eingang (Referenz) als Fläche: weiß 8 % (gain: Hüllkurve weiß 7 %)
                    juce::Path in;
                    in.startNewSubPath (plot.getX(), plot.getBottom());
                    for (int k = 0; k < numFrames; ++k)
                        in.lineTo (xAt (k), yForLevel (at (k).inDb));
                    in.lineTo (plot.getRight(), plot.getBottom());
                    in.closeSubPath();
                    g.setColour (mode == Mode::gain ? t.track : t.reference);
                    g.fillPath (in);

                    if (mode == Mode::levels)
                    {
                        juce::Path out, outArea;
                        outArea.startNewSubPath (plot.getX(), plot.getBottom());
                        for (int k = 0; k < numFrames; ++k)
                        {
                            const float y = yForLevel (at (k).outDb);
                            if (k == 0) out.startNewSubPath (xAt (k), y);
                            else        out.lineTo (xAt (k), y);
                            outArea.lineTo (xAt (k), y);
                        }
                        outArea.lineTo (plot.getRight(), plot.getBottom());
                        outArea.closeSubPath();
                        g.setColour (pc.withAlpha (0.22f));
                        g.fillPath (outArea);
                        ds::alu::strokeGlow (g, out, pc, 2.0f, 2.2f);
                    }
                    else
                    {
                        const float mid = plot.getCentreY();
                        juce::Path curve, area;
                        area.startNewSubPath (plot.getX(), mid);
                        for (int k = 0; k < numFrames; ++k)
                        {
                            const float y = mid - juce::jlimit (-1.0f, 1.0f, at (k).gainDb / gainRangeDb) * plot.getHeight() * 0.5f;
                            if (k == 0) curve.startNewSubPath (xAt (k), y);
                            else        curve.lineTo (xAt (k), y);
                            area.lineTo (xAt (k), y);
                        }
                        area.lineTo (plot.getRight(), mid);
                        area.closeSubPath();
                        g.setColour (pc.withAlpha (0.2f));
                        g.fillPath (area);
                        ds::alu::strokeGlow (g, curve, pc, 2.0f, 2.2f);
                    }
                }
            }

            // GR-Meter rechts: Absenkung von oben in pc, Hold-Strich an der größten Absenkung der letzten 1,5 s (§6.11)
            if (mode == Mode::levels && showMeter)
            {
                float held = 0.0f;
                for (int k = numFrames - holdFrames; k < numFrames; ++k)
                    held = juce::jmax (held, at (k).gainDb);
                ds::alu::drawReductionBar (g, meterArea(), at (numFrames - 1).gainDb / gainRangeDb, held / gainRangeDb, pc, t);
            }

            paintThresholds (g, t, pc, plot);
        }

        void mouseMove (const juce::MouseEvent& e) override
        {
            const int h = lineAt (e.position.y);
            if (h != hovered)
            {
                hovered = h;
                setMouseCursor (h >= 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
                repaint();
            }
        }

        void mouseExit (const juce::MouseEvent&) override
        {
            hovered = -1;
            repaint();
        }

        void mouseDown (const juce::MouseEvent& e) override { dragging = lineAt (e.position.y); }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (dragging >= 0)
                lines[(size_t) dragging].setDb (levelForY (e.position.y));
        }

        void mouseUp (const juce::MouseEvent&) override { dragging = -1; }

        static constexpr int numFrames = 180;   // 6 s bei 30 Bildern/s
        static constexpr int holdFrames = 45;   // 1,5 s

    private:
        /** Schwellen-Linien gestrichelt 5/4, Beschriftung nach lineLabels. */
        void paintThresholds (juce::Graphics& g, const ds::AluTheme& t, juce::Colour pc, juce::Rectangle<float> plot)
        {
            struct Label { juce::String text; float y; juce::Colour colour; bool subdued; };
            std::vector<Label> labels;

            for (size_t i = 0; i < lines.size(); ++i)
            {
                const auto& line = lines[i];
                const float y = yForLevel (line.db());
                const bool hot = (int) i == hovered || (int) i == dragging;
                const auto colour = (line.subdued ? t.scale : pc).withAlpha (hot ? 1.0f : 0.9f);
                g.setColour (colour);
                const float dash[] = { 5.0f, 4.0f };
                g.drawDashedLine ({ plot.getX(), y, plot.getRight(), y }, dash, 2, hot ? 2.0f : 1.5f);

                const auto text = ds::alu::upper (tr (line.label)) + " " + ds::alu::withRealMinus (juce::String (line.db(), 1)) + " dB";
                if (lineLabels == LineLabels::merged && ! labels.empty() && std::abs (labels.back().y - y) < 14.0f)
                {
                    // dicht beieinander: eine Zeile "THRESHOLD 0.0 dB · CEILING −0.3 dB" in pc (Soll-Bild Vintage Limiter)
                    labels.back().text << " " << juce::String::charToString ((juce::juce_wchar) 0x00B7) << " " << text;
                    labels.back().colour = pc;
                }
                else
                    labels.push_back ({ text, y, colour, line.subdued });
            }

            g.setFont (ds::alu::font (11.0f, ds::Weight::semiBold, true));
            for (auto& l : labels)
            {
                if (lineLabels == LineLabels::boxed)
                {
                    // über der Linie; untergeordnete Linien und Linien am oberen Rand darunter; Grund in Muldenfarbe
                    const bool below = l.subdued || l.y - 16.0f < plot.getY();
                    const juce::Rectangle<float> box (plot.getX() + 8.0f, below ? l.y + 4.0f : l.y - 16.0f,
                                                      juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), l.text) + 1.0f, 13.0f);
                    g.setColour (t.wellTop.withAlpha (0.8f));
                    g.fillRoundedRectangle (box.expanded (4.0f, 1.0f), 3.0f);
                    g.setColour (l.colour);
                    g.drawText (l.text, box.withWidth (200.0f), juce::Justification::centredLeft);
                }
                else
                {
                    // über der Linie, ganz oben darunter (sonst abgeschnitten)
                    const float labelY = l.y - 16.0f < plot.getY() ? l.y + 4.0f : l.y - 16.0f;
                    g.setColour (l.colour);
                    g.drawText (l.text, juce::Rectangle<float> (plot.getX() + 8.0f, labelY, plot.getWidth() - 16.0f, 13.0f),
                                juce::Justification::centredLeft);
                }
            }
        }

        /** Leveler (Linien) und Gate (offene Abschnitte). */
        void paintLines (juce::Graphics& g, const ds::AluTheme& t, juce::Colour pc, juce::Rectangle<float> plot, float dx)
        {
            const auto xAt = [&] (int k) { return plot.getX() + (float) k * dx; };
            const auto refLine = t.readout.withAlpha (0.3f);   // Referenzlinie weiß 30 % (7a)
            const juce::PathStrokeType thin (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

            if (look == Look::lines)
            {
                juce::Path in, out;
                for (int k = 0; k < numFrames; ++k)
                {
                    const juce::Point<float> pi (xAt (k), yForLevel (at (k).inDb)), po (xAt (k), yForLevel (at (k).outDb));
                    if (k == 0) { in.startNewSubPath (pi); out.startNewSubPath (po); }
                    else        { in.lineTo (pi);          out.lineTo (po); }
                }
                g.setColour (refLine);
                g.strokePath (in, thin);
                ds::alu::strokeGlow (g, out, pc, 2.0f, 2.2f);
                return;
            }

            // Gate: offen, solange kaum abgesenkt wird
            const auto isOpen = [&] (int k) { return at (k).gainDb < 1.5f; };
            for (int k = 0; k < numFrames;)
            {
                if (! isOpen (k)) { ++k; continue; }
                int e = k;
                while (e + 1 < numFrames && isOpen (e + 1)) ++e;
                g.setColour (pc.withAlpha (0.08f));
                g.fillRect (juce::Rectangle<float> (xAt (k) - dx * 0.5f, plot.getY() - 10.0f, (float) (e - k + 1) * dx, plot.getHeight() + 20.0f));
                k = e + 1;
            }

            // Signal: im offenen Abschnitt pc mit Glow, sonst weiß 30 %
            juce::Path closedPath, openPath;
            for (int k = 0; k < numFrames; ++k)
            {
                const juce::Point<float> p (xAt (k), yForLevel (at (k).outDb));
                auto& path = isOpen (k) ? openPath : closedPath;
                if (k == 0 || isOpen (k - 1) != isOpen (k))
                    path.startNewSubPath (k > 0 ? juce::Point<float> (xAt (k - 1), yForLevel (at (k - 1).outDb)) : p);
                path.lineTo (p);
            }
            g.setColour (refLine);
            g.strokePath (closedPath, thin);
            ds::alu::strokeGlow (g, openPath, pc, 2.0f, 2.2f);
        }

        /** Verlauf: oben/unten 10 px, rechts Platz für GR-Meter und Skala (bzw. nur Skala). */
        juce::Rectangle<float> plotArea() const
        {
            auto r = wellArea().reduced (0.0f, 10.0f);
            return r.withTrimmedRight (mode == Mode::levels && showMeter ? 52.0f : 36.0f);
        }

        /** GR-Meter direkt rechts neben dem Verlauf, unter "GR"; Skala rechts daneben (Soll-Bild). */
        juce::Rectangle<float> meterArea() const
        {
            const auto plot = plotArea();
            return { plot.getRight() + 18.0f, plot.getY() + 14.0f, 6.0f, plot.getHeight() - 14.0f };
        }

        float yForLevel (float db) const
        {
            const auto plot = plotArea();
            return plot.getY() + juce::jlimit (0.0f, 1.0f, db / floorDb) * plot.getHeight();
        }

        float levelForY (float y) const
        {
            const auto plot = plotArea();
            return juce::jlimit (floorDb, 0.0f, (y - plot.getY()) / plot.getHeight() * floorDb);
        }

        int lineAt (float y) const
        {
            for (size_t i = 0; i < lines.size(); ++i)
                if (lines[i].setDb && std::abs (yForLevel (lines[i].db()) - y) < 6.0f)
                    return (int) i;
            return -1;
        }

        const Frame& at (int k) const { return frames[(size_t) ((write + k) % numFrames)]; }

        void push (const Frame& f)
        {
            frames[(size_t) write] = f;
            write = (write + 1) % numFrames;
        }

        void timerCallback() override
        {
            push (poll());
            repaint();
            if (onFrame) onFrame();
        }

        std::function<Frame()> poll;
        Mode mode;
        std::vector<Frame> frames;
        int write = 0, hovered = -1, dragging = -1;
    };

    //==============================================================================
    /** Frequenzgang der aktuellen Einstellung (20 Hz .. 20 kHz) im Alu-Look.
        'state' liefert einen Schlüssel der Einstellung - nur wenn er sich ändert, wird neu gezeichnet.
        'dbAt' liefert den Pegel in dB bei einer Frequenz (exakt aus der DSP-Klasse berechnet).
        'handles' (optional) liefert Frequenzen, an denen ein Griff auf der Kurve sitzt.
        Raster und Skalen sind gecacht (paintBackground), pro Bild nur Kurve, Griffe, Statuszeile und overlay. */
    class ResponseDisplay : public Display,
                            private juce::Timer
    {
    public:
        using Overlay = std::function<void (juce::Graphics&, juce::Rectangle<float> plot, const ds::AluTheme&, juce::Colour pc)>;

        /** EQ-Fassung (EQ, Tape, Vintage EQ): ±rangeDb, Raster alle gridStepDb, Fläche bis 0 dB. */
        ResponseDisplay (std::function<juce::String()> stateKey, std::function<double (double hz)> responseDb, float rangeDb, float gridStepDb,
                         std::function<std::vector<double>()> handleFrequencies = {})
            : state (std::move (stateKey)), dbAt (std::move (responseDb)), handles (std::move (handleFrequencies)),
              minDb (-rangeDb), maxDb (rangeDb), gridStep (gridStepDb), symmetric (true)
        {
            setInterceptsMouseClicks (false, false);
            startTimerHz (30);
        }

        /** Filter-Fassung (Filter, Comb, Ladder, Nonlinear, Formant): Pegelachse minDb ... maxDb, Fläche nach unten,
            Statuszeile 'label' oben links in pc (rechts steht die Skala, Schema 7a). */
        ResponseDisplay (std::function<juce::String()> stateKey, std::function<double (double hz)> responseDb,
                         float minDbIn, float maxDbIn, float gridStepDb, std::function<juce::String()> labelText = {},
                         std::function<std::vector<double>()> handleFrequencies = {})
            : state (std::move (stateKey)), dbAt (std::move (responseDb)), label (std::move (labelText)),
              handles (std::move (handleFrequencies)), minDb (minDbIn), maxDb (maxDbIn), gridStep (gridStepDb), symmetric (false)
        {
            setInterceptsMouseClicks (false, false);
            startTimerHz (30);
        }

        ~ResponseDisplay() override { stopTimer(); }

        /** Zusätzlicher Inhalt über der Kurve (z.B. ein XY-Feld). */
        Overlay overlay;

        /** Kurvenfeld in der Mulde: oben und unten 14 px frei (Beschriftung). */
        juce::Rectangle<float> plotArea() const { return wellArea().reduced (0.0f, 14.0f); }

        void paintBackground (juce::Graphics& g, juce::Rectangle<float> area, const ds::AluTheme& t, juce::Colour) override
        {
            const auto plot = plotArea();
            g.setFont (ds::alu::scaleFont());

            // Frequenzen: Hauptlinien 100 / 1k / 10k mit Beschriftung unten, sonst feines Raster
            for (double hz : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
            {
                const bool major = hz == 100.0 || hz == 1000.0 || hz == 10000.0;
                const float x = xFor (plot, hz);
                g.setColour (major ? t.gridStrong : t.grid);
                g.fillRect (juce::Rectangle<float> (x, area.getY(), 1.0f, area.getHeight()));
                if (major)
                {
                    g.setColour (t.scale);
                    g.drawText (hz >= 1000.0 ? juce::String (juce::roundToInt (hz / 1000.0)) + "k" : juce::String (juce::roundToInt (hz)),
                                juce::Rectangle<float> (x + 4.0f, area.getBottom() - 17.0f, 40.0f, 13.0f), juce::Justification::centredLeft);
                }
            }

            // Pegel: 0 dB kräftig, Beschriftung rechts über der Linie
            juce::Array<float> levels;
            if (symmetric)
            {
                levels.add (0.0f);
                for (float step = gridStep; step < maxDb - 0.01f; step += gridStep)
                    levels.addArray ({ step, -step });
            }
            else
                for (float db = std::ceil (minDb / gridStep) * gridStep; db <= maxDb + 0.01f; db += gridStep)
                    if (db > minDb + 0.01f)   // nicht am unteren Rand
                        levels.add (db);

            for (auto db : levels)
            {
                const float y = yFor (plot, db);
                const bool zero = std::abs (db) < 0.01f;
                g.setColour (zero ? t.gridStrong : t.grid);
                g.fillRect (juce::Rectangle<float> (area.getX(), y, area.getWidth(), 1.0f));
                if (! zero && db < maxDb - 0.01f)
                {
                    g.setColour (t.scale);
                    g.drawText (ds::alu::withRealMinus ((db > 0 ? "+" : "") + juce::String (juce::roundToInt (db))),
                                juce::Rectangle<float> (area.getRight() - 38.0f, y - 14.0f, 32.0f, 13.0f), juce::Justification::centredRight);
                }
            }
        }

        void paintContent (juce::Graphics& g, juce::Rectangle<float> area, const ds::AluTheme& t, juce::Colour pc) override
        {
            const auto plot = plotArea();

            // Kurve: Filter fein abgetastet (dichte Kammzähne, schmale Spitzen), EQ etwas gröber
            const float stepX = symmetric ? 1.5f : 0.5f;
            juce::Path curve;
            bool first = true;
            for (float x = plot.getX(); x <= plot.getRight(); x += stepX)
            {
                const double hz = 20.0 * std::pow (1000.0, (x - plot.getX()) / plot.getWidth());
                const float y = yFor (plot, dbAt (hz));
                if (first) curve.startNewSubPath (x, y);
                else       curve.lineTo (x, y);
                first = false;
            }

            juce::Path fill (curve);
            const float base = symmetric ? yFor (plot, 0.0) : area.getBottom() + 2.0f;   // EQ: Fläche zur 0-dB-Linie
            fill.lineTo (plot.getRight(), base);
            fill.lineTo (plot.getX(), base);
            fill.closeSubPath();

            g.setColour (pc.withAlpha (0.16f));
            g.fillPath (fill);
            ds::alu::strokeGlow (g, curve, pc, 2.0f, 2.2f);

            if (handles)
                for (auto hz : handles())
                    ds::alu::drawHandle (g, { xFor (plot, hz), yFor (plot, dbAt (hz)) }, pc, t);

            if (label)
                drawStatus (g, area, label(), juce::Justification::topLeft);

            if (overlay)
                overlay (g, plot, t, pc);
        }

    private:
        static float xFor (juce::Rectangle<float> plot, double hz)
        {
            return plot.getX() + (float) (std::log (hz / 20.0) / std::log (1000.0)) * plot.getWidth();
        }

        float yFor (juce::Rectangle<float> plot, double db) const
        {
            const double span = maxDb - minDb;
            db = juce::jlimit ((double) minDb - 0.05 * span, (double) maxDb + 0.05 * span, db);
            return plot.getY() + (float) ((maxDb - db) / span) * plot.getHeight();
        }

        void timerCallback() override
        {
            auto key = state() + (label ? label() : juce::String());
            if (key != lastKey)
            {
                lastKey = key;
                repaint();
            }
        }

        std::function<juce::String()> state;
        std::function<double (double)> dbAt;
        std::function<juce::String()> label;
        std::function<std::vector<double>()> handles;
        float minDb, maxDb, gridStep;
        bool symmetric;
        juce::String lastKey;
    };
}
