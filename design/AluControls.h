#pragma once

/*
    Designschema „Alu“ Version 2 (DESIGN-SCHEMA-ALU.md, freigegeben 25.11.2026): Bauteile über den
    Drehregler hinaus. Alle zeichnen mit dem ds::AluLookAndFeel des Fensters (Tokens aus AluTheme, Farbe pc).
    Unabhängig vom PB Kit: das Kit bindet sie an Parameter (pb::ParamControl), Apps und Plugins ohne Kit
    setzen sie direkt ein.

        Funktionsregler (§6.7)   ds::alu::setFunction (slider, ds::alu::Function::mix)   - Bogen/Kerben je Funktion
                                 ds::alu::functionForName ("Threshold")                  - Funktion aus dem Namen
        Großer Regler            ds::alu::setKnobScale (slider, 1.4f)                    - nur Nut und Kappe wachsen
        Mittelraste (§6.11)      ds::AluSlider                                           - rastet um 0 ein, Shift fein
        Fader (§6.8)             ds::alu::setFader (slider)       (Slider::LinearVertical, Werteanzeige 60 x 20)
        Mini-Slider (§6.8)       ds::alu::setMini (slider)        (Slider::LinearHorizontal, ohne Werteanzeige)
        Taster C (§6.4)          ds::alu::setKey (toggle)         LED über quadratischer Kappe, Name darunter
        Flache LED-Taste (7b)    ds::alu::setFlatKey (toggle)     erhaben 26 px, LED + Text
        Sync-Taste (§6.7)        ds::alu::setSyncKey (toggle)     erhaben 18 px, LED 5 px + Text
        Inaktiv / gedimmt        setEnabled (false) bzw. ds::alu::setDimmed (c, true): 45 %, entsättigt
        Wahlschalter (§6.8)      ds::AluSwitch                    2-4 Optionen, Hebel im Schlitz
        Tastenfeld (§6.8)        ds::AluKeypad                    5-8 Optionen, auch Segment-Reihe (7e)
        Rastregler (§6.7, 6.8)   ds::AluRastKnob                  Rastpunkte statt Bogen (Takt, Stimmen, Stufen)
        Stepper (7e)             ds::AluStepper                   ‹ Wert ›, Klick auf den Wert: Raster-Panel
        Pfeiltaste               ds::AluArrowButton               erhaben, Chevron (Preset-Leiste, Stepper)
        Auswahl-Knopf (7g)       ds::AluPicker + AluNotePanel / AluChordPanel
        Meter (§6.11)            ds::AluLevelMeter (LED-Peak mit Hold, GR), ds::AluVuMeter, ds::AluLoudnessMeter

    Nachträge (Kit-Lücken 27.11.2026):
        Statuszeile (7a)         ds::alu::drawStatus (g, area, text, pc) - Großbuchstaben, Einheiten bleiben (upperWords)
        Textknopf (Mockup)       ds::alu::setCapsButton (textButton) - 11 px Bold, Großbuchstaben
        Taste mit Symbol/LED     ds::AluKey (erhaben, optional LED und Symbol, Text in Großbuchstaben)
        Bogen vom Anfang         ds::alu::setArcFromStart (slider) - bipolarer Bereich, dessen Ende „Aus“ bedeutet
        Kleine Werteanzeige      ds::alu::setReadoutSize (slider, 62, 18) - kleine und kompakte Regler (7e.1)
        Helle Varianten (7d)     AluStepper::setLight, AluKeypad::setSoft (Hummingbird)
        Feste Hell/Dunkel        AluLookAndFeel::setFixedMode (true|false) (Split, Hummingbird)
        Datenfarben, pc-Tabelle  AluTheme::dataVocal/Bass/Drums/Other ..., ds::alu::pluginColour ("Compressor")
*/

#include "AluLookAndFeel.h"

namespace ds
{
namespace alu
{
    //==========================================================================
    // Funktionsregler (§6.7)

    enum class Function { none, mix, drive, thresh, spread, gain, freq, time, attack, release, hold, decay, sustain,
                          rate, feedback, tone };

    inline const juce::Identifier functionProperty { "pbFunction" };   // Name aus dem Schema

    juce::String toString (Function);
    Function functionFromString (const juce::String&);

    /** Funktion aus einem Parameternamen (Englisch oder Deutsch, Groß/Klein egal), Tabelle §6.7. */
    Function functionForName (const juce::String& name);

