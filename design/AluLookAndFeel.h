#pragma once

/*
    Designschema „Alu“: gebürstete Aluminium-Frontplatte (Hell = Silber, Dunkel = Graphit).
    Verbindlich: DESIGN-SCHEMA-ALU.md (PB Inspect\design-ergebnisse\PB Alu (Standard)\pb-alu).

    Unabhängig vom PB Kit - auch für normale Apps (Vst Host, Audio Splitter) und die Vocal-Plugins:

        ds::AluLookAndFeel lnf;                    // App: setDefaultLookAndFeel, Plugin: im Editor setLookAndFeel
        lnf.setPluginColour (ds::AluTheme::aluIndigo());   // Farbe "pc": Bögen, LEDs, Fokus, Kennstreifen
        lnf.onThemeChanged = [this] { repaint(); };

        void paint (Graphics& g) override
        {
            lnf.drawPlate (g, getLocalBounds());                         // Platte, gecacht
            ds::alu::drawSeam (g, 48.0f, 0.0f, (float) getWidth(), lnf.theme());
            ds::alu::drawWell (g, area, 8.0f, lnf.theme());              // dunkle Mulde für Anzeigen
            ds::alu::drawEngraved (g, "Titel", r, Justification::centredLeft, lnf.theme().textTitle, lnf.theme());
        }

    Standard-Controls bekommen den Look über das LookAndFeel:
        Slider (Rotary)  -> Nut + Bogen in pc + Kappe aus gedrehtem Metall, Werteanzeige als Mulde
        ComboBox         -> erhabenes Auswahlfeld, Menü als erhabenes Panel mit LED vor der gewählten Zeile
        ToggleButton     -> LED-Taster (Pille, Text in Großbuchstaben auf dem Taster)
        TextButton       -> erhabene Taste
        Label            -> ds::alu::setCaption (label) = Regler-Label (11 px, Großbuchstaben, Gravur)
        ds::AluPowerButton -> runder Bypass-/Ein-Schalter

    Version 2 (Schema 25.11.2026): Funktionsregler, Fader, Mini-Slider, Taster C, flache LED-Taste, Sync-Taste,
    Wahlschalter, Tastenfeld, Rastregler, Stepper, Auswahl-Knopf und Meter - siehe AluControls.h. Apps ohne diese
    Eigenschaften sehen aus wie bisher.
*/

#include "DesignSystem.h"
#include "AluTheme.h"
#include <optional>

namespace ds
{
namespace alu
{
    //==========================================================================
    // Schrift: Source Sans 3 (Schema §5)

    /** Source Sans 3; tabular = Tabellenziffern (tnum), tracking = Laufweite (0.08 = +8 %). */
    juce::FontOptions font (float sizePx, Weight weight = Weight::regular, bool tabular = false, float tracking = 0.0f);

    /** Gängige Schriften des Schemas. */
    inline juce::FontOptions captionFont()  { return font (11.0f, Weight::semiBold, false, 0.08f); }   // Regler-Label, LATENZ
    inline juce::FontOptions readoutFont()  { return font (13.0f, Weight::medium, true); }            // Werteanzeige
    inline juce::FontOptions scaleFont()    { return font (11.0f, Weight::regular, true); }           // Display-Skala
    inline juce::FontOptions titleFont()    { return font (20.0f, Weight::extraBold, false, 0.005f); } // Plugin-Name

    /** Echtes Minus (U+2212) statt Bindestrich vor Zahlen. */
    juce::String withRealMinus (const juce::String&);

    /** Rückweg für Eingaben: U+2212 wieder zu '-' (für valueFromText). */
    juce::String withAsciiMinus (const juce::String&);

    //==========================================================================
    // Ebenen (Schema §2, Rezepte §8.2)

    enum class State { normal, hover, pressed };

    /** Naht: 1 px seamLo, darunter 1 px seamHi. */
    void drawSeam (juce::Graphics&, float y, float x0, float x1, const AluTheme&);

    /** Mulde: Verlauf, Innenschatten oben, Innenrand, helle Kante darunter. */
    void drawWell (juce::Graphics&, juce::Rectangle<float>, float radius, const AluTheme&);

    /** Mulde in zwei Teilen, damit Anzeigen ihren Inhalt dazwischen zeichnen können:
        Grund (helle Kante darunter + Verlauf) und Overlay (Innenschatten oben + Innenrand). */
    void drawWellBase (juce::Graphics&, juce::Rectangle<float>, float radius, const AluTheme&);
    void drawWellOverlay (juce::Graphics&, juce::Rectangle<float>, float radius, const AluTheme&);

    /** Physische Pixel je logischem Pixel (für gecachte Bilder in voller Schärfe). */
    float pixelScale (juce::Graphics&);

