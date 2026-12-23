#pragma once

// FH Maximizer im Look der FH Profi-Linie (kit/FhPro.h). Vorlage: profi-linie-handoff, Abschnitt "FH Maximizer",
// mockups/quelle/Maximizer.dc.html (Maße in Design-Pixeln des Inhalts 960 x 520).
//
//   oben        Mode als Pillen, rechts Style (nur Psychoakustisch/Spektral)
//   links       GR-Verlauf gespiegelt (Absenkung nach oben in Akzent, Upward-Anhebung nach unten in Grün-Grau),
//               darunter das Spektrum mit den drei Multiband-Trennstellen als Chips (waagerecht ziehen) und je Band
//               Attack/Release (Multiband, senkrecht ziehen)
//   rechts      LED-Pegel GR L, GR R, OUT, LUFS; integrierte Lautheit, Abstand zum Ziel, Short-Term, True-Peak-Maximum
//               (Klick setzt zurück); darunter Target und LEARN
//   unten       Konsole: Gain als Ring, Output (LINK), Character, Soft Clip mit Clip Style, Transient, Upward,
//               Indep. Trans./Sust. als Bogenschieber, TRUE PEAK, LINK INDEP., DELTA

#include "FhPro.h"
#include "MaximizerDsp.h"
#include "FhSmooth.h"
#include <functional>
#include <memory>
#include <vector>

namespace mxui
{
    namespace pro = pb::pro;
    using Column = MaximizerDsp::Column;

    /** Editor-Bild ohne Host: Werte aus einem echten DSP-Lauf. */
    struct Demo
    {
        std::vector<Column> columns;
        std::vector<MaximizerDsp::SpectrumSample> spectrum;
        double spectrumRate = 48000.0;
        float shortTerm = -100.0f, integrated = -100.0f, truePeak = 0.0f, outDb = -120.0f;
        float grNow[2] {};
        float bandGr[MaximizerDsp::maxBands] {};
    };

    inline float get (juce::AudioProcessorValueTreeState& p, const juce::String& id)
    {
        auto* v = p.getRawParameterValue (id);
        return v != nullptr ? v->load() : 0.0f;
    }

    inline int currentMode (juce::AudioProcessorValueTreeState& p)
    {
        return juce::jlimit (0, MaximizerDsp::numModes - 1, (int) get (p, "mode"));
    }

    /** Grün-Grau der Upward-Anhebung (Mockup upC). */
    inline juce::Colour upColour (const pro::Look& look)
    {
        return look.dark ? juce::Colour (0xff7ee0b5) : juce::Colour (0xff13805a);
    }

    /** Auswahlliste eines Parameters im Profi-Look (wie die Dropdowns des Kits). */
    inline void showChoices (juce::Component& target, pro::ParamRef& param)
    {
        const auto items = param.choices();
        const int current = juce::roundToInt (param.plain());
        juce::PopupMenu menu;
        for (int i = 0; i < items.size(); ++i)
            menu.addItem (i + 1, items[i], true, i == current);
        auto* lnf = dynamic_cast<pro::LookAndFeel*> (&target.getLookAndFeel());
        if (lnf != nullptr)
            menu.setLookAndFeel (lnf);
        auto options = lnf != nullptr ? lnf->menuOptions (target) : juce::PopupMenu::Options().withTargetComponent (&target);
        auto* state = param.get();
        menu.showMenuAsync (options, [state] (int result)
        {
            if (result <= 0 || state == nullptr)
                return;
            state->beginChangeGesture();
            state->setValueNotifyingHost (state->convertTo0to1 ((float) (result - 1)));
            state->endChangeGesture();
        });
    }

    //==============================================================================
    /** Anzeige über die obere Inhaltsfläche (0..960 x 328): Verlauf, Spektrum, Messkasten. */
    class Display : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Display (juce::AudioProcessorValueTreeState& p, MaximizerDsp& d)
            : params (p), dsp (d), fft (fftOrder),
              window ((size_t) fftSize, juce::dsp::WindowingFunction<float>::hann, false)
        {
            frames.resize (numFrames);
            spectrumRing.assign ((size_t) fftSize * 2, {});
            smoothed.reset (fftSize / 2, -140.0f);
            fftData.assign ((size_t) fftSize * 2, 0.0f);
            for (int k = 0; k < 3; ++k)
                splits.push_back (std::make_unique<pro::ParamRef> (p, "xover" + juce::String (k + 1)));
            for (int k = 0; k < 4; ++k)
            {
                times.push_back (std::make_unique<pro::ParamRef> (p, "att" + juce::String (k + 1)));
                times.push_back (std::make_unique<pro::ParamRef> (p, "rel" + juce::String (k + 1)));
            }
        }

        void fill (const Demo& demo)
        {
            float t = 0.0f, gr = 0.0f, up = 0.0f;
            for (auto& c : demo.columns)
            {
                gr = juce::jmax (gr, c.grDb);
                up = juce::jmax (up, c.upDb);
                t += 30.0f / (float) MaximizerDsp::columnsPerSecond;
                if (t >= 1.0f)
                {
                    pushFrame (gr, up);
                    t -= 1.0f;
                    gr = up = 0.0f;
                }
            }
            for (auto& s : demo.spectrum)
                pushSpectrum (s);
            computeSpectrum (demo.spectrumRate);
            smoothed.snap();
            shortTerm = demo.shortTerm;
            integrated = demo.integrated;
            tpMax = demo.truePeak;
            outDb = demo.outDb;
            for (int c = 0; c < 2; ++c)
                grNow[c] = demo.grNow[c];
            for (int k = 0; k < MaximizerDsp::maxBands; ++k)
                bandGr[k] = demo.bandGr[k];
            frozen = true;   // Editor-Bild: Messwerte nicht vom (stillen) Plugin-DSP überschreiben
        }

        /** Je Bild: das Spektrum läuft weich auf die letzten Messwerte zu. */
        void advance (double dt)
        {
            if (! frozen && smoothed.advance (dt, 35.0f, 200.0f))
                repaint (14, 208, 642, 86);
        }

