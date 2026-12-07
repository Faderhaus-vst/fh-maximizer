#pragma once

/*
    Gemeinsames Designsystem für alle eigenen Apps und Plugins.

    Kanonische Fassung: "D:\Claude Projekte\Design System\design" - von dort mit sync.ps1 in die Projekte
    kopiert. Änderungen bitte dort machen, nicht in den Kopien.

    1. Aufmerksamkeit über Schriftstärken
         ExtraBold  Überschriften / Inhaltsstruktur
         Bold       nur primäre Bedienelemente (Haupt-Buttons)
         Medium     Ausgleich bei Icons + Text (sekundäre Buttons, Tabs, Icon-Beschriftungen)
         Regular    Fließtext, Formularfelder
    2. Farben als semantische Tokens (Hell/Dunkel), Kontraste per Test nach WCAG geprüft
    3. Source Sans 3, Schriftgrößen nach der großen Sekunde (x 1,125, kaufmännisch gerundet)
    4. Eckenrundungen 4 / 8 / 10 / 16 / voll, Outline-Icons auf 20 x 20 mit 1,5 px Strich
*/

#include <juce_gui_basics/juce_gui_basics.h>
#include <optional>

namespace ds
{
//==============================================================================
// Typografie

enum class Weight { regular = 400, medium = 500, semiBold = 600, bold = 700, extraBold = 800 };   // semiBold: Alu-Labels

/** Schriftgröße eines Skalen-Tokens, z.B. fontSize (100) = 14 px, fontSize (1500) = 73 px.
    Stufen: 25, 50, 75, 100, 200, 300 ... 1500. Basis 14 px bei 100, je Stufe x 1,125. */
float fontSize (int token);

namespace size
{
    // vorberechnet (DesignSystemTest prüft, dass sie zur Formel passen)
    constexpr float s25 = 10, s50 = 11, s75 = 12, s100 = 14, s200 = 16, s300 = 18, s400 = 20, s500 = 22,
                    s600 = 25, s700 = 28, s800 = 32, s900 = 36, s1000 = 40, s1100 = 45, s1200 = 51,
                    s1300 = 58, s1400 = 65, s1500 = 73;
}

namespace lineHeight
{
    constexpr float ui = 1.2f;     // UI-Elemente (115-130 %)
    constexpr float body = 1.5f;   // Fließtext, Code
}

/** Source Sans 3 in der gewünschten Stärke (px-Größe wie im Web). */
juce::FontOptions font (float sizePx, Weight weight = Weight::regular);

/** Die Schrift als Typeface (z.B. für LookAndFeel::getTypefaceForFont). */
juce::Typeface::Ptr typeface (Weight weight = Weight::regular);

//==============================================================================
// Formen

namespace radius
{
    constexpr float small = 4.0f;        // Checkboxen, kleine Controls
    constexpr float medium = 8.0f;       // Standard: Felder, Karten, Buttons mit Ecken
    constexpr float large = 10.0f;       // Panels, Toolbars, Dropdown-Menüs
    constexpr float extraLarge = 16.0f;  // Dialoge
    inline float full (float height) { return height * 0.5f; }   // Pillen-Buttons, Suchleisten
}

constexpr float iconGrid = 20.0f;
constexpr float iconStroke = 1.5f;

//==============================================================================
// Farben

enum class ThemeMode { system, light, dark };

/** Semantische Farb-Tokens. Namen nach Einsatzzweck, nie nach Farbton. */
struct Palette
{
    juce::Colour backgroundBase;            // Fensterhintergrund
    juce::Colour backgroundLayer1;          // Flächen auf dem Hintergrund (Panels, Listen)
    juce::Colour backgroundLayer2;          // erhöhte Flächen (Karten, Menüs, Dialoge)

    juce::Colour neutralContentDefault;     // normaler Text, Icons
    juce::Colour neutralContentSubdued;     // Nebentext, Beschriftungen
    juce::Colour neutralContentDisabled;    // deaktiviert (von WCAG ausgenommen)

    juce::Colour neutralBackgroundDefault;  // sekundäre Buttons, Schalter aus
    juce::Colour neutralBackgroundHover;
    juce::Colour neutralBackgroundDown;

    juce::Colour borderDefault;             // Ränder von Eingabefeldern/Controls (>= 3:1)
    juce::Colour borderSubtle;              // Trennlinien, Kartenränder (dekorativ)

    juce::Colour accentBackgroundDefault;   // primäre Buttons, Schalter an, Füllungen
    juce::Colour accentBackgroundHover;
    juce::Colour accentBackgroundDown;
    juce::Colour accentContentDefault;      // Akzentfarbe als Text/Icon auf dem Hintergrund
    juce::Colour accentContentOnAccent;     // Text/Icon auf accentBackground

    juce::Colour focusIndicator;

