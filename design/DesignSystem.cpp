#include "DesignSystem.h"
#include "DesignFonts.h"
#include "AluTheme.h"

using namespace juce;

namespace ds
{
namespace
{
    /** Fensterhintergrund/Titelleiste: Alu-Fenster in plateTop, sonst backgroundBase. */
    Colour windowColourFor (const Component& c)
    {
        return c.getProperties()[aluWindowProperty] ? AluTheme::get (isDark()).plateTop : palette().backgroundBase;
    }

    Colour titleTextColourFor (const Component& c)
    {
        return c.getProperties()[aluWindowProperty] ? AluTheme::get (isDark()).textLabel : palette().neutralContentSubdued;
    }
}

//==============================================================================
// Typografie

float fontSize (int token)
{
    // Basis: Stufe 100 = 14 px. Jede Stufe darüber (200, 300, ...) x 1,125, darunter (75, 50, 25) / 1,125.
    // Gerechnet wird ungerundet weiter, gerundet wird erst das Ergebnis (kaufmännisch).
    int steps = 0;

    if (token >= 100)       steps = token / 100 - 1;
    else if (token == 75)   steps = -1;
    else if (token == 50)   steps = -2;
    else if (token == 25)   steps = -3;
    else                    jassertfalse;

    return (float) std::floor (14.0 * std::pow (1.125, steps) + 0.5);
}

namespace
{
    // DeletedAtShutdown: wird beim Herunterfahren von JUCE freigegeben (wichtig in Plugins, die mehrfach
    // geladen und entladen werden) und bei Bedarf neu angelegt.
    struct Typefaces : public DeletedAtShutdown
    {
        ~Typefaces() override { instance = nullptr; }

        static inline Typefaces* instance = nullptr;

        Typefaces()
        {
            base = Typeface::createSystemTypefaceFor (DesignFonts::SourceSans3VFUpright_ttf,
                                                      (size_t) DesignFonts::SourceSans3VFUpright_ttfSize);

            for (auto w : { Weight::regular, Weight::medium, Weight::semiBold, Weight::bold, Weight::extraBold })
            {
                Typeface::Ptr t;

                if (base != nullptr)
                {
                    const FontVariableSetting setting { "wght", (float) (int) w };
                    t = base->cloneWithVariableSettings (Span<const FontVariableSetting> (&setting, 1));
                }

                byWeight[(size_t) index (w)] = t != nullptr ? t : base;
            }
        }

        static int index (Weight w)
        {
            switch (w)
            {
                case Weight::regular:   return 0;
                case Weight::medium:    return 1;
                case Weight::semiBold:  return 2;
                case Weight::bold:      return 3;
                case Weight::extraBold: return 4;
            }
            return 0;
        }

        Typeface::Ptr base;
        std::array<Typeface::Ptr, 5> byWeight;
    };

    Typefaces& typefaces()
    {
        if (Typefaces::instance == nullptr)
            Typefaces::instance = new Typefaces();

        return *Typefaces::instance;
    }
}

Typeface::Ptr typeface (Weight weight)
{
    return typefaces().byWeight[(size_t) Typefaces::index (weight)];
}

FontOptions font (float sizePx, Weight weight)
{
    if (auto t = typeface (weight))
        return FontOptions (t).withPointHeight (sizePx);

    return FontOptions().withPointHeight (sizePx).withStyle (weight >= Weight::bold ? "Bold" : "Regular");
}

//==============================================================================
// Farben

namespace
{
    constexpr int grayTokens[] = { 25, 50, 75, 100, 200, 300, 400, 500, 600, 700, 800, 900, 1000 };

    // Graustufen hell / dunkel
    constexpr uint32 grayLight[] = { 0xffffffff, 0xfff8f8f8, 0xfff3f3f3, 0xffe9e9e9, 0xffe1e1e1, 0xffdadada, 0xffc6c6c6,
                                     0xff8f8f8f, 0xff717171, 0xff505050, 0xff292929, 0xff131313, 0xff000000 };
    constexpr uint32 grayDark[]  = { 0xff111111, 0xff1b1b1b, 0xff222222, 0xff2c2c2c, 0xff323232, 0xff393939, 0xff444444,
                                     0xff6d6d6d, 0xff8a8a8a, 0xffafafaf, 0xffdbdbdb, 0xfff2f2f2, 0xffffffff };

    Colour grayFor (bool dark, int token)
    {
        for (size_t i = 0; i < std::size (grayTokens); ++i)
            if (grayTokens[i] == token)
                return Colour (dark ? grayDark[i] : grayLight[i]);

        jassertfalse;
        return Colours::magenta;
    }

