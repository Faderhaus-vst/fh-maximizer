#pragma once

/*
    Designschema „Alu“ Version 2: Farb-Tokens und Maße (Quelle: DESIGN-SCHEMA-ALU.md, freigegeben 25.11.2026,
    pb-alu-v2/pb-alu/kit/PbAluTheme.h).
    Hell = Silber-Alu, Dunkel = Graphit-Alu. Gleiche Struktur, nur andere Werte - Formen nie per if (dark).

    Standard-Look aller Plugins ohne eigenes Design (PB Kit) und künftig auch der Apps (Vst Host, Audio Splitter)
    und Vocal-Plugins. Der bisherige ds::LookAndFeel bleibt daneben unverändert (Faderhaus-App).

    Zeichnen: ds::AluLookAndFeel und die Helfer in ds::alu (AluLookAndFeel.h).
*/

#include <juce_graphics/juce_graphics.h>

namespace ds
{
struct AluTheme
{
    // Platte
    juce::Colour plateTop, plateBottom, plateSheen;
    float        brushAmount = 0.0f;
    juce::Colour edgeHi, edgeLo, seamHi, seamLo;

    // Text auf Alu
    juce::Colour textTitle, textLabel, textDisabled;
    juce::Colour engrave;  float engraveDy = 0.0f;     // Gravur: Farbe und Versatz (+1 hell, -1 dunkel)

    // Erhaben
    juce::Colour raisedTop, raisedBottom, raisedHoverTop, raisedHoverBottom;
    juce::Colour pressedTop, pressedBottom, raisedBorder, drop;

    // Kappe
    juce::Colour capRimTop, capRimBottom, capA, capB, capC, pointer, pointerShadow;

    // Mulde
    juce::Colour wellTop, wellBottom, wellBevel, wellInner;

    // Display-Inhalt (in beiden Modi gleich, weil die Mulde immer dunkel ist)
    juce::Colour readout    { 0xFFDDE2E7 };
    juce::Colour scale      { 0xFF78808A };
    juce::Colour grid       { juce::Colours::white.withAlpha (0.065f) };
    juce::Colour gridStrong { juce::Colours::white.withAlpha (0.12f) };
    juce::Colour track      { juce::Colours::white.withAlpha (0.07f) };
    juce::Colour ledOff     { 0xFF24272B };
    juce::Colour meterLow   { 0xFF4CC98A }, meterMid { 0xFFF2C94C }, meterHigh { 0xFFFF5B4F };
    juce::Colour negative   { 0xFFFF5B4F };
    juce::Colour reference  { juce::Colours::white.withAlpha (0.08f) };    // Eingangssignal/Referenz im Display
    juce::Colour cellFill   { juce::Colours::white.withAlpha (0.025f) };   // Schaltfläche im Display (Rand gridStrong)
    juce::Colour cellFillOn { juce::Colours::white.withAlpha (0.06f) };    // aktive Schaltfläche (Rand 1,5 px pc)
    juce::Colour glass      { juce::Colours::white.withAlpha (0.045f) };   // Glasreflex oben in der Mulde

    // v2 (Schema §6.7-6.11, 7g): Kerben, Dry-Bogen, Klaviatur und Intervall-Punkte - in beiden Modi gleich
    juce::Colour notch      { 0xFF050607 };                                 // Gain-Kerben in der Nut (über dem Bogen)
    juce::Colour dryArc     { juce::Colour (0xFFDDE2E7).withAlpha (0.5f) }; // Mix: Dry-Bogen (readout 50 %)
    juce::Colour dotOff     { 0xFF30343A };                                 // Intervall-Punkt aus (Akkord-Leiste)
    juce::Colour keyWhiteTop { 0xFFF6F4EE }, keyWhiteBottom { 0xFFD9D6CC }, keyWhiteText { 0xFF4A4E55 };   // Elfenbein
    juce::Colour keyBlackTop { 0xFF2B2E33 }, keyBlackBottom { 0xFF15171A };                               // Graphit
    juce::Colour keyOnText  { 0xFF111111 };                                 // Notenname auf leuchtender Taste
    juce::Colour needle     { juce::Colours::white };                       // VU-Nadel

