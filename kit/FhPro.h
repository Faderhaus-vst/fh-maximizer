#pragma once

// FH Profi-Linie: gemeinsame Oberfläche der Profi-Plugins (FH Clarity ... FH Tune).
// Vorlage: "D:\Claude Projekte\PB Inspect\profi-linie-handoff" (HANDOFF.md Abschnitte 1-5, mockups/quelle/lib2.js).
// Umstellung eines Plugins: "D:\Claude Projekte\PB Inspect\profi-linie-handoff\ROLLOUT.md".
//
// Freiwillig (opt-in): Plugins ohne Profi-Linie behalten den Alu-Editor des Kits. Ein Profi-Plugin überschreibt
// nur createEditor() seines pb::Processor:
//
//     juce::AudioProcessorEditor* createEditor() override { return new MyEditor (*this); }
//
//     class MyEditor : public pb::pro::Editor
//     {
//     public:
//         explicit MyEditor (pb::Processor& p) : pb::pro::Editor (p, pb::pro::accentFor ("Compressor 2"))
//         {
//             content().addAndMakeVisible (threshold);   // alles in Design-Pixeln: Inhalt 960 x 520
//             threshold.setTopCentre (120, 290);
//             setHintKey ("hint.curve");
//         }
//         pb::pro::RingKnob threshold { p.params, "threshold" };
//     };
//
// Fenster: Standard 960 x 600, frei skalierbar mit festem Seitenverhältnis 8 : 5. Alles (auch Schrift und Striche)
// wird mit s = Breite / 960 skaliert - die Plugins zeichnen und platzieren immer in Design-Pixeln (Skalierung 1,0).
// Hell/Dunkel folgt dem Windows-App-Modus (ds::Theme), gleiche Geometrie, nur die Tokens wechseln.

#include "PbPlugin.h"

namespace pb::pro
{
    //==============================================================================
    // Tokens (HANDOFF §2, lib2.js tk())

    struct Tokens
    {
        bool dark = true;
        juce::Colour bgTop, bgBottom, text, muted, faint, line, line2, grid, grid2, ctrl, ctrlHi, track,
                     capHi, capLo, capEdge, capRing, groove, tick, ink, panel, footBg, chipBg, glowBase;

        static const Tokens& get (bool dark);
    };

    /** Plugin-Farbe (palette.json): dark für alles im Dunkelmodus, light für Flächen/Kurven im Hellmodus,
        textLight für kleine Schrift in Akzent im Hellmodus. */
    struct Accent
    {
        juce::Colour dark, light, textLight;
    };

    /** Akzent der 23 Profi-Plugins nach Namen ("Compressor 2", "FH Compressor 2", "EQ 2" ...). Unbekannt: neutral. */
    Accent accentFor (const juce::String& pluginName);

    /** Alle Namen aus palette.json (für Tests und Übersichten). */
    juce::StringArray accentNames();

    /** a * t + b * (1 - t) wie mix() in lib2.js. */
    juce::Colour mix (juce::Colour a, juce::Colour b, float t);

    /** Was eine Komponente zum Zeichnen braucht: Tokens, Akzent, Modus. */
    struct Look
    {
        const Tokens* t = &Tokens::get (true);
        Accent accent { juce::Colour (0xffc9d0da), juce::Colour (0xff4b5563), juce::Colour (0xff4b5563) };
        bool dark = true;
        bool bypassed = false;   // Inhalt gedimmt: Akzent entsättigt (Sättigung 0,2)

        const Tokens& tokens() const          { return *t; }
        /** Akzent für Flächen, Bögen, Kurven. */
        juce::Colour acc() const;
        /** Akzent für kleine Schrift (hell: textLight). */
        juce::Colour accText() const;
        /** Akzent mit Deckkraft, A(x) im Handoff. */
        juce::Colour A (float alpha) const    { return acc().withAlpha (alpha); }
        /** Kurven- und Linienfarbe (dunkel: Akzent aufgehellt, hell: Akzent). */
        juce::Colour lineColour() const;
        /** mix (acc, other, amount): Anteil Akzent. */
        juce::Colour mixAcc (juce::Colour other, float accentAmount) const { return mix (acc(), other, accentAmount); }