    Palette makePalette (bool dark)
    {
        auto g = [dark] (int t) { return grayFor (dark, t); };
        Palette p;

        p.backgroundBase           = dark ? g (25) : g (75);
        p.backgroundLayer1         = dark ? g (50) : g (50);
        p.backgroundLayer2         = dark ? g (75) : g (25);

        p.neutralContentDefault    = g (800);
        p.neutralContentSubdued    = g (700);
        p.neutralContentDisabled   = dark ? g (500) : g (400);

        p.neutralBackgroundDefault = dark ? g (200) : g (100);
        p.neutralBackgroundHover   = dark ? g (300) : g (200);
        p.neutralBackgroundDown    = dark ? g (400) : g (300);

        p.borderDefault            = dark ? g (600) : g (600);
        p.borderSubtle             = dark ? g (200) : g (200);

        // Akzent: categorical-100 Indigo
        p.accentBackgroundDefault  = dark ? Colour (0xff99a1ff) : Colour (0xff5424db);
        p.accentBackgroundHover    = dark ? Colour (0xffb0b6ff) : Colour (0xff4719c4);
        p.accentBackgroundDown     = dark ? Colour (0xffc5c9ff) : Colour (0xff3c14aa);
        p.accentContentDefault     = dark ? Colour (0xff99a1ff) : Colour (0xff5424db);
        p.accentContentOnAccent    = dark ? g (25) : g (25);   // dunkel: fast schwarz auf hellem Indigo, hell: weiß

        p.focusIndicator           = p.accentContentDefault;

        p.negativeContent          = dark ? Colour (0xffff7b72) : Colour (0xffc4281c);
        p.negativeBackground       = dark ? Colour (0xffc4281c) : Colour (0xffc4281c);
        p.positiveContent          = dark ? Colour (0xff4cc98a) : Colour (0xff10784a);
        p.noticeContent            = dark ? Colour (0xfff2a33a) : Colour (0xff9a5400);

        p.meterLow                 = dark ? Colour (0xff4cc98a) : Colour (0xff1c9a62);
        p.meterMid                 = dark ? Colour (0xfff2c94c) : Colour (0xffd9a400);
        p.meterHigh                = dark ? Colour (0xffff5b4f) : Colour (0xffd7372b);
        p.trackBackground          = dark ? g (300) : g (200);
        return p;
    }
}

Colour gray (int token)          { return grayFor (isDark(), token); }

Colour categorical (int token)
{
    const bool dark = isDark();

    switch (token)
    {
        case 100: return dark ? Colour (0xff99a1ff) : Colour (0xff5424db);   // Indigo
        case 200: return dark ? Colour (0xffff3377) : Colour (0xffd92361);   // Magenta
        case 400: return dark ? Colour (0xff345bf8) : Colour (0xff5d89ff);   // Blau
        default:  jassertfalse; return Colours::magenta;
    }
}

const Palette& paletteFor (bool dark)
{
    static const Palette light = makePalette (false), darkPalette = makePalette (true);
    return dark ? darkPalette : light;
}

const Palette& palette() { return paletteFor (isDark()); }

double contrastRatio (Colour a, Colour b)
{
    auto luminance = [] (Colour c)
    {
        auto channel = [] (uint8 v)
        {
            const double s = v / 255.0;
            return s <= 0.04045 ? s / 12.92 : std::pow ((s + 0.055) / 1.055, 2.4);
        };

        return 0.2126 * channel (c.getRed()) + 0.7152 * channel (c.getGreen()) + 0.0722 * channel (c.getBlue());
    };

    const double la = luminance (a), lb = luminance (b);
    return (jmax (la, lb) + 0.05) / (jmin (la, lb) + 0.05);
}

//==============================================================================
// Theme

Theme* Theme::instance = nullptr;

Theme& Theme::get()
{
    if (instance == nullptr)
        instance = new Theme();

    return *instance;
}

Theme* Theme::getIfExists() { return instance; }

Theme::Theme()
{
    // Für Tests/Bilder: DS_THEME=light|dark erzwingt ein Theme (wirkt auch in Plugins, die ein Host lädt)
    if (const auto forced = SystemStats::getEnvironmentVariable ("DS_THEME", {}); forced.isNotEmpty())
        mode = modeFromString (forced);

    Desktop::getInstance().addDarkModeSettingListener (this);
    dark = ! (mode == ThemeMode::light || (mode == ThemeMode::system && ! Desktop::getInstance().isDarkModeActive()));
}

Theme::~Theme()
{
    // DeletedAtShutdown löscht in umgekehrter Reihenfolge -> Desktop existiert hier noch
    Desktop::getInstance().removeDarkModeSettingListener (this);
    instance = nullptr;
}

void Theme::setMode (ThemeMode m)
{
    mode = m;
    update();
}

void Theme::darkModeSettingChanged()
{
    update();
}

void Theme::update()
{
    const bool newDark = mode == ThemeMode::dark  ? true
                       : mode == ThemeMode::light ? false
                                                  : Desktop::getInstance().isDarkModeActive();

    if (newDark != dark)
    {
        dark = newDark;
        sendChangeMessage();
    }
}

String Theme::modeToString (ThemeMode m)
{
    return m == ThemeMode::light ? "light" : m == ThemeMode::dark ? "dark" : "system";
}

ThemeMode Theme::modeFromString (const String& s)
{
    return s == "light" ? ThemeMode::light : s == "dark" ? ThemeMode::dark : ThemeMode::system;
}

void refreshAllWindows()
{
    auto& desktop = Desktop::getInstance();

    for (int i = 0; i < desktop.getNumComponents(); ++i)
        if (auto* c = desktop.getComponent (i))
        {
            updateTitleBar (*c);

            // Fenster des eigenen Programms (nicht Plugin-Fenster fremder Hersteller): Hintergrund mitwechseln
            if (auto* rw = dynamic_cast<ResizableWindow*> (c))
                if (rw->getProperties()[themedWindowProperty])
                    rw->setBackgroundColour (windowColourFor (*rw));

            c->sendLookAndFeelChange();
            c->repaint();
        }
}

//==============================================================================
// Text

namespace
{
    const Identifier roleProperty { "ds-role" };
}

Colour colourFor (TextRole role)
{
    const auto& p = palette();

    switch (role)
    {
        case TextRole::body:     return p.neutralContentDefault;
        case TextRole::heading:  return p.neutralContentDefault;
        case TextRole::subdued:  return p.neutralContentSubdued;
        case TextRole::accent:   return p.accentContentDefault;
        case TextRole::positive: return p.positiveContent;
        case TextRole::notice:   return p.noticeContent;
        case TextRole::negative: return p.negativeContent;
        case TextRole::disabled: return p.neutralContentDisabled;
    }

    return p.neutralContentDefault;
}

void setTextRole (Label& l, TextRole role, float sizePx, std::optional<Weight> weight)
{
    const auto w = weight.value_or (role == TextRole::heading ? Weight::extraBold : Weight::regular);
    l.setFont (font (sizePx, w));
    l.getProperties().set (roleProperty, (int) role);
    l.removeColour (Label::textColourId);
    l.repaint();
}

void styleTextEditor (TextEditor& te)
{
    te.setFont (font (size::s100));
    te.applyFontToAllText (font (size::s100));
    te.setIndents (10, 0);
    te.setJustification (Justification::centredLeft);
}

#if ! JUCE_WINDOWS
void setNativeTitleBarDark (void*, bool) {}
void setNativeTitleBarSeamless (void*, uint32, uint32) {}
#else
void setNativeTitleBarDark (void* hwnd, bool dark);                          // DesignSystemWin.cpp
void setNativeTitleBarSeamless (void* hwnd, uint32 background, uint32 text);  // DesignSystemWin.cpp
#endif

void updateTitleBar (Component& c)
{
    if (auto* peer = c.getPeer())
        if (c.isOnDesktop() && c.getParentComponent() == nullptr && (peer->getStyleFlags() & ComponentPeer::windowHasTitleBar) != 0)
        {
            setNativeTitleBarDark (peer->getNativeHandle(), isDark());

            if (c.getProperties()[seamlessTitleBarProperty])
                setNativeTitleBarSeamless (peer->getNativeHandle(), windowColourFor (c).getARGB(),
                                           titleTextColourFor (c).getARGB());
        }
}

void makeTitleBarSeamless (ResizableWindow& w)
{
    w.getProperties().set (seamlessTitleBarProperty, true);
    themeWindow (w);
}

void themeWindow (ResizableWindow& w)
{
    w.getProperties().set (themedWindowProperty, true);
    w.setBackgroundColour (windowColourFor (w));
    updateTitleBar (w);
}

//==============================================================================
void fillPanel (Graphics& g, Rectangle<float> r, Colour fill, float cornerRadius, Colour border)
{
    g.setColour (fill);
    g.fillRoundedRectangle (r, cornerRadius);

    if (! border.isTransparent())
    {
        g.setColour (border);
        g.drawRoundedRectangle (r.reduced (0.5f), cornerRadius, 1.0f);
    }
}

//==============================================================================
IconButton::IconButton (const String& tooltip, Icon i) : Button (tooltip), icon (i)
{
    setTooltip (tooltip);
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void IconButton::paintButton (Graphics& g, bool over, bool down)
{
    const auto& p = palette();
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = getToggleState();
    const auto onC = hasOnColour ? onColour : p.accentContentDefault;
    const float r = radius::full (jmin (b.getWidth(), b.getHeight()));

    if (on)
        fillPanel (g, b, onC.withAlpha (down ? 0.32f : over ? 0.26f : 0.18f), r);
    else if (drawBackground || over)
        fillPanel (g, b, down ? p.neutralBackgroundDown : over ? p.neutralBackgroundHover : p.neutralBackgroundDefault, r);

    auto fg = on ? onC : p.neutralContentDefault;
    if (! isEnabled())
        fg = p.neutralContentDisabled;

    const float iconSize = jmin (iconGrid, jmin (b.getWidth(), b.getHeight()) - 6.0f);
    drawIcon (g, icon, Rectangle<float> (iconSize, iconSize).withCentre (b.getCentre()), fg);
}

//==============================================================================
// LookAndFeel

namespace
{
    String variantOf (const Component& c)
    {
        return c.getProperties()[variantProperty].toString();
    }

    void outlineRounded (Graphics& g, Rectangle<float> r, float radius, Colour c, float thickness)
    {
        g.setColour (c);
        g.drawRoundedRectangle (r.reduced (thickness * 0.5f), radius, thickness);
    }
}

LookAndFeel::LookAndFeel()
{
    applyTheme();
    Theme::get().addChangeListener (this);
}

LookAndFeel::~LookAndFeel()
{
    if (auto* t = Theme::getIfExists())
        t->removeChangeListener (this);
}

void LookAndFeel::changeListenerCallback (ChangeBroadcaster*)
{
    applyTheme();
    refreshAllWindows();

    if (onThemeChanged)
        onThemeChanged();
}

void LookAndFeel::applyTheme()
{
    const auto& p = palette();

    auto scheme = isDark() ? getDarkColourScheme() : getLightColourScheme();
    scheme.setUIColour (ColourScheme::windowBackground, p.backgroundBase);
    scheme.setUIColour (ColourScheme::widgetBackground, p.backgroundLayer2);
    scheme.setUIColour (ColourScheme::menuBackground, p.backgroundLayer2);
    scheme.setUIColour (ColourScheme::outline, p.borderDefault);
    scheme.setUIColour (ColourScheme::defaultText, p.neutralContentDefault);
    scheme.setUIColour (ColourScheme::defaultFill, p.accentBackgroundDefault);
    scheme.setUIColour (ColourScheme::highlightedText, p.accentContentOnAccent);
    scheme.setUIColour (ColourScheme::highlightedFill, p.accentBackgroundDefault);
    scheme.setUIColour (ColourScheme::menuText, p.neutralContentDefault);
    setColourScheme (scheme);

    const std::initializer_list<std::pair<int, Colour>> themeColours
    {
        { ResizableWindow::backgroundColourId, p.backgroundBase },
        { DocumentWindow::textColourId, p.neutralContentDefault },
        { Label::textColourId, p.neutralContentDefault },
        { Label::backgroundColourId, Colours::transparentBlack },
        { Label::outlineColourId, Colours::transparentBlack },
        { TextButton::buttonColourId, p.neutralBackgroundDefault },
        { TextButton::buttonOnColourId, p.accentBackgroundDefault },
        { TextButton::textColourOffId, p.neutralContentDefault },
        { TextButton::textColourOnId, p.accentContentOnAccent },
        { ToggleButton::textColourId, p.neutralContentDefault },
        { ToggleButton::tickColourId, p.accentContentOnAccent },
        { ToggleButton::tickDisabledColourId, p.neutralContentDisabled },
        { ComboBox::backgroundColourId, p.backgroundLayer2 },
        { ComboBox::textColourId, p.neutralContentDefault },
        { ComboBox::outlineColourId, p.borderDefault },
        { ComboBox::arrowColourId, p.neutralContentSubdued },
        { ComboBox::buttonColourId, p.neutralBackgroundDefault },
        { ComboBox::focusedOutlineColourId, p.focusIndicator },
        // Menüs leicht durchsichtig, damit das Fenster abgerundete Ecken bekommt
        { PopupMenu::backgroundColourId, p.backgroundLayer2.withAlpha (0.995f) },
        { PopupMenu::textColourId, p.neutralContentDefault },
        { PopupMenu::headerTextColourId, p.neutralContentSubdued },
        { PopupMenu::highlightedBackgroundColourId, p.neutralBackgroundHover },
        { PopupMenu::highlightedTextColourId, p.neutralContentDefault },
        { Slider::backgroundColourId, p.trackBackground },
        { Slider::trackColourId, p.accentBackgroundDefault },
        { Slider::thumbColourId, p.accentBackgroundDefault },
        { Slider::rotarySliderFillColourId, p.accentBackgroundDefault },
        { Slider::rotarySliderOutlineColourId, p.trackBackground },
        { Slider::textBoxTextColourId, p.neutralContentDefault },
        { Slider::textBoxBackgroundColourId, Colours::transparentBlack },
        { Slider::textBoxOutlineColourId, Colours::transparentBlack },
        { Slider::textBoxHighlightColourId, p.accentBackgroundDefault.withAlpha (0.35f) },
        { TextEditor::backgroundColourId, p.backgroundLayer2 },
        { TextEditor::textColourId, p.neutralContentDefault },
        { TextEditor::outlineColourId, p.borderDefault },
        { TextEditor::focusedOutlineColourId, p.focusIndicator },
        { TextEditor::highlightColourId, p.accentBackgroundDefault.withAlpha (0.35f) },
        { TextEditor::highlightedTextColourId, p.neutralContentDefault },
        { CaretComponent::caretColourId, p.accentContentDefault },
        { ListBox::backgroundColourId, p.backgroundLayer1 },
        { ListBox::textColourId, p.neutralContentDefault },
        { ListBox::outlineColourId, p.borderSubtle },
        { ScrollBar::thumbColourId, p.borderDefault },
        { TooltipWindow::backgroundColourId, p.backgroundLayer2 },
        { TooltipWindow::textColourId, p.neutralContentDefault },
        { TooltipWindow::outlineColourId, p.borderSubtle },
        { AlertWindow::backgroundColourId, p.backgroundLayer2.withAlpha (0.995f) },
        { AlertWindow::textColourId, p.neutralContentDefault },
        { AlertWindow::outlineColourId, p.borderSubtle },
        { TabbedComponent::backgroundColourId, Colours::transparentBlack },
        { TabbedComponent::outlineColourId, Colours::transparentBlack },
        { TabbedButtonBar::tabOutlineColourId, Colours::transparentBlack },
        { TabbedButtonBar::frontOutlineColourId, Colours::transparentBlack },
        { TabbedButtonBar::tabTextColourId, p.neutralContentSubdued },
        { TabbedButtonBar::frontTextColourId, p.neutralContentDefault },
        { ProgressBar::backgroundColourId, p.trackBackground },
        { ProgressBar::foregroundColourId, p.accentBackgroundDefault },
        { HyperlinkButton::textColourId, p.accentContentDefault },
        { DirectoryContentsDisplayComponent::highlightColourId, p.neutralBackgroundHover },
        { DirectoryContentsDisplayComponent::textColourId, p.neutralContentDefault },
        { FileChooserDialogBox::titleTextColourId, p.neutralContentDefault },
        { GroupComponent::outlineColourId, p.borderSubtle },
        { GroupComponent::textColourId, p.neutralContentSubdued },
    };

    for (auto& [id, colour] : themeColours)
        setColour (id, colour);
}

//==============================================================================
Typeface::Ptr LookAndFeel::getTypefaceForFont (const Font& f)
{
    // Alle Standard-Schriften (ohne eigene Schriftart) werden Source Sans 3
    if (f.getTypefaceName() == Font::getDefaultSansSerifFontName() || f.getTypefaceName().isEmpty())
        if (auto t = typeface (f.isBold() ? Weight::bold : Weight::regular))
            return t;

    return LookAndFeel_V4::getTypefaceForFont (f);
}

Font LookAndFeel::getTextButtonFont (TextButton& b, int buttonHeight)
{
    const auto v = variantOf (b);
    const bool strong = v == "primary" || v == "negative";
    return font (jmin (size::s100, (float) buttonHeight * 0.6f), strong ? Weight::bold : Weight::medium);
}

Font LookAndFeel::getLabelFont (Label& l)
{
    // eigene Schrift des Labels respektieren, aber auf Source Sans 3 umlenken (getTypefaceForFont)
    return l.getFont();
}

Font LookAndFeel::getComboBoxFont (ComboBox& box)          { return font (jmin (size::s100, (float) box.getHeight() * 0.55f)); }
Font LookAndFeel::getPopupMenuFont()                       { return font (size::s100); }
Font LookAndFeel::getAlertWindowTitleFont()                { return font (size::s300, Weight::extraBold); }
Font LookAndFeel::getAlertWindowMessageFont()              { return font (size::s100); }
Font LookAndFeel::getAlertWindowFont()                     { return font (size::s100); }
Font LookAndFeel::getTabButtonFont (TabBarButton&, float h) { return font (jmin (size::s100, h * 0.5f), Weight::medium); }

//==============================================================================
void LookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    const auto& p = palette();
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const float rad = radius::full (r.getHeight());
    const auto v = variantOf (b);
    const bool on = b.getToggleState() && b.getClickingTogglesState();

    Colour fill, border;

    if (v == "primary" || on)
        fill = down ? p.accentBackgroundDown : over ? p.accentBackgroundHover : p.accentBackgroundDefault;
    else if (v == "negative")
        fill = p.negativeBackground.withMultipliedBrightness (down ? 0.85f : over ? 0.93f : 1.0f);
    else if (v == "quiet")
        fill = down ? p.neutralBackgroundDown : over ? p.neutralBackgroundHover : Colours::transparentBlack;
    else
        fill = down ? p.neutralBackgroundDown : over ? p.neutralBackgroundHover : p.neutralBackgroundDefault;

    if (! b.isEnabled())
        fill = fill.isTransparent() ? fill : p.neutralBackgroundDefault.withAlpha (0.6f);

    fillPanel (g, r, fill, rad, border);

    if (b.hasKeyboardFocus (true) && b.isShowing())
        outlineRounded (g, r.expanded (0.0f), rad, p.focusIndicator, 2.0f);
}

void LookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    const auto& p = palette();
    const auto v = variantOf (b);
    const bool on = b.getToggleState() && b.getClickingTogglesState();