    // Datenfarben in Anzeigen (7c, 7e) - nur auf dunklem Grund
    juce::Colour dataVocal  { 0xFFF5A524 }, dataBass { 0xFF8C93FF }, dataDrums { 0xFFF0545C }, dataOther { 0xFF9AA1AA };
    juce::Colour dataOwn    { 0xFFE2B33C };   // Match EQ: eigenes Signal (Gold)
    juce::Colour dataKick   { 0xFFE4E7EB }, data808 { 0xFFC9A866 };   // Kick Duck

    // Weiche helle Variante (7d, Hummingbird): Rinne der Umschalter
    juce::Colour softRail;

    bool dark = false;

    static const AluTheme& get (bool isDark)
    {
        static const AluTheme light = makeLight(), darkTheme = makeDark();
        return isDark ? darkTheme : light;
    }

    /** Fallback-Plugin-Farbe für alle ohne eigene Farbe (EQ, Filter, Gain, Utility ...). */
    static juce::Colour aluIndigo() { return juce::Colour (0xFF8C93FF); }

private:
    static juce::Colour a (juce::uint32 rgb, float alpha) { return juce::Colour (0xFF000000 | rgb).withAlpha (alpha); }

    static AluTheme makeLight()
    {
        AluTheme t;
        t.dark = false;
        t.plateTop = juce::Colour (0xFFEDEFF2);  t.plateBottom = juce::Colour (0xFFC6CAD0);
        t.plateSheen = a (0xFFFFFF, 0.45f);      t.brushAmount = 0.30f;
        t.edgeHi = a (0xFFFFFF, 0.95f);          t.edgeLo = a (0x282D37, 0.30f);
        t.seamHi = a (0xFFFFFF, 0.85f);          t.seamLo = a (0x282D37, 0.22f);
        t.textTitle = juce::Colour (0xFF25282C); t.textLabel = juce::Colour (0xFF50555C); t.textDisabled = juce::Colour (0xFF9EA3AA);
        t.engrave = a (0xFFFFFF, 0.80f);         t.engraveDy = 1.0f;
        t.raisedTop = juce::Colour (0xFFF8F9FB);      t.raisedBottom = juce::Colour (0xFFCDD1D7);
        t.raisedHoverTop = juce::Colour (0xFFFFFFFF); t.raisedHoverBottom = juce::Colour (0xFFD6DAE0);
        t.pressedTop = juce::Colour (0xFFBFC4CA);     t.pressedBottom = juce::Colour (0xFFDADDE2);
        t.raisedBorder = a (0x282D37, 0.28f);         t.drop = a (0x1E232D, 0.35f);
        t.capRimTop = juce::Colour (0xFFFFFFFF); t.capRimBottom = juce::Colour (0xFF9DA2A9);
        t.capA = juce::Colour (0xFFF3F4F6);      t.capB = juce::Colour (0xFFC3C7CD); t.capC = juce::Colour (0xFFFBFBFC);
        t.pointer = juce::Colour (0xFF2A2D31);   t.pointerShadow = a (0xFFFFFF, 0.70f);
        t.wellTop = juce::Colour (0xFF101215);   t.wellBottom = juce::Colour (0xFF1B1E22);
        t.wellBevel = a (0xFFFFFF, 0.90f);       t.wellInner = a (0x000000, 0.85f);
        t.softRail = a (0x282D37, 0.07f);
        return t;
    }