    /** Runde Mulde (Reglernut, LED aus). */
    void drawWellEllipse (juce::Graphics&, juce::Rectangle<float>, const AluTheme&);

    /** Erhabene Fläche (Combo, Taster, Bypass, Menü); pressed = umgekehrtes Licht + Innenschatten. */
    void drawRaised (juce::Graphics&, juce::Rectangle<float>, float radius, const AluTheme&, State);

    /** Glasreflex oben in einer Display-Mulde (weiß 4,5 % -> 0 über die oberen 38 %). */
    void drawGlass (juce::Graphics&, juce::Rectangle<float>, float radius);

    /** Strich mit Glow (Kurven, Bogen, Icons). */
    void strokeGlow (juce::Graphics&, const juce::Path&, juce::Colour, float width, float glowRadius,
                     juce::PathStrokeType::JointStyle = juce::PathStrokeType::curved,
                     juce::PathStrokeType::EndCapStyle = juce::PathStrokeType::rounded);

    /** Fläche mit Glow (Segmente, Kennstreifen, Griffe). */
    void fillGlow (juce::Graphics&, const juce::Path&, juce::Colour, float glowRadius);

    /** LED 7 px: an = Kern weiß nach pc mit Glow 6 / 12 px, aus = kleine Mulde in ledOff. */
    void drawLed (juce::Graphics&, juce::Point<float> centre, bool on, juce::Colour pc, const AluTheme&, float size = 7.0f);

    /** Griff/Punkt im Display: Kreis 10 px, Füllung wellTop, Rand 2 px pc, Glow. */
    void drawHandle (juce::Graphics&, juce::Point<float> centre, juce::Colour pc, const AluTheme&);

    /** Großbuchstaben für Labels und Taster: wie String::toUpperCase, aber ä/ö/ü sicher zu Ä/Ö/Ü und ß zu "SS"
        (toUpperCase verlässt sich auf die C-Laufzeit und lässt Umlaute unter Windows teils klein). */
    juce::String upper (const juce::String&);

    /** Text mit Gravur (zuerst engrave um engraveDy versetzt, dann normal). */
    void drawEngraved (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Justification,
                       juce::Colour, const AluTheme&);

    /** Fokusring: 2 px pc mit 2 px Abstand zur Form. */
    void drawFocusRing (juce::Graphics&, juce::Rectangle<float> shape, float radius, juce::Colour pc);

    /** Power-Symbol (Bypass), 16 px, 1,75 px Strich. */
    juce::Path powerIconPath (juce::Rectangle<float> area);

    /** Pegelmeter (Schema §6.6): Schiene ledOff, Füllung von unten (level 0..1). gainReduction: von oben in pc. */
    void drawMeter (juce::Graphics&, juce::Rectangle<float> bar, float level, const AluTheme&,
                    juce::Colour pc = {}, bool gainReduction = false);

    //==========================================================================
    // Label-Rollen

    inline const juce::Identifier roleProperty { "ds-alu-role" };

    /** Regler-Label/Abschnittstitel: 11 px SemiBold, Großbuchstaben, +8 %, Gravur, textLabel. */
    inline void setCaption (juce::Label& l) { l.getProperties().set (roleProperty, "caption"); l.repaint(); }

    /** Titel auf Alu: textTitle mit Gravur (Schrift des Labels). */
    inline void setTitle (juce::Label& l)   { l.getProperties().set (roleProperty, "title"); l.repaint(); }

    /** Werteanzeige: Mulde 84 x 20, readout, Tabellenziffern. */
    inline void setReadout (juce::Label& l) { l.getProperties().set (roleProperty, "readout"); l.repaint(); }

    /** Text in einer Mulde (Liste, Display), ohne eigene Mulde: readout, subdued = scale. */
    inline void setDisplayText (juce::Label& l, bool subdued = false)
    {
        l.getProperties().set (roleProperty, subdued ? "displayScale" : "display");
        l.repaint();
    }

    /** Schaltfläche in einer Mulde (Schema §6.6): Radius 5, Füllung cellFill, Rand gridStrong, Text readout.
        Hover: cellFillOn und Rand pc. An (Toggle): cellFillOn, Rand 1,5 px pc, Text pc.
        Ein ds::setTone (negative/notice/positive) färbt den Text als Licht. */
    inline const juce::Identifier displayButtonProperty { "ds-alu-display-button" };
    inline void setDisplayButton (juce::Button& b) { b.getProperties().set (displayButtonProperty, true); b.repaint(); }

    /** Control liegt in einer Mulde (Liste/Display): linearer Slider als Schiene track + Bogen pc + Griff
        (Kreis 10 px, Schema §6.6), seine Werteanzeige ohne eigene Mulde. */
    inline const juce::Identifier onWellProperty { "ds-alu-on-well" };
    inline void setOnWell (juce::Component& c) { c.getProperties().set (onWellProperty, true); c.repaint(); }