        /** 30 Hz: Daten vom DSP abholen. */
        void update()
        {
            if (frozen)
                return;
            Column buffer[256];
            float gr = 0.0f, up = 0.0f;
            int got;
            while ((got = dsp.readColumns (buffer, 256)) > 0)
                for (int i = 0; i < got; ++i)
                {
                    gr = juce::jmax (gr, buffer[i].grDb);
                    up = juce::jmax (up, buffer[i].upDb);
                    outDb = juce::jmax (outDb - 1.0f, juce::Decibels::gainToDecibels (buffer[i].outPeak, -120.0f));
                }
            pushFrame (gr, up);

            MaximizerDsp::SpectrumSample spec[1024];
            int n = 0;
            while ((got = dsp.readSpectrum (spec, 1024)) > 0)
            {
                for (int i = 0; i < got; ++i)
                    pushSpectrum (spec[i]);
                n += got;
            }
            if (n > 0)
                computeSpectrum (dsp.getSpectrumRate());

            for (int c = 0; c < 2; ++c)
                grNow[c] = juce::jmax (dsp.reductionNow[(size_t) c].exchange (0.0f), grNow[c] * 0.85f);
            for (int k = 0; k < MaximizerDsp::maxBands; ++k)
                bandGr[k] = juce::jmax (dsp.bandReductionNow[(size_t) k].exchange (0.0f), bandGr[k] * 0.85f);
            shortTerm = dsp.loudness.shortTerm.load();
            integrated = dsp.loudness.integrated.load();
            tpMax = dsp.truePeakHold.load();
        }

        /** Absenkung der letzten 8 Bilder (Chip "GR", Segmentring des Hauptreglers). */
        float recentPeakGr() const
        {
            float m = 0.0f;
            for (int k = numFrames - 8; k < numFrames; ++k)
                m = juce::jmax (m, at (k).gr);
            return m;
        }

        bool hitTest (int, int y) override   { return y < 300; }