    static AluTheme makeDark()
    {
        AluTheme t;
        t.dark = true;
        t.plateTop = juce::Colour (0xFF44474C);  t.plateBottom = juce::Colour (0xFF2B2D31);
        t.plateSheen = a (0xFFFFFF, 0.05f);      t.brushAmount = 0.22f;
        t.edgeHi = a (0xFFFFFF, 0.14f);          t.edgeLo = a (0x000000, 0.55f);
        t.seamHi = a (0xFFFFFF, 0.08f);          t.seamLo = a (0x000000, 0.45f);
        t.textTitle = juce::Colour (0xFFE6E8EB); t.textLabel = juce::Colour (0xFFA3A8AF); t.textDisabled = juce::Colour (0xFF6A6F76);
        t.engrave = a (0x000000, 0.60f);         t.engraveDy = -1.0f;
        t.raisedTop = juce::Colour (0xFF55585E);      t.raisedBottom = juce::Colour (0xFF34363A);
        t.raisedHoverTop = juce::Colour (0xFF5E6268); t.raisedHoverBottom = juce::Colour (0xFF3A3C41);
        t.pressedTop = juce::Colour (0xFF2C2E32);     t.pressedBottom = juce::Colour (0xFF3A3D42);
        t.raisedBorder = a (0x000000, 0.55f);         t.drop = a (0x000000, 0.55f);
        t.capRimTop = juce::Colour (0xFF6E7279); t.capRimBottom = juce::Colour (0xFF26282B);
        t.capA = juce::Colour (0xFF5C6066);      t.capB = juce::Colour (0xFF3B3E43); t.capC = juce::Colour (0xFF686C73);
        t.pointer = juce::Colour (0xFFE6E8EB);   t.pointerShadow = a (0x000000, 0.60f);
        t.wellTop = juce::Colour (0xFF08090A);   t.wellBottom = juce::Colour (0xFF121417);
        t.wellBevel = a (0xFFFFFF, 0.10f);       t.wellInner = a (0x000000, 0.85f);
        t.softRail = a (0x000000, 0.18f);
        return t;
    }
};

/** Maße aus Abschnitt 6 (logische Pixel). */
namespace aluMetrics
{
    constexpr int   margin = 16, headerH = 48, seamH = 2, displayGapTop = 12, displayGapBottom = 8;
    constexpr int   rowH = 118, colW = 112, colPad = 4, labelH = 18;
    constexpr int   knobGroove = 64, knobCap = 46, knobFaceInset = 3, readoutGap = 4;
    constexpr float arcRadius = 28.0f, arcWidth = 4.0f;
    constexpr float rotaryStart = juce::MathConstants<float>::pi * 1.2f;  // -144° ab 12 Uhr
    constexpr float rotaryEnd   = juce::MathConstants<float>::pi * 2.8f;  // +144°
    constexpr float pointerFrom = 4.0f, pointerTo = 19.0f, pointerW = 2.0f;
    constexpr int   readoutW = 84, readoutH = 20, readoutRadius = 4;
    constexpr int   comboH = 30, comboMinW = 84, comboRadius = 6, menuRowH = 26;
    constexpr int   toggleH = 28, ledSize = 7, togglePadL = 10, togglePadR = 14, toggleLedGap = 8, toggleMargin = 6;
    constexpr int   bypassSize = 32, latencyW = 120, latencyReadoutW = 52, latencyReadoutH = 20, headerGap = 12;
    constexpr float displayRadius = 8.0f, menuRadius = 8.0f, tagW = 4.0f, tagH = 20.0f;

    // v2: Kopf (§6.1, 6.9, 6.12)
    constexpr int   headGap = 8, presetArrowW = 22, presetH = 26, presetRadius = 5, presetMenuW = 240, latencyLabelGap = 6;
    constexpr int   compactLatencyBelow = 700;                     // darunter nur die Mulde ohne „LATENZ“
    inline int presetFieldW (int windowW) { return windowW >= 800 ? 220 : windowW >= 600 ? 170 : 116; }

    // v2: Reglerzeile (§6.1, 6.4, 6.7, 6.8)
    constexpr int   colMinW = 92, rowGap = 10, seamInset = 32, mixSeamW = 16, mixSeamInset = 10, groupPad = 5, groupExtra = 10;
    constexpr int   keyCap = 26, keyRadius = 5, keyBlock = 70, keyMinW = 64;                    // Taster C
    constexpr int   flatKeyH = 26, syncKeyH = 18;                                                // flache LED-Taste, Sync-Taste
    constexpr int   faderColW = 68, faderSlotW = 6, faderCapW = 26, faderCapH = 14, faderReadoutW = 60, faderTicksW = 14;
    constexpr int   miniHeadH = 16, miniTrackH = 16, miniGap = 10, miniTop = 8, miniCapW = 12, miniInset = 5;
    constexpr int   switchSlotW = 12, switchRowH = 17, switchLeverW = 18, switchLeverH = 13, switchGap = 8;
    constexpr int   padKey = 30, padGap = 4, padInset = 5, padRadius = 8, padKeyRadius = 4;
    constexpr int   stepperArrowW = 18, stepperH = 26, stepperCompactBelow = 96;
    constexpr int   pickerColW = 128, pickerW = 118, pickerH = 60, pickerRadius = 9;
    constexpr float rastDotR = 30.0f, rastDot = 1.6f, rastDotOn = 2.6f;
    constexpr float disabledAlpha = 0.45f;
}
}