    /** Einstellungszeile (Apps): kleiner LED-Taster ohne Text links, daneben der Text normal geschrieben
        (für lange Sätze statt eines LED-Tasters in Großbuchstaben). */
    inline const juce::Identifier ledRowProperty { "ds-alu-led-row" };
    inline void setLedRow (juce::Button& b) { b.getProperties().set (ledRowProperty, true); b.repaint(); }

    //==========================================================================
    // Fenster

    /** Fenster mit Alu-Platte: Hintergrund und Windows-Titelleiste in plateTop statt backgroundBase
        (sonst wie ds::makeTitleBarSeamless / ds::themeWindow, folgt Hell/Dunkel). */
    void makeTitleBarSeamless (juce::ResizableWindow&);
    void themeWindow (juce::ResizableWindow&);
}

//==============================================================================
/** LookAndFeel „Alu“. Erbt vom ds::LookAndFeel (der selbst unverändert bleibt).
    Für Apps deckt er auch Textfelder (Mulde), Listen (Mulde, Farben), Fader (Nut + erhabene Fader-Kappe),
    Häkchen (LED), Scrollbalken, Tabs (erhabene Segmente), Dialoge/Tooltips (erhabene Panels), Fortschritt
    (Mulde + pc) und Labels mit ds::TextRole (Alu-Textfarben, Gravur) ab.
    Folgt ds::Theme (Hell/Dunkel nach Windows-App-Modus oder DS_THEME), leert dann die Caches und ruft
    onThemeChanged (vom ds::LookAndFeel geerbt).

    Erhabene Controls (ComboBox, ToggleButton, TextButton, AluPowerButton) zeichnen ihre Fläche um
    raisedInset eingerückt - der Rand ist Platz für Schlagschatten und Fokusring. */
class AluLookAndFeel : public LookAndFeel
{
public:
    AluLookAndFeel();
    ~AluLookAndFeel() override;

    /** Rand um erhabene Flächen (oben, links, unten, rechts) für Schatten und Fokusring. */
    static constexpr int insetTop = 4, insetSide = 5, insetBottom = 7;
    static juce::Rectangle<float> raisedArea (juce::Rectangle<int> componentBounds);

    /** Apps mit fertigen Layouts (und JUCE-Komponenten wie AudioDeviceSelectorComponent) haben Controls von
        22-30 px Höhe ohne Platz für den Rand. Kompakt: erhabene Flächen, die niedriger als 30 px + Rand sind,
        rücken nur 1 / 2 / 3 px ein (Schatten teils beschnitten). Standard aus (Plugins unverändert). */
    void setCompactInsets (bool shouldBeCompact)    { compactInsets = shouldBeCompact; }
    juce::Rectangle<float> fieldArea (juce::Rectangle<int> componentBounds) const;
    /** Umgekehrt: Bounds für eine sichtbare Fläche. */
    static juce::Rectangle<int> boundsForRaised (juce::Rectangle<int> visibleArea);

    const AluTheme& theme() const       { return AluTheme::get (dark); }

    /** Hell/Dunkel fest einstellen (true = Dunkel, false = Hell) statt dem Windows-Modus (DS_THEME) zu folgen -
        für Geräte mit festem Design (Split: heller Kopf, dunkler Körper; Hummingbird). Leer = wieder folgen. */
    void setFixedMode (std::optional<bool> isDarkMode);
    std::optional<bool> getFixedMode() const { return fixedMode; }
    bool isDark() const                 { return dark; }

    /** Plugin-Farbe pc (Schema §4): nur auf dunklem Grund oder als Licht. */
    void setPluginColour (juce::Colour c);
    juce::Colour getPluginColour() const { return pc; }

    /** Platte (Verlauf, Glanz, Bürstung, Kanten) - gecacht pro Modus, Größe und Skalierung. */
    void drawPlate (juce::Graphics&, juce::Rectangle<int> bounds);

    /** Kappe eines Drehreglers (gedrehtes Metall), gecacht pro Modus, Größe und Skalierung. */
    void drawCap (juce::Graphics&, juce::Rectangle<float> area, bool hover);

    /** Kappe und Zeiger eines Drehreglers (Mitte c, Faktor k = Nut / 64 px, Winkel ab 12 Uhr). */
    void drawKnobTop (juce::Graphics&, juce::Point<float> c, float k, float angle, bool disabled, bool hover);

    /** Caches leeren (passiert bei Theme-Wechsel von selbst). */
    void clearCaches();