    juce::Colour negativeContent;           // Fehler, Warnungen (Text)
    juce::Colour negativeBackground;        // Fehler-Flächen, Clip
    juce::Colour positiveContent;           // "läuft", "aktuell"
    juce::Colour noticeContent;             // Hinweise, "nicht verbunden"

    juce::Colour meterLow, meterMid, meterHigh;
    juce::Colour trackBackground;           // Slider-Schiene, Meter-Hintergrund
};

/** Graustufen-Tokens (gray-25 ... gray-1000) des aktuellen Themes. */
juce::Colour gray (int token);

/** Kategorische Farben (Diagramme, Markierungen): 100 Indigo, 200 Magenta, 400 Blau. */
juce::Colour categorical (int token);

/** Paletten für ein bestimmtes Theme (für Tests); im Code sonst palette() benutzen. */
const Palette& paletteFor (bool dark);

/** Palette des aktuellen Themes. */
const Palette& palette();

/** Kontrastverhältnis nach WCAG 2.x (1 ... 21). */
double contrastRatio (juce::Colour a, juce::Colour b);

//==============================================================================
/** Hell/Dunkel: folgt Windows (Einstellungen > Personalisierung > Farben > App-Modus), außer die App
    legt es fest. Meldet Wechsel an Listener (ChangeBroadcaster, auf dem Message-Thread). */
class Theme : public juce::ChangeBroadcaster,
              public juce::DeletedAtShutdown,
              private juce::DarkModeSettingListener
{
public:
    static Theme& get();
    static Theme* getIfExists();

    bool isDark() const { return dark; }
    ThemeMode getMode() const { return mode; }
    void setMode (ThemeMode);

    static juce::String modeToString (ThemeMode);
    static ThemeMode modeFromString (const juce::String&);

    ~Theme() override;

private:
    Theme();
    void darkModeSettingChanged() override;
    void update();

    static Theme* instance;
    ThemeMode mode = ThemeMode::system;
    bool dark = true;
};

inline bool isDark() { return Theme::get().isDark(); }

//==============================================================================
// Icons: Outline, 20 x 20, 1,5 px

enum class Icon
{
    plus, close, check, chevronUp, chevronDown, chevronLeft, chevronRight,
    power, save, settings, headphones, window, refresh, download, folder,
    play, trash, info, alert, speaker, speakerMute, menu, more, external, learn, link,
    search, bell, help, home, grid, layers, music, star, filter
};

/** Zeichnet ein Icon zentriert in 'area' (Rasterzelle 20 x 20, skaliert mit; Strich 1,5 px bei 20 px). */
void drawIcon (juce::Graphics&, Icon, juce::Rectangle<float> area, juce::Colour colour);

//==============================================================================
// Bausteine

/** Fläche mit Rundung und optionalem Rand. */
void fillPanel (juce::Graphics&, juce::Rectangle<float>, juce::Colour fill, float cornerRadius = radius::medium,
                juce::Colour border = juce::Colours::transparentBlack);

/** Rolle eines Labels: bestimmt Farbe (wechselt mit dem Theme) und Standard-Stärke. */
enum class TextRole { body, subdued, heading, accent, positive, notice, negative, disabled };

/** Setzt Rolle, Größe und Stärke (Standard: heading = ExtraBold, sonst Regular). Mehrfach aufrufbar,
    z.B. um einen Status von positive auf negative umzuschalten. */
void setTextRole (juce::Label&, TextRole, float sizePx = size::s100, std::optional<Weight> weight = std::nullopt);

/** Farbe zu einer Rolle im aktuellen Theme. */
juce::Colour colourFor (TextRole);

/** Eingabefeld im Standard-Look (Regular 14 px, Innenabstand, senkrecht zentriert). */
void styleTextEditor (juce::TextEditor&);

/** Windows-Titelleiste eines Fensters hell/dunkel passend zum Theme (nur echte Fenster). */
void updateTitleBar (juce::Component& topLevelWindow);

/** Eigenes Fenster anmelden: Hintergrund und Titelleiste wechseln mit dem Theme. Nach dem Sichtbarmachen aufrufen. */
inline const juce::Identifier themedWindowProperty { "ds-themed-window" };
void themeWindow (juce::ResizableWindow&);

/** Hauptfenster mit nahtloser Titelleiste (wie die Faderhaus-App): Windows 11 färbt die Leiste in der Hintergrundfarbe,
    ohne Titeltext und kleines Symbol - nur die Fensterknöpfe bleiben (nativ: Andocken, Snap-Layouts).
    Folgt Hell/Dunkel von selbst. Nach dem Sichtbarmachen aufrufen; ersetzt themeWindow. */
inline const juce::Identifier seamlessTitleBarProperty { "ds-seamless-title-bar" };
/** Fenster im Alu-Look (ds::alu::makeTitleBarSeamless / themeWindow): Hintergrund und Leiste in AluTheme::plateTop. */
inline const juce::Identifier aluWindowProperty { "ds-alu-window" };
void makeTitleBarSeamless (juce::ResizableWindow&);

/** Varianten für TextButtons: button.getProperties().set (ds::variantProperty, "primary"). */
inline const juce::Identifier variantProperty { "ds-variant" };
inline void makePrimary (juce::Button& b)   { b.getProperties().set (variantProperty, "primary"); }
inline void makeSecondary (juce::Button& b) { b.getProperties().set (variantProperty, "secondary"); }
inline void makeQuiet (juce::Button& b)     { b.getProperties().set (variantProperty, "quiet"); }
inline void makeNegative (juce::Button& b)  { b.getProperties().set (variantProperty, "negative"); }

/** Textfarbe eines (meist quiet) Buttons nach Rolle, z.B. Warnhinweis zum Anklicken. Folgt dem Theme. */
inline const juce::Identifier toneProperty { "ds-tone" };
inline void setTone (juce::Button& b, TextRole role) { b.getProperties().set (toneProperty, (int) role); b.repaint(); }

/** Knopf nur mit Icon (quiet, rund); als Schalter mit Akzentfarbe, wenn an. */
class IconButton : public juce::Button
{
public:
    IconButton (const juce::String& tooltip, Icon icon);