    inline void setFunction (juce::Component& c, Function f) { c.getProperties().set (functionProperty, toString (f)); c.repaint(); }
    inline Function functionOf (const juce::Component& c)    { return functionFromString (c.getProperties()[functionProperty].toString()); }

    /** Symbol vor dem Label (12 px, 1,5 px Strich); leer, wenn die Funktion keins hat. */
    juce::Path functionIcon (Function, juce::Rectangle<float> area);
    bool hasIcon (Function);

    /** Notensymbol (Takt, Werteanzeige des Rastreglers), gefüllter Kopf. */
    juce::Path noteIcon (juce::Rectangle<float> area);

    /** Symbol zeichnen: Strich 1,5 px, Notensymbol mit gefülltem Kopf; glow > 0: in Farbe mit Glow. */
    void drawIcon (juce::Graphics&, const juce::Path&, juce::Colour, float strokeWidth = 1.5f, float glow = 0.0f);
    void drawNote (juce::Graphics&, juce::Rectangle<float> area, juce::Colour, bool glow);

    /** Regler-Label mit Symbol: 11 px SemiBold, Großbuchstaben, +8 %, Gravur, textLabel; mittig in area. */
    void drawCaption (juce::Graphics&, const juce::String& text, juce::Rectangle<float> area, Function, bool enabled,
                      const AluTheme&, juce::Justification = juce::Justification::centred, float sizePx = 11.0f);
    float captionWidth (const juce::String& text, Function, float sizePx = 11.0f);

    //==========================================================================
    // Größe, Zustände, Stile

    inline const juce::Identifier knobScaleProperty { "ds-alu-knob-scale" };
    /** Großer Regler (Tune, Reverb 2 Decay): Faktor 1,3-1,6 für Nut und Kappe, Schrift bleibt. */
    inline void setKnobScale (juce::Slider& s, float scale) { s.getProperties().set (knobScaleProperty, scale); s.resized(); s.repaint(); }
    inline float knobScaleOf (const juce::Component& c)    { return c.getProperties().getWithDefault (knobScaleProperty, 1.0f); }

    inline const juce::Identifier dimProperty { "ds-alu-dim" };
    /** Gedimmt, aber bedienbar (z.B. Zeit-Regler bei Sync an): 45 %, entsättigt. */
    inline void setDimmed (juce::Component& c, bool dim)
    {
        if ((bool) c.getProperties()[dimProperty] == dim) return;
        c.getProperties().set (dimProperty, dim);
        c.repaint();
        for (auto* child : c.getChildren()) { child->getProperties().set (dimProperty, dim); child->repaint(); }
    }
    inline bool isDimmed (const juce::Component& c) { return (bool) c.getProperties()[dimProperty]; }

    /** Inaktiv (deaktiviert oder gedimmt): mit 45 % Deckkraft zeichnen. */
    inline bool isFaded (const juce::Component& c) { return ! c.isEnabled() || isDimmed (c); }

    /** Zeichnet bis zum Ende des Blocks mit 45 % Deckkraft, wenn active (inaktiv/gedimmt, Schema §2). */
    struct ScopedFade
    {
        ScopedFade (juce::Graphics&, bool active);
        ~ScopedFade();
        juce::Graphics& g;
        bool active;
        JUCE_DECLARE_NON_COPYABLE (ScopedFade)
    };

    /** Licht-Farbe eines Bauteils: pc, gedimmt entsättigt, deaktiviert textDisabled (§2). */
    juce::Colour lightColour (const juce::Component&, juce::Colour pc, const AluTheme&);

    inline const juce::Identifier styleProperty { "ds-alu-style" };
    inline void setStyle (juce::Component& c, const char* style) { c.getProperties().set (styleProperty, style); c.repaint(); }
    inline bool hasStyle (const juce::Component& c, const char* style) { return c.getProperties()[styleProperty].toString() == style; }

    inline const juce::Identifier arcFromStartProperty { "ds-alu-arc-from-start" };
    /** Bipolarer Bereich, dessen unteres Ende „Aus“ bedeutet (z.B. -60 ... +6 dB): Bogen vom Anfang statt von der 0,
        keine Mittelraste-Marke. */
    inline void setArcFromStart (juce::Slider& s, bool b = true) { s.getProperties().set (arcFromStartProperty, b); s.repaint(); }
    inline bool isArcFromStart (const juce::Component& c)        { return (bool) c.getProperties()[arcFromStartProperty]; }