        static Look make (bool dark, Accent, bool bypassed = false);
    };

    /** Look der nächsten Profi-Fläche über der Komponente (Inhalt: mit Bypass-Dimmung). Ohne: Dunkel, neutral. */
    const Look& lookOf (const juce::Component&);

    /** Basis der Flächen, die einen Look weitergeben (Fenster, Inhalt). */
    class LookHolder
    {
    public:
        virtual ~LookHolder() = default;
        Look look;
    };

    //==============================================================================
    // Schrift: Source Sans 3 (eingebettet im Designsystem), 400 / 600 / 700

    enum class Weight { regular, semiBold, bold };

    /** px = Schriftgröße in Design-Pixeln, trackingEm = Sperrung in em (Großbuchstaben 0,13-0,16),
        tabular = Ziffern gleich breit (tabular-nums). */
    juce::Font font (float px, Weight = Weight::regular, float trackingEm = 0.0f, bool tabular = false);

    /** Höhe einer Textzeile (line-height normal) für eine Schriftgröße. */
    float lineHeight (float px);

    /** Großbuchstaben, auch ä/ö/ü (Beschriftungen). */
    juce::String upper (const juce::String&);

    float textWidth (const juce::Font&, const juce::String&);

    /** Text einzeilig, ohne Abschneiden (wird bei Platznot leicht gestaucht). */
    void drawText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, const juce::Font&, juce::Colour,
                   juce::Justification = juce::Justification::centred);

    //==============================================================================
    // Zahlenformat (HANDOFF §5): Hz unter 1000 ganzzahlig, darüber "2.40 kHz"; ms unter 10 mit einer Stelle, ab 1000
    // "1.25 s"; dB mit Vorzeichen und echtem Minus; % ganzzahlig. Deutsch: Komma statt Punkt.

    namespace fmt
    {
        bool german();
        /** Zahl mit festen Nachkommastellen, Dezimalzeichen der Sprache, echtes Minus. */
        juce::String number (double v, int decimals);
        juce::String hz (float);
        juce::String ms (float);
        juce::String db (float);          // "+3.0 dB", "−18.0 dB", "0.0 dB"
        juce::String dbUnsigned (float);  // "6.0 dB" (Knee, Range)
        juce::String percent (float v0to100);
        juce::String ratio (float);       // "4.0 : 1", "20 : 1"
        juce::String seconds (float);     // "2.50 s"
        juce::String latency (double ms); // "0 ms", "42.7 ms"
        /** "-" -> "−" (U+2212). */
        juce::String realMinus (const juce::String&);

        /** Wert eines Parameters nach seiner Einheit (Hz, ms, dB, %, :1, sonst Parametertext). Bipolare dB-Bereiche
            mit Vorzeichen, unipolare ohne. Auswahl: übersetzter Eintrag. */
        juce::String value (const juce::RangedAudioParameter&, float plainValue);
    }

    //==============================================================================
    // Bedienverhalten (HANDOFF §5)

    namespace interact
    {
        constexpr float dragPerPixel = 0.005f;    // Drehregler: 200 px senkrecht = voller Weg
        constexpr float fineFactor = 0.25f;       // Shift
        constexpr float wheelStep = 0.01f;        // Mausrad: 1/100 Weg je Raste
        constexpr float hoverGrow = 1.2f;         // Griffe in Anzeigen beim Überfahren

        /** Änderung (0..1) für eine Mausbewegung: senkrecht (oben = mehr) oder waagerecht über fullRangePx. */
        float dragDelta (float pixels, float fullRangePx, bool fine);
        /** Änderung (0..1) für eine Mausrad-Bewegung (deltaY wie juce::MouseWheelDetails, eine Raste ~0,23). */
        float wheelDelta (const juce::MouseWheelDetails&, bool fine);
    }

    //==============================================================================
    /** Bindung an einen Parameter (Gesten, Standardwert, Text). Für eigene Anzeigen und Griffe. */
    class ParamRef
    {
    public:
        ParamRef (juce::AudioProcessorValueTreeState&, const juce::String& id);

        juce::RangedAudioParameter* get() const        { return param; }
        explicit operator bool() const                 { return param != nullptr; }
        const juce::String& id() const                 { return paramId; }

        float value01() const;
        float plain() const;
        void begin();
        void set01 (float);
        void setPlain (float);
        void end();
        /** Einmal setzen mit Geste (Klick, Mausrad, Doppelklick). */
        void setOnce01 (float);
        void setOncePlain (float);
        void reset();                                   // Standardwert
        juce::String text() const;                       // fmt::value
        juce::String name() const;                       // übersetzter Parametername
        bool isBipolar() const;
        int numChoices() const;                          // 0 = keine Auswahl
        juce::StringArray choices() const;               // übersetzt

    private:
        juce::String paramId;
        juce::RangedAudioParameter* param = nullptr;
    };

    //==============================================================================
    /** Basis aller ziehbaren Bauteile: an einen Parameter gebunden (Automation, Gesten), Ziehen senkrecht oder
        waagerecht, Shift = fein, Doppelklick = Standard, Mausrad = 1/100 Weg, Hover. */
    class Control : public juce::Component,
                    public juce::SettableTooltipClient,
                    private juce::AudioProcessorParameter::Listener,
                    private juce::AsyncUpdater
    {
    public:
        Control (juce::AudioProcessorValueTreeState&, const juce::String& parameterId);
        ~Control() override;

        ParamRef& ref()                                   { return param; }
        const ParamRef& ref() const                       { return param; }

        /** Eigene Beschriftung (Wörterbuch-Schlüssel), sonst der Parametername. */
        void setCaptionKey (const juce::String& key)      { captionKey = key; repaint(); }
        juce::String caption() const;
        /** Eigener Werttext statt fmt::value. */
        void setFormatter (std::function<juce::String (float plainValue)> f) { formatter = std::move (f); repaint(); }
        juce::String valueText() const;
        /** Tooltip über das Wörterbuch. */
        void setTooltipKey (const juce::String& key);

        /** Inaktiv: 40 % Deckkraft, nicht bedienbar. */
        void setActive (bool);

        bool isDragging() const                           { return dragging; }
        bool isHovered() const                            { return hovered; }

        /** Bevorzugte Größe; setTopCentre platziert so, dass der Regler mittig über x steht. */
        virtual juce::Point<int> preferredSize() const = 0;
        void setTopCentre (int x, int top);

        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        void mouseEnter (const juce::MouseEvent&) override  { hovered = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override   { hovered = false; repaint(); }

    protected:
        enum class Axis { vertical, horizontal };
        /** Achse und Weg in Design-Pixeln für den vollen Bereich (senkrecht 200, waagerecht = Breite). */
        void setDragAxis (Axis a, float fullRangePx)      { axis = a; fullRange = fullRangePx; }
        /** Nur in diesem Bereich startet ein Ziehen (leer = überall). */
        virtual bool hitsHandle (juce::Point<float>) const { return true; }

    private:
        void parameterValueChanged (int, float) override  { triggerAsyncUpdate(); }
        void parameterGestureChanged (int, bool) override {}
        void handleAsyncUpdate() override                  { repaint(); }

        ParamRef param;
        juce::String captionKey;
        std::function<juce::String (float)> formatter;
        Axis axis = Axis::vertical;
        float fullRange = 1.0f / interact::dragPerPixel;
        float startValue = 0.0f;
        juce::Point<float> startPos;
        bool dragging = false, hovered = false, active = true, fineMode = false;
    };

    //==============================================================================
    /** Standard-Drehregler (HANDOFF §4.2): size = Rahmen (34, 44, 52, 56, 64, 84, 100), Name und Wert darunter. */
    class Knob : public Control
    {
    public:
        Knob (juce::AudioProcessorValueTreeState&, const juce::String& parameterId, int size = 64);

        void setKnobSize (int s)                          { size = s; repaint(); }
        int getKnobSize() const                           { return size; }
        /** Bipolar: Bogen von der Mitte (Standard: bei Bereichen mit min < 0 < max). */
        void setBipolar (bool b)                          { bipolar = b; repaint(); }

        juce::Point<int> preferredSize() const override;
        void paint (juce::Graphics&) override;

        /** Zeichnet nur den Regler (ohne Text) in box (Kantenlänge size + 12). Für eigene Anzeigen. */
        static void drawKnob (juce::Graphics&, juce::Rectangle<float> box, int size, float value01, bool bipolar,
                              bool dragging, bool hovered, const Look&);

    private:
        int size;
        std::optional<bool> bipolar;
    };

    //==============================================================================
    /** Hauptregler „Ring“ (HANDOFF §4.1): 128er Raster auf 112 x 112, äußerer Segmentring = Absenkung/Aktivität
        (setActivityDb, bis 12 dB voll; Plugins ohne Absenkung lassen ihn leer). Name und Wert darunter. */
    class RingKnob : public Control
    {
    public:
        RingKnob (juce::AudioProcessorValueTreeState&, const juce::String& parameterId);

        void setActivityDb (float db);
        /** Durchmesser (Standard 112). */
        void setDiameter (float d)                         { diameter = d; repaint(); }

        juce::Point<int> preferredSize() const override;
        void paint (juce::Graphics&) override;

    private:
        bool hitsHandle (juce::Point<float>) const override;
        float activity = 0.0f, diameter = 112.0f;
    };

    //==============================================================================
    /** Bogenschieber für Nebenwerte (HANDOFF §4.3): flache Bezierkurve, Breite 60-90, waagerecht ziehen. */
    class ArcSlider : public Control
    {
    public:
        ArcSlider (juce::AudioProcessorValueTreeState&, const juce::String& parameterId, int width = 84);

        void setBipolar (bool b)                          { bipolar = b; repaint(); }
        juce::Point<int> preferredSize() const override;
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        bool hitsHandle (juce::Point<float>) const override;
        float arcX() const;
        int width;
        std::optional<bool> bipolar;
    };

    //==============================================================================
    /** Schiene (Listen-Schieber, HANDOFF §4.4): Name (labelWidth) | Schiene | Wert (64), Zeilenhöhe 24. */
    class Rail : public Control
    {
    public:
        Rail (juce::AudioProcessorValueTreeState&, const juce::String& parameterId, int railWidth = 120, int labelWidth = 94);

        juce::Point<int> preferredSize() const override;
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        bool hitsHandle (juce::Point<float>) const override;
        int railWidth, labelWidth;
    };

    //==============================================================================
    /** Leucht-Schild (Ein/Aus, HANDOFF §4.5) an einem Bool-Parameter. Stil standard: Kapsel 24 hoch mit Rand;
        compact: 18 hoch ohne Rand (AUTO an Reglern, Compressor 2). */
    class GlowTag : public juce::Component,
                    public juce::SettableTooltipClient,
                    private juce::AudioProcessorParameter::Listener,
                    private juce::AsyncUpdater
    {
    public:
        enum class Style { standard, compact };
        GlowTag (juce::AudioProcessorValueTreeState&, const juce::String& parameterId, const juce::String& textKey,
                 Style = Style::standard);
        ~GlowTag() override;

        void setTooltipKey (const juce::String& key);
        juce::Point<int> preferredSize() const;
        void setTopCentre (int x, int top);
        bool isOn() const;

        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override  { repaint(); }
        void mouseExit (const juce::MouseEvent&) override   { repaint(); }

    private:
        void parameterValueChanged (int, float) override  { triggerAsyncUpdate(); }
        void parameterGestureChanged (int, bool) override {}
        void handleAsyncUpdate() override                  { repaint(); }
        ParamRef param;
        juce::String textKey;
        Style style;
    };

    //==============================================================================
    /** Pillen (Auswahl aus wenigen Stufen, HANDOFF §4.6) an einem Auswahl- oder Bool-Parameter. */
    class Pills : public juce::Component,
                  public juce::SettableTooltipClient,
                  private juce::AudioProcessorParameter::Listener,
                  private juce::AsyncUpdater
    {
    public:
        Pills (juce::AudioProcessorValueTreeState&, const juce::String& parameterId, int height = 24, int padX = 10,
               float fontPx = 12.0f);
        ~Pills() override;

        /** Eigene Texte (Schlüssel) statt der Parameter-Einträge. */
        void setItemKeys (const juce::StringArray& keys)   { itemKeys = keys; repaint(); }
        void setTooltipKey (const juce::String& key);
        juce::Point<int> preferredSize() const;

        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;

        /** Pillen ohne Parameter zeichnen (A/B im Kopf, eigene Umschalter). Gibt die Breiten zurück. */
        static std::vector<float> draw (juce::Graphics&, juce::Rectangle<float> area, const juce::StringArray& items,
                                        int selected, int height, int padX, float fontPx, float gap, const Look&);
        static float itemWidth (const juce::String&, int padX, float fontPx);

    private:
        void parameterValueChanged (int, float) override  { triggerAsyncUpdate(); }
        void parameterGestureChanged (int, bool) override {}
        void handleAsyncUpdate() override                  { repaint(); }
        juce::StringArray items() const;
        int selected() const;
        ParamRef param;
        juce::StringArray itemKeys;
        int height, padX;
        float fontPx;
    };

    //==============================================================================
    /** Dropdown-Kapsel (viele Stufen, HANDOFF §4.7): Beschriftung + Wert + Chevron, öffnet eine Liste.
        withArrows: Pfeile ‹ › schalten zusätzlich eine Stufe weiter. */
    class Dropdown : public juce::Component,
                     public juce::SettableTooltipClient,
                     private juce::AudioProcessorParameter::Listener,
                     private juce::AsyncUpdater
    {
    public:
        Dropdown (juce::AudioProcessorValueTreeState&, const juce::String& parameterId, const juce::String& captionKey = {},
                  bool withArrows = false);
        ~Dropdown() override;

        void setTooltipKey (const juce::String& key);
        /** Wert in Akzent (dunkel) bzw. text (hell) - Standard laut §4.7; aus: immer text (Compressor 2). */
        void setValueAccent (bool b)                       { valueAccent = b; repaint(); }
        void setFontSize (float valuePx)                    { valueFontPx = valuePx; repaint(); }
        void showList();

        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override  { repaint(); }
        void mouseExit (const juce::MouseEvent&) override   { repaint(); }

    private:
        void parameterValueChanged (int, float) override  { triggerAsyncUpdate(); }
        void parameterGestureChanged (int, bool) override {}
        void handleAsyncUpdate() override                  { repaint(); }
        void stepBy (int delta);
        juce::Rectangle<float> arrowArea (bool right) const;
        ParamRef param;
        juce::String captionKey;
        bool arrows, valueAccent = true, open = false;
        float valueFontPx = 13.5f;
        juce::Component::SafePointer<Dropdown> self { this };
    };

    //==============================================================================
    /** Schalter (Level Match, Delta im Fuß, HANDOFF §4.8): Spur 30 x 16, Knopf 12. */
    class Switch : public juce::Component,
                   public juce::SettableTooltipClient,
                   private juce::AudioProcessorParameter::Listener,
                   private juce::AsyncUpdater
    {
    public:
        Switch (juce::AudioProcessorValueTreeState&, const juce::String& parameterId, const juce::String& captionKey = {});
        ~Switch() override;

        juce::Point<int> preferredSize() const;
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;

        static void drawSwitch (juce::Graphics&, juce::Rectangle<float> track, bool on, const Look&);

    private:
        void parameterValueChanged (int, float) override  { triggerAsyncUpdate(); }
        void parameterGestureChanged (int, bool) override {}
        void handleAsyncUpdate() override                  { repaint(); }
        ParamRef param;
        juce::String captionKey;
    };

    //==============================================================================
    // Zeichenhilfen für Anzeigen

    /** Wert-Chip (HANDOFF §4.9). accent: Rand 1 px Akzent, Füllung Hintergrund, Schein (gezogene Größen);
        sonst ctrl-Füllung ohne Rand, Text muted ("Gain reduction · up to 24 dB"). Gibt den Rahmen zurück. */
    enum class ChipStyle { accent, plain, dashed };
    juce::Rectangle<float> chipBounds (juce::Point<float> topLeft, const juce::String&, ChipStyle, float height = 22.0f);
    juce::Rectangle<float> drawChip (juce::Graphics&, juce::Point<float> topLeft, const juce::String&, const Look&,
                                     ChipStyle = ChipStyle::accent, float height = 22.0f);

    /** Anzeigefläche: Füllung panel, Rand line2, Radius 10-12. */
    void drawPanel (juce::Graphics&, juce::Rectangle<float>, const Look&, float radius = 10.0f);

    /** Strich mit Lichtsaum (Kurven): erst Saum (glowWidth, 0,18), dann die Linie. */
    void strokeGlow (juce::Graphics&, const juce::Path&, juce::Colour, float width, float glowWidth, float glowAlpha = 0.18f);

    /** Kreisbogen um c, Winkel in Grad (0 = oben, im Uhrzeigersinn). */
    juce::Path arc (juce::Point<float> c, float r, float fromDeg, float toDeg);

    /** Konsole (HANDOFF §3): Verlauf von transparent zu Hintergrund (86 % ab 34 %, 96 % unten) über einer Anzeige,
        die bis unten durchläuft. Klicks gehen durch. */
    class ConsoleShade : public juce::Component
    {
    public:
        ConsoleShade()                                      { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics&) override;
    };

    //==============================================================================
    /** Popup-Listen, Dialoge (Preset speichern) und Tooltips im Profi-Look. */
    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();
        void setLook (const Look&, float scale);

        juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
        void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
        void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                                const juce::String& shortcutKeyText, const juce::Drawable* icon,
                                const juce::Colour* textColour) override;
        juce::Font getPopupMenuFont() override;
        void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardMenuItemHeight,
                                        int& idealWidth, int& idealHeight) override;
        int getPopupMenuBorderSize() override                { return juce::roundToInt (5.0f * scale); }
        juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
        void drawTooltip (juce::Graphics&, const juce::String&, int width, int height) override;
        void drawCornerResizer (juce::Graphics&, int w, int h, bool isMouseOver, bool isMouseDragging) override;

        juce::PopupMenu::Options menuOptions (juce::Component& target) const;
        float getScale() const                               { return scale; }

    private:
        Look look;
        float scale = 1.0f;
    };

    //==============================================================================
    /** Sitzungsdaten eines Plugins für A/B und Undo/Redo (überleben das Schließen des Editors, liegen am
        pb::Processor). Undo-Schritte entstehen bei jeder abgeschlossenen Geste (Ziehen, Klick) aus der Oberfläche
        oder einem Host-Bedienelement; Automation ohne Geste erzeugt keine. */
    class Session : private juce::AudioProcessorParameter::Listener
    {
    public:
        explicit Session (juce::AudioProcessor&);
        ~Session() override;

        static Session& of (pb::Processor&);

        // A/B
        int activeSlot() const                               { return active; }
        void selectSlot (int slot);   // aktuellen Stand im alten Platz merken, den anderen laden (beim ersten Mal: Kopie)

        // Undo/Redo
        bool canUndo() const                                 { return ! undoStack.empty(); }
        bool canRedo() const                                 { return ! redoStack.empty(); }
        void undo();
        void redo();
        /** Eine Aktion ohne Gesten (z.B. Preset laden) als ein Undo-Schritt. */
        void perform (const std::function<void()>&);

        std::vector<float> capture() const;
        void apply (const std::vector<float>&);

        static constexpr size_t maxSteps = 100;

    private:
        void parameterValueChanged (int, float) override {}
        void parameterGestureChanged (int, bool starting) override;
        void commit (std::vector<float> before);

        juce::AudioProcessor& processor;
        std::vector<juce::RangedAudioParameter*> params;
        std::vector<std::vector<float>> undoStack, redoStack;
        std::vector<float> before, slots[2];
        int active = 0, gestures = 0;
        bool applying = false;
    };

    //==============================================================================
    class Editor;

    /** Strg+S (macOS Cmd+S): Preset speichern. */
    bool isSaveShortcut (const juce::KeyPress&);

    /** Preset-Leiste der Kopfzeile: Pfeil zurück, Kapsel 216 x 30 (öffnet die Liste), Pfeil vor, Speichern-Symbol.
        Gesamtbreite wie bisher (326), damit nichts in der Kopfzeile verrutscht. */
    class PresetCapsule : public juce::Component,
                          public juce::SettableTooltipClient,
                          private juce::Timer
    {
    public:
        PresetCapsule (PresetManager&, Session&);
        static constexpr int arrowW = 28, capsuleW = 216, capsuleH = 30, gap = 10, saveW = 28, saveGap = 6;
        static constexpr int width = 2 * (arrowW + gap) + capsuleW + saveGap + saveW;

        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override    { repaint(); }
        void mouseExit (const juce::MouseEvent&) override    { repaint(); }
        juce::String getTooltip() override;
        void showMenu();

        /** Speichern-Symbol und Strg+S: eigenes, geändertes Preset überschreiben, sonst "Speichern unter …". */
        void save();

    private:
        void timerCallback() override;
        juce::Rectangle<float> capsule() const;
        juce::Rectangle<float> prevBox() const;
        juce::Rectangle<float> nextBox() const;
        juce::Rectangle<float> saveBox() const;
        PresetManager& manager;
        Session& session;
        PresetMenu menu;
        juce::String shown;
        bool shownModified = false, open = false;
        juce::uint32 lastSave = 0;
        juce::Component::SafePointer<PresetCapsule> self { this };
    };

    /** Eintrag der Fußleiste: Text-Knopf "Name Wert ˅" an einem Parameter (Auswahl/Schalter: Klick öffnet die
        Liste; Zahl: senkrecht ziehen, Doppelklick = Standard). Schalter mit asSwitch: Name + Schalter 30 x 16. */
    struct FooterItem
    {
        juce::String parameterId, captionKey;
        bool asSwitch = false;
    };

    //==============================================================================
    /** Editor der Profi-Linie: Leuchtschiene, Kopfzeile (Marke, FH, Name in Akzent, Preset-Leiste, A/B, Undo/Redo,
        Latenz, Bypass), Inhalt (960 x 520 Design-Pixel, gehört dem Plugin), Fußleiste (globale Einstellungen,
        Hinweis, Pegel In/Out). Frei skalierbar 8 : 5, Hell/Dunkel nach Windows. */
    class Editor : public juce::AudioProcessorEditor,
                   private juce::Timer,
                   private juce::ChangeListener,
                   private i18n::Listener
    {
    public:
        Editor (pb::Processor&, Accent);
        ~Editor() override;

        static constexpr int designW = 960, designH = 600, headH = 48, footH = 30;
        static constexpr int contentY = headH + 1, contentH = designH - headH - 1 - footH - 1;   // 49, 520
        static constexpr int minW = 720, maxW = 1920;

        /** Fläche des Plugins (Design-Pixel 960 x 520, unter der Kopflinie). Wird bei Bypass gedimmt. */
        juce::Component& content();

        /** Hinweis in der Fußleiste (Schlüssel), z.B. "Drag the threshold in the history". */
        void setHintKey (const juce::String& key);
        void setFooterItems (std::vector<FooterItem>);

        const Look& look() const;
        Session& session()                                   { return sessionRef; }
        pb::Processor& getProcessor()                        { return processor; }
        float getScale() const                               { return (float) getWidth() / (float) designW; }

        void resized() override;
        void paint (juce::Graphics&) override;
        /** Strg+S/Cmd+S speichert das Preset (nicht, wenn der Editor in einem anderen steckt, z.B. FH Kette). */
        bool keyPressed (const juce::KeyPress&) override;

        /** Wie das Speichern-Symbol der Kopfzeile (für eigene Tasten/Menüs). */
        void savePreset();

    protected:
        /** Inhalt neu anordnen (nach Sprachwechsel, Bypass) - Design-Pixel. Standard: nichts. */
        virtual void layoutContent() {}
        /** Vom 30-Hz-Timer (Message-Thread): Anzeigen, Werte nachziehen. */
        virtual void tick() {}
        /** Nach Hell/Dunkel-Wechsel. */
        virtual void lookChanged() {}

    private:
        class Root;
        class Header;
        class Footer;
        class Content;
        void timerCallback() override;
        void changeListenerCallback (juce::ChangeBroadcaster*) override;
        void languageChanged() override;
        void updateLook();

        pb::Processor& processor;
        Accent accent;
        Session& sessionRef;
        LookAndFeel lookAndFeel;
        std::unique_ptr<Root> root;
        juce::TooltipWindow tooltips { this, 600 };
    };
}