        void paint (juce::Graphics& g) override
        {
            const auto& look = pro::lookOf (*this);
            const auto& T = look.tokens();
            const auto acc = look.acc();
            const auto upC = upColour (look);
            const int mode = currentMode (params);
            const bool mb = mode == (int) MaximizerDsp::Mode::multiband;
            const float uOp = look.dark ? 0.5f : 0.4f;

            pro::drawText (g, pro::upper (pb::tr ("param.mode")), { 14.0f, 8.0f, modeCaptionW(), 22.0f },
                           captionFont(), T.muted, juce::Justification::centredLeft);

            //--- GR-Verlauf ----------------------------------------------------------------
            for (float d : { 3.0f, 6.0f, 9.0f })
            {
                g.setColour (T.grid);
                g.fillRect (juce::Rectangle<float> (14.0f, C - d * K - 0.5f, 642.0f, 1.0f));
                g.fillRect (juce::Rectangle<float> (14.0f, C + d * K - 0.5f, 642.0f, 1.0f));
                const auto sf = pro::font (10.0f, pro::Weight::semiBold, 0.0f, true);
                const auto txt = juce::String ((int) d);
                pro::drawText (g, txt, { 612.0f, C - d * K - 13.0f, 40.0f, pro::lineHeight (10.0f) }, sf, T.faint, juce::Justification::centredRight);
                pro::drawText (g, txt, { 612.0f, C + d * K + 1.0f, 40.0f, pro::lineHeight (10.0f) }, sf, T.faint, juce::Justification::centredRight);
            }

            juce::Path grFill, grLine, upFill, upLine;
            std::vector<juce::Point<float>> grPts, upPts;
            float grTop = C, upBottom = C;
            for (int k = 0; k < numFrames; ++k)
            {
                const auto& f = at (k);
                const float x = 14.0f + (float) k / (float) (numFrames - 1) * 642.0f;
                const float yg = C - juce::jlimit (0.0f, 11.5f, f.gr) * K;
                const float yu = C + juce::jlimit (0.0f, 10.0f, f.up) * K;
                grPts.push_back ({ x, yg });
                upPts.push_back ({ x, yu });
                grTop = juce::jmin (grTop, yg);
                upBottom = juce::jmax (upBottom, yu);
            }
            const auto build = [] (const std::vector<juce::Point<float>>& pts, juce::Path& line, juce::Path& fill)
            {
                pb::smooth::addCurve (line, pts);
                fill.startNewSubPath (14.0f, C);
                pb::smooth::addCurve (fill, pts, false);
            };
            build (grPts, grLine, grFill);
            build (upPts, upLine, upFill);
            grFill.lineTo (656.0f, C);
            grFill.closeSubPath();
            upFill.lineTo (656.0f, C);
            upFill.closeSubPath();
            g.setGradientFill (juce::ColourGradient::vertical (acc.withAlpha (0.05f), juce::jmin (grTop, C - 1.0f), acc.withAlpha (uOp), C));
            g.fillPath (grFill);
            g.setColour (look.lineColour());
            g.strokePath (grLine, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setGradientFill (juce::ColourGradient::vertical (upC.withAlpha (uOp), C, upC.withAlpha (0.05f), juce::jmax (upBottom, C + 1.0f)));
            g.fillPath (upFill);
            g.setColour (upC);
            g.strokePath (upLine, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (T.grid2);
            g.fillRect (juce::Rectangle<float> (14.0f, C - 0.6f, 642.0f, 1.2f));

            const auto lf = pro::font (9.5f, pro::Weight::bold, 0.14f);
            pro::drawText (g, pro::upper (pb::tr ("label.reduction")), { 22.0f, 46.0f, 300.0f, pro::lineHeight (9.5f) }, lf,
                           look.dark ? acc : look.accText(), juce::Justification::centredLeft);
            pro::drawText (g, pro::upper (pb::tr ("label.upwardBoost")), { 22.0f, 184.0f, 300.0f, pro::lineHeight (9.5f) }, lf,
                           upC, juce::Justification::centredLeft);
            const float pk = recentPeakGr();
            const auto grText = juce::String ("GR ") + (pk > 0.05f ? pro::fmt::realMinus ("-") : juce::String())
                                + pro::fmt::number (pk, 1) + " dB";
            pro::drawText (g, grText, { 440.0f, 46.0f, 200.0f, pro::lineHeight (10.5f) }, pro::font (10.5f, pro::Weight::bold, 0.0f, true),
                           T.text, juce::Justification::centredRight);

            //--- Spektrum ------------------------------------------------------------------
            const auto lane = juce::Rectangle<float> (14.0f, 208.0f, 642.0f, 86.0f);
            g.setColour (look.dark ? juce::Colours::white.withAlpha (0.025f) : juce::Colours::black.withAlpha (0.03f));
            g.fillRoundedRectangle (lane, 8.0f);

            float edges[MaximizerDsp::maxBands + 1];
            const int bands = bandEdges (mode, edges);
            {
                juce::Graphics::ScopedSaveState state (g);
                juce::Path clip;
                clip.addRoundedRectangle (lane, 8.0f);
                g.reduceClipRegion (clip);
                if (mb)
                    for (int k = 0; k < 4; ++k)
                    {
                        g.setColour (acc.withAlpha (k % 2 == 1 ? 0.06f : 0.12f));
                        g.fillRect (juce::Rectangle<float> (bx (edges[k]), 208.0f, bx (edges[k + 1]) - bx (edges[k]), 86.0f));
                    }
                for (int k = 0; k < bands; ++k)   // Bandabsenkung (Spektral, Multiband) von oben, 12 dB = halbe Höhe
                {
                    const float h = juce::jlimit (0.0f, 1.0f, bandGr[k] / 12.0f) * 43.0f;
                    if (h > 0.5f)
                    {
                        g.setColour (acc.withAlpha (0.24f));
                        g.fillRoundedRectangle ({ bx (edges[k]) + 2.0f, 208.0f, bx (edges[k + 1]) - bx (edges[k]) - 4.0f, h }, 2.0f);
                    }
                }
                for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
                {
                    g.setColour (T.grid);
                    g.fillRect (juce::Rectangle<float> (bx (hz) - 0.5f, 212.0f, 1.0f, 78.0f));
                }

                juce::Path spec;
                spec.startNewSubPath (14.0f, 294.0f);
                const double binHz = spectrumRate / fftSize;
                {
                    // tiefe Frequenzen: weiche Kurve durch die FFT-Bins, hohe: Maximum der Bins im Abschnitt, dann geglättet
                    constexpr int n = 320;
                    std::vector<float> db ((size_t) n + 1), scratch;
                    std::vector<juce::Point<float>> pts;
                    const float half = std::pow (1000.0f, 0.5f / (float) n);
                    for (int i = 0; i <= n; ++i)
                    {
                        const float bin = 20.0f * std::pow (1000.0f, (float) i / (float) n) / (float) binHz;
                        db[(size_t) i] = pb::smooth::peakAt (smoothed.data(), smoothed.size(), juce::jmax (1.0f, bin), bin / half, bin * half);
                    }
                    pb::smooth::gaussian (db, 2.2f, scratch);
                    for (int i = 0; i <= n; ++i)
                        pts.push_back ({ 14.0f + 642.0f * (float) i / (float) n, sy (db[(size_t) i]) });
                    pb::smooth::addCurve (spec, pts, false);
                }
                spec.lineTo (656.0f, 294.0f);
                spec.closeSubPath();
                g.setColour (look.dark ? juce::Colour (154, 163, 174).withAlpha (0.14f) : juce::Colour (90, 98, 110).withAlpha (0.12f));
                g.fillPath (spec);
                g.setColour (look.dark ? juce::Colour (200, 206, 214).withAlpha (0.4f) : juce::Colour (60, 66, 74).withAlpha (0.35f));
                g.strokePath (spec, juce::PathStrokeType (1.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            const auto sf = pro::font (10.0f, pro::Weight::semiBold, 0.0f, true);
            const std::pair<float, const char*> scale[] = { { 50.0f, "50" }, { 100.0f, "100" }, { 200.0f, "200" }, { 500.0f, "500" },
                                                            { 1000.0f, "1k" }, { 2000.0f, "2k" }, { 5000.0f, "5k" }, { 10000.0f, "10k" } };
            for (auto& [hz, txt] : scale)
                pro::drawText (g, txt, { bx (hz) + 3.0f, 279.0f, 40.0f, pro::lineHeight (10.0f) }, sf, T.faint, juce::Justification::centredLeft);
            pro::drawText (g, pro::upper (pb::tr ("label.spectrum")), { 22.0f, 212.0f, 300.0f, pro::lineHeight (9.5f) }, lf, T.muted,
                           juce::Justification::centredLeft);

            // Trennstellen: gestrichelt, Chips (nur Multiband bedienbar)
            for (int k = 0; k < 3; ++k)
            {
                const float x = bx (splits[(size_t) k]->plain());
                juce::Path line, dashed;
                line.startNewSubPath (x, 212.0f);
                line.lineTo (x, 294.0f);
                const float dash[] = { 4.0f, 4.0f };
                juce::PathStrokeType (1.3f).createDashedStroke (dashed, line, dash, 2);
                g.setColour (acc.withAlpha (mb ? 0.9f : 0.3f));
                g.fillPath (dashed);
            }
            for (int k = 0; k < 3; ++k)
            {
                const auto r = splitChip (k);
                const float op = mb ? 1.0f : 0.35f;
                const bool hot = mb && (hotSplit == k || dragSplit == k);
                g.setColour ((look.dark ? juce::Colour (0xff16181b) : juce::Colours::white).withMultipliedAlpha (op));
                g.fillRoundedRectangle (r, 9.0f);
                g.setColour (acc.withMultipliedAlpha (op));
                g.drawRoundedRectangle (r.reduced (0.5f), 8.5f, hot ? 1.6f : 1.0f);
                pro::drawText (g, splits[(size_t) k]->text(), r, chipFont(), T.text.withMultipliedAlpha (op));
            }
            if (mb)
                for (int i = 0; i < 8; ++i)
                {
                    const auto r = timeChip (i);
                    g.setColour (look.dark ? juce::Colour (22, 24, 27).withAlpha (0.8f) : juce::Colours::white.withAlpha (0.85f));
                    g.fillRoundedRectangle (r, 8.0f);
                    if (hotTime == i || dragTime == i)
                    {
                        g.setColour (look.A (0.6f));
                        g.drawRoundedRectangle (r.reduced (0.5f), 7.5f, 1.0f);
                    }
                    const auto [l, v] = timeTexts (i);
                    const auto lf2 = pro::font (10.0f, pro::Weight::regular, 0.0f, true);
                    const auto vf2 = pro::font (10.0f, pro::Weight::bold, 0.0f, true);
                    const float w1 = pro::textWidth (lf2, l), w2 = pro::textWidth (vf2, v);
                    const float x0 = r.getCentreX() - (w1 + 3.0f + w2) * 0.5f;
                    pro::drawText (g, l, { x0, r.getY(), w1 + 1.0f, r.getHeight() }, lf2, T.muted, juce::Justification::centredLeft);
                    pro::drawText (g, v, { x0 + w1 + 3.0f, r.getY(), w2 + 1.0f, r.getHeight() }, vf2, dragTime == i ? look.accText() : T.muted,
                                   juce::Justification::centredLeft);
                }

            //--- Messkasten ----------------------------------------------------------------
            const auto box = meterBox();
            g.setColour (look.dark ? juce::Colour (12, 14, 16).withAlpha (0.6f) : juce::Colours::white.withAlpha (0.75f));
            g.fillRoundedRectangle (box, 10.0f);
            g.setColour (T.line2);
            g.drawRoundedRectangle (box.reduced (0.5f), 10.0f, 1.0f);

            const float tp = juce::Decibels::gainToDecibels (tpMax, -100.0f);
            struct Col { const char* label; float frac; juce::Colour c; bool down; };
            const Col cols[] = {
                { "GR L", grNow[0] / 12.0f, acc, true },
                { "GR R", grNow[1] / 12.0f, acc, true },
                { "OUT", (outDb + 30.0f) / 30.0f, look.dark ? juce::Colour (0xffe6e9ed) : juce::Colour (0xff4a5058), false },
                { "LUFS", (shortTerm + 30.0f) / 24.0f, upC, false } };
            const auto cf = pro::font (9.5f, pro::Weight::bold, 0.1f);
            for (int ci = 0; ci < 4; ++ci)
            {
                const float x = 690.0f + (float) ci * 62.0f;
                pro::drawText (g, cols[ci].label, { x + 11.0f - 30.0f, 48.0f, 60.0f, pro::lineHeight (9.5f) }, cf, T.muted);
                const int on = juce::roundToInt (juce::jlimit (0.0f, 1.0f, cols[ci].frac) * 20.0f);
                for (int k = 0; k < 20; ++k)
                {
                    const float y = cols[ci].down ? 66.0f + (float) k * 6.6f : 66.0f + (float) (19 - k) * 6.6f;
                    g.setColour (k < on ? cols[ci].c : T.track);
                    g.fillRoundedRectangle ({ x, y, 22.0f, 5.0f }, 1.5f);
                }
            }

            // integrierte Lautheit groß, darunter die Zeilen
            {
                const auto nf = pro::font (22.0f, pro::Weight::bold, 0.0f, true);
                const auto capF = captionFont();
                const auto num = lufsText (integrated);
                const auto cap = pro::upper (pb::tr ("label.lufsInt"));
                const float w1 = pro::textWidth (nf, num), w2 = pro::textWidth (capF, cap), gap = 5.0f;
                const float x0 = 808.0f - (w1 + gap + w2) * 0.5f, base = 204.0f + nf.getAscent() + 2.0f;
                g.setColour (T.text);
                g.setFont (nf);
                g.drawSingleLineText (num, juce::roundToInt (x0), juce::roundToInt (base));
                g.setColour (T.muted);
                g.setFont (capF);
                g.drawSingleLineText (cap, juce::roundToInt (x0 + w1 + gap), juce::roundToInt (base));
            }
            const float tgt = get (params, "target");
            const bool hasI = integrated > -90.0f;
            const float diff = integrated - tgt;
            const juce::String rows[3][2] = {
                { pb::tr ("label.distance"), hasI ? signedNumber (diff) + " LU" : dash() },
                { pb::tr ("label.shortTerm"), shortTerm > -90.0f ? pro::fmt::realMinus (pro::fmt::number (shortTerm, 1)) + " LUFS" : dash() },
                { pb::tr ("label.truePeakMax"), tpMax > 0.0f ? pro::fmt::realMinus (pro::fmt::number (tp, 1)) + " dBTP" : dash() } };
            const auto rf = pro::font (11.0f, pro::Weight::semiBold);
            const auto vf = pro::font (11.0f, pro::Weight::bold, 0.0f, true);
            for (int i = 0; i < 3; ++i)
            {
                const auto r = juce::Rectangle<float> (684.0f, 230.0f + (float) i * (pro::lineHeight (11.0f) + 2.0f), 250.0f, pro::lineHeight (11.0f));
                pro::drawText (g, rows[i][0], r, rf, T.muted, juce::Justification::centredLeft);
                const bool over = i == 2 && tpMax > 0.0f && tp > get (params, "output") + 0.05f;
                pro::drawText (g, rows[i][1], r, vf, over ? look.accText() : T.text, juce::Justification::centredRight);
            }
        }

        //--- Maus --------------------------------------------------------------------------
        void mouseMove (const juce::MouseEvent& e) override
        {
            const int s = splitAt (e.position), t = timeAt (e.position);
            if (s != hotSplit || t != hotTime)
            {
                hotSplit = s;
                hotTime = t;
                repaint();
            }
            setMouseCursor (s >= 0 ? juce::MouseCursor::LeftRightResizeCursor
                          : t >= 0 ? juce::MouseCursor::UpDownResizeCursor
                          : onNumbers (e.position) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        }

        void mouseExit (const juce::MouseEvent&) override   { hotSplit = hotTime = -1; repaint(); }

        void mouseDown (const juce::MouseEvent& e) override
        {
            dragSplit = splitAt (e.position);
            dragTime = timeAt (e.position);
            if (dragSplit >= 0)
                splits[(size_t) dragSplit]->begin();
            else if (dragTime >= 0)
            {
                startValue = times[(size_t) dragTime]->value01();
                times[(size_t) dragTime]->begin();
            }
            else if (onNumbers (e.position))
            {
                dsp.resetMeters();
                integrated = LoudnessMeter::silentLufs;
                tpMax = 0.0f;
                repaint();
            }
        }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (dragSplit >= 0)
            {
                // Chip folgt der Maus; Reihenfolge der Trennstellen bleibt erhalten
                float hz = 20.0f * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, (e.position.x - 14.0f) / 642.0f));
                if (dragSplit > 0) hz = juce::jmax (hz, splits[(size_t) dragSplit - 1]->plain() * 1.25f);
                if (dragSplit < 2) hz = juce::jmin (hz, splits[(size_t) dragSplit + 1]->plain() / 1.25f);
                splits[(size_t) dragSplit]->setPlain (hz);
            }
            else if (dragTime >= 0)
                times[(size_t) dragTime]->set01 (startValue + pro::interact::dragDelta ((float) -e.getDistanceFromDragStartY(),
                                                                                        1.0f / pro::interact::dragPerPixel, e.mods.isShiftDown()));
            repaint();
        }

        void mouseUp (const juce::MouseEvent&) override
        {
            if (dragSplit >= 0) splits[(size_t) dragSplit]->end();
            if (dragTime >= 0)  times[(size_t) dragTime]->end();
            dragSplit = dragTime = -1;
            repaint();
        }

        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            if (const int s = splitAt (e.position); s >= 0) splits[(size_t) s]->reset();
            if (const int t = timeAt (e.position); t >= 0)  times[(size_t) t]->reset();
        }

        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
        {
            if (const int t = timeAt (e.position); t >= 0)
                times[(size_t) t]->setOnce01 (times[(size_t) t]->value01() + pro::interact::wheelDelta (w, e.mods.isShiftDown()));
        }

        juce::String getTooltip() override
        {
            const auto p = getMouseXYRelative().toFloat();
            if (splitAt (p) >= 0 || timeAt (p) >= 0)  return pb::tr ("tip.band");
            if (onNumbers (p))                         return pb::tr ("tip.reset");
            if (meterBox().contains (p))               return pb::tr ("tip.noCompliance");
            return {};
        }

        static float modeCaptionW()   { return std::ceil (pro::textWidth (captionFont(), pro::upper (pb::tr ("param.mode")))) + 1.0f; }
        static juce::Font captionFont() { return pro::font (10.5f, pro::Weight::bold, 0.13f); }

    private:
        struct Frame { float gr = 0.0f, up = 0.0f; };
        static constexpr int numFrames = 170, fftOrder = 11, fftSize = 1 << fftOrder;
        static constexpr float C = 122.0f, K = 8.2f;

        static float bx (float hz)   { return 14.0f + std::log (juce::jlimit (20.0f, 20000.0f, hz) / 20.0f) / std::log (1000.0f) * 642.0f; }
        static float sy (float db)   { return juce::jlimit (214.0f, 294.0f, 214.0f + -db / 72.0f * 80.0f); }
        static juce::Font chipFont() { return pro::font (10.0f, pro::Weight::bold, 0.0f, true); }
        static juce::Rectangle<float> meterBox() { return { 670.0f, 40.0f, 276.0f, 254.0f }; }
        static juce::String dash()   { return juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x93")); }

        static juce::String lufsText (float v)
        {
            return v <= -90.0f ? dash() : pro::fmt::realMinus (pro::fmt::number (v, 1));
        }

        static juce::String signedNumber (float v)
        {
            return (v > 0.05f ? "+" : v < -0.05f ? pro::fmt::realMinus ("-") : juce::String()) + pro::fmt::number (std::abs (v), 1);
        }

        const Frame& at (int k) const   { return frames[(size_t) ((write + k) % numFrames)]; }

        void pushFrame (float gr, float up)
        {
            frames[(size_t) write] = { gr, up };
            write = (write + 1) % numFrames;
        }

        int bandEdges (int mode, float* edges) const
        {
            const int bands = mode == (int) MaximizerDsp::Mode::spectral ? MaximizerDsp::numBandsSpectral
                            : mode == (int) MaximizerDsp::Mode::multiband ? MaximizerDsp::numBandsMulti : 0;
            edges[0] = 20.0f;
            for (int k = 1; k < juce::jmax (bands, 4); ++k)
                edges[k] = mode == (int) MaximizerDsp::Mode::spectral ? MaximizerDsp::spectralCrossovers()[(size_t) k - 1]
                                                                      : splits[(size_t) k - 1]->plain();
            edges[juce::jmax (bands, 4)] = 20000.0f;
            return bands;
        }

        juce::Rectangle<float> splitChip (int k) const
        {
            const auto t = splits[(size_t) k]->text();
            const float w = std::ceil (pro::textWidth (chipFont(), t)) + 16.0f;
            return { bx (splits[(size_t) k]->plain()) - w * 0.5f, 214.0f, w, 18.0f };
        }

        std::pair<juce::String, juce::String> timeTexts (int i) const
        {
            return { i % 2 == 0 ? "A" : "R", times[(size_t) i]->text() };
        }

        juce::Rectangle<float> timeChip (int i) const
        {
            float edges[MaximizerDsp::maxBands + 1];
            bandEdges ((int) MaximizerDsp::Mode::multiband, edges);
            const int band = i / 2;
            const float cx = (bx (edges[band]) + bx (edges[band + 1])) * 0.5f;
            const auto [l, v] = timeTexts (i);
            const float w = pro::textWidth (pro::font (10.0f, pro::Weight::regular, 0.0f, true), l)
                            + pro::textWidth (pro::font (10.0f, pro::Weight::bold, 0.0f, true), v) + 3.0f + 12.0f;
            return { cx - w * 0.5f, i % 2 == 0 ? 238.0f : 256.0f, std::ceil (w), 16.0f };
        }

        bool multiband() const   { return currentMode (params) == (int) MaximizerDsp::Mode::multiband; }

        int splitAt (juce::Point<float> p) const
        {
            if (! multiband())
                return -1;
            for (int k = 2; k >= 0; --k)
                if (splitChip (k).expanded (2.0f).contains (p) || (std::abs (p.x - bx (splits[(size_t) k]->plain())) < 4.0f && p.y > 212.0f && p.y < 294.0f))
                    return k;
            return -1;
        }

        int timeAt (juce::Point<float> p) const
        {
            if (! multiband())
                return -1;
            for (int i = 0; i < 8; ++i)
                if (timeChip (i).expanded (1.0f).contains (p))
                    return i;
            return -1;
        }

        static bool onNumbers (juce::Point<float> p)   { return juce::Rectangle<float> (670.0f, 200.0f, 276.0f, 94.0f).contains (p); }

        void pushSpectrum (const MaximizerDsp::SpectrumSample& s)
        {
            spectrumRing[(size_t) ringPos] = s;
            spectrumRing[(size_t) (ringPos + fftSize)] = s;
            ringPos = (ringPos + 1) % fftSize;
        }

        void computeSpectrum (double rate)
        {
            spectrumRate = rate;
            for (int i = 0; i < fftSize; ++i)
                fftData[(size_t) i] = spectrumRing[(size_t) (ringPos + i)].out;
            std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
            window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
            fft.performFrequencyOnlyForwardTransform (fftData.data());
            smoothed.feed ([this] (int b)
            {
                return b == 0 ? -140.0f : juce::Decibels::gainToDecibels (fftData[(size_t) b] * (4.0f / fftSize), -140.0f);
            });
        }

        juce::AudioProcessorValueTreeState& params;
        MaximizerDsp& dsp;
        std::vector<std::unique_ptr<pro::ParamRef>> splits, times;
        std::vector<Frame> frames;
        int write = 0;

        juce::dsp::FFT fft;
        juce::dsp::WindowingFunction<float> window;
        std::vector<MaximizerDsp::SpectrumSample> spectrumRing;
        std::vector<float> fftData;
        pb::smooth::SmoothValues smoothed;
        int ringPos = 0;
        double spectrumRate = 48000.0;

        float outDb = -120.0f, shortTerm = -100.0f, integrated = -100.0f, tpMax = 0.0f;
        float grNow[2] {};
        float bandGr[MaximizerDsp::maxBands] {};
        int hotSplit = -1, hotTime = -1, dragSplit = -1, dragTime = -1;
        float startValue = 0.0f;
        bool frozen = false;
    };

    //==============================================================================
    /** "STYLE" mit Kapsel rechts in der Mode-Zeile: Stil des Modus (Psychoakustisch, Spektral), sonst "—". */
    class StyleButton : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit StyleButton (juce::AudioProcessorValueTreeState& p) : params (p), psy (p, "psystyle"), spec (p, "specstyle")
        {
            setTooltip (pb::tr ("tip.style"));
        }

        pro::ParamRef* active()
        {
            const int m = currentMode (params);
            return m == (int) MaximizerDsp::Mode::psychoacoustic ? &psy : m == (int) MaximizerDsp::Mode::spectral ? &spec : nullptr;
        }

        juce::String valueText()
        {
            auto* p = active();
            return p != nullptr ? p->text() : juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x94"));
        }

        int preferredWidth()
        {
            return (int) std::ceil (Display::modeCaptionW() + 8.0f + buttonW());
        }

        void paint (juce::Graphics& g) override
        {
            const auto& look = pro::lookOf (*this);
            const auto& T = look.tokens();
            const float op = active() != nullptr ? 1.0f : 0.4f;
            const auto cap = pro::upper (pb::tr ("label.style"));
            const float bw = buttonW();
            auto b = getLocalBounds().toFloat();
            const auto btn = b.removeFromRight (bw).withSizeKeepingCentre (bw, 22.0f);
            b.removeFromRight (8.0f);
            pro::drawText (g, cap, b, Display::captionFont(), T.muted.withMultipliedAlpha (op), juce::Justification::centredRight);
            g.setColour (isMouseOver() && active() != nullptr ? T.ctrlHi : T.ctrl);
            g.fillRoundedRectangle (btn, 11.0f);
            g.setColour (T.line2.withMultipliedAlpha (op));
            g.drawRoundedRectangle (btn.reduced (0.5f), 10.5f, 1.0f);
            pro::drawText (g, valueText(), btn, valueFont(), T.text.withMultipliedAlpha (op));
        }

        void mouseEnter (const juce::MouseEvent&) override  { repaint(); }
        void mouseExit (const juce::MouseEvent&) override   { repaint(); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (e.mouseWasClicked())
                if (auto* p = active())
                    showChoices (*this, *p);
        }

    private:
        static juce::Font valueFont()   { return pro::font (11.5f, pro::Weight::bold); }
        float buttonW()                 { return std::ceil (pro::textWidth (valueFont(), valueText())) + 20.0f + 2.0f; }
        juce::AudioProcessorValueTreeState& params;
        pro::ParamRef psy, spec;
    };

    //==============================================================================
    /** Clip Style unter Soft Clip: Beschriftung, darunter ‹ Wert ›. Klick auf den Wert öffnet die Liste. */
    class StepField : public juce::Component,
                      public juce::SettableTooltipClient,
                      private juce::AudioProcessorParameter::Listener,
                      private juce::AsyncUpdater
    {
    public:
        StepField (juce::AudioProcessorValueTreeState& p, const juce::String& id, const juce::String& key) : param (p, id), captionKey (key)
        {
            if (auto* prm = param.get())
                prm->addListener (this);
        }

        ~StepField() override
        {
            if (auto* prm = param.get())
                prm->removeListener (this);
        }

        static constexpr int width = 140, height = 14 + 4 + 22;

        void setTopCentre (int x, int top)   { setBounds (x - width / 2, top, width, height); }

        void paint (juce::Graphics& g) override
        {
            const auto& look = pro::lookOf (*this);
            const auto& T = look.tokens();
            pro::drawText (g, pro::upper (pb::tr (captionKey)), { 0.0f, 0.0f, (float) width, 14.0f },
                           pro::font (9.5f, pro::Weight::bold, 0.14f), T.muted);
            const auto v = valueBox();
            g.setColour (isMouseOver() ? T.ctrlHi : T.ctrl);
            g.fillRoundedRectangle (v, 11.0f);
            g.setColour (T.line2);
            g.drawRoundedRectangle (v.reduced (0.5f), 10.5f, 1.0f);
            pro::drawText (g, param.text(), v, valueFont(), T.text);
            const auto af = pro::font (14.0f, pro::Weight::regular);
            pro::drawText (g, juce::String::charToString ((juce::juce_wchar) 0x2039), arrow (false), af, T.muted);
            pro::drawText (g, juce::String::charToString ((juce::juce_wchar) 0x203a), arrow (true), af, T.muted);
        }

        void mouseEnter (const juce::MouseEvent&) override  { repaint(); }
        void mouseExit (const juce::MouseEvent&) override   { repaint(); }

        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! e.mouseWasClicked())
                return;
            const int n = param.numChoices();
            const int cur = juce::roundToInt (param.plain());
            if (arrow (false).contains (e.position))      param.setOncePlain ((float) ((cur + n - 1) % n));
            else if (arrow (true).contains (e.position))  param.setOncePlain ((float) ((cur + 1) % n));
            else if (valueBox().contains (e.position))    showChoices (*this, param);
        }