    inline const juce::Identifier readoutWProperty { "ds-alu-readout-w" }, readoutHProperty { "ds-alu-readout-h" };
    /** Werteanzeige eines Reglers in anderer Größe (kleine Regler 62 x 18, kompakte 76 x 20). */
    inline void setReadoutSize (juce::Slider& s, int w, int h)
    {
        s.getProperties().set (readoutWProperty, w);
        s.getProperties().set (readoutHProperty, h);
        s.setTextBoxStyle (s.getTextBoxPosition(), s.isTextBoxEditable(), w, h);
        s.resized();
    }

    /** Erhabener Textknopf wie im Mockup (.tbtn): 11 px Bold, Großbuchstaben, +6 % (statt 13 px SemiBold). */
    inline void setCapsButton (juce::Button& b)     { setStyle (b, "caps"); }

    inline void setFader (juce::Slider& s)          { setStyle (s, "fader"); s.setSliderStyle (juce::Slider::LinearVertical); }
    inline void setMini (juce::Slider& s)           { setStyle (s, "mini"); s.setSliderStyle (juce::Slider::LinearHorizontal);
                                                      s.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0); }
    inline const juce::Identifier smallProperty { "ds-alu-small" };
    /** Kleine Variante (7e.1, Bass Control 2): flache LED-Taste 22 px, 10 px SemiBold, LED 5 px. */
    inline void setSmall (juce::Component& c, bool b = true) { c.getProperties().set (smallProperty, b); c.repaint(); }
    inline bool isSmall (const juce::Component& c)           { return (bool) c.getProperties()[smallProperty]; }

    inline const juce::Identifier rowKeyProperty { "ds-alu-row-key" };
    /** Kleine flache Taste in einer Reihe kleiner Regler (7e.1, Mockup-Reihe): 24 px, 10,5 px Bold, LED 5 px. */
    inline void setRowKey (juce::Button& b)         { b.getProperties().set (styleProperty, "flat"); b.getProperties().set (smallProperty, true);
                                                      b.getProperties().set (rowKeyProperty, true); b.repaint(); }
    inline bool isRowKey (const juce::Component& c) { return (bool) c.getProperties()[rowKeyProperty]; }

    inline void setKey (juce::Button& b)            { setStyle (b, "key"); }
    inline void setFlatKey (juce::Button& b)        { setStyle (b, "flat"); }
    inline void setSyncKey (juce::Button& b)        { setStyle (b, "sync"); }

    /** Spaltenbreite eines Tasters C: max (64, Text + 16) (§6.4). */
    int keyColumnWidth (const juce::String& text);
    /** Sichtbare Breite der flachen LED-Taste und der Sync-Taste für ihren Text. */
    int flatKeyWidth (const juce::String& text, bool small = false);
    int syncKeyWidth (const juce::String& text);

    /** Fader-Kerben: 12 dB bei Bereichen über 40 dB, sonst 6 bzw. 5 dB; 0 immer dabei. */
    juce::Array<double> faderTicks (double minimum, double maximum);

    //==========================================================================
    // Zeichenhelfer für eigene Anzeigen und Köpfe

    /** Flache LED-Taste (7b): erhaben, Radius 5, LED 6 px, 11 px Bold Großbuchstaben; an = gedrückt + LED pc. */
    void drawFlatKey (juce::Graphics&, juce::Rectangle<float>, const juce::String& text, bool on, bool over,
                      juce::Colour pc, const AluTheme&, bool enabled = true, bool small = false);
    /** Zeilen-Taste der kleinen Reihen (7e.1): 24 px, 10,5 px Bold, LED 5 px. */
    void drawRowKey (juce::Graphics&, juce::Rectangle<float>, const juce::String& text, bool on, bool over,
                     juce::Colour pc, const AluTheme&, bool enabled = true);

    /** Sync-Taste (§6.7): erhaben 18 px, Radius 4, LED 5 px, 10,5 px Bold. */
    void drawSyncKey (juce::Graphics&, juce::Rectangle<float>, const juce::String& text, bool on, bool over,
                      juce::Colour pc, const AluTheme&, bool enabled = true);

    /** Text als Licht mit Glow (Tastenfeld gewählt, Statuszeilen). */
    void drawGlowText (juce::Graphics&, const juce::String&, const juce::Font&, juce::Rectangle<float>,
                       juce::Justification, juce::Colour, float glow = 2.0f);