    void setIcon (Icon i)                       { icon = i; repaint(); }
    void setOnColour (juce::Colour c)           { onColour = c; hasOnColour = true; repaint(); }
    void setDrawBackground (bool b)             { drawBackground = b; repaint(); }

    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    Icon icon;
    juce::Colour onColour;
    bool hasOnColour = false, drawBackground = false;
};

//==============================================================================
/** Aussehen aller Standard-Controls nach dem Designsystem. Als Default-LookAndFeel setzen
    (App) bzw. im Editor mit setLookAndFeel (Plugin). Wechselt bei Theme-Änderung von selbst. */
class LookAndFeel : public juce::LookAndFeel_V4,
                    private juce::ChangeListener
{
public:
    LookAndFeel();
    ~LookAndFeel() override;

    /** Farben neu setzen (passiert automatisch bei Theme-Wechsel). */
    void applyTheme();

    /** Wird nach einem Theme-Wechsel aufgerufen (nach applyTheme und Neuzeichnen). */
    std::function<void()> onThemeChanged;

    // Schrift
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getAlertWindowTitleFont() override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getAlertWindowFont() override;
    juce::Font getTabButtonFont (juce::TabBarButton&, float height) override;

    // Buttons
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawTickBox (juce::Graphics&, juce::Component&, float x, float y, float w, float h,
                      bool ticked, bool enabled, bool over, bool down) override;

    // Auswahl, Menüs
    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawPopupMenuBackgroundWithOptions (juce::Graphics&, int width, int height, const juce::PopupMenu::Options&) override;
    void drawPopupMenuItemWithOptions (juce::Graphics&, const juce::Rectangle<int>& area, bool isHighlighted,
                                       const juce::PopupMenu::Item&, const juce::PopupMenu::Options&) override;
    void drawPopupMenuSectionHeaderWithOptions (juce::Graphics&, const juce::Rectangle<int>& area,
                                                const juce::String& sectionName, const juce::PopupMenu::Options&) override;
    int getPopupMenuBorderSizeWithOptions (const juce::PopupMenu::Options&) override;

    // Slider
    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos, float minPos,
                           float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPosProportional,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    int getSliderThumbRadius (juce::Slider&) override;

    void drawLabel (juce::Graphics&, juce::Label&) override;

    // Textfelder, Tooltips, Scrollbalken, Tabs, Dialoge
    void fillTextEditorBackground (juce::Graphics&, int width, int height, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int width, int height, juce::TextEditor&) override;
    void drawTooltip (juce::Graphics&, const juce::String& text, int width, int height) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height, bool isScrollbarVertical,
                        int thumbStartPosition, int thumbSize, bool isMouseOver, bool isMouseDown) override;
    void drawTabButton (juce::TabBarButton&, juce::Graphics&, bool isMouseOver, bool isMouseDown) override;
    void drawTabAreaBehindFrontButton (juce::TabbedButtonBar&, juce::Graphics&, int w, int h) override;
    int getTabButtonBestWidth (juce::TabBarButton&, int tabDepth) override;
    void drawAlertBox (juce::Graphics&, juce::AlertWindow&, const juce::Rectangle<int>& textArea, juce::TextLayout&) override;
    void drawProgressBar (juce::Graphics&, juce::ProgressBar&, int width, int height, double progress, const juce::String& textToShow) override;
    void drawCallOutBoxBackground (juce::CallOutBox&, juce::Graphics&, const juce::Path&, juce::Image&) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
};

/** Alle offenen Fenster neu einfärben (nach einem Theme-Wechsel). */
void refreshAllWindows();
}