    Colour c = (v == "primary" || on) ? p.accentContentOnAccent
             : v == "negative"        ? Colours::white
                                      : p.neutralContentDefault;

    if (b.getProperties().contains (toneProperty) && ! (v == "primary" || on))
        c = colourFor ((TextRole) (int) b.getProperties()[toneProperty]);

    if (! b.isEnabled())
        c = p.neutralContentDisabled;

    const auto f = getTextButtonFont (b, b.getHeight());
    g.setFont (f);
    g.setColour (c);

    const int pad = jmin (16, b.getHeight() / 2);
    const int lines = jmax (1, (int) ((float) b.getHeight() / (f.getHeight() * lineHeight::ui)));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (pad, 0), Justification::centred, lines, 0.8f);
}

void LookAndFeel::drawTickBox (Graphics& g, Component& c, float x, float y, float w, float h,
                               bool ticked, bool enabled, bool over, bool)
{
    const auto& p = palette();
    auto box = Rectangle<float> (x, y, w, h).reduced (0.75f);

    if (ticked)
    {
        fillPanel (g, box, enabled ? (over ? p.accentBackgroundHover : p.accentBackgroundDefault) : p.neutralContentDisabled, radius::small);
        drawIcon (g, Icon::check, box.reduced (1.0f), p.accentContentOnAccent);
    }
    else
    {
        fillPanel (g, box, p.backgroundLayer2, radius::small);
        outlineRounded (g, box, radius::small, enabled ? (over ? p.neutralContentSubdued : p.borderDefault) : p.neutralContentDisabled, iconStroke);
    }

    if (c.hasKeyboardFocus (false))
        outlineRounded (g, box.expanded (2.5f), radius::small + 2.0f, p.focusIndicator, 2.0f);
}

void LookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool down)
{
    const auto& p = palette();
    const float boxSize = jmin (18.0f, (float) b.getHeight() - 4.0f);
    const auto box = Rectangle<float> (2.0f, ((float) b.getHeight() - boxSize) * 0.5f, boxSize, boxSize);

    drawTickBox (g, b, box.getX(), box.getY(), box.getWidth(), box.getHeight(), b.getToggleState(), b.isEnabled(), over, down);

    g.setColour (b.isEnabled() ? p.neutralContentDefault : p.neutralContentDisabled);
    g.setFont (font (jmin (size::s100, (float) b.getHeight() * 0.7f)));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft (roundToInt (box.getRight()) + 8),
                      Justification::centredLeft, 2, 0.9f);
}

//==============================================================================
void LookAndFeel::drawComboBox (Graphics& g, int width, int height, bool, int, int, int, int, ComboBox& box)
{
    const auto& p = palette();
    auto r = Rectangle<float> (0, 0, (float) width, (float) height).reduced (0.5f);
    const bool focused = box.hasKeyboardFocus (true);

    fillPanel (g, r, box.findColour (ComboBox::backgroundColourId), radius::medium);
    outlineRounded (g, r, radius::medium, focused ? p.focusIndicator : box.findColour (ComboBox::outlineColourId), focused ? 2.0f : 1.0f);

    const float iconSize = jmin (iconGrid, (float) height - 8.0f);
    drawIcon (g, Icon::chevronDown,
              Rectangle<float> (iconSize, iconSize).withCentre ({ (float) width - 8.0f - iconSize * 0.5f, (float) height * 0.5f }),
              box.isEnabled() ? p.neutralContentSubdued : p.neutralContentDisabled);
}

void LookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (4, 1, box.getWidth() - 34, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

void LookAndFeel::drawPopupMenuBackgroundWithOptions (Graphics& g, int width, int height, const PopupMenu::Options&)
{
    const auto& p = palette();
    g.fillAll (Colours::transparentBlack);
    fillPanel (g, Rectangle<float> (0, 0, (float) width, (float) height), p.backgroundLayer2, radius::large, p.borderSubtle);
}

int LookAndFeel::getPopupMenuBorderSizeWithOptions (const PopupMenu::Options&) { return 6; }

void LookAndFeel::drawPopupMenuItemWithOptions (Graphics& g, const Rectangle<int>& area, bool highlighted,
                                                const PopupMenu::Item& item, const PopupMenu::Options&)
{
    const auto& p = palette();

    if (item.isSeparator)
    {
        g.setColour (p.borderSubtle);
        g.fillRect (area.reduced (8, 0).withSizeKeepingCentre (area.getWidth() - 16, 1).toFloat());
        return;
    }

    auto r = area.reduced (4, 1).toFloat();

    if (highlighted && item.isEnabled)
        fillPanel (g, r, p.neutralBackgroundHover, radius::medium);

    const auto textColour = item.isEnabled ? (item.colour.isTransparent() ? p.neutralContentDefault : item.colour)
                                           : p.neutralContentDisabled;

    auto content = r.reduced (8, 0);
    auto tickArea = content.removeFromLeft (20);

    if (item.isTicked)
        drawIcon (g, Icon::check, tickArea.withSizeKeepingCentre (16, 16), p.accentContentDefault);

    content.removeFromLeft (6);

    if (item.subMenu != nullptr)
        drawIcon (g, Icon::chevronRight, content.removeFromRight (16).withSizeKeepingCentre (16, 16), p.neutralContentSubdued);

    if (item.shortcutKeyDescription.isNotEmpty())
    {
        g.setFont (font (size::s75));
        g.setColour (p.neutralContentSubdued);
        g.drawText (item.shortcutKeyDescription, content, Justification::centredRight);
    }

    g.setFont (font (size::s100));
    g.setColour (textColour);
    g.drawFittedText (item.text, content.toNearestInt(), Justification::centredLeft, 1);
}

void LookAndFeel::drawPopupMenuSectionHeaderWithOptions (Graphics& g, const Rectangle<int>& area,
                                                        const String& sectionName, const PopupMenu::Options&)
{
    g.setFont (font (size::s75, Weight::extraBold));
    g.setColour (palette().neutralContentSubdued);
    g.drawFittedText (sectionName.toUpperCase(), area.reduced (12, 0).withTrimmedTop (4), Justification::centredLeft, 1);
}

//==============================================================================
void LookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int width, int height, float sliderPos, float minPos,
                                    float maxPos, Slider::SliderStyle style, Slider& s)
{
    if (style != Slider::LinearHorizontal && style != Slider::LinearVertical && style != Slider::LinearBar)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minPos, maxPos, style, s);
        return;
    }

    const auto& p = palette();
    const bool enabled = s.isEnabled();
    const auto bounds = Rectangle<int> (x, y, width, height).toFloat();
    const bool vertical = style == Slider::LinearVertical;
    const float track = 4.0f;

    if (style == Slider::LinearBar)
    {
        fillPanel (g, bounds, p.trackBackground, radius::medium);
        g.saveState();
        g.reduceClipRegion (bounds.withRight (sliderPos).toNearestInt());
        fillPanel (g, bounds, enabled ? p.accentBackgroundDefault : p.neutralContentDisabled, radius::medium);
        g.restoreState();
        return;
    }

    Rectangle<float> rail, fillRect;

    if (vertical)
    {
        rail = Rectangle<float> (track, bounds.getHeight()).withCentre (bounds.getCentre());
        fillRect = rail.withTop (sliderPos);
    }
    else
    {
        rail = Rectangle<float> (bounds.getWidth(), track).withCentre (bounds.getCentre());
        fillRect = rail.withRight (sliderPos);
    }

    fillPanel (g, rail, p.trackBackground, radius::full (track));
    fillPanel (g, fillRect, enabled ? p.accentBackgroundDefault : p.neutralContentDisabled, radius::full (track));

    // Griff: Kreis (waagerecht) bzw. Pille (senkrecht, Mischpult-Fader)
    const auto centre = vertical ? Point<float> (bounds.getCentreX(), sliderPos) : Point<float> (sliderPos, bounds.getCentreY());
    const auto thumb = vertical ? Rectangle<float> (jmin (30.0f, bounds.getWidth() - 2.0f), 16.0f).withCentre (centre)
                                : Rectangle<float> (16.0f, 16.0f).withCentre (centre);

    fillPanel (g, thumb, p.backgroundLayer2, radius::full (thumb.getHeight()));
    outlineRounded (g, thumb, radius::full (thumb.getHeight()), enabled ? p.accentBackgroundDefault : p.neutralContentDisabled, 2.0f);

    if (s.hasKeyboardFocus (false))
        outlineRounded (g, thumb.expanded (3.0f), radius::full (thumb.getHeight() + 6.0f), p.focusIndicator, 2.0f);
}