    /** Großbuchstaben nur für Wörter: Wörter mit Ziffern und Einheiten (Hz, kHz, ms, s, dB, dBFS, dBTP, LUFS, ct, %, x)
        bleiben, wie sie geschrieben sind ("375 ms · 1/8 Takt" -> "375 ms · 1/8 TAKT"). */
    juce::String upperWords (const juce::String&);

    /** Statuszeile einer Anzeige (7a): 11 px SemiBold, Laufweite 4 %, Großbuchstaben (Einheiten bleiben), Farbe pc. */
    void drawStatus (juce::Graphics&, juce::Rectangle<float> area, const juce::String& text, juce::Colour pc,
                     juce::Justification = juce::Justification::topRight);
    juce::FontOptions statusFont();

    /** Plugin-Farbe pc nach Schema (§4, 7b, 7c, 7d, 7e) zum englischen Plugin-Namen ohne "PB " ("Compressor",
        "Vintage EQ", "Reverb 4D" ...); unbekannt: Alu-Indigo. */
    juce::Colour pluginColour (const juce::String& pluginName);

    /** Werteanzeige-Mulde mit Text (readout, Tabellenziffern), optional Notensymbol in pc davor. */
    void drawReadout (juce::Graphics&, juce::Rectangle<float>, const juce::String& text, const AluTheme&,
                      bool faded = false, juce::Colour noteColour = {});

    /** LED-Pegel (§6.11): Schiene ledOff, Füllung grün bis 75 %, gelb bis 88 %, rot darüber; Hold-Strich 2 px
        (rot im roten Bereich). level/hold 0..1 von unten; hold < 0 = keiner. */
    void drawLevelBar (juce::Graphics&, juce::Rectangle<float> bar, float level, float hold, const AluTheme&);

    /** GR-Meter: Füllung pc von oben, Hold-Strich readout an der größten Absenkung (0..1 von oben). */
    void drawReductionBar (juce::Graphics&, juce::Rectangle<float> bar, float reduction, float hold,
                           juce::Colour pc, const AluTheme&);

    /** Flache eingravierte Mulde der Gruppe Zeit + Takt (§6.7): Radius 12, oben Innenschatten seamLo, unten 1 px
        Lichtkante seamHi, Hintergrund seamLo 60 % nach transparent. */
    void drawGroupWell (juce::Graphics&, juce::Rectangle<float>, const AluTheme&);

    /** Senkrechte Naht (2 px: seamLo, seamHi), z.B. vor Mix oder zwischen Abschnitten. */
    void drawVerticalSeam (juce::Graphics&, juce::Rectangle<float>, const AluTheme&);

    /** Filter-Kurvensymbole des Tastenfelds (viewBox 20 x 14, §6.8). */
    enum class Curve { none, lowPass, highPass, bandPass, notch, peak, lowShelf, highShelf };
    juce::Path curveIcon (Curve, juce::Rectangle<float> area);

    /** Optionen für Menüs mit LED in jeder Zeile (Preset-Menü §6.9): aus = ledOff, gewählt = pc, Aktionen mit Symbol
        (PopupMenu::Item::image) in textLabel. Gilt auch für die Untermenüs. */
    juce::PopupMenu::Options ledMenu (juce::PopupMenu::Options);
    bool isLedMenu (const juce::PopupMenu::Options&);
}

//==============================================================================
/** Drehregler mit Mittelraste (§6.11): bei bipolarem Bereich rastet der Wert im Bereich ±3 % um 0 auf genau 0 ein,
    mit Shift (Feinmodus) ohne Raste. Shift = feiner ziehen. Sonst ein normaler juce::Slider (Attachment, Textfeld). */
class AluSlider : public juce::Slider
{
public:
    AluSlider();
    AluSlider (SliderStyle, TextEntryBoxPosition);

    bool centreDetent = true;

    double snapValue (double attemptedValue, DragMode) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    bool fine = false;
    void init();
};

//==============================================================================
/** Basis der Auswahl-Bauteile: Optionen + Index, onChange beim Ändern durch den Nutzer. */
class AluChoice : public juce::Component,
                  public juce::SettableTooltipClient
{
public:
    void setOptions (const juce::StringArray& texts);
    const juce::StringArray& getOptions() const       { return options; }
    void setSelectedIndex (int index, juce::NotificationType = juce::dontSendNotification);
    int getSelectedIndex() const                       { return selected; }
    void step (int delta, bool wrap = false);

    std::function<void (int)> onChange;

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override  { repaint(); }
    void focusLost (FocusChangeType) override    { repaint(); }

protected:
    AluChoice();
    virtual void optionsChanged() {}
    void select (int index);   // durch den Nutzer
    AluLookAndFeel* alu() const;
    const AluTheme& theme() const;
    juce::Colour pc() const;

    juce::StringArray options;
    int selected = 0;
    float wheelAccu = 0.0f;
};