    //--- LookAndFeel ----------------------------------------------------------
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPosProportional,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;
    juce::Slider::SliderLayout getSliderLayout (juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;

    void drawLabel (juce::Graphics&, juce::Label&) override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::BorderSize<int> getLabelBorderSize (juce::Label&) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawComboBoxTextWhenNothingSelected (juce::Graphics&, juce::ComboBox&, juce::Label&) override;
    juce::PopupMenu::Options getOptionsForComboBoxPopupMenu (juce::ComboBox&, juce::Label&) override;

    void drawPopupMenuBackgroundWithOptions (juce::Graphics&, int width, int height, const juce::PopupMenu::Options&) override;
    void drawPopupMenuItemWithOptions (juce::Graphics&, const juce::Rectangle<int>& area, bool isHighlighted,
                                       const juce::PopupMenu::Item&, const juce::PopupMenu::Options&) override;
    void getIdealPopupMenuItemSizeWithOptions (const juce::String& text, bool isSeparator, int standardMenuItemHeight,
                                               int& idealWidth, int& idealHeight, const juce::PopupMenu::Options&) override;
    int getPopupMenuBorderSizeWithOptions (const juce::PopupMenu::Options&) override;
    juce::Font getPopupMenuFont() override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;

    void drawTextEditorOutline (juce::Graphics&, int width, int height, juce::TextEditor&) override;
    void fillTextEditorBackground (juce::Graphics&, int width, int height, juce::TextEditor&) override;

    // Für Apps (Fader, Listen, Tabs, Dialoge): Material nach Schema §2
    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos, float minPos,
                           float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    int getSliderThumbRadius (juce::Slider&) override;
    void drawTickBox (juce::Graphics&, juce::Component&, float x, float y, float w, float h,
                      bool ticked, bool enabled, bool over, bool down) override;
    void drawLevelMeter (juce::Graphics&, int width, int height, float level) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height, bool isScrollbarVertical,
                        int thumbStartPosition, int thumbSize, bool isMouseOver, bool isMouseDown) override;
    void drawTabButton (juce::TabBarButton&, juce::Graphics&, bool isMouseOver, bool isMouseDown) override;
    void drawTabAreaBehindFrontButton (juce::TabbedButtonBar&, juce::Graphics&, int w, int h) override;
    void drawAlertBox (juce::Graphics&, juce::AlertWindow&, const juce::Rectangle<int>& textArea, juce::TextLayout&) override;
    void drawTooltip (juce::Graphics&, const juce::String& text, int width, int height) override;
    void drawProgressBar (juce::Graphics&, juce::ProgressBar&, int width, int height, double progress, const juce::String& textToShow) override;
    void drawCallOutBoxBackground (juce::CallOutBox&, juce::Graphics&, const juce::Path&, juce::Image&) override;
    void drawPopupMenuSectionHeaderWithOptions (juce::Graphics&, const juce::Rectangle<int>& area,
                                                const juce::String& sectionName, const juce::PopupMenu::Options&) override;
    int getCallOutBoxBorderSize (const juce::CallOutBox&) override;
    float getCallOutBoxCornerSize (const juce::CallOutBox&) override;

    /** Sichtbare Breite eines LED-Tasters für seinen Text (Innenabstand 10 + LED 7 + 8 + Text + 14). */
    static int toggleWidthFor (const juce::String& text);

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;   // ersetzt den des ds::LookAndFeel
    void applyAluColours();

    bool dark = false, compactInsets = false;
    std::optional<bool> fixedMode;
    juce::Colour pc = AluTheme::aluIndigo();

    struct CachedImage { juce::Image image; int w = 0, h = 0; float scale = 0.0f; bool dark = false; };
    CachedImage plate, cap;
};

//==============================================================================
/** Runder Ein-/Bypass-Schalter 32 x 32 (Schema §6.5). Toggle-State an = Effekt an: erhaben, Symbol in pc
    mit Glow. Aus = gedrückt, Symbol in textLabel. Farben vom AluLookAndFeel des Fensters. */
class AluPowerButton : public juce::Button
{
public:
    explicit AluPowerButton (const juce::String& tooltip);
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

//==============================================================================
/** Knopf nur mit Icon im Alu-Look, gleiche Schnittstelle wie ds::IconButton.
    Auf der Platte: erhaben und rund (mit setDrawBackground immer, sonst nur bei Hover), Icon in textLabel;
    als Schalter an = gedrückt, Icon in pc mit Glow.
    In einer Mulde (setOnWell): ohne Fläche, Icon in scale, Hover readout, an = pc mit Glow. */
class AluIconButton : public juce::Button
{
public:
    AluIconButton (const juce::String& tooltip, Icon icon);

    void setIcon (Icon i)                   { icon = i; repaint(); }
    void setOnColour (juce::Colour c)       { onColour = c; hasOnColour = true; repaint(); }
    void setDrawBackground (bool b)         { drawBackground = b; repaint(); }
    void setOnWell (bool b)                 { onWell = b; repaint(); }

    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    Icon icon;
    juce::Colour onColour;
    bool hasOnColour = false, drawBackground = false, onWell = false;
};
}
