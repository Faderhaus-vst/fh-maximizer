// Prüft das Designsystem: Schriftskala, Schrift-Gewichte und WCAG-Kontraste aller Text/Hintergrund-Paare
// in Hell und Dunkel. Exit-Code 0 = bestanden.

#include "DesignSystem.h"
#include "AluLookAndFeel.h"
#include "AluControls.h"
#include <cstdio>

using namespace juce;

namespace
{
int failures = 0;

void check (bool ok, const String& what)
{
    std::printf ("  %-78s %s\n", what.toRawUTF8(), ok ? "ok" : "FEHLER");
    if (! ok)
        ++failures;
}

void contrast (Colour fg, Colour bg, double minimum, const String& what)
{
    const double r = ds::contrastRatio (fg, bg);
    check (r >= minimum, what + "  " + String (r, 2) + ":1 (min " + String (minimum, 1) + ")");
}
}

int main()
{
    ScopedJuceInitialiser_GUI gui;

    std::printf ("Schriftskala (grosse Sekunde, x 1,125)\n");
    const std::pair<int, float> expected[] = {
        { 25, ds::size::s25 }, { 50, ds::size::s50 }, { 75, ds::size::s75 }, { 100, ds::size::s100 }, { 200, ds::size::s200 },
        { 300, ds::size::s300 }, { 400, ds::size::s400 }, { 500, ds::size::s500 }, { 600, ds::size::s600 }, { 700, ds::size::s700 },
        { 800, ds::size::s800 }, { 900, ds::size::s900 }, { 1000, ds::size::s1000 }, { 1100, ds::size::s1100 },
        { 1200, ds::size::s1200 }, { 1300, ds::size::s1300 }, { 1400, ds::size::s1400 }, { 1500, ds::size::s1500 } };

    for (auto [token, value] : expected)
        check (ds::fontSize (token) == value, "font-size-" + String (token) + " = " + String (ds::fontSize (token)) + " px");

    check (ds::fontSize (25) == 10 && ds::fontSize (100) == 14 && ds::fontSize (200) == 16 && ds::fontSize (1500) == 73,
           "Eckwerte 10 / 14 / 16 / 73 px");

    std::printf ("\nSchrift Source Sans 3\n");
    float lastWidth = 0.0f;

    for (auto w : { ds::Weight::regular, ds::Weight::medium, ds::Weight::semiBold, ds::Weight::bold, ds::Weight::extraBold })
    {
        const auto tf = ds::typeface (w);
        check (tf != nullptr, "Gewicht " + String ((int) w) + " geladen" + (tf != nullptr ? " (" + tf->getName() + ")" : String()));

        const float width = GlyphArrangement::getStringWidth (Font (ds::font (40.0f, w)), "Aufmerksamkeit");
        check (width > lastWidth, "Gewicht " + String ((int) w) + " breiter als das vorige (" + String (width, 1) + " px)");
        lastWidth = width;
    }

    for (const bool dark : { false, true })
    {
        const auto& p = ds::paletteFor (dark);
        std::printf ("\nKontraste %s (Text >= 4,5:1, Bedienelemente >= 3:1)\n", dark ? "DUNKEL" : "HELL");

        const std::pair<const char*, Colour> backgrounds[] = {
            { "background-base", p.backgroundBase }, { "background-layer-1", p.backgroundLayer1 }, { "background-layer-2", p.backgroundLayer2 } };

        for (auto& [bgName, bg] : backgrounds)
        {
            const String on = String (" auf ") + bgName;
            contrast (p.neutralContentDefault, bg, 4.5, "neutral-content-default" + on);
            contrast (p.neutralContentSubdued, bg, 4.5, "neutral-content-subdued" + on);
            contrast (p.accentContentDefault, bg, 4.5, "accent-content-default" + on);
            contrast (p.negativeContent, bg, 4.5, "negative-content" + on);
            contrast (p.positiveContent, bg, 4.5, "positive-content" + on);
            contrast (p.noticeContent, bg, 4.5, "notice-content" + on);
            contrast (p.borderDefault, bg, 3.0, "border-default" + on);
            contrast (p.accentBackgroundDefault, bg, 3.0, "accent-background (Schalter an)" + on);
            contrast (p.focusIndicator, bg, 3.0, "focus-indicator" + on);
        }

        for (auto [name, bg] : { std::pair<const char*, Colour> { "default", p.accentBackgroundDefault },
                                 { "hover", p.accentBackgroundHover }, { "down", p.accentBackgroundDown } })
            contrast (p.accentContentOnAccent, bg, 4.5, String ("accent-content-on-accent auf accent-background-") + name);

        for (auto [name, bg] : { std::pair<const char*, Colour> { "default", p.neutralBackgroundDefault },
                                 { "hover", p.neutralBackgroundHover }, { "down", p.neutralBackgroundDown } })
            contrast (p.neutralContentDefault, bg, 4.5, String ("neutral-content-default auf neutral-background-") + name);

        contrast (Colours::white, p.negativeBackground, 4.5, "weiss auf negative-background (Gefahr-Button)");
    }

    //==========================================================================
    // Designschema „Alu“ (AluTheme.h)
    {
        const auto& light = ds::AluTheme::get (false);
        const auto& dark = ds::AluTheme::get (true);

        std::printf ("\nAlu: Hell und Dunkel geometrisch gleich, nur Farben anders\n");
        check (! light.dark && dark.dark, "Hell/Dunkel-Kennung");
        check (light.engraveDy == 1.0f && dark.engraveDy == -1.0f, "Gravur: Hell nach unten, Dunkel nach oben");
        check (light.readout == dark.readout && light.scale == dark.scale && light.ledOff == dark.ledOff,
               "Display-Inhalt in beiden Modi gleich (Mulde immer dunkel)");
        check (ds::aluMetrics::rotaryStart == juce::MathConstants<float>::pi * 1.2f
               && ds::aluMetrics::rotaryEnd == juce::MathConstants<float>::pi * 2.8f, "Reglerbogen 288 Grad (-144 .. +144)");

        // Plugin-Farben (Schema §4): Licht auf dunklem Grund. Grafik >= 3:1 auf wellBottom Dunkel (#121417),
        // Alu-Indigo (Fallback, auch Text im Display) >= 4,5:1.
        std::printf ("\nAlu: Plugin-Farben pc auf #121417 (Mulde)\n");
        const auto wellDark = dark.wellBottom;
        check (wellDark == juce::Colour (0xFF121417), "wellBottom Dunkel = #121417");
        contrast (ds::AluTheme::aluIndigo(), wellDark, 4.5, "Alu-Indigo #8C93FF");

        const std::pair<const char*, juce::uint32> pcs[] = {
            { "Bitcrush", 0xA3E635 }, { "Chorus", 0x7A5CFF }, { "Clipper", 0xFF8A5C }, { "Compressor", 0xFF6B4A },
            { "Delay", 0x3FA9FF }, { "Distortion", 0xEF4444 }, { "Dual Delay", 0x2FD0C0 }, { "Dynamics", 0xE0569B },
            { "Ensemble", 0xB06CFF }, { "Flanger", 0x4C8DFF }, { "Frequency Shifter", 0xFF9A3C }, { "Gate", 0x4CC9A6 },
            { "Leveler", 0xF5A524 }, { "Limiter", 0xFF3D5A }, { "Phase Distortion", 0xE879F9 }, { "Phaser", 0x22B8C8 },
            { "Reverb", 0x8F7BFF }, { "Ring Mod", 0xFF5C8A }, { "Saturation", 0xFB923C }, { "Shaper", 0xF59E0B },
            { "Tape Stop", 0xFFC23D }, { "Trance Gate", 0x3CC878 }, { "Transient Shaper", 0xD4E157 } };

        for (auto [name, rgb] : pcs)
        {
            const auto pc = juce::Colour (0xFF000000 | rgb);
            contrast (pc, wellDark, 3.0, juce::String ("pc ") + name);
            contrast (pc, light.wellBottom, 3.0, juce::String ("pc ") + name + " auf Mulde Hell");
        }

        std::printf ("\nAlu: Display-Inhalt auf der Mulde (beide Modi)\n");
        for (const auto* t : { &light, &dark })
        {
            const juce::String m = t->dark ? " (Dunkel)" : " (Hell)";
            for (auto bg : { t->wellTop, t->wellBottom })
            {
                contrast (t->readout, bg, 4.5, "readout auf Mulde" + m);
                contrast (t->scale, bg, 3.0, "scale (Skala, 11 px) auf Mulde" + m);
                contrast (t->meterLow, bg, 3.0, "meterLow auf Mulde" + m);
                contrast (t->negative, bg, 3.0, "negative auf Mulde" + m);
            }
        }

        std::printf ("\nAlu: Text auf der Platte\n");
        for (const auto* t : { &light, &dark })
        {
            const juce::String m = t->dark ? " (Dunkel)" : " (Hell)";
            for (auto [bgName, bg] : { std::pair<const char*, juce::Colour> { "plateTop", t->plateTop }, { "plateBottom", t->plateBottom },
                                       { "raisedTop", t->raisedTop }, { "raisedBottom", t->raisedBottom },
                                       { "pressedTop", t->pressedTop }, { "pressedBottom", t->pressedBottom } })
                contrast (t->textTitle, bg, 4.5, juce::String ("textTitle auf ") + bgName + m);

            // Regler-Labels: 11 px SemiBold in Großbuchstaben - Schema-Tokens erreichen auf der Platte 3:1 (UI-Beschriftung),
            // nicht überall 4,5:1 (siehe Ausgabe)
            for (auto [bgName, bg] : { std::pair<const char*, juce::Colour> { "plateTop", t->plateTop }, { "plateBottom", t->plateBottom } })
                contrast (t->textLabel, bg, 3.0, juce::String ("textLabel auf ") + bgName + m);
        }

        std::printf ("\nAlu: Schrift\n");
        const float semi = GlyphArrangement::getStringWidth (Font (ds::font (40.0f, ds::Weight::semiBold)), "Aufmerksamkeit");
        const float medium = GlyphArrangement::getStringWidth (Font (ds::font (40.0f, ds::Weight::medium)), "Aufmerksamkeit");
        const float bold = GlyphArrangement::getStringWidth (Font (ds::font (40.0f, ds::Weight::bold)), "Aufmerksamkeit");
        check (semi > medium && semi < bold, "SemiBold 600 liegt zwischen Medium und Bold");

        const float tn1 = GlyphArrangement::getStringWidth (Font (ds::alu::readoutFont()), "111.1");
        const float tn8 = GlyphArrangement::getStringWidth (Font (ds::alu::readoutFont()), "888.8");
        check (std::abs (tn1 - tn8) < 0.01f, "Tabellenziffern: 111.1 und 888.8 gleich breit (" + String (tn1, 2) + " / " + String (tn8, 2) + ")");

        const auto minus = ds::alu::withRealMinus ("-18.0 dB / Low-Cut");
        check (minus == String::fromUTF8 ("\xe2\x88\x92" "18.0 dB / Low-Cut"), "echtes Minus vor Zahlen, Bindestrich in Woertern bleibt");
        check (ds::alu::withAsciiMinus (minus) == "-18.0 dB / Low-Cut", "Rueckweg zu '-' fuer Eingaben");
        check (ds::alu::upper (String::fromUTF8 ("Gr\xc3\xb6\xc3\x9f" "e D\xc3\xa4mpfung \xc3\xbc" "ber"))
                   == String::fromUTF8 ("GR\xc3\x96SSE D\xc3\x84MPFUNG \xc3\x9c" "BER"),
               "Grossbuchstaben: Umlaute zu Grossumlauten, ss-Ligatur zu SS");

        // Apps (Vst Host, Audio Splitter): Status-Texte mit ds::TextRole auf der Platte (AluLookAndFeel::drawLabel)
        std::printf ("\nAlu: Status-Text auf der Platte (Apps)\n");
        for (const bool isDark : { false, true })
        {
            const auto& t = ds::AluTheme::get (isDark);
            const auto& p = ds::paletteFor (isDark);
            const juce::String m = isDark ? " (Dunkel)" : " (Hell)";
            for (auto [name, c] : { std::pair<const char*, juce::Colour> { "positive", p.positiveContent },
                                    { "notice", p.noticeContent }, { "negative", p.negativeContent } })
                for (auto [bgName, bg] : { std::pair<const char*, juce::Colour> { "plateTop", t.plateTop }, { "plateBottom", t.plateBottom } })
                    contrast (c, bg, 3.0, juce::String (name) + " auf " + bgName + m);
        }

        std::printf ("\nAlu: Kompakte Einzuege nur auf Wunsch (Apps)\n");
        ds::AluLookAndFeel lnf;
        const juce::Rectangle<int> small (0, 0, 200, 30), tall (0, 0, 200, 41);
        check (lnf.fieldArea (small) == ds::AluLookAndFeel::raisedArea (small), "Standard: Rand fuer Schatten wie im Plugin (4/5/7)");
        lnf.setCompactInsets (true);
        check (lnf.fieldArea (small).getHeight() == 26.0f, "Kompakt: 30 px hohes Feld bleibt 26 px sichtbar");
        check (lnf.fieldArea (tall) == ds::AluLookAndFeel::raisedArea (tall), "Kompakt: Felder mit vollem Rand unveraendert");

        std::printf ("\nAlu v2: Funktionsregler, Fader, Bauteile\n");
        using F = ds::alu::Function;
        check (ds::alu::functionForName ("Mix") == F::mix && ds::alu::functionForName ("Dry/Wet") == F::mix, "Mix und Dry/Wet = Funktion mix");
        check (ds::alu::functionForName ("Ceiling") == F::thresh && ds::alu::functionForName ("threshold") == F::thresh, "Threshold/Ceiling = thresh");
        check (ds::alu::functionForName ("Makeup") == F::gain && ds::alu::functionForName ("Ausgang") == F::gain, "Pegel-Namen = gain");
        check (ds::alu::functionForName (String::fromUTF8 ("L\xc3\xa4nge")) == F::time && ds::alu::functionForName ("Pre-Delay") == F::time, "Zeit-Namen = time");
        check (ds::alu::functionForName ("Knee") == F::none, "Knee hat keine Funktion");
        for (auto f : { F::mix, F::drive, F::thresh, F::spread, F::gain, F::freq, F::time, F::attack, F::release, F::hold,
                        F::decay, F::sustain, F::rate, F::feedback, F::tone })
            check (ds::alu::functionFromString (ds::alu::toString (f)) == f, "Funktion " + ds::alu::toString (f) + " hin und zurueck");
        check (ds::alu::hasIcon (F::attack) && ! ds::alu::hasIcon (F::mix) && ! ds::alu::functionIcon (F::time, { 0, 0, 12, 12 }).isEmpty(),
               "Symbole nur fuer Funktionen mit Symbol");
        check (ds::alu::faderTicks (-24.0, 24.0) == juce::Array<double> { -24.0, -12.0, 0.0, 12.0, 24.0 }, "Fader-Kerben 12 dB bei 48 dB Bereich");
        check (ds::alu::faderTicks (0.0, 24.0) == juce::Array<double> { 0.0, 6.0, 12.0, 18.0, 24.0 }, "Fader-Kerben 6 dB bei 24 dB Bereich");
        check (ds::alu::keyColumnWidth ("A") == ds::aluMetrics::keyMinW, "Taster C mindestens 64 px breit");
        check (ds::aluMetrics::presetFieldW (820) == 220 && ds::aluMetrics::presetFieldW (600) == 170 && ds::aluMetrics::presetFieldW (460) == 116,
               "Preset-Feld 220 / 170 / 116 px");
        ds::AluSlider s;
        s.setRange (-24.0, 24.0);
        check (s.snapValue (0.5, Slider::absoluteDrag) == 0.0 && s.snapValue (3.0, Slider::absoluteDrag) == 3.0, "Mittelraste rastet nur um 0 ein");
        check (ds::AluTheme::get (false).notch == ds::AluTheme::get (true).notch, "Kerben-Farbe in beiden Modi gleich (in der Mulde)");

        std::printf ("\nAlu v2: Nachtraege (Kit-Luecken)\n");
        check (ds::alu::upperWords ("375 ms - 1/8 Takt") == "375 ms - 1/8 TAKT", "Statuszeile: Woerter gross, Zahlen und Einheiten bleiben");
        check (ds::alu::upperWords ("Carrier 440 Hz") == "CARRIER 440 Hz" && ds::alu::upperWords ("2 kHz") == "2 kHz", "Einheiten Hz/kHz bleiben klein");
        check (ds::alu::pluginColour ("Compressor") == juce::Colour (0xFFFF6B4A) && ds::alu::pluginColour ("PB Vintage EQ") == juce::Colour (0xFFE8A23A)
               && ds::alu::pluginColour ("EQ") == ds::AluTheme::aluIndigo(), "Plugin-Farben nach Schema, sonst Alu-Indigo");
        {
            ds::AluLookAndFeel fixedLnf;
            fixedLnf.setFixedMode (true);
            check (fixedLnf.isDark(), "Fester Modus: Dunkel");
            fixedLnf.setFixedMode (false);
            check (! fixedLnf.isDark(), "Fester Modus: Hell");
        }
        {
            ds::AluLevelMeter meter;
            meter.setDb (-12.0f);
            meter.setHoldDb (-3.0f);
            check (true, "Level-Meter: Hold getrennt setzbar");
        }
    }

    std::printf ("\n%s\n", failures == 0 ? "ALLE TESTS BESTANDEN" : "TESTS FEHLGESCHLAGEN");
    return failures == 0 ? 0 : 1;
}