//==============================================================================
/** Wahlschalter (§6.8): Schlitz 12 px, Hebel 18 x 13, rechts je Option LED 5 px + Name 11,5 px. */
class AluSwitch : public AluChoice
{
public:
    AluSwitch() = default;
    int getIdealWidth() const;                          // ohne Label
    int getIdealHeight() const   { return options.size() * aluMetrics::switchRowH; }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    int indexAt (float y) const;
};

//==============================================================================
/** Tastenfeld (§6.8): Mulde Radius 8, Innenabstand 5, erhabene Tasten 30 x 30 (Breite einstellbar), Radius 4.
    Taste: Kurvensymbol über Kürzel (8,5 px Bold) oder nur Text (11 px Bold). Gewählt: gedrückt, Symbol und Text pc. */
class AluKeypad : public AluChoice
{
public:
    struct Key { juce::String shortText; alu::Curve curve = alu::Curve::none; };

    AluKeypad() = default;
    /** Kürzel/Symbol je Option (gleiche Reihenfolge wie setOptions); ohne: der Optionstext. */
    void setKeys (std::vector<Key>);
    void setLayout (int columns, int keyWidth = aluMetrics::padKey, int keyHeight = aluMetrics::padKey);
    /** Segment-Reihe (7e): eine Zeile, Tasten teilen die Breite, Text 11 px Bold Großbuchstaben. */
    void setSegmentRow (bool);
    /** Weiche helle Variante (7d, Hummingbird): Rinne softRail statt Mulde, gewählte Taste weiß erhaben,
        Schrift in normaler Schreibweise 12 px SemiBold. */
    void setSoft (bool);

    int getIdealWidth() const;
    int getIdealHeight() const;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> keyBounds (int index) const;
    std::vector<Key> keys;
    int columns = 4, keyW = aluMetrics::padKey, keyH = aluMetrics::padKey;
    bool segment = false, soft = false;
};

//==============================================================================
/** Rastregler (§6.7, 6.8): Nut und Kappe wie der Drehregler, statt Bogen Rastpunkte auf r 30 (bis zum Wert pc,
    gewählter 2,6 px mit Glow, übrige scale 55 %). Ziehen und Mausrad rasten je Stufe; Doppelklick = Standard. */
class AluRastKnob : public AluChoice
{
public:
    AluRastKnob();
    int defaultIndex = 0;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override       { repaint(); }
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override    { repaint(); }
    void mouseExit (const juce::MouseEvent&) override     { repaint(); }

private:
    int dragStartIndex = 0;
};

//==============================================================================
/** Erhabene Pfeiltaste mit Chevron (Preset-Leiste 22 x 26, Stepper 18 px), Radius 5. */
class AluArrowButton : public juce::Button
{
public:
    explicit AluArrowButton (bool pointsRight);
    void paintButton (juce::Graphics&, bool over, bool down) override;
    bool hitTest (int x, int y) override   { return raisedShape().contains ((float) x, (float) y); }

    /** Sichtbare Größe der Taste (mittig, Rest = Platz für Schatten). Ohne: Rand wie AluLookAndFeel::raisedArea. */
    void setRaisedSize (int w, int h)      { raisedW = w; raisedH = h; repaint(); }
    juce::Rectangle<float> raisedShape() const;

private:
    bool right;
    int raisedW = 0, raisedH = 0;
};

//==============================================================================
/** Stepper ‹ Wert › (7e): Mulde mit dem Wert mittig, Pfeiltasten erhaben 18 px links/rechts; unter 96 px Breite
    kompakt mit 9-px-Chevrons in der Mulde. Klick auf den Wert öffnet ein Raster-Panel mit allen Optionen. */