int LookAndFeel::getSliderThumbRadius (Slider& s)
{
    return s.isVertical() ? 8 : 8;
}

void LookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int width, int height, float pos,
                                    float startAngle, float endAngle, Slider& s)
{
    const auto& p = palette();
    const bool enabled = s.isEnabled();
    auto bounds = Rectangle<int> (x, y, width, height).toFloat().reduced (4.0f);
    const float r = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float arcW = jmax (3.0f, r * 0.1f);

    // Bereich mit Null in der Mitte (z.B. -24..+24 dB, Pan): Bogen von der Null aus, nicht vom Anfang
    float origin = startAngle;
    if (s.getMinimum() < 0.0 && s.getMaximum() > 0.0)
        origin = startAngle + (float) s.valueToProportionOfLength (0.0) * (endAngle - startAngle);

    Path bg, val;
    bg.addCentredArc (c.x, c.y, r - arcW * 0.5f, r - arcW * 0.5f, 0, startAngle, endAngle, true);
    val.addCentredArc (c.x, c.y, r - arcW * 0.5f, r - arcW * 0.5f, 0, jmin (origin, angle), jmax (origin, angle), true);

    const PathStrokeType stroke (arcW, PathStrokeType::curved, PathStrokeType::rounded);
    g.setColour (p.trackBackground);
    g.strokePath (bg, stroke);
    g.setColour (enabled ? p.accentBackgroundDefault : p.neutralContentDisabled);
    g.strokePath (val, stroke);

    // Knopf
    const float kr = r - arcW - 5.0f;
    const auto knob = Rectangle<float> (kr * 2.0f, kr * 2.0f).withCentre (c);
    fillPanel (g, knob, p.backgroundLayer2, kr);
    outlineRounded (g, knob, kr, p.borderDefault, iconStroke);

    const auto dir = Point<float> (std::sin (angle), -std::cos (angle));
    g.setColour (enabled ? p.neutralContentDefault : p.neutralContentDisabled);
    g.drawLine (Line<float> (c + dir * (kr * 0.35f), c + dir * (kr * 0.8f)), 2.0f);

    if (s.hasKeyboardFocus (false))
        outlineRounded (g, bounds.expanded (2.0f), r + 2.0f, p.focusIndicator, 2.0f);
}