    private:
        void parameterValueChanged (int, float) override  { triggerAsyncUpdate(); }
        void parameterGestureChanged (int, bool) override {}
        void handleAsyncUpdate() override                  { repaint(); }

        static juce::Font valueFont()   { return pro::font (11.5f, pro::Weight::bold); }

        juce::Rectangle<float> valueBox() const
        {
            const float w = juce::jmax (70.0f, std::ceil (pro::textWidth (valueFont(), param.text())) + 18.0f + 2.0f);
            return { (float) width * 0.5f - w * 0.5f, 18.0f, w, 22.0f };
        }

        juce::Rectangle<float> arrow (bool right) const
        {
            const auto v = valueBox();
            return right ? juce::Rectangle<float> (v.getRight() + 2.0f, 18.0f, 16.0f, 22.0f)
                         : juce::Rectangle<float> (v.getX() - 18.0f, 18.0f, 16.0f, 22.0f);
        }

        pro::ParamRef param;
        juce::String captionKey;
    };

    //==============================================================================
    /** Zeile unter dem Messkasten: TARGET ‹ −14 LUFS › und LEARN (misst 5 s und setzt den Gain aufs Ziel). */
    class TargetRow : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit TargetRow (juce::AudioProcessorValueTreeState& p) : target (p, "target") {}

        std::function<void()> onLearn;
        juce::String learnText;   // leer = "LEARN"
        bool learning = false;

        void paint (juce::Graphics& g) override
        {
            const auto& look = pro::lookOf (*this);
            const auto& T = look.tokens();
            const auto acc = look.acc();
            pro::drawText (g, pro::upper (pb::tr ("param.target")), { 4.0f, 0.0f, 120.0f, 24.0f }, Display::captionFont(), T.muted,
                           juce::Justification::centredLeft);
            const auto af = pro::font (14.0f, pro::Weight::regular);
            pro::drawText (g, juce::String::charToString ((juce::juce_wchar) 0x2039), arrow (false), af, T.muted);
            pro::drawText (g, juce::String::charToString ((juce::juce_wchar) 0x203a), arrow (true), af, T.muted);
            const auto v = valueBox();
            g.setColour (T.ctrl);
            g.fillRoundedRectangle (v, 12.0f);
            g.setColour (T.line2);
            g.drawRoundedRectangle (v.reduced (0.5f), 11.5f, 1.0f);
            pro::drawText (g, target.text(), v, valueFont(), T.text);

            const auto l = learnBox();
            const bool on = learning;
            if (on)
            {
                g.setColour (look.A (0.14f));
                g.fillRoundedRectangle (l, 12.0f);
            }
            g.setColour (on ? acc : T.line2);
            g.drawRoundedRectangle (l.reduced (0.5f), 11.5f, 1.0f);
            const auto dot = juce::Rectangle<float> (l.getX() + 10.0f, l.getCentreY() - 3.0f, 6.0f, 6.0f);
            if (on)
            {
                g.setColour (acc);
                g.fillEllipse (dot);
            }
            else
            {
                g.setColour (T.faint);
                g.drawEllipse (dot.reduced (0.75f), 1.5f);
            }
            pro::drawText (g, learnCaption(), l.withTrimmedLeft (22.0f).withTrimmedRight (10.0f), learnFont(),
                           on ? (look.dark ? acc : T.text) : T.muted, juce::Justification::centredLeft);
        }

        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! e.mouseWasClicked())
                return;
            const float t = target.plain();
            if (arrow (false).contains (e.position))      target.setOncePlain (juce::jmax (-24.0f, t - 1.0f));
            else if (arrow (true).contains (e.position))  target.setOncePlain (juce::jmin (-6.0f, t + 1.0f));
            else if (learnBox().contains (e.position) && onLearn) onLearn();
            repaint();
        }

        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            if (valueBox().contains (e.position))
                target.reset();
        }

        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
        {
            if (valueBox().contains (e.position))
                target.setOncePlain (juce::jlimit (-24.0f, -6.0f, target.plain() + (w.deltaY > 0 ? 1.0f : -1.0f)));
        }

        juce::String getTooltip() override
        {
            const auto p = getMouseXYRelative().toFloat();
            if (learnBox().contains (p))   return pb::tr ("tip.learn");
            return pb::tr ("tip.target");
        }

    private:
        static juce::Font valueFont()   { return pro::font (12.0f, pro::Weight::bold, 0.0f, true); }
        static juce::Font learnFont()   { return pro::font (10.0f, pro::Weight::bold, 0.14f); }
        juce::String learnCaption() const { return pro::upper (learnText.isNotEmpty() ? learnText : pb::tr ("label.learn")); }

        juce::Rectangle<float> learnBox() const
        {
            const float w = std::ceil (pro::textWidth (learnFont(), learnCaption())) + 32.0f + 2.0f;
            return { (float) getWidth() - 4.0f - w, 0.0f, w, 24.0f };
        }

        juce::Rectangle<float> arrow (bool right) const
        {
            const auto v = valueBox();
            return right ? juce::Rectangle<float> (v.getRight() + 4.0f, 0.0f, 18.0f, 24.0f)
                         : juce::Rectangle<float> (v.getX() - 22.0f, 0.0f, 18.0f, 24.0f);
        }

        juce::Rectangle<float> valueBox() const
        {
            const float w = std::ceil (pro::textWidth (valueFont(), target.text())) + 20.0f + 2.0f;
            return { learnBox().getX() - 10.0f - 18.0f - 4.0f - w, 0.0f, w, 24.0f };
        }

        pro::ParamRef target;
    };

    //==============================================================================
    class Editor : public pro::Editor, private juce::AudioProcessorParameter::Listener
    {
    public:
        Editor (pb::Processor& p, MaximizerDsp& d, const Demo* demo)
            : pro::Editor (p, pro::accentFor ("Maximizer")), proc (p), dsp (d), display (p.params, d),
              modes (p.params, "mode", 22, 9, 11.0f), style (p.params),
              gain (p.params, "gain"),
              output (p.params, "output", 62), character (p.params, "character", 62),
              softClip (p.params, "softclip", 56), transient (p.params, "transient", 56),
              upward (p.params, "upward", 80), indepTrans (p.params, "indeptrans", 80), indepSust (p.params, "indepsust", 80),
              clipStyle (p.params, "clipstyle", "param.clipstyle"),
              link (p.params, "link", "label.link"), truePeak (p.params, "truepeak", "label.truePeak"),
              linkIndep (p.params, "indeplink", "label.linkIndep"), delta (p.params, "delta", "label.delta"),
              targetRow (p.params)
        {
            if (demo != nullptr)
                display.fill (*demo);

            auto& c = content();
            c.addAndMakeVisible (display);
            c.addAndMakeVisible (shade);
            for (juce::Component* comp : std::initializer_list<juce::Component*> {
                     &modes, &style, &targetRow, &gain, &output, &character, &softClip, &transient, &upward, &indepTrans, &indepSust,
                     &clipStyle, &link, &truePeak, &linkIndep, &delta })
                c.addAndMakeVisible (comp);

            gain.setFormatter ([] (float v) { return (v > 0.05f ? "+" : "") + pro::fmt::number (v, 1) + " dB"; });
            upward.setTooltipKey ("tip.upward");
            softClip.setTooltipKey ("tip.softclip");
            clipStyle.setTooltip (pb::tr ("tip.clipstyle"));
            transient.setTooltipKey ("tip.transient");
            indepTrans.setTooltipKey ("tip.indeptrans");
            indepSust.setTooltipKey ("tip.indepsust");
            linkIndep.setTooltipKey ("tip.indeplink");
            delta.setTooltipKey ("tip.delta");
            link.setTooltipKey ("tip.link");
            truePeak.setTooltipKey ("tip.truepeak");

            targetRow.onLearn = [this]
            {
                dsp.startLearning (5.0);
                targetRow.learning = true;
                targetRow.learnText = pb::tr ("label.measuringPct", 0);
                targetRow.repaint();
            };

            if (auto* g = proc.params.getParameter ("gain"))
                g->addListener (this);
            lastGain = proc.param ("gain");

            layoutContent();
            tick();
            clock = std::make_unique<pb::smooth::FrameClock> (display, [this] (double dt) { display.advance (dt); });
        }

        ~Editor() override
        {
            if (auto* g = proc.params.getParameter ("gain"))
                g->removeListener (this);
        }

    protected:
        void layoutContent() override
        {
            // Konsole: 192 hoch am unteren Rand des Inhalts (Oberkante 328), Maße aus Maximizer.dc.html
            constexpr int top = contentH - 192;
            display.setBounds (0, 0, designW, top);
            shade.setBounds (0, top, designW, 192);

            const int mx = 14 + (int) Display::modeCaptionW() + 8;
            modes.setBounds (mx, 8, modes.preferredSize().x, 22);
            const int sw = style.preferredWidth();
            style.setBounds (designW - 14 - sw, 8, sw, 22);
            targetRow.setBounds (670, 300, 276, 24);

            gain.setTopCentre (92, top + 2);
            output.setTopCentre (216, top + 58 - (62 + 12) / 2);
            character.setTopCentre (332, top + 58 - (62 + 12) / 2);
            softClip.setTopCentre (452, top + 58 - (56 + 12) / 2);
            transient.setTopCentre (566, top + 58 - (56 + 12) / 2);
            upward.setTopCentre (216, top + 124);
            indepTrans.setTopCentre (566, top + 124);
            indepSust.setTopCentre (676, top + 124);
            clipStyle.setTopCentre (452, top + 128);
            link.setTopCentre (216, top - 4);
            truePeak.setTopCentre (866, top + 36);
            linkIndep.setTopCentre (676, top + 74);
            delta.setTopCentre (866, top + 76);
        }

        void tick() override
        {
            linkGainToOutput();
            display.update();
            updateLearn();

            const int mode = currentMode (proc.params);
            if (mode != lastMode)
            {
                lastMode = mode;
                static const char* const infoKeys[] = { "info.mode0", "info.mode1", "info.mode2", "info.mode3", "info.mode4", "info.mode5" };
                setHintKey (infoKeys[mode]);
                style.repaint();
            }
            const int sw = style.preferredWidth();
            if (sw != style.getWidth())
                style.setBounds (designW - 14 - sw, 8, sw, 22);
            indepSust.setActive (proc.param ("indeplink") < 0.5f);
            gain.setActivityDb (display.recentPeakGr());
            display.repaint();
            targetRow.repaint();
        }

    private:
        //--- Link: Gain in einer Geste gezogen -> Output um denselben Betrag in die Gegenrichtung ------------------
        void parameterValueChanged (int, float) override {}
        void parameterGestureChanged (int, bool starting) override
        {
            if (starting) gainGesture.store (true);
            else { gainGesture.store (false); gesturePending.store (true); }
        }

        void linkGainToOutput()
        {
            const float g = proc.param ("gain");
            const bool dragging = gainGesture.load() || gesturePending.exchange (false);
            if (proc.param ("link") > 0.5f && dragging && std::abs (g - lastGain) > 1.0e-4f)
                if (auto* out = proc.params.getParameter ("output"))
                {
                    const float next = juce::jlimit (-20.0f, 0.0f, proc.param ("output") - (g - lastGain));
                    out->beginChangeGesture();
                    out->setValueNotifyingHost (out->convertTo0to1 (next));
                    out->endChangeGesture();
                }
            lastGain = g;
        }

        void updateLearn()
        {
            switch (dsp.learnState.load())
            {
                case MaximizerDsp::learnMeasuring:
                    targetRow.learning = true;
                    targetRow.learnText = pb::tr ("label.measuringPct", juce::roundToInt (dsp.learnProgress.load() * 100.0f));
                    break;
                case MaximizerDsp::learnDone:
                    dsp.learnState.store (MaximizerDsp::learnIdle);
                    if (auto* prm = proc.params.getParameter ("gain"))
                    {
                        const float g = MaximizerDsp::gainForTarget (dsp.learnedLufs.load(), proc.param ("target"));
                        prm->beginChangeGesture();
                        prm->setValueNotifyingHost (prm->convertTo0to1 (g));
                        prm->endChangeGesture();
                        lastGain = proc.param ("gain");   // Lernen ist keine Link-Geste
                        gesturePending.store (false);
                    }
                    targetRow.learning = false;
                    targetRow.learnText = {};
                    break;
                case MaximizerDsp::learnFailed:
                    dsp.learnState.store (MaximizerDsp::learnIdle);
                    targetRow.learning = false;
                    targetRow.learnText = pb::tr ("label.tooQuiet");
                    failTicks = 90;
                    break;
                default:
                    if (failTicks > 0 && --failTicks == 0)
                        targetRow.learnText = {};
                    break;
            }
        }

        pb::Processor& proc;
        MaximizerDsp& dsp;
        Display display;
        pro::ConsoleShade shade;
        pro::Pills modes;
        StyleButton style;
        pro::RingKnob gain;
        pro::Knob output, character, softClip, transient;
        pro::ArcSlider upward, indepTrans, indepSust;
        StepField clipStyle;
        pro::GlowTag link, truePeak, linkIndep, delta;
        TargetRow targetRow;

        std::atomic<bool> gainGesture { false }, gesturePending { false };
        float lastGain = 0.0f;
        int lastMode = -1, failTicks = 0;
        std::unique_ptr<pb::smooth::FrameClock> clock;   // zuletzt: wird zuerst gelöscht
    };
}