class AluStepper : public AluChoice
{
public:
    AluStepper();
    void setNoteIcon (bool b)     { noteIcon = b; repaint(); }
    void setWrap (bool b)         { wrap = b; }
    /** Heller Stepper (7d, Hummingbird): weißes Feld statt dunkler Mulde, Text textTitle. */
    void setLight (bool b)        { light = b; repaint(); }
    /** Ohne Raster-Panel (Klick auf den Wert schaltet weiter). */
    void setPanelEnabled (bool b) { panelEnabled = b; }
    /** Tooltip auch an den Pfeiltasten. */
    void setTooltip (const juce::String&) override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    void showPanel();

private:
    bool compact() const          { return getWidth() < aluMetrics::stepperCompactBelow; }
    juce::Rectangle<float> wellBounds() const;
    AluArrowButton prev { false }, next { true };
    bool noteIcon = false, wrap = false, panelOpen = false, light = false, panelEnabled = true;
};

//==============================================================================
/** Auswahl-Knopf (7g): erhabene Taste 118 x 60, Radius 9, links ein Fenster (Mulde) mit dem Wert groß (19 px
    ExtraBold) und einer Zusatzzeile (Text in scale oder Intervall-Leiste), rechts Chevron. Klick öffnet das Panel
    über dem Knopf (createPanel); offen = gedrückt + 2-px-Ring pc. Mausrad: onWheel. */
class AluPicker : public juce::Component
{
public:
    AluPicker();

    void setValue (const juce::String& big, const juce::String& subText);
    void setIntervals (const juce::Array<int>& semitones);   // statt Zusatztext: 12 Punkte, Töne in pc

    std::function<std::unique_ptr<juce::Component>()> createPanel;
    std::function<void (int delta, bool shift)> onWheel;

    void showPanel();
    void closePanel();

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override    { repaint(); }
    void mouseExit (const juce::MouseEvent&) override     { repaint(); }

private:
    juce::String big, sub;
    juce::Array<int> intervals;
    bool showIntervals = false;
    juce::Component::SafePointer<juce::CallOutBox> box;
    float wheelAccu = 0.0f;
};

/** Erhabene Taste auf der Platte mit optionaler LED und Symbol, Text in Großbuchstaben (Transcribe-Werkzeugleiste,
    Lern-Tasten). Als Schalter (setClickingTogglesState): mit LED leuchtet die LED, ohne LED wird die Taste gedrückt.
    Bounds = sichtbare Fläche + AluLookAndFeel-Rand (boundsForRaised). */
class AluKey : public juce::Button
{
public:
    using IconPath = std::function<juce::Path (juce::Rectangle<float>)>;
    AluKey();

    void setLed (bool hasLed, juce::Colour colour = {})   { led = hasLed; ledColour = colour; repaint(); }
    void setIcon (Icon i)                                 { icon = i; hasIcon = true; repaint(); }
    void setIconPath (IconPath p)                         { iconPath = std::move (p); repaint(); }

    static juce::FontOptions keyFont();
    /** Breite der Komponente (mit Schattenrand) für den aktuellen Inhalt. */
    int getPreferredWidth() const;

    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    bool led = false, hasIcon = false;
    juce::Colour ledColour;
    Icon icon {};
    IconPath iconPath;
};

/** Intervall-Leiste: 12 Punkte à 4 px, Töne in pc mit Glow (aus: dotOff). */
void drawIntervalDots (juce::Graphics&, juce::Rectangle<float> area, const juce::Array<int>& semitones,
                       juce::Colour pc, const AluTheme&);

//==============================================================================
/** Panel Tonhöhe (7g): Oktave-Stepper und Frequenz, eine Oktave als Klaviatur (Elfenbein/Graphit, gewählte Taste pc),
    unten LED-Taste „Folgt MIDI-Note“ (nur mit followText). Klick auf eine Taste wählt (onSelect: MIDI-Note) und schließt. */
class AluNotePanel : public juce::Component
{
public:
    AluNotePanel (int midiNote, int minNote, int maxNote, const juce::String& octaveText, const juce::String& followText,
                  bool following);

    std::function<void (int midiNote)> onSelect;
    std::function<void (bool)> onFollow;
    std::function<juce::String (int midiNote)> frequencyText;   // rechts oben, z.B. „130.8 Hz“
    std::function<juce::String (int pitchClass)> noteName;      // „C“, „C♯“ ...; Oktave hängt das Panel an

    /** Nur Tonklasse (Tonart, Grundton): ohne Oktave-Zeile, Tasten ohne Oktavzahl; onSelect liefert 0..11. */
    void setPitchClassOnly (bool);