Label* LookAndFeel::createSliderTextBox (Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (font (size::s100));
    l->setColour (Label::outlineColourId, Colours::transparentBlack);
    l->setColour (Label::backgroundColourId, Colours::transparentBlack);
    l->setColour (Label::textColourId, palette().neutralContentDefault);
    l->setColour (Label::outlineWhenEditingColourId, palette().focusIndicator);
    l->setColour (TextEditor::backgroundColourId, palette().backgroundLayer2);
    return l;
}

//==============================================================================
void LookAndFeel::drawLabel (Graphics& g, Label& l)
{
    g.fillAll (l.findColour (Label::backgroundColourId));

    if (l.isBeingEdited())
        return;

    // Farbe: ausdrücklich gesetzt > Rolle (folgt dem Theme) > Standard
    Colour c = palette().neutralContentDefault;

    // Wertefeld eines Reglers: JUCE setzt die Farbe nur einmal beim Anlegen (evtl. noch mit fremdem
    // LookAndFeel/Theme) -> hier immer die aktuelle Farbe nehmen
    if (dynamic_cast<Slider*> (l.getParentComponent()) != nullptr)
        c = palette().neutralContentDefault;
    else if (l.isColourSpecified (Label::textColourId))
        c = l.findColour (Label::textColourId);
    else if (l.getProperties().contains (roleProperty))
        c = colourFor ((TextRole) (int) l.getProperties()[roleProperty]);

    if (! l.isEnabled())
        c = c.withMultipliedAlpha (0.5f);

    const auto f = getLabelFont (l);
    g.setColour (c);
    g.setFont (f);

    const auto area = getLabelBorderSize (l).subtractedFrom (l.getLocalBounds());
    g.drawFittedText (l.getText(), area, l.getJustificationType(),
                      jmax (1, (int) ((float) area.getHeight() / f.getHeight())), l.getMinimumHorizontalScale());
}

//==============================================================================
void LookAndFeel::fillTextEditorBackground (Graphics& g, int width, int height, TextEditor& te)
{
    fillPanel (g, Rectangle<float> (0, 0, (float) width, (float) height), te.findColour (TextEditor::backgroundColourId), radius::medium);
}

void LookAndFeel::drawTextEditorOutline (Graphics& g, int width, int height, TextEditor& te)
{
    if (! te.isEnabled())
        return;

    const bool focused = te.hasKeyboardFocus (true) && ! te.isReadOnly();
    outlineRounded (g, Rectangle<float> (0, 0, (float) width, (float) height), radius::medium,
                    te.findColour (focused ? TextEditor::focusedOutlineColourId : TextEditor::outlineColourId), focused ? 2.0f : 1.0f);
}

void LookAndFeel::drawTooltip (Graphics& g, const String& text, int width, int height)
{
    const auto& p = palette();
    g.fillAll (Colours::transparentBlack);
    fillPanel (g, Rectangle<float> (0, 0, (float) width, (float) height), p.backgroundLayer2, radius::medium, p.borderDefault);

    AttributedString s;
    s.setJustification (Justification::centredLeft);
    s.append (text, font (size::s75), p.neutralContentDefault);

    TextLayout layout;
    layout.createLayoutWithBalancedLineLengths (s, (float) width - 20.0f);
    layout.draw (g, Rectangle<float> (10, 6, (float) width - 20.0f, (float) height - 12.0f));
}