    /** Kleine Punkte auf den Tönen einer Skala (Tonklassen 0..11), z.B. Tune. */
    void setHighlightedClasses (const juce::Array<int>& pitchClasses)   { highlighted = pitchClasses; repaint(); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> keyBounds (int pitchClass, bool& black) const;
    int note, minNote, maxNote;
    juce::String octaveText, followText;
    AluArrowButton octDown { false }, octUp { true };
    bool following;
    int shownOctave;
    bool pitchOnly = false;
    juce::Array<int> highlighted;
    juce::Rectangle<float> followArea;
    float keysTop() const   { return pitchOnly ? 10.0f : 48.0f; }
};

/** Panel Akkord (7g): Spalten mit Gruppen-Titeln, Zeile 24 px: LED, Name, Intervall-Leiste in Mini-Mulde.
    Gewählt = gedrückt + LED pc. Klick wählt (onSelect: Index in der flachen Liste) und schließt. */
class AluChordPanel : public juce::Component
{
public:
    struct Entry { juce::String name; juce::Array<int> intervals; };
    struct Group { juce::String title; std::vector<Entry> entries; int column = 0; };

    AluChordPanel (std::vector<Group>, int selectedIndex);
    std::function<void (int index)> onSelect;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override   { hover = -1; repaint(); }

private:
    struct Row { juce::Rectangle<float> bounds; int index; const Entry* entry; };
    std::vector<Group> groups;
    std::vector<Row> rows;
    std::vector<std::pair<juce::Rectangle<float>, juce::String>> titles;
    int selected, hover = -1;
};

//==============================================================================
/** Pegelmeter (§6.11) als eigenes Bauteil (Schiene, Breite = Komponente). LED-Peak mit Hold (1,5 s halten, dann
    20 dB/s fallen; Klick setzt zurück) oder GR-Meter (pc von oben, Hold an der größten Absenkung). Werte in dB. */
class AluLevelMeter : public juce::Component, private juce::Timer
{
public:
    enum class Mode { peak, reduction };
    explicit AluLevelMeter (Mode m = Mode::peak, float floorDb = -60.0f, float topDb = 0.0f);

    /** peak: Pegel in dBFS; reduction: Absenkung in dB (>= 0). Message-Thread. */
    void setDb (float db);
    /** Hold-Strich unabhängig vom Pegel setzen (z.B. Editor-Bilder, PB_DEMO). */
    void setHoldDb (float db);
    void resetHold();

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override   { resetHold(); }

private:
    void timerCallback() override;
    float toLevel (float db) const;
    Mode mode;
    float floorDb, topDb, current = -100.0f, hold = -100.0f;
    double holdTime = 0.0;
};

/** VU-Meter (§6.11, Vintage Comp/Limiter, Tape): Mulde 240-250 px mit warmem Schimmer, Bogenskala -20 ... +3 in
    readout, ab 0 rotes Band, Nadel mit 300 ms Ballistik, Drehpunkt unten, Bezeichnung links oben, „VU“ rechts in pc.
    0 VU = -18 dBFS (referenceDbfs). */
class AluVuMeter : public juce::Component, private juce::Timer
{
public:
    explicit AluVuMeter (const juce::String& caption = {});
    void setCaption (const juce::String& c)   { caption = c; repaint(); }
    void setDbfs (float db)                   { target = db; if (shown < -90.0f) shown = db; repaint(); }
    void setVu (float vu)                     { setDbfs (vu + referenceDbfs); }   // direkt in VU (z.B. GR)
    float referenceDbfs = -18.0f;

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    juce::String caption;
    float target = -100.0f, shown = -100.0f;
};

/** Lautheit (§6.11, Master/Maximizer): Balken Momentan und Kurzzeit (-36 ... 0 LUFS) mit Zielmarke,
    Werte Integriert, Kurzzeit, Momentan in LUFS und True Peak in dBTP. Labels sind Texte des Aufrufers. */
class AluLoudnessMeter : public juce::Component
{
public:
    struct Labels { juce::String integrated = "INT", shortTerm = "S", momentary = "M", truePeak = "TP"; };
    AluLoudnessMeter();
    void setLabels (Labels l)       { labels = std::move (l); repaint(); }
    void setValues (float momentary, float shortTerm, float integrated, float truePeak);
    float targetLufs = -14.0f;

    void paint (juce::Graphics&) override;

private:
    Labels labels;
    float m = -100.0f, s = -100.0f, i = -100.0f, tp = -100.0f;
};
}