Rectangle<int> LookAndFeel::getTooltipBounds (const String& tipText, Point<int> screenPos, Rectangle<int> parentArea)
{
    AttributedString s;
    s.append (tipText, font (size::s75));

    TextLayout layout;
    layout.createLayoutWithBalancedLineLengths (s, 360.0f);

    const int w = (int) (layout.getWidth() + 22.0f), h = (int) (layout.getHeight() + 14.0f);
    return Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
                           screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6) : screenPos.y + 6, w, h)
               .constrainedWithin (parentArea);
}

void LookAndFeel::drawScrollbar (Graphics& g, ScrollBar&, int x, int y, int width, int height, bool vertical,
                                 int thumbStart, int thumbSize, bool over, bool down)
{
    const auto& p = palette();
    auto thumb = vertical ? Rectangle<int> (x, thumbStart, width, thumbSize) : Rectangle<int> (thumbStart, y, thumbSize, height);
    auto t = thumb.toFloat().reduced (vertical ? 2.0f : 0.0f, vertical ? 0.0f : 2.0f);

    if (thumbSize > 0)
        fillPanel (g, t, p.borderDefault.withAlpha (down ? 1.0f : over ? 0.85f : 0.55f), radius::full (jmin (t.getWidth(), t.getHeight())));
}

void LookAndFeel::drawTabButton (TabBarButton& b, Graphics& g, bool over, bool down)
{
    const auto& p = palette();
    auto r = b.getLocalBounds().toFloat();
    const bool front = b.isFrontTab();

    if (over && ! front)
        fillPanel (g, r.reduced (2.0f, 4.0f), down ? p.neutralBackgroundDown : p.neutralBackgroundHover, radius::medium);

    g.setFont (getTabButtonFont (b, r.getHeight()));
    g.setColour (front ? p.neutralContentDefault : p.neutralContentSubdued);
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (8, 0), Justification::centred, 1);

    if (front)
    {
        auto line = r.removeFromBottom (2.0f).reduced (6.0f, 0.0f);
        fillPanel (g, line, p.accentContentDefault, 1.0f);
    }
}

void LookAndFeel::drawTabAreaBehindFrontButton (TabbedButtonBar& bar, Graphics& g, int w, int h)
{
    g.setColour (palette().borderSubtle);
    if (bar.getOrientation() == TabbedButtonBar::TabsAtTop)
        g.fillRect (0, h - 1, w, 1);
}

int LookAndFeel::getTabButtonBestWidth (TabBarButton& b, int depth)
{
    return GlyphArrangement::getStringWidthInt (getTabButtonFont (b, (float) depth), b.getButtonText()) + 32;
}

void LookAndFeel::drawAlertBox (Graphics& g, AlertWindow& alert, const Rectangle<int>& textArea, TextLayout& layout)
{
    const auto& p = palette();
    g.fillAll (Colours::transparentBlack);
    fillPanel (g, alert.getLocalBounds().toFloat(), p.backgroundLayer2, radius::extraLarge, p.borderSubtle);

    // Symbol links neben der Überschrift, Text rechts daneben. JUCE reserviert dafür bei Fenstern mit Symbol
    // 80 px in der Breite, überlässt das Verschieben aber dem LookAndFeel - ohne das lag der Titel über dem Symbol.
    constexpr float pad = 24.0f, iconSize = 24.0f, iconGap = 12.0f;
    const bool hasIcon = alert.getAlertType() != MessageBoxIconType::NoIcon;
    const float titleLine = getAlertWindowTitleFont().getHeight();
    const auto iconArea = Rectangle<float> (pad, pad + (titleLine - iconSize) * 0.5f, iconSize, iconSize);

    if (alert.getAlertType() == MessageBoxIconType::WarningIcon)
        drawIcon (g, Icon::alert, iconArea, p.noticeContent);
    else if (alert.getAlertType() == MessageBoxIconType::InfoIcon || alert.getAlertType() == MessageBoxIconType::QuestionIcon)
        drawIcon (g, Icon::info, iconArea, p.accentContentDefault);

    g.setColour (p.neutralContentDefault);

    if (hasIcon)
    {
        const float left = iconArea.getRight() + iconGap;
        layout.draw (g, Rectangle<float> (left, pad, (float) alert.getWidth() - left - pad, (float) textArea.getBottom() - pad));
    }
    else
    {
        layout.draw (g, textArea.toFloat());
    }
}

void LookAndFeel::drawProgressBar (Graphics& g, ProgressBar& bar, int width, int height, double progress, const String& text)
{
    const auto& p = palette();
    auto r = Rectangle<float> (0, 0, (float) width, (float) height);
    auto rail = r.withSizeKeepingCentre (r.getWidth(), jmin (6.0f, r.getHeight()));

    fillPanel (g, rail, p.trackBackground, radius::full (rail.getHeight()));

    if (progress >= 0.0 && progress <= 1.0)
        fillPanel (g, rail.withWidth (rail.getWidth() * (float) progress), p.accentBackgroundDefault, radius::full (rail.getHeight()));

    if (text.isNotEmpty() && height > 14)
    {
        g.setColour (p.neutralContentDefault);
        g.setFont (font (size::s75));
        g.drawText (text, bar.getLocalBounds(), Justification::centred);
    }
}

void LookAndFeel::drawCallOutBoxBackground (CallOutBox&, Graphics& g, const Path& path, Image&)
{
    const auto& p = palette();
    g.setColour (p.backgroundLayer2);
    g.fillPath (path);
    g.setColour (p.borderSubtle);
    g.strokePath (path, PathStrokeType (1.0f));
}
}
