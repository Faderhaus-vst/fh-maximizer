#include "AluLookAndFeel.h"
#include "AluControls.h"

using namespace juce;

namespace ds
{
namespace alu
{
//==============================================================================
// Schrift

FontOptions font (float sizePx, Weight weight, bool tabular, float tracking)
{
    auto f = ds::font (sizePx, weight);
    if (tabular)
        f = f.withFeatureEnabled (FontFeatureTag ("tnum"));
    if (tracking != 0.0f)
        f = f.withKerningFactor (tracking);
    return f;
}

String withRealMinus (const String& s)
{
    String out;
    out.preallocateBytes (s.getNumBytesAsUTF8() + 4);
    for (auto p = s.getCharPointer(); ! p.isEmpty();)
    {
        const auto c = p.getAndAdvance();
        const auto next = *p;
        if (c == '-' && (CharacterFunctions::isDigit (next) || next == '.' || next == 0x221E))
            out << String::charToString ((juce_wchar) 0x2212);
        else
            out << String::charToString (c);
    }
    return out;
}

String withAsciiMinus (const String& s)
{
    return s.replace (String::charToString ((juce_wchar) 0x2212), "-");
}

//==============================================================================
// Ebenen

namespace
{
    /** Fläche außerhalb einer Form (für Innenschatten). */
    Path outsideOf (const Path& shape, Rectangle<float> bounds)
    {
        Path ring;
        ring.addRectangle (bounds.expanded (24.0f));
        ring.addPath (shape);
        ring.setUsingNonZeroWinding (false);
        return ring;
    }

    void innerShadow (Graphics& g, const Path& shape, Colour colour, int blur, Point<int> offset)
    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (shape);
        DropShadow (colour, blur, offset).drawForPath (g, outsideOf (shape, shape.getBounds()));
    }

    /** 1 px Lichtkante innen oben (CSS: inset 0 1px 0). */
    void innerTopLight (Graphics& g, const Path& shape, Colour colour)
    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (shape);
        Path lower (shape);
        lower.applyTransform (AffineTransform::translation (0.0f, 1.0f));
        g.setColour (colour);
        g.fillPath (outsideOf (lower, shape.getBounds()));
    }

    void wellShape (Graphics& g, const Path& shape, const AluTheme& t)
    {
        const auto r = shape.getBounds();

        // helle Kante unter der Mulde (Licht von oben)
        Path bevel (shape);
        bevel.applyTransform (AffineTransform::translation (0.0f, 1.0f));
        g.setColour (t.wellBevel);
        g.fillPath (bevel);

        g.setGradientFill (ColourGradient (t.wellTop, r.getX(), r.getY(), t.wellBottom, r.getX(), r.getBottom(), false));
        g.fillPath (shape);

        innerShadow (g, shape, t.wellInner, 4, { 0, 2 });

        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (shape);
        g.setColour (Colours::black.withAlpha (0.6f));
        g.strokePath (shape, PathStrokeType (2.0f));   // halb innen = 1 px Innenrand
    }
}

void drawSeam (Graphics& g, float y, float x0, float x1, const AluTheme& t)
{
    g.setColour (t.seamLo);
    g.fillRect (Rectangle<float> (x0, y, x1 - x0, 1.0f));
    g.setColour (t.seamHi);
    g.fillRect (Rectangle<float> (x0, y + 1.0f, x1 - x0, 1.0f));
}

void drawWell (Graphics& g, Rectangle<float> r, float radius, const AluTheme& t)
{
    Path shape;
    shape.addRoundedRectangle (r, radius);
    wellShape (g, shape, t);
}

void drawWellBase (Graphics& g, Rectangle<float> r, float radius, const AluTheme& t)
{
    Path shape;
    shape.addRoundedRectangle (r, radius);
    Path bevel (shape);
    bevel.applyTransform (AffineTransform::translation (0.0f, 1.0f));
    g.setColour (t.wellBevel);
    g.fillPath (bevel);
    g.setGradientFill (ColourGradient (t.wellTop, r.getX(), r.getY(), t.wellBottom, r.getX(), r.getBottom(), false));
    g.fillPath (shape);
}

void drawWellOverlay (Graphics& g, Rectangle<float> r, float radius, const AluTheme& t)
{
    Path shape;
    shape.addRoundedRectangle (r, radius);
    innerShadow (g, shape, t.wellInner, 4, { 0, 2 });
    Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (shape);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.strokePath (shape, PathStrokeType (2.0f));
}

float pixelScale (Graphics& g)
{
    return jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
}

void drawWellEllipse (Graphics& g, Rectangle<float> r, const AluTheme& t)
{
    Path shape;
    shape.addEllipse (r);
    wellShape (g, shape, t);
}

void drawRaised (Graphics& g, Rectangle<float> r, float radius, const AluTheme& t, State state)
{
    Path shape;
    shape.addRoundedRectangle (r, radius);

    if (state == State::pressed)
    {
        // umgekehrtes Licht: 1 px edgeHi unter der Form, Innenschatten statt Schlagschatten
        Path below (shape);
        below.applyTransform (AffineTransform::translation (0.0f, 1.0f));
        g.setColour (t.edgeHi);
        g.fillPath (below);

        g.setGradientFill (ColourGradient (t.pressedTop, r.getX(), r.getY(), t.pressedBottom, r.getX(), r.getBottom(), false));
        g.fillPath (shape);
        innerShadow (g, shape, t.drop, 3, { 0, 2 });
    }
    else
    {
        DropShadow (t.drop, 5, { 0, 2 }).drawForPath (g, shape);
        DropShadow (t.drop, 1, { 0, 1 }).drawForPath (g, shape);

        const bool hover = state == State::hover;
        g.setGradientFill (ColourGradient (hover ? t.raisedHoverTop : t.raisedTop, r.getX(), r.getY(),
                                           hover ? t.raisedHoverBottom : t.raisedBottom, r.getX(), r.getBottom(), false));
        g.fillPath (shape);

        Path inner;
        inner.addRoundedRectangle (r.reduced (1.0f), jmax (0.0f, radius - 1.0f));
        innerTopLight (g, inner, t.edgeHi);
    }

    g.setColour (t.raisedBorder);
    g.drawRoundedRectangle (r.reduced (0.5f), jmax (0.0f, radius - 0.5f), 1.0f);
}

void drawGlass (Graphics& g, Rectangle<float> r, float radius)
{
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.045f), r.getX(), r.getY(),
                                       Colours::white.withAlpha (0.0f), r.getX(), r.getY() + r.getHeight() * 0.38f, false));
    g.fillRoundedRectangle (r, radius);
}

void strokeGlow (Graphics& g, const Path& path, Colour colour, float width, float glowRadius,
                 PathStrokeType::JointStyle joint, PathStrokeType::EndCapStyle cap)
{
    Path stroked;
    PathStrokeType (width, joint, cap).createStrokedPath (stroked, path);
    fillGlow (g, stroked, colour, glowRadius);
}

void fillGlow (Graphics& g, const Path& path, Colour colour, float glowRadius)
{
    if (glowRadius > 0.0f)
        DropShadow (colour.withMultipliedAlpha (0.7f), jmax (1, roundToInt (glowRadius * 2.0f)), {}).drawForPath (g, path);
    g.setColour (colour);
    g.fillPath (path);
}

void drawLed (Graphics& g, Point<float> centre, bool on, Colour pc, const AluTheme& t, float size)
{
    const auto r = Rectangle<float> (size, size).withCentre (centre);
    Path dot;
    dot.addEllipse (r);

    if (on)
    {
        DropShadow (pc.withMultipliedAlpha (0.5f), 12, {}).drawForPath (g, dot);
        DropShadow (pc, 6, {}).drawForPath (g, dot);

        const Point<float> hot (r.getX() + r.getWidth() * 0.4f, r.getY() + r.getHeight() * 0.35f);
        ColourGradient grad (Colours::white, hot, pc, { hot.x + size * 0.885f, hot.y }, true);
        grad.addColour (0.15 / 1.0, Colours::white);
        grad.addColour (0.45 / 1.0, pc);
        g.setGradientFill (grad);
        g.fillPath (dot);
    }
    else
    {
        Path below (dot);
        below.applyTransform (AffineTransform::translation (0.0f, 1.0f));
        g.setColour (t.edgeHi);
        g.fillPath (below);
        g.setColour (t.ledOff);
        g.fillPath (dot);
        innerShadow (g, dot, Colours::black.withAlpha (0.8f), 1, { 0, 1 });
    }
}

void drawHandle (Graphics& g, Point<float> centre, Colour pc, const AluTheme& t)
{
    const auto r = Rectangle<float> (10.0f, 10.0f).withCentre (centre);
    g.setColour (t.wellTop);
    g.fillEllipse (r);
    Path ring;
    ring.addEllipse (r.reduced (1.0f));
    strokeGlow (g, ring, pc, 2.0f, 2.2f);
}

String upper (const String& text)
{
    String out;
    out.preallocateBytes (text.getNumBytesAsUTF8() + 8);

    for (auto p = text.getCharPointer(); ! p.isEmpty();)
    {
        const juce_wchar c = p.getAndAdvance();
        switch (c)
        {
            case 0x00e4: out += String::charToString ((juce_wchar) 0x00c4); break;   // ä -> Ä
            case 0x00f6: out += String::charToString ((juce_wchar) 0x00d6); break;   // ö -> Ö
            case 0x00fc: out += String::charToString ((juce_wchar) 0x00dc); break;   // ü -> Ü
            case 0x00df: out += "SS"; break;                                         // ß -> SS
            default:     out += String::charToString (CharacterFunctions::toUpperCase (c)); break;
        }
    }
    return out;
}

void drawEngraved (Graphics& g, const String& text, Rectangle<float> r, Justification just, Colour colour, const AluTheme& t)
{
    g.setColour (t.engrave);
    g.drawText (text, r.translated (0.0f, t.engraveDy), just, false);
    g.setColour (colour);
    g.drawText (text, r, just, false);
}

void drawFocusRing (Graphics& g, Rectangle<float> shape, float radius, Colour pc)
{
    g.setColour (pc);
    g.drawRoundedRectangle (shape.expanded (3.0f), radius + 3.0f, 2.0f);
}

Path powerIconPath (Rectangle<float> area)
{
    // Raster 20 x 20 wie im Mockup: Strich oben (10,3)-(10,9), Bogen r = 6 um (10, 10.24), oben offen
    Path p;
    p.startNewSubPath (10.0f, 3.0f);
    p.lineTo (10.0f, 9.0f);
    const float gap = std::atan2 (3.8f, 4.64f);
    p.addCentredArc (10.0f, 10.24f, 6.0f, 6.0f, 0.0f, gap, MathConstants<float>::twoPi - gap, true);
    p.applyTransform (AffineTransform::scale (area.getWidth() / 20.0f, area.getHeight() / 20.0f)
                          .translated (area.getX(), area.getY()));
    return p;
}

void drawMeter (Graphics& g, Rectangle<float> bar, float level, const AluTheme& t, Colour pc, bool gainReduction)
{
    g.setColour (t.ledOff);
    g.fillRoundedRectangle (bar, 2.0f);

    level = jlimit (0.0f, 1.0f, level);
    if (level <= 0.0f)
        return;

    Path fill;
    if (gainReduction)
    {
        fill.addRoundedRectangle (bar.withHeight (bar.getHeight() * level), 2.0f);
        fillGlow (g, fill, pc, 2.2f);
    }
    else
    {
        fill.addRoundedRectangle (bar.withTop (bar.getBottom() - bar.getHeight() * level), 2.0f);
        g.setColour (level > 0.9f ? t.meterHigh : level > 0.7f ? t.meterMid : t.meterLow);
        g.fillPath (fill);
    }
}
}

//==============================================================================
// AluLookAndFeel

namespace
{
    String roleOf (const Component& c) { return c.getProperties()[alu::roleProperty].toString(); }

    juce::FontOptions comboFont()  { return alu::font (13.0f, Weight::semiBold); }
    juce::FontOptions toggleFont() { return alu::font (12.0f, Weight::semiBold, false, 0.06f); }

    /** Konusverlauf der Kappe: 8 Stopps (Grad ab 12 Uhr im Uhrzeigersinn). */
    Colour capColourAt (float degrees, const AluTheme& t)
    {
        const std::pair<float, Colour> stops[] = { { 0.0f, t.capA }, { 40.0f, t.capB }, { 90.0f, t.capC }, { 140.0f, t.capB },
                                                   { 180.0f, t.capA }, { 220.0f, t.capB }, { 270.0f, t.capC }, { 320.0f, t.capB },
                                                   { 360.0f, t.capA } };
        for (size_t i = 1; i < std::size (stops); ++i)
            if (degrees <= stops[i].first)
                return stops[i - 1].second.interpolatedWith (stops[i].second,
                                                             (degrees - stops[i - 1].first) / (stops[i].first - stops[i - 1].first));
        return t.capA;
    }

    float scaleOf (Graphics& g) { return jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor()); }

    const Identifier dsRoleProperty { "ds-role" };   // ds::setTextRole (DesignSystem.cpp)

    /** Text auf Alu nach ds::TextRole: Akzent nie als Textfarbe auf Alu (Schema §4). */
    Colour plateColourFor (TextRole role, const AluTheme& t)
    {
        switch (role)
        {
            case TextRole::body:
            case TextRole::heading:
            case TextRole::accent:   return t.textTitle;
            case TextRole::subdued:  return t.textLabel;
            case TextRole::disabled: return t.textDisabled;
            case TextRole::positive: return palette().positiveContent;
            case TextRole::notice:   return palette().noticeContent;
            case TextRole::negative: return palette().negativeContent;
        }
        return t.textTitle;
    }

    /** Text in einer Mulde nach ds::TextRole: Farben als Licht auf dunklem Grund. */
    Colour wellColourFor (TextRole role, const AluTheme& t, Colour pc)
    {
        switch (role)
        {
            case TextRole::accent:   return pc;
            case TextRole::positive: return t.meterLow;
            case TextRole::notice:   return t.meterMid;
            case TextRole::negative: return t.negative;
            case TextRole::subdued:
            case TextRole::disabled: return t.scale;
            case TextRole::body:
            case TextRole::heading:  break;
        }
        return t.readout;
    }

    std::optional<TextRole> toneOf (const Component& c)
    {
        const auto& props = c.getProperties();
        if (props.contains (toneProperty))
            return (TextRole) (int) props[toneProperty];
        return std::nullopt;
    }

    /** Mehrzeiliger Text mit Gravur (wie drawFittedText). */
    void drawEngravedFitted (Graphics& g, const String& text, Rectangle<int> area, Justification just, Colour colour,
                             const AluTheme& t, int maxLines, float minScale)
    {
        g.setColour (t.engrave);
        g.drawFittedText (text, area.translated (0, (int) t.engraveDy), just, maxLines, minScale);
        g.setColour (colour);
        g.drawFittedText (text, area, just, maxLines, minScale);
    }

    /** Icon mit Glow (Icons aktiv in pc, Schema §7). */
    void drawGlowIcon (Graphics& g, Icon icon, Rectangle<float> area, Colour colour, float glowRadius)
    {
        const float scale = scaleOf (g);
        const auto bounds = area.expanded (glowRadius * 2.0f + 2.0f).getSmallestIntegerContainer();
        Image img (Image::ARGB, jmax (1, roundToInt ((float) bounds.getWidth() * scale)),
                   jmax (1, roundToInt ((float) bounds.getHeight() * scale)), true);
        {
            Graphics ig (img);
            ig.addTransform (AffineTransform::scale (scale));
            drawIcon (ig, icon, area.translated ((float) -bounds.getX(), (float) -bounds.getY()), colour);
        }

        Graphics::ScopedSaveState s (g);
        g.addTransform (AffineTransform::scale (1.0f / scale).translated ((float) bounds.getX(), (float) bounds.getY()));
        DropShadow (colour.withMultipliedAlpha (0.7f), jmax (1, roundToInt (glowRadius * 2.0f * scale)), {}).drawForImage (g, img);
        g.setOpacity (1.0f);
        g.drawImageAt (img, 0, 0);
    }
}

Rectangle<float> AluLookAndFeel::raisedArea (Rectangle<int> b)
{
    return b.toFloat().withTrimmedTop ((float) insetTop).withTrimmedBottom ((float) insetBottom).reduced ((float) insetSide, 0.0f);
}

Rectangle<float> AluLookAndFeel::fieldArea (Rectangle<int> b) const
{
    if (compactInsets && b.getHeight() < aluMetrics::comboH + insetTop + insetBottom)
        return b.toFloat().withTrimmedTop (1.0f).withTrimmedBottom (3.0f).reduced (2.0f, 0.0f);
    return raisedArea (b);
}

Rectangle<int> AluLookAndFeel::boundsForRaised (Rectangle<int> visible)
{
    return visible.withTrimmedTop (-insetTop).withTrimmedBottom (-insetBottom).expanded (insetSide, 0);
}

AluLookAndFeel::AluLookAndFeel()
{
    dark = Theme::get().isDark();
    applyAluColours();
}

AluLookAndFeel::~AluLookAndFeel() = default;

void AluLookAndFeel::setFixedMode (std::optional<bool> isDarkMode)
{
    fixedMode = isDarkMode;
    dark = fixedMode.has_value() ? *fixedMode : Theme::get().isDark();
    clearCaches();
    applyAluColours();
    refreshAllWindows();
    if (onThemeChanged)
        onThemeChanged();
}

void AluLookAndFeel::changeListenerCallback (ChangeBroadcaster*)
{
    if (fixedMode.has_value())   // fester Modus: Windows-Modus ignorieren
        return;
    dark = Theme::get().isDark();
    clearCaches();
    applyTheme();          // Farben des ds::LookAndFeel (Textfelder, Listen ...)
    applyAluColours();
    refreshAllWindows();

    if (onThemeChanged)
        onThemeChanged();
}

void AluLookAndFeel::setPluginColour (Colour c)
{
    pc = c;
    applyAluColours();
}

void AluLookAndFeel::clearCaches()
{
    plate = {};
    cap = {};
}

void AluLookAndFeel::applyAluColours()
{
    const auto& t = theme();

    setColour (Label::textColourId, t.textTitle);
    setColour (ComboBox::textColourId, t.textTitle);
    setColour (ComboBox::arrowColourId, t.textLabel);
    setColour (ToggleButton::textColourId, t.textTitle);
    setColour (TextButton::textColourOffId, t.textTitle);
    setColour (TextButton::textColourOnId, t.textTitle);
    setColour (Slider::rotarySliderFillColourId, pc);
    setColour (Slider::rotarySliderOutlineColourId, t.track);
    setColour (Slider::textBoxTextColourId, t.readout);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxHighlightColourId, pc.withAlpha (0.35f));
    setColour (CaretComponent::caretColourId, pc);
    setColour (TextEditor::highlightColourId, pc.withAlpha (0.35f));
    // Menüs knapp undurchsichtig, damit das Menüfenster runde Ecken zeigen kann
    setColour (PopupMenu::backgroundColourId, t.raisedBottom.withAlpha (0.995f));
    setColour (PopupMenu::textColourId, t.textTitle);
    setColour (PopupMenu::highlightedTextColourId, t.textTitle);
    setColour (PopupMenu::headerTextColourId, t.textLabel);

    // Apps: Fenster, Textfelder (Mulde), Listen (Mulde), Dialoge (erhaben)
    setColour (ResizableWindow::backgroundColourId, t.plateTop);
    setColour (TextEditor::textColourId, t.readout);
    setColour (TextEditor::backgroundColourId, t.wellBottom);
    setColour (TextEditor::outlineColourId, Colours::transparentBlack);
    setColour (TextEditor::focusedOutlineColourId, pc);
    setColour (TextEditor::highlightedTextColourId, t.readout);
    setColour (Label::textWhenEditingColourId, t.readout);
    setColour (Label::backgroundWhenEditingColourId, Colours::transparentBlack);
    setColour (Label::outlineWhenEditingColourId, Colours::transparentBlack);
    setColour (ListBox::backgroundColourId, t.wellBottom);
    setColour (ListBox::outlineColourId, Colours::black.withAlpha (0.6f));
    setColour (ListBox::textColourId, t.readout);
    setColour (TableHeaderComponent::textColourId, t.scale);
    setColour (TableHeaderComponent::backgroundColourId, t.wellTop);
    setColour (TableHeaderComponent::outlineColourId, t.gridStrong);
    setColour (TableHeaderComponent::highlightColourId, t.cellFillOn);
    setColour (AlertWindow::backgroundColourId, t.raisedBottom);
    setColour (AlertWindow::textColourId, t.textTitle);
    setColour (AlertWindow::outlineColourId, t.raisedBorder);
    setColour (HyperlinkButton::textColourId, t.textTitle);
    setColour (TooltipWindow::textColourId, t.textTitle);
    setColour (ProgressBar::foregroundColourId, pc);
    setColour (ScrollBar::thumbColourId, t.scale);
    setColour (GroupComponent::textColourId, t.textLabel);
    setColour (GroupComponent::outlineColourId, t.seamLo);
}

//==============================================================================
// Platte und Kappe (gecacht)

void AluLookAndFeel::drawPlate (Graphics& g, Rectangle<int> bounds)
{
    const auto& t = theme();
    const float scale = scaleOf (g);
    const int w = bounds.getWidth(), h = bounds.getHeight();

    if (plate.image.isNull() || plate.w != w || plate.h != h || plate.scale != scale || plate.dark != dark)
    {
        Image img (Image::ARGB, jmax (1, roundToInt ((float) w * scale)), jmax (1, roundToInt ((float) h * scale)), true);
        {
            Graphics ig (img);
            ig.addTransform (AffineTransform::scale (scale));
            const auto r = Rectangle<float> (0.0f, 0.0f, (float) w, (float) h);

            // 1. senkrechter Verlauf
            ig.setGradientFill (ColourGradient (t.plateTop, 0.0f, 0.0f, t.plateBottom, 0.0f, (float) h, false));
            ig.fillRect (r);

            // 2. Glanz: 100° geneigt, Bänder bei 28 % und 78 %
            {
                const float a = degreesToRadians (100.0f);
                const Point<float> dir (std::sin (a), -std::cos (a));
                const float len = std::abs ((float) w * dir.x) + std::abs ((float) h * dir.y);
                const auto c = r.getCentre();
                const auto clear = t.plateSheen.withAlpha (0.0f);
                ColourGradient sheen (clear, c - dir * (len * 0.5f), clear, c + dir * (len * 0.5f), false);
                sheen.addColour (0.28, t.plateSheen);
                sheen.addColour (0.46, clear);
                sheen.addColour (0.62, clear);
                sheen.addColour (0.78, t.plateSheen);
                ig.setGradientFill (sheen);
                ig.fillRect (r);
            }

            // 3. Bürstung: Zeilen mit zufälliger Grundhelligkeit und einzelnen Kratzern (fester Seed)
            {
                Random rng (7);
                for (int y = 0; y < h; ++y)
                {
                    const float n = rng.nextFloat() * 2.0f - 1.0f;
                    ig.setColour ((n > 0.0f ? Colours::white : Colours::black).withAlpha (std::abs (n) * 0.10f * t.brushAmount));
                    ig.fillRect (0, y, w, 1);
                    for (int s = 0; s < 3; ++s)
                    {
                        const int x = rng.nextInt (jmax (1, w)), length = 40 + rng.nextInt (260);
                        ig.setColour (Colours::white.withAlpha (0.12f * t.brushAmount));
                        ig.fillRect (x, y, length, 1);
                    }
                }
            }

            // 4. Kanten
            ig.setColour (t.edgeHi);
            ig.fillRect (0, 0, w, 1);
            ig.setColour (t.edgeLo);
            ig.fillRect (0, h - 1, w, 1);
        }
        plate = { img, w, h, scale, dark };
    }

    g.setOpacity (1.0f);   // drawImage nimmt sonst die Deckkraft der letzten Farbe
    g.drawImage (plate.image, bounds.toFloat());
}

void AluLookAndFeel::drawCap (Graphics& g, Rectangle<float> area, bool hover)
{
    const auto& t = theme();
    const float scale = scaleOf (g);
    const float d = area.getWidth();
    constexpr float pad = 14.0f;   // Platz für den Schlagschatten
    const int size = roundToInt (d * 100.0f);

    if (cap.image.isNull() || cap.w != size || cap.scale != scale || cap.dark != dark)
    {
        const float total = d + 2.0f * pad;
        Image img (Image::ARGB, roundToInt (total * scale), roundToInt (total * scale), true);
        {
            Graphics ig (img);
            ig.addTransform (AffineTransform::scale (scale));
            const auto rim = Rectangle<float> (pad, pad, d, d);
            Path rimPath;
            rimPath.addEllipse (rim);

            DropShadow (t.drop, 4, { 0, 3 }).drawForPath (ig, rimPath);
            DropShadow (t.drop.withMultipliedAlpha (0.6f), 10, { 0, 6 }).drawForPath (ig, rimPath);

            ig.setGradientFill (ColourGradient (t.capRimTop, 0.0f, rim.getY(), t.capRimBottom, 0.0f, rim.getBottom(), false));
            ig.fillPath (rimPath);

            // Fläche: gedrehtes Metall (180 Keile à 2°, Licht fest)
            const auto face = rim.reduced ((float) aluMetrics::knobFaceInset);
            Path facePath;
            facePath.addEllipse (face);
            {
                Graphics::ScopedSaveState s (ig);
                ig.reduceClipRegion (facePath);
                for (int i = 0; i < 180; ++i)
                {
                    const float a0 = (float) i * 2.0f, a1 = a0 + 2.0f;
                    Path wedge;
                    wedge.addPieSegment (face.expanded (1.0f), degreesToRadians (a0) - 0.004f, degreesToRadians (a1) + 0.004f, 0.0f);
                    ig.setColour (capColourAt (a0 + 1.0f, t));
                    ig.fillPath (wedge);
                }

                // Drehrillen alle 2 px
                ig.setColour (Colours::black.withAlpha (0.035f));
                const auto c = face.getCentre();
                for (float rr = 1.5f; rr < face.getWidth() * 0.5f; rr += 2.0f)
                    ig.drawEllipse (Rectangle<float> (rr * 2.0f, rr * 2.0f).withCentre (c), 1.0f);

                // radialer Glanz bei 50 % / 30 %
                const Point<float> hot (c.x, face.getY() + face.getHeight() * 0.3f);
                ig.setGradientFill (ColourGradient (Colours::white.withAlpha (0.18f), hot, Colours::white.withAlpha (0.0f),
                                                    { hot.x + face.getWidth() * 0.516f, hot.y }, true));
                ig.fillPath (facePath);
            }

            // Innenlicht oben, dunkle Kante unten
            alu::innerTopLight (ig, facePath, Colours::white.withAlpha (0.25f));
            {
                Graphics::ScopedSaveState s (ig);
                ig.reduceClipRegion (facePath);
                Path upper (facePath);
                upper.applyTransform (AffineTransform::translation (0.0f, -1.0f));
                ig.setColour (Colours::black.withAlpha (0.18f));
                ig.fillPath (alu::outsideOf (upper, face));
            }
        }
        cap = { img, size, 0, scale, dark };
    }

    g.setOpacity (1.0f);   // drawImage nimmt sonst die Deckkraft der letzten Farbe (z.B. track)
    g.drawImage (cap.image, area.expanded (pad));

    if (hover)
    {
        g.setColour (Colours::white.withAlpha (0.06f));
        g.fillEllipse (area.reduced ((float) aluMetrics::knobFaceInset));
    }
}

//==============================================================================
// Drehregler (§6.2) mit Funktionsvarianten (§6.7), Mittelraste (§6.11); Fader und Mini-Slider (§6.8)

Slider::SliderLayout AluLookAndFeel::getSliderLayout (Slider& s)
{
    const auto b = s.getLocalBounds();

    // Fader: Schiene 64 px (Griffweg 56 px, 4 px Rand oben/unten), darunter Werteanzeige 60 x 20
    if (alu::hasStyle (s, "fader"))
    {
        Slider::SliderLayout layout;
        const int groove = roundToInt ((float) aluMetrics::knobGroove * alu::knobScaleOf (s));   // kleiner Fader: kürzere Schiene
        const int top = b.getY();
        layout.sliderBounds = Rectangle<int> (b.getX(), top + 4, b.getWidth(), groove - 8);
        if (s.getTextBoxPosition() != Slider::NoTextBox)
        {
            const int rw = jmin ((int) s.getProperties().getWithDefault (alu::readoutWProperty, aluMetrics::faderReadoutW), b.getWidth());
            const int rh = (int) s.getProperties().getWithDefault (alu::readoutHProperty, aluMetrics::readoutH);
            layout.textBoxBounds = Rectangle<int> (b.getX() + (b.getWidth() - rw) / 2, top + groove + aluMetrics::readoutGap, rw, rh);
        }
        return layout;
    }

    // Mini-Slider: Bahn über die volle Breite, Griff 12 px (Weg = Breite - 12)
    if (alu::hasStyle (s, "mini"))
    {
        Slider::SliderLayout layout;
        layout.sliderBounds = b.reduced (aluMetrics::miniCapW / 2, 0);
        return layout;
    }

    if (! s.isRotary() || s.getTextBoxPosition() != Slider::TextBoxBelow)
        return LookAndFeel_V4::getSliderLayout (s);

    // Nut 64 (großer Regler: x Faktor), 4 px Abstand, Werteanzeige 84 x 20 - als Block senkrecht mittig
    const int readoutH = (int) s.getProperties().getWithDefault (alu::readoutHProperty, aluMetrics::readoutH);
    const int wanted = roundToInt ((float) aluMetrics::knobGroove * alu::knobScaleOf (s));
    const int groove = jmin (wanted, b.getHeight() - readoutH - aluMetrics::readoutGap, b.getWidth());
    const int block = groove + aluMetrics::readoutGap + readoutH;
    const int top = b.getY() + (b.getHeight() - block) / 2;

    Slider::SliderLayout layout;
    layout.sliderBounds = Rectangle<int> (b.getX(), top, b.getWidth(), groove);
    const int rw = jmin ((int) s.getProperties().getWithDefault (alu::readoutWProperty, aluMetrics::readoutW), b.getWidth());
    layout.textBoxBounds = Rectangle<int> (b.getX() + (b.getWidth() - rw) / 2, top + groove + aluMetrics::readoutGap, rw, readoutH);
    return layout;
}

Label* AluLookAndFeel::createSliderTextBox (Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    alu::setReadout (*l);
    l->setJustificationType (Justification::centred);
    l->setFont (alu::readoutFont());
    l->setColour (Label::textColourId, theme().readout);
    l->setColour (Label::backgroundColourId, Colours::transparentBlack);
    l->setColour (Label::outlineColourId, Colours::transparentBlack);
    l->setColour (Label::textWhenEditingColourId, theme().readout);
    l->setColour (Label::backgroundWhenEditingColourId, Colours::transparentBlack);
    l->setColour (Label::outlineWhenEditingColourId, Colours::transparentBlack);
    return l;
}

void AluLookAndFeel::drawKnobTop (Graphics& g, Point<float> c, float k, float angle, bool disabled, bool hover)
{
    const auto& t = theme();
    const auto capArea = Rectangle<float> ((float) aluMetrics::knobCap * k, (float) aluMetrics::knobCap * k).withCentre (c);
    drawCap (g, capArea, hover);

    // Zeiger 2 px, rechts daneben 1 px pointerShadow (Gravur); dreht mit dem Wert, das Licht bleibt fest
    const Point<float> dir (std::sin (angle), -std::cos (angle)), side (std::cos (angle), std::sin (angle));
    const Line<float> pointer (c + dir * (aluMetrics::pointerFrom * k), c + dir * (aluMetrics::pointerTo * k));
    Path ptr, shadow;
    ptr.startNewSubPath (pointer.getStart());
    ptr.lineTo (pointer.getEnd());
    PathStrokeType (aluMetrics::pointerW * k, PathStrokeType::curved, PathStrokeType::rounded).createStrokedPath (shadow, ptr);
    Path ptrShape (shadow);
    shadow.applyTransform (AffineTransform::translation (side.x, side.y));
    g.setColour (t.pointerShadow);
    g.fillPath (shadow);
    g.setColour (disabled ? t.textDisabled : t.pointer);
    g.fillPath (ptrShape);
}

namespace
{
    /** Strich quer durch die Nut (Kerben, Marken) im Winkel a von r0 bis r1. */
    void radialLine (Graphics& g, Point<float> c, float a, float r0, float r1, float width, Colour colour, float glow = 0.0f)
    {
        const Point<float> dir (std::sin (a), -std::cos (a));
        Path p;
        p.startNewSubPath (c + dir * r0);
        p.lineTo (c + dir * r1);
        if (glow > 0.0f)
            alu::strokeGlow (g, p, colour, width, glow);
        else
        {
            g.setColour (colour);
            g.strokePath (p, PathStrokeType (width, PathStrokeType::curved, PathStrokeType::rounded));
        }
    }

    Path arcPath (Point<float> c, float r, float a0, float a1)
    {
        Path p;
        p.addCentredArc (c.x, c.y, r, r, 0.0f, jmin (a0, a1), jmax (a0, a1), true);
        return p;
    }
}

void AluLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int width, int height, float pos,
                                       float startAngle, float endAngle, Slider& s)
{
    const auto& t = theme();
    const bool enabled = s.isEnabled(), faded = alu::isFaded (s);
    const auto light = alu::lightColour (s, pc, t);
    const bool glowOn = ! faded;
    const auto area = Rectangle<int> (x, y, width, height).toFloat();
    const float groove = jmin ((float) aluMetrics::knobGroove * alu::knobScaleOf (s), area.getWidth(), area.getHeight());
    const float k = groove / (float) aluMetrics::knobGroove;   // kleinere Regler (Apps) und große Regler skalieren mit
    const auto c = area.getCentre();
    const auto grooveArea = Rectangle<float> (groove, groove).withCentre (c);
    const float angle = startAngle + pos * (endAngle - startAngle);
    const auto fn = alu::functionOf (s);

    const double lo = s.getMinimum(), hi = s.getMaximum();
    const bool bipolarRange = lo < 0.0 && hi > 0.0 && ! alu::isArcFromStart (s);
    const auto angleOfValue = [&] (double v) { return startAngle + (float) s.valueToProportionOfLength (v) * (endAngle - startAngle); };
    const bool atZero = bipolarRange && std::abs (s.getValue()) <= (hi - lo) * 1.0e-6;

    if (faded)
        g.beginTransparencyLayer (aluMetrics::disabledAlpha);

    alu::drawWellEllipse (g, grooveArea, t);

    // Schiene und Bogen in der Nut (Radius 28, 4 px)
    const float arcR = aluMetrics::arcRadius * k, arcW = aluMetrics::arcWidth * k;
    const PathStrokeType stroke (arcW, PathStrokeType::curved, PathStrokeType::rounded);
    g.setColour (t.track);
    g.strokePath (arcPath (c, arcR, startAngle, endAngle), stroke);

    const auto valueArc = [&] (float a0, float a1)
    {
        if (std::abs (a1 - a0) < 0.009f) return;
        if (glowOn) alu::strokeGlow (g, arcPath (c, arcR, a0, a1), light, arcW, 2.5f * k);
        else        { g.setColour (light); g.strokePath (arcPath (c, arcR, a0, a1), stroke); }
    };

    switch (fn)
    {
        case alu::Function::mix:
        {
            // Dry = Rest bis zum Ende hell (3 px), Wet = pc vom Anfang bis zum Wert; D und W an den Enden
            if (pos < 0.999f)
            {
                g.setColour (t.dryArc);
                g.strokePath (arcPath (c, arcR, angle, endAngle), PathStrokeType (3.0f * k, PathStrokeType::curved, PathStrokeType::rounded));
            }
            valueArc (startAngle, angle);
            g.setFont (alu::font (8.5f * k, Weight::extraBold));
            g.setColour (t.readout);
            for (auto [letter, deg] : { std::pair<const char*, float> { "D", -160.0f }, { "W", 160.0f } })
            {
                const float a = degreesToRadians (deg);
                const Point<float> p (c.x + 26.0f * k * std::sin (a), c.y - 26.0f * k * std::cos (a));
                g.drawText (letter, Rectangle<float> (10.0f * k, 10.0f * k).withCentre (p.translated (0.0f, -0.5f * k)), Justification::centred, false);
            }
            break;
        }
        case alu::Function::drive:
        {
            // Keil: Breite wächst von 1,4 px am Anfang bis 8,2 px am Ende des Gesamtbogens
            if (pos > 0.004f)
            {
                Path wedge;
                constexpr int steps = 40;
                for (int i = 0; i <= steps; ++i)
                {
                    const float a = startAngle + (angle - startAngle) * (float) i / steps;
                    const float w = (1.4f + 6.8f * (a - startAngle) / (endAngle - startAngle)) * k;
                    const Point<float> p (c.x + (arcR + w * 0.5f) * std::sin (a), c.y - (arcR + w * 0.5f) * std::cos (a));
                    if (i == 0) wedge.startNewSubPath (p); else wedge.lineTo (p);
                }
                for (int i = steps; i >= 0; --i)
                {
                    const float a = startAngle + (angle - startAngle) * (float) i / steps;
                    const float w = (1.4f + 6.8f * (a - startAngle) / (endAngle - startAngle)) * k;
                    wedge.lineTo (c.x + (arcR - w * 0.5f) * std::sin (a), c.y - (arcR - w * 0.5f) * std::cos (a));
                }
                wedge.closeSubPath();
                Path outline;
                PathStrokeType (0.8f * k, PathStrokeType::curved, PathStrokeType::rounded).createStrokedPath (outline, wedge);
                wedge.addPath (outline);
                if (glowOn) alu::fillGlow (g, wedge, light, 2.5f * k);
                else        { g.setColour (light); g.fillPath (wedge); }
            }
            break;
        }
        case alu::Function::thresh:
        {
            // gestrichelt 3/3 in pc 75 % vom Anfang bis zum Wert, Marke 3 px quer durch die Nut mit Glow; nie bipolar
            if (angle - startAngle > 0.009f)
            {
                Path dashed;
                const float dashes[] = { 3.0f * k, 3.0f * k };
                PathStrokeType (arcW, PathStrokeType::curved, PathStrokeType::butt)
                    .createDashedStroke (dashed, arcPath (c, arcR, startAngle, angle), dashes, 2);
                g.setColour (light.withMultipliedAlpha (0.75f));
                g.fillPath (dashed);
            }
            radialLine (g, c, angle, 23.5f * k, 32.0f * k, 3.0f * k, light, glowOn ? 1.25f * k : 0.0f);
            break;
        }
        case alu::Function::spread:
        {
            // symmetrisch von 12 Uhr, halber Öffnungswinkel = Wert x 144°; bei 0 ein Punkt oben
            const float half = pos * (endAngle - startAngle) * 0.5f;
            const float top = MathConstants<float>::twoPi;
            if (half < degreesToRadians (0.5f))
            {
                Path dot;
                dot.addEllipse (Rectangle<float> (4.0f * k, 4.0f * k).withCentre ({ c.x, c.y - arcR }));
                if (glowOn) alu::fillGlow (g, dot, light, 1.25f * k);
                else        { g.setColour (light); g.fillPath (dot); }
            }
            else
                valueArc (top - half, top + half);
            break;
        }
        default:
        {
            // normal; bipolar (Bereich enthält 0) vom Winkel der 0 aus
            valueArc (bipolarRange ? angleOfValue (0.0) : startAngle, angle);
            break;
        }
    }

    // Kerben (über dem Bogen)
    if (fn == alu::Function::gain)
    {
        for (double v = std::ceil (lo / 6.0) * 6.0; v <= hi + 1.0e-6; v += 6.0)
        {
            if (std::abs (v) < 1.0e-6)
                radialLine (g, c, angleOfValue (0.0), 23.5f * k, 32.0f * k, (atZero ? 2.0f : 1.4f) * k,
                            atZero ? light : t.scale, atZero && glowOn ? 1.0f * k : 0.0f);
            else
                radialLine (g, c, angleOfValue (v), 25.6f * k, 30.4f * k, 1.3f * k, t.notch);
        }
    }
    else if (fn == alu::Function::freq)
    {
        for (double v : { 10.0, 100.0, 1000.0, 10000.0 })
            if (v > lo && v < hi)
                radialLine (g, c, angleOfValue (v), 23.5f * k, 32.0f * k, 1.2f * k, t.scale);
    }

    // Mittelraste: Strich bei der 0, bei genau 0 in pc mit Glow
    if (bipolarRange && fn != alu::Function::thresh && fn != alu::Function::gain && fn != alu::Function::spread
        && fn != alu::Function::mix && fn != alu::Function::drive)
        radialLine (g, c, angleOfValue (0.0), 23.5f * k, 32.0f * k, (atZero ? 2.0f : 1.2f) * k,
                    atZero ? light : t.scale, atZero && glowOn ? 1.0f * k : 0.0f);

    // Kappe und Zeiger
    drawKnobTop (g, c, k, angle, ! enabled, enabled && s.isMouseOverOrDragging());

    if (faded)
        g.endTransparencyLayer();

    if (s.hasKeyboardFocus (false))
        alu::drawFocusRing (g, grooveArea, groove * 0.5f, pc);
}

//==============================================================================
// Labels

Font AluLookAndFeel::getLabelFont (Label& l)
{
    const auto role = roleOf (l);
    if (role == "readout")  return alu::readoutFont();
    if (role == "caption")  return alu::captionFont();
    if (dynamic_cast<ComboBox*> (l.getParentComponent()) != nullptr)
        return comboFont();
    return ds::LookAndFeel::getLabelFont (l);
}

BorderSize<int> AluLookAndFeel::getLabelBorderSize (Label& l)
{
    const auto role = roleOf (l);
    if (role == "readout" || role == "caption" || dynamic_cast<ComboBox*> (l.getParentComponent()) != nullptr)
        return {};
    return ds::LookAndFeel::getLabelBorderSize (l);
}

void AluLookAndFeel::drawLabel (Graphics& g, Label& l)
{
    const auto& t = theme();
    const auto role = roleOf (l);
    const auto bounds = l.getLocalBounds().toFloat();
    const bool enabled = l.isEnabled();

    if (role == "readout")
    {
        // inaktiv oder gedimmt (Zeit-Regler bei Sync an): 45 %
        const bool faded = ! enabled || alu::isDimmed (l) || (l.getParentComponent() != nullptr && alu::isDimmed (*l.getParentComponent()));
        if (faded)
            g.beginTransparencyLayer (0.45f);
        // in einer Mulde (Slider mit setOnWell): nur der Wert, keine zweite Mulde
        const auto* parent = l.getParentComponent();
        if (parent == nullptr || ! parent->getProperties()[alu::onWellProperty])
            alu::drawWell (g, bounds, (float) aluMetrics::readoutRadius, t);
        if (! l.isBeingEdited())
        {
            g.setFont (alu::readoutFont());
            g.setColour (enabled ? t.readout : t.textDisabled);
            g.drawFittedText (alu::withRealMinus (l.getText()), l.getLocalBounds().reduced (4, 0), Justification::centred, 1, 0.8f);
        }
        if (faded)
            g.endTransparencyLayer();
        return;
    }

    if (l.isBeingEdited())
        return;

    if (role == "caption")
    {
        g.setFont (alu::captionFont());
        alu::drawEngraved (g, alu::upper (l.getText()), bounds, l.getJustificationType(), enabled ? t.textLabel : t.textDisabled, t);
        return;
    }

    if (role == "title" || dynamic_cast<ComboBox*> (l.getParentComponent()) != nullptr)
    {
        g.setFont (getLabelFont (l));
        alu::drawEngraved (g, l.getText(), getLabelBorderSize (l).subtractedFrom (l.getLocalBounds()).toFloat(),
                           l.getJustificationType(), enabled ? t.textTitle : t.textDisabled, t);
        return;
    }

    g.fillAll (l.findColour (Label::backgroundColourId));

    const auto f = getLabelFont (l);
    const auto area = getLabelBorderSize (l).subtractedFrom (l.getLocalBounds());
    const int maxLines = jmax (1, (int) ((float) area.getHeight() / f.getHeight()));
    const auto dsRole = l.getProperties().contains (dsRoleProperty)
                            ? std::optional<TextRole> ((TextRole) (int) l.getProperties()[dsRoleProperty]) : std::nullopt;
    g.setFont (f);

    // Text in einer Mulde: Licht auf dunklem Grund, ohne Gravur
    if (role == "display" || role == "displayScale")
    {
        auto c = l.isColourSpecified (Label::textColourId) ? l.findColour (Label::textColourId)
               : dsRole.has_value() && role == "display"   ? wellColourFor (*dsRole, t, pc)
               : role == "display"                         ? t.readout : t.scale;
        if (! enabled)
            c = t.scale.withMultipliedAlpha (0.6f);
        g.setColour (c);
        g.drawFittedText (l.getText(), area, l.getJustificationType(), maxLines, l.getMinimumHorizontalScale());
        return;
    }

    // Text auf der Platte: Alu-Textfarben (auch für ds::TextRole), Gravur
    auto c = l.isColourSpecified (Label::textColourId) ? l.findColour (Label::textColourId)
           : dsRole.has_value()                        ? plateColourFor (*dsRole, t) : t.textTitle;
    if (! enabled)
        c = t.textDisabled;
    drawEngravedFitted (g, l.getText(), area, l.getJustificationType(), c, t, maxLines, l.getMinimumHorizontalScale());
}

void AluLookAndFeel::drawTextEditorOutline (Graphics& g, int width, int height, TextEditor& te)
{
    // Editor in einer Werteanzeige: die Mulde ist der Rahmen
    if (auto* parent = te.getParentComponent(); parent != nullptr && roleOf (*parent) == "readout")
        return;

    // Fokus: 1,5 px pc innen (der Ring nach §2 läge außerhalb des Feldes)
    if (te.isEnabled() && te.hasKeyboardFocus (true) && ! te.isReadOnly())
    {
        g.setColour (pc);
        g.drawRoundedRectangle (Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (1.25f), 5.0f, 1.5f);
    }
}

void AluLookAndFeel::fillTextEditorBackground (Graphics& g, int width, int height, TextEditor& te)
{
    if (auto* parent = te.getParentComponent(); parent != nullptr && roleOf (*parent) == "readout")
        return;

    // Eingabefeld = Mulde (Text readout, Cursor pc)
    const auto r = Rectangle<float> (0.0f, 0.0f, (float) width, (float) height - 1.0f);
    if (! te.isEnabled())
        g.beginTransparencyLayer (0.45f);
    alu::drawWell (g, r, 6.0f, theme());
    if (! te.isEnabled())
        g.endTransparencyLayer();
}

//==============================================================================
// Auswahlfeld und Menü

Font AluLookAndFeel::getComboBoxFont (ComboBox&) { return comboFont(); }

void AluLookAndFeel::drawComboBoxTextWhenNothingSelected (Graphics& g, ComboBox& box, Label&)
{
    // Platzhalter wie der Feldtext eingerückt (10 px), Gravur in textLabel
    const auto& t = theme();
    const auto area = fieldArea (box.getLocalBounds()).withTrimmedLeft (10.0f).withTrimmedRight (8.0f + 12.0f + 8.0f);
    g.setFont (comboFont());
    alu::drawEngraved (g, box.getTextWhenNothingSelected(), area, Justification::centredLeft,
                       box.isEnabled() ? t.textLabel : t.textDisabled, t);
}

void AluLookAndFeel::drawComboBox (Graphics& g, int width, int height, bool, int, int, int, int, ComboBox& box)
{
    const auto& t = theme();
    const auto field = fieldArea ({ 0, 0, width, height });
    const bool enabled = box.isEnabled();
    const auto state = box.isPopupActive() ? alu::State::pressed
                     : enabled && box.isMouseOver (true) ? alu::State::hover : alu::State::normal;

    if (! enabled)
        g.beginTransparencyLayer (0.45f);

    alu::drawRaised (g, field, (float) aluMetrics::comboRadius, t, state);

    // Chevron 12 px, 8 px vom rechten Rand
    const auto icon = Rectangle<float> (12.0f, 12.0f).withCentre ({ field.getRight() - 8.0f - 6.0f, field.getCentreY() });
    Path chevron;
    chevron.startNewSubPath (icon.getX() + 3.0f, icon.getY() + 4.5f);
    chevron.lineTo (icon.getX() + 6.0f, icon.getY() + 7.5f);
    chevron.lineTo (icon.getX() + 9.0f, icon.getY() + 4.5f);
    g.setColour (enabled ? t.textLabel : t.textDisabled);
    g.strokePath (chevron, PathStrokeType (1.75f, PathStrokeType::curved, PathStrokeType::rounded));

    if (! enabled)
        g.endTransparencyLayer();

    if (box.hasKeyboardFocus (true))
        alu::drawFocusRing (g, field, (float) aluMetrics::comboRadius, pc);
}

void AluLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    const auto field = fieldArea (box.getLocalBounds()).toNearestInt();
    label.setBounds (field.withTrimmedLeft (10).withTrimmedRight (8 + 12 + 8));
    label.setFont (comboFont());
}

PopupMenu::Options AluLookAndFeel::getOptionsForComboBoxPopupMenu (ComboBox& box, Label& label)
{
    // Menü 34 px unter der Oberkante des Feldes, mindestens so breit wie das Feld
    const auto field = fieldArea (box.getLocalBounds()).toNearestInt();
    const auto screen = box.localAreaToGlobal (field.withHeight (34 - getPopupMenuBorderSizeWithOptions ({})));
    return LookAndFeel_V4::getOptionsForComboBoxPopupMenu (box, label)
               .withTargetScreenArea (screen)
               .withMinimumWidth (field.getWidth())
               .withStandardItemHeight (aluMetrics::menuRowH);
}

Font AluLookAndFeel::getPopupMenuFont() { return alu::font (13.0f, Weight::medium); }

int AluLookAndFeel::getPopupMenuBorderSizeWithOptions (const PopupMenu::Options&) { return 4; }

void AluLookAndFeel::drawPopupMenuBackgroundWithOptions (Graphics& g, int width, int height, const PopupMenu::Options&)
{
    g.fillAll (Colours::transparentBlack);
    alu::drawRaised (g, Rectangle<float> (0.0f, 0.0f, (float) width, (float) height), aluMetrics::menuRadius, theme(), alu::State::normal);
}

void AluLookAndFeel::getIdealPopupMenuItemSizeWithOptions (const String& text, bool isSeparator, int,
                                                           int& idealWidth, int& idealHeight, const PopupMenu::Options&)
{
    if (isSeparator)
    {
        idealWidth = 50;
        idealHeight = 9;
        return;
    }
    idealHeight = aluMetrics::menuRowH;
    idealWidth = 8 + 6 + 8 + GlyphArrangement::getStringWidthInt (Font (getPopupMenuFont()), text) + 16;
}

void AluLookAndFeel::drawPopupMenuItemWithOptions (Graphics& g, const Rectangle<int>& area, bool highlighted,
                                                   const PopupMenu::Item& item, const PopupMenu::Options& options)
{
    const auto& t = theme();
    auto r = area.toFloat();
    const bool ledMenu = alu::isLedMenu (options);

    if (item.isSeparator)
    {
        alu::drawSeam (g, r.getCentreY() - 1.0f, r.getX() + 6.0f, r.getRight() - 6.0f, t);
        return;
    }

    if (highlighted && item.isEnabled)
    {
        g.setColour (t.textTitle.withAlpha (0.10f));
        g.fillRoundedRectangle (r, 4.0f);
    }

    auto content = r.reduced (8.0f, 0.0f);

    // Untermenü: Chevron rechts in textLabel
    if (item.subMenu != nullptr)
    {
        const auto chev = content.removeFromRight (12.0f).withSizeKeepingCentre (12.0f, 12.0f);
        Path p;
        p.startNewSubPath (chev.getX() + 4.5f, chev.getY() + 3.0f);
        p.lineTo (chev.getX() + 7.5f, chev.getY() + 6.0f);
        p.lineTo (chev.getX() + 4.5f, chev.getY() + 9.0f);
        g.setColour (t.textLabel);
        g.strokePath (p, PathStrokeType (1.75f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // Aktion mit Symbol (Preset-Menü: Speichern, Ordner) in textLabel
    if (ledMenu && item.image != nullptr)
    {
        // Symbol im Raster 20 x 20 (DrawablePath), als Strich 1,5 px in textLabel
        const auto iconArea = content.removeFromLeft (14.0f).withSizeKeepingCentre (14.0f, 14.0f);
        if (auto* dp = dynamic_cast<DrawablePath*> (item.image.get()))
        {
            g.setColour (item.isEnabled ? t.textLabel : t.textDisabled);
            g.strokePath (dp->getPath(), PathStrokeType (1.5f / (iconArea.getWidth() / 20.0f), PathStrokeType::curved, PathStrokeType::rounded),
                          AffineTransform::scale (iconArea.getWidth() / 20.0f).translated (iconArea.getX(), iconArea.getY()));
        }
        else
            item.image->drawWithin (g, iconArea, RectanglePlacement::centred, 1.0f);
        content.removeFromLeft (8.0f);
        g.setFont (getPopupMenuFont());
        alu::drawEngraved (g, item.text, content, Justification::centredLeft, item.isEnabled ? t.textLabel : t.textDisabled, t);
        return;
    }

    const auto ledArea = content.removeFromLeft (6.0f);
    if (item.isTicked || ledMenu)
        alu::drawLed (g, ledArea.getCentre(), item.isTicked, pc, t, 6.0f);
    content.removeFromLeft (8.0f);

    g.setFont (item.isTicked && ledMenu ? alu::font (13.0f, Weight::bold) : getPopupMenuFont());
    alu::drawEngraved (g, item.text, content, Justification::centredLeft, item.isEnabled ? t.textTitle : t.textDisabled, t);
}

//==============================================================================
// LED-Taster, Tasten

int AluLookAndFeel::toggleWidthFor (const String& text)
{
    return aluMetrics::togglePadL + aluMetrics::ledSize + aluMetrics::toggleLedGap
         + roundToInt (GlyphArrangement::getStringWidth (Font (toggleFont()), alu::upper (text)) + 0.5f)
         + aluMetrics::togglePadR;
}

void AluLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool down)
{
    const auto& t = theme();

    // Taster C (§6.4): Klickfläche = ganze Spalte; LED 7 + 7 + Kappe 26 senkrecht mittig im Block 70 px unter
    // der Label-Zeile (18 px), Name in der Zeile der Werteanzeigen (4 px darunter, 20 px)
    if (alu::hasStyle (b, "key"))
    {
        const bool on = b.getToggleState(), enabled = b.isEnabled(), faded = alu::isFaded (b);
        const auto light = alu::lightColour (b, pc, t);
        const auto col = b.getLocalBounds().toFloat();
        const float blockTop = col.getY() + (float) aluMetrics::labelH;
        const float stackTop = blockTop + ((float) aluMetrics::keyBlock - (7.0f + 7.0f + (float) aluMetrics::keyCap)) * 0.5f;
        const auto keyCap = Rectangle<float> ((float) aluMetrics::keyCap, (float) aluMetrics::keyCap)
                             .withPosition (col.getCentreX() - aluMetrics::keyCap * 0.5f, stackTop + 14.0f);
        {
            alu::ScopedFade fade (g, faded);
            alu::drawLed (g, { col.getCentreX(), stackTop + 3.5f }, on, light, t, (float) aluMetrics::ledSize);
            alu::drawRaised (g, keyCap, (float) aluMetrics::keyRadius, t,
                             on || down ? alu::State::pressed : over && enabled ? alu::State::hover : alu::State::normal);
            const auto name = Rectangle<float> (col.getX(), blockTop + (float) aluMetrics::keyBlock + (float) aluMetrics::readoutGap,
                                                col.getWidth(), (float) aluMetrics::readoutH);
            g.setFont (alu::captionFont());
            alu::drawEngraved (g, alu::upper (b.getButtonText()), name, Justification::centred, enabled ? t.textLabel : t.textDisabled, t);
        }
        if (b.hasKeyboardFocus (false))
            alu::drawFocusRing (g, keyCap, (float) aluMetrics::keyRadius, pc);
        return;
    }

    // flache LED-Taste (7b) und Sync-Taste (§6.7)
    if (alu::hasStyle (b, "flat") || alu::hasStyle (b, "sync"))
    {
        const bool sync = alu::hasStyle (b, "sync");
        const auto field = sync ? b.getLocalBounds().toFloat().withSizeKeepingCentre ((float) b.getWidth() - 2.0f, (float) aluMetrics::syncKeyH)
                                : raisedArea (b.getLocalBounds());
        const bool on = b.getToggleState() || down;
        alu::ScopedFade dimmed (g, alu::isDimmed (b) && b.isEnabled());   // gedimmt, aber bedienbar
        if (sync)                  alu::drawSyncKey (g, field, b.getButtonText(), on, over, pc, t, b.isEnabled());
        else if (alu::isRowKey (b)) alu::drawRowKey (g, field, b.getButtonText(), on, over, pc, t, b.isEnabled());
        else                       alu::drawFlatKey (g, field, b.getButtonText(), on, over, pc, t, b.isEnabled(), alu::isSmall (b));
        if (b.hasKeyboardFocus (false))
            alu::drawFocusRing (g, field, sync ? 4.0f : (float) aluMetrics::keyRadius, pc);
        return;
    }

    // Schalter in einer Liste (Mulde, z.B. Kanäle der Geräteauswahl): LED und Text als Licht, ohne Fläche
    // (JUCEs Kanal-Liste der Geräteauswahl ist keine ListBox, färbt ihre Schalter aber mit ListBox::textColourId)
    if (b.findParentComponentOfClass<ListBox>() != nullptr
        || (b.isColourSpecified (ToggleButton::textColourId) && b.findColour (ToggleButton::textColourId) == findColour (ListBox::textColourId)))
    {
        const bool on = b.getToggleState(), enabled = b.isEnabled();
        const auto r = b.getLocalBounds().toFloat();
        if (over && enabled)
        {
            g.setColour (t.cellFillOn);
            g.fillRoundedRectangle (r.reduced (1.0f), 4.0f);
        }
        alu::drawLed (g, { r.getX() + 12.0f, r.getCentreY() }, on && enabled, pc, AluTheme::get (true), (float) aluMetrics::ledSize);   // Mulde ist immer dunkel
        g.setFont (ds::font (size::s100));
        g.setColour (! enabled ? t.scale.withMultipliedAlpha (0.6f) : on ? t.readout : t.scale);
        g.drawFittedText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft (26), Justification::centredLeft, 1, 0.9f);
        return;
    }

    // Einstellungszeile: kleiner LED-Taster, Text daneben normal geschrieben
    if (b.getProperties()[alu::ledRowProperty])
    {
        const bool on = b.getToggleState(), enabled = b.isEnabled();
        const float h = jmin (22.0f, (float) b.getHeight() - 4.0f);
        const auto pill = Rectangle<float> (2.0f, ((float) b.getHeight() - h) * 0.5f - 1.0f, 34.0f, h);

        if (! enabled)
            g.beginTransparencyLayer (0.45f);
        alu::drawRaised (g, pill, h * 0.5f, t, on || down ? alu::State::pressed : over && enabled ? alu::State::hover : alu::State::normal);
        alu::drawLed (g, pill.getCentre(), on && enabled, pc, t, (float) aluMetrics::ledSize);
        if (! enabled)
            g.endTransparencyLayer();

        g.setFont (ds::font (size::s100));
        drawEngravedFitted (g, b.getButtonText(), b.getLocalBounds().withTrimmedLeft (34 + 2 + 10), Justification::centredLeft,
                            enabled ? t.textTitle : t.textDisabled, t, 2, 0.9f);

        if (b.hasKeyboardFocus (false))
            alu::drawFocusRing (g, pill, h * 0.5f, pc);
        return;
    }

    const auto field = fieldArea (b.getLocalBounds());
    const bool on = b.getToggleState(), enabled = b.isEnabled();
    const float radius = field.getHeight() * 0.5f;

    if (! enabled)
        g.beginTransparencyLayer (0.45f);

    alu::drawRaised (g, field, radius, t, on || down ? alu::State::pressed : over && enabled ? alu::State::hover : alu::State::normal);

    const float ledX = field.getX() + (float) aluMetrics::togglePadL + (float) aluMetrics::ledSize * 0.5f;
    alu::drawLed (g, { ledX, field.getCentreY() }, on && enabled, pc, t, (float) aluMetrics::ledSize);

    g.setFont (toggleFont());
    const auto text = field.withTrimmedLeft ((float) (aluMetrics::togglePadL + aluMetrics::ledSize + aluMetrics::toggleLedGap))
                           .withTrimmedRight ((float) aluMetrics::togglePadR - 4.0f);
    alu::drawEngraved (g, alu::upper (b.getButtonText()), text, Justification::centredLeft, enabled ? t.textTitle : t.textDisabled, t);

    if (! enabled)
        g.endTransparencyLayer();

    if (b.hasKeyboardFocus (false))
        alu::drawFocusRing (g, field, radius, pc);
}

void AluLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    const auto& t = theme();

    // Schaltfläche in einer Mulde (§6.6)
    if (b.getProperties()[alu::displayButtonProperty])
    {
        const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool on = b.getToggleState() && b.isEnabled();
        const bool active = on || (b.isEnabled() && (over || down || b.hasKeyboardFocus (false)));
        g.setColour (active ? t.cellFillOn : t.cellFill);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (active ? pc : t.gridStrong);
        g.drawRoundedRectangle (r.reduced (active ? 0.75f : 0.0f), 5.0f, active ? 1.5f : 1.0f);
        return;
    }

    // "quiet" (ds::makeQuiet): ohne Fläche, Hover nur als Hauch
    if (b.getProperties()[variantProperty].toString() == "quiet")
    {
        if (over || down)
        {
            g.setColour (t.textTitle.withAlpha (down ? 0.12f : 0.07f));
            g.fillRoundedRectangle (b.getLocalBounds().toFloat(), (float) aluMetrics::comboRadius);
        }
        return;
    }

    const auto field = fieldArea (b.getLocalBounds());
    const bool on = b.getToggleState() && b.getClickingTogglesState();
    alu::drawRaised (g, field, (float) aluMetrics::comboRadius, theme(),
                     down || on ? alu::State::pressed : over ? alu::State::hover : alu::State::normal);

    if (b.hasKeyboardFocus (false))
        alu::drawFocusRing (g, field, (float) aluMetrics::comboRadius, pc);
}

Font AluLookAndFeel::getTextButtonFont (TextButton&, int) { return comboFont(); }

void AluLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    const auto& t = theme();
    g.setFont (getTextButtonFont (b, b.getHeight()));
    const auto tone = toneOf (b);

    if (b.getProperties()[alu::displayButtonProperty])
    {
        g.setColour (! b.isEnabled() ? t.scale : b.getToggleState() ? pc : tone.has_value() ? wellColourFor (*tone, t, pc) : t.readout);
        g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (10, 2), Justification::centred, 3, 0.9f);
        return;
    }

    if (b.getProperties()[variantProperty].toString() == "quiet")
    {
        drawEngravedFitted (g, b.getButtonText(), b.getLocalBounds().reduced (8, 2), Justification::centred,
                            ! b.isEnabled() ? t.textDisabled : tone.has_value() ? plateColourFor (*tone, t) : t.textTitle, t, 3, 0.9f);
        return;
    }

    if (alu::hasStyle (b, "caps"))
    {
        g.setFont (alu::font (11.0f, Weight::bold, false, 0.06f));
        alu::drawEngraved (g, alu::upper (b.getButtonText()), fieldArea (b.getLocalBounds()).reduced (6.0f, 0.0f), Justification::centred,
                           b.isEnabled() ? t.textTitle : t.textDisabled, t);
        return;
    }

    alu::drawEngraved (g, b.getButtonText(), fieldArea (b.getLocalBounds()).reduced (8.0f, 0.0f), Justification::centred,
                       b.isEnabled() ? t.textTitle : t.textDisabled, t);
}

//==============================================================================
// Ein-/Bypass-Schalter

AluPowerButton::AluPowerButton (const String& tooltip) : Button (tooltip)
{
    setTooltip (tooltip);
}

void AluPowerButton::paintButton (Graphics& g, bool over, bool down)
{
    auto* lnf = dynamic_cast<AluLookAndFeel*> (&getLookAndFeel());
    const auto& t = lnf != nullptr ? lnf->theme() : AluTheme::get (ds::isDark());
    const auto pc = lnf != nullptr ? lnf->getPluginColour() : AluTheme::aluIndigo();

    const auto area = AluLookAndFeel::raisedArea (getLocalBounds());
    const float size = jmin (area.getWidth(), area.getHeight());
    const auto circle = Rectangle<float> (size, size).withCentre (area.getCentre());
    const bool effectOn = getToggleState();

    alu::drawRaised (g, circle, size * 0.5f, t,
                     ! effectOn || down ? alu::State::pressed : over ? alu::State::hover : alu::State::normal);

    const auto icon = alu::powerIconPath (Rectangle<float> (16.0f, 16.0f).withCentre (circle.getCentre()));
    if (effectOn && isEnabled())
        alu::strokeGlow (g, icon, pc, 1.75f, 1.5f);
    else
    {
        g.setColour (isEnabled() ? t.textLabel : t.textDisabled);
        g.strokePath (icon, PathStrokeType (1.75f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    if (hasKeyboardFocus (false))
        alu::drawFocusRing (g, circle, size * 0.5f, pc);
}

//==============================================================================
// Für Apps: Fader, Häkchen, Scrollbalken, Tabs, Dialoge, Tooltips, Fortschritt

int AluLookAndFeel::getSliderThumbRadius (Slider& s)
{
    if (alu::hasStyle (s, "fader"))
        return 4;   // Griffweg 56 px in der 64-px-Schiene
    if (alu::hasStyle (s, "mini"))
        return aluMetrics::miniCapW / 2;
    if (s.getSliderStyle() == Slider::LinearVertical || s.getSliderStyle() == Slider::LinearHorizontal)
        return 8;   // halbe Länge der Fader-Kappe (16 px)
    return ds::LookAndFeel::getSliderThumbRadius (s);
}

void AluLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int width, int height, float sliderPos, float minPos,
                                       float maxPos, Slider::SliderStyle style, Slider& s)
{
    const bool vertical = style == Slider::LinearVertical;
    if (! vertical && style != Slider::LinearHorizontal)
    {
        ds::LookAndFeel::drawLinearSlider (g, x, y, width, height, sliderPos, minPos, maxPos, style, s);
        return;
    }

    const auto& t = theme();
    const bool enabled = s.isEnabled();

    // Fader (§6.8): Schiene 6 x 64 (Mulde), Skala 14 px links, Füllung pc von der 0, Griff 26 x 14 mit Querrille
    if (alu::hasStyle (s, "fader") && vertical)
    {
        const bool faded = alu::isFaded (s);
        const auto light = alu::lightColour (s, pc, t);
        const auto rail = Rectangle<int> (x, y - 4, width, height + 8).toFloat();   // volle 64 px
        const float boxX = rail.getCentreX() - 20.0f;                                // Fader-Block 40 px (Mockup)
        const auto slotR = Rectangle<float> (boxX + 20.0f, rail.getY(), (float) aluMetrics::faderSlotW, rail.getHeight());
        const double lo = s.getMinimum(), hi = s.getMaximum();
        const bool bip = lo < 0.0 && hi > 0.0;
        const bool atZero = bip && std::abs (s.getValue()) <= (hi - lo) * 1.0e-6;
        const float yZero = bip ? (float) s.getPositionOfValue (0.0) : rail.getBottom() - 4.0f;
        {
            alu::ScopedFade fade (g, faded);
            for (double v : alu::faderTicks (lo, hi))
            {
                const float ty = std::round ((float) s.getPositionOfValue (v)) + 0.5f;
                const bool zero = std::abs (v) < 1.0e-6;
                g.setColour (zero && atZero ? light : zero ? t.scale : t.textLabel.withMultipliedAlpha (0.55f));
                g.fillRect (Rectangle<float> (boxX + (zero ? 2.0f : 5.0f), ty - 0.5f, zero ? 10.0f : 7.0f, 1.0f));
            }
            alu::drawWell (g, slotR, 3.0f, t);
            if (std::abs (sliderPos - yZero) > 0.5f)
            {
                Path fill;
                fill.addRoundedRectangle (Rectangle<float> (slotR.getX() + 1.0f, jmin (yZero, sliderPos) - 2.0f, slotR.getWidth() - 2.0f,
                                                            std::abs (sliderPos - yZero) + 4.0f).getIntersection (slotR.reduced (1.0f)), 2.0f);
                if (faded) { g.setColour (light); g.fillPath (fill); }
                else       alu::fillGlow (g, fill, light, 3.0f);
            }
            const auto capR = Rectangle<float> ((float) aluMetrics::faderCapW, (float) aluMetrics::faderCapH)
                                  .withCentre ({ slotR.getCentreX(), sliderPos });
            alu::drawRaised (g, capR, 3.0f, t, enabled && s.isMouseOverOrDragging() ? alu::State::hover : alu::State::normal);
            g.setColour (t.pointerShadow);
            g.fillRoundedRectangle (capR.getX() + 3.0f, capR.getY() + 7.0f, capR.getWidth() - 6.0f, 2.0f, 1.0f);
            g.setColour (enabled ? t.pointer : t.textDisabled);
            g.fillRoundedRectangle (capR.getX() + 3.0f, capR.getY() + 6.0f, capR.getWidth() - 6.0f, 2.0f, 1.0f);
        }
        if (s.hasKeyboardFocus (false))
            alu::drawFocusRing (g, Rectangle<float> ((float) aluMetrics::faderCapW, (float) aluMetrics::faderCapH)
                                       .withCentre ({ slotR.getCentreX(), sliderPos }), 3.0f, pc);
        return;
    }

    // Mini-Slider (§6.8): Bahn 4 px (5 px eingerückt), Füllung pc mit Glow, Griff 12 x 16 mit senkrechter Rille
    if (alu::hasStyle (s, "mini") && ! vertical)
    {
        const bool faded = alu::isFaded (s);
        const auto light = alu::lightColour (s, pc, t);
        const auto track = Rectangle<int> (x - aluMetrics::miniCapW / 2, y, width + aluMetrics::miniCapW, height).toFloat();
        const auto slotR = Rectangle<float> (track.getX() + (float) aluMetrics::miniInset, track.getCentreY() - 2.0f,
                                             track.getWidth() - 2.0f * (float) aluMetrics::miniInset, 4.0f);
        const double lo = s.getMinimum(), hi = s.getMaximum();
        const float x0 = lo < 0.0 && hi > 0.0 ? (float) s.getPositionOfValue (0.0) : track.getX();
        const auto capR = Rectangle<float> ((float) aluMetrics::miniCapW, 16.0f).withCentre ({ sliderPos, track.getCentreY() });
        {
            alu::ScopedFade fade (g, faded);
            alu::drawWell (g, slotR, 2.0f, t);
            if (std::abs (sliderPos - x0) > 0.5f)
            {
                Path fill;
                fill.addRoundedRectangle (Rectangle<float> (jmin (x0, sliderPos), slotR.getY(), std::abs (sliderPos - x0), slotR.getHeight()), 2.0f);
                if (faded) { g.setColour (light); g.fillPath (fill); }
                else       alu::fillGlow (g, fill, light, 2.5f);
            }
            alu::drawRaised (g, capR, 3.0f, t, enabled && s.isMouseOverOrDragging() ? alu::State::hover : alu::State::normal);
            g.setColour (enabled ? t.pointer : t.textDisabled);
            g.fillRoundedRectangle (capR.getCentreX() - 1.0f, capR.getY() + 3.0f, 2.0f, capR.getHeight() - 6.0f, 1.0f);
        }
        if (s.hasKeyboardFocus (false))
            alu::drawFocusRing (g, capR, 3.0f, pc);
        return;
    }

    const auto area = Rectangle<int> (x, y, width, height).toFloat();
    constexpr float slot = 6.0f;
    const bool bipolarRange = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float zeroPos = bipolarRange ? (float) s.getPositionOfValue (0.0) : (vertical ? area.getBottom() : area.getX());

    // In einer Mulde: Schiene track, Wert pc mit Glow, Griff als Kreis (Schema §6.6)
    if (s.getProperties()[alu::onWellProperty])
    {
        if (! enabled)
            g.beginTransparencyLayer (0.45f);

        const auto rail = vertical ? Rectangle<float> (area.getCentreX() - 2.0f, area.getY(), 4.0f, area.getHeight())
                                   : Rectangle<float> (area.getX(), area.getCentreY() - 2.0f, area.getWidth(), 4.0f);
        g.setColour (t.track);
        g.fillRoundedRectangle (rail, 2.0f);

        if (std::abs (sliderPos - zeroPos) > 0.5f)
        {
            Path value;
            if (vertical)
                value.addRoundedRectangle (rail.withY (jmin (zeroPos, sliderPos)).withHeight (std::abs (sliderPos - zeroPos)), 2.0f);
            else
                value.addRoundedRectangle (rail.withX (jmin (zeroPos, sliderPos)).withWidth (std::abs (sliderPos - zeroPos)), 2.0f);
            if (enabled)
                alu::fillGlow (g, value, pc, 2.5f);
            else
            {
                g.setColour (t.textDisabled);
                g.fillPath (value);
            }
        }

        const Point<float> handle = vertical ? Point<float> (area.getCentreX(), sliderPos) : Point<float> (sliderPos, area.getCentreY());
        alu::drawHandle (g, handle, enabled ? pc : t.textDisabled, t);

        if (! enabled)
            g.endTransparencyLayer();

        if (s.hasKeyboardFocus (false))
            alu::drawFocusRing (g, Rectangle<float> (10.0f, 10.0f).withCentre (handle), 5.0f, pc);
        return;
    }

    if (! enabled)
        g.beginTransparencyLayer (0.45f);

    // Nut (Mulde) über den ganzen Bereich
    const auto groove = vertical ? Rectangle<float> (area.getCentreX() - slot * 0.5f, area.getY() - slot * 0.5f, slot, area.getHeight() + slot)
                                 : Rectangle<float> (area.getX() - slot * 0.5f, area.getCentreY() - slot * 0.5f, area.getWidth() + slot, slot);
    alu::drawWell (g, groove, slot * 0.5f, t);

    // Wert als Lichtlinie in pc (bipolar ab der 0)
    const float origin = zeroPos;
    if (std::abs (sliderPos - origin) > 0.5f)
    {
        Path line;
        if (vertical)
            line.addRoundedRectangle (Rectangle<float> (area.getCentreX() - 1.0f, jmin (origin, sliderPos), 2.0f, std::abs (sliderPos - origin)), 1.0f);
        else
            line.addRoundedRectangle (Rectangle<float> (jmin (origin, sliderPos), area.getCentreY() - 1.0f, std::abs (sliderPos - origin), 2.0f), 1.0f);

        if (enabled)
            alu::fillGlow (g, line, pc, 2.0f);
        else
        {
            g.setColour (t.textDisabled);
            g.fillPath (line);
        }
    }

    // Fader-Kappe: erhaben, 16 px lang, Griffrille quer
    const auto faderCap = vertical ? Rectangle<float> (jmin (30.0f, area.getWidth() - 2.0f), 16.0f).withCentre ({ area.getCentreX(), sliderPos })
                              : Rectangle<float> (16.0f, jmin (24.0f, area.getHeight() - 2.0f)).withCentre ({ sliderPos, area.getCentreY() });
    const bool active = enabled && (s.isMouseOverOrDragging() || s.isMouseButtonDown());
    alu::drawRaised (g, faderCap, 3.0f, t, active ? alu::State::hover : alu::State::normal);

    const auto c = faderCap.getCentre();
    if (vertical)
    {
        g.setColour (t.pointerShadow);
        g.fillRect (Rectangle<float> (faderCap.getX() + 5.0f, c.y, faderCap.getWidth() - 10.0f, 1.0f));
        g.setColour (enabled ? t.pointer : t.textDisabled);
        g.fillRect (Rectangle<float> (faderCap.getX() + 5.0f, c.y - 1.0f, faderCap.getWidth() - 10.0f, 1.0f));
    }
    else
    {
        g.setColour (t.pointerShadow);
        g.fillRect (Rectangle<float> (c.x + 1.0f, faderCap.getY() + 5.0f, 1.0f, faderCap.getHeight() - 10.0f));
        g.setColour (enabled ? t.pointer : t.textDisabled);
        g.fillRect (Rectangle<float> (c.x - 0.5f, faderCap.getY() + 5.0f, 1.0f, faderCap.getHeight() - 10.0f));
    }

    if (! enabled)
        g.endTransparencyLayer();

    if (s.hasKeyboardFocus (false))
        alu::drawFocusRing (g, faderCap, 3.0f, pc);
}

void AluLookAndFeel::drawLevelMeter (Graphics& g, int width, int height, float level)
{
    // Pegel (z.B. Eingang in der Geräteauswahl): Mulde mit LED-Segmenten
    const auto& t = theme();
    const auto r = Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f, 1.0f);
    alu::drawWell (g, r, 3.0f, t);

    constexpr int segments = 10;
    const auto inner = r.reduced (3.0f);
    const float gap = 2.0f, segW = (inner.getWidth() - gap * (segments - 1)) / (float) segments;
    const float lit = std::pow (jlimit (0.0f, 1.0f, level), 0.25f) * (float) segments;   // wie JUCE: 4. Wurzel

    for (int i = 0; i < segments; ++i)
    {
        const auto seg = Rectangle<float> (inner.getX() + (float) i * (segW + gap), inner.getY(), segW, inner.getHeight());
        if ((float) i < lit)
        {
            g.setColour (i >= segments - 1 ? t.meterHigh : i >= segments - 3 ? t.meterMid : t.meterLow);
            g.fillRoundedRectangle (seg, 1.0f);
        }
        else
        {
            g.setColour (t.ledOff);
            g.fillRoundedRectangle (seg, 1.0f);
        }
    }
}

void AluLookAndFeel::drawTickBox (Graphics& g, Component&, float x, float y, float w, float h,
                                  bool ticked, bool enabled, bool, bool)
{
    // Häkchen (z.B. Kanal-Listen) als LED
    const auto r = Rectangle<float> (x, y, w, h);
    alu::drawLed (g, r.getCentre(), ticked && enabled, pc, AluTheme::get (true), jmin (9.0f, jmin (w, h)));   // meist in Listen (Mulde)
}

void AluLookAndFeel::drawScrollbar (Graphics& g, ScrollBar&, int x, int y, int width, int height, bool vertical,
                                    int thumbStart, int thumbSize, bool over, bool down)
{
    if (thumbSize <= 0)
        return;

    auto thumb = (vertical ? Rectangle<int> (x, thumbStart, width, thumbSize) : Rectangle<int> (thumbStart, y, thumbSize, height)).toFloat();
    thumb = vertical ? thumb.withSizeKeepingCentre (jmin (4.0f, thumb.getWidth()), thumb.getHeight() - 2.0f)
                     : thumb.withSizeKeepingCentre (thumb.getWidth() - 2.0f, jmin (4.0f, thumb.getHeight()));
    g.setColour (theme().scale.withAlpha (down ? 0.95f : over ? 0.8f : 0.55f));
    g.fillRoundedRectangle (thumb, 2.0f);
}

void AluLookAndFeel::drawTabButton (TabBarButton& b, Graphics& g, bool over, bool down)
{
    const auto& t = theme();
    const bool front = b.isFrontTab();
    const auto field = b.getLocalBounds().toFloat().withTrimmedTop (4.0f).withTrimmedBottom (8.0f).reduced (3.0f, 0.0f);

    alu::drawRaised (g, field, (float) aluMetrics::comboRadius, t,
                     front || down ? alu::State::pressed : over ? alu::State::hover : alu::State::normal);

    const auto f = getTabButtonFont (b, field.getHeight());
    g.setFont (f);
    const float textW = GlyphArrangement::getStringWidth (f, b.getButtonText());
    const float ledGap = 6.0f + 6.0f;
    const float x0 = field.getCentreX() - (textW + ledGap) * 0.5f;
    alu::drawLed (g, { x0 + 3.0f, field.getCentreY() }, front, pc, t, 6.0f);
    alu::drawEngraved (g, b.getButtonText(), field.withLeft (x0 + ledGap).withWidth (textW + 2.0f), Justification::centredLeft,
                       front ? t.textTitle : t.textLabel, t);

    if (b.hasKeyboardFocus (false))
        alu::drawFocusRing (g, field, (float) aluMetrics::comboRadius, pc);
}

void AluLookAndFeel::drawTabAreaBehindFrontButton (TabbedButtonBar& bar, Graphics& g, int w, int h)
{
    if (bar.getOrientation() == TabbedButtonBar::TabsAtTop)
        alu::drawSeam (g, (float) h - 2.0f, 0.0f, (float) w, theme());
}

void AluLookAndFeel::drawAlertBox (Graphics& g, AlertWindow& alert, const Rectangle<int>& textArea, TextLayout& layout)
{
    const auto& t = theme();
    g.fillAll (Colours::transparentBlack);

    // Dialog = erhabenes Panel
    const auto r = alert.getLocalBounds().toFloat();
    constexpr float radius = 10.0f;
    Path shape;
    shape.addRoundedRectangle (r, radius);
    g.setGradientFill (ColourGradient (t.raisedTop, 0.0f, r.getY(), t.raisedBottom, 0.0f, r.getBottom(), false));
    g.fillPath (shape);
    Path inner;
    inner.addRoundedRectangle (r.reduced (1.0f), radius - 1.0f);
    alu::innerTopLight (g, inner, t.edgeHi);
    g.setColour (t.raisedBorder);
    g.drawRoundedRectangle (r.reduced (0.5f), radius - 0.5f, 1.0f);

    // Symbol als Licht in einer runden Mulde links neben der Überschrift (wie ds::LookAndFeel: JUCE reserviert 80 px)
    constexpr float pad = 24.0f, iconSize = 24.0f, iconGap = 12.0f;
    const auto type = alert.getAlertType();
    const bool hasIcon = type != MessageBoxIconType::NoIcon;
    const float titleLine = getAlertWindowTitleFont().getHeight();
    const auto iconArea = Rectangle<float> (pad, pad + (titleLine - iconSize) * 0.5f, iconSize, iconSize);

    if (hasIcon)
    {
        alu::drawWellEllipse (g, iconArea.expanded (6.0f), t);
        const bool warning = type == MessageBoxIconType::WarningIcon;
        drawGlowIcon (g, warning ? Icon::alert : Icon::info, iconArea.reduced (3.0f), warning ? t.meterMid : pc, 2.0f);

        const float left = iconArea.getRight() + 6.0f + iconGap;
        layout.draw (g, Rectangle<float> (left, pad, (float) alert.getWidth() - left - pad, (float) textArea.getBottom() - pad));
    }
    else
    {
        layout.draw (g, textArea.toFloat());
    }
}

void AluLookAndFeel::drawTooltip (Graphics& g, const String& text, int width, int height)
{
    const auto& t = theme();
    g.fillAll (Colours::transparentBlack);
    const auto r = Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);
    g.setGradientFill (ColourGradient (t.raisedTop, 0.0f, 0.0f, t.raisedBottom, 0.0f, (float) height, false));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (t.raisedBorder);
    g.drawRoundedRectangle (r.reduced (0.5f), 5.5f, 1.0f);

    AttributedString s;
    s.setJustification (Justification::centredLeft);
    s.append (text, ds::font (size::s75), t.textTitle);

    TextLayout layout;
    layout.createLayoutWithBalancedLineLengths (s, (float) width - 20.0f);
    layout.draw (g, Rectangle<float> (10.0f, 6.0f, (float) width - 20.0f, (float) height - 12.0f));
}

void AluLookAndFeel::drawProgressBar (Graphics& g, ProgressBar& bar, int width, int height, double progress, const String& text)
{
    const auto& t = theme();
    const auto r = Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);
    const auto rail = r.withSizeKeepingCentre (r.getWidth(), jmin (8.0f, r.getHeight() - 1.0f));

    alu::drawWell (g, rail, rail.getHeight() * 0.5f, t);

    if (progress >= 0.0 && progress <= 1.0)
    {
        const auto inner = rail.reduced (2.0f);
        Path fill;
        fill.addRoundedRectangle (inner.withWidth (jmax (inner.getHeight(), inner.getWidth() * (float) progress)), inner.getHeight() * 0.5f);
        alu::fillGlow (g, fill, pc, 2.0f);
    }

    if (text.isNotEmpty() && height > 14)
    {
        g.setFont (alu::captionFont());
        alu::drawEngraved (g, text, bar.getLocalBounds().toFloat().withBottom (rail.getY() - 2.0f), Justification::centredBottom, t.textLabel, t);
    }
}

int AluLookAndFeel::getCallOutBoxBorderSize (const CallOutBox&)    { return 20; }   // wie JUCE (Apps unverändert)
float AluLookAndFeel::getCallOutBoxCornerSize (const CallOutBox&)  { return 10.0f; }

void AluLookAndFeel::drawCallOutBoxBackground (CallOutBox&, Graphics& g, const Path& path, Image&)
{
    // Panel (Stepper-Raster, Auswahl-Knopf 7g): erhaben, Radius 10; Schatten wie Erhaben plus ein weicher Schatten
    // nach unten (Schema: y +14 / Blur 30 - hier so weit, wie der 20-px-Rand der CallOutBox es zulässt)
    const auto& t = theme();
    const auto r = path.getBounds();
    DropShadow (t.drop, 14, { 0, 5 }).drawForPath (g, path);
    DropShadow (t.drop, 5, { 0, 2 }).drawForPath (g, path);
    g.setGradientFill (ColourGradient (t.raisedTop, 0.0f, r.getY(), t.raisedBottom, 0.0f, r.getBottom(), false));
    g.fillPath (path);
    g.setColour (t.raisedBorder);
    g.strokePath (path, PathStrokeType (1.0f));
}

void AluLookAndFeel::drawPopupMenuSectionHeaderWithOptions (Graphics& g, const Rectangle<int>& area, const String& name,
                                                            const PopupMenu::Options&)
{
    g.setFont (alu::captionFont());
    alu::drawEngraved (g, alu::upper (name), area.toFloat().reduced (10.0f, 0.0f).withTrimmedTop (4.0f),
                       Justification::centredLeft, theme().textLabel, theme());
}

//==============================================================================
// Icon-Knopf

AluIconButton::AluIconButton (const String& tooltip, Icon i) : Button (tooltip), icon (i)
{
    setTooltip (tooltip);
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void AluIconButton::paintButton (Graphics& g, bool over, bool down)
{
    auto* lnf = dynamic_cast<AluLookAndFeel*> (&getLookAndFeel());
    const auto& t = lnf != nullptr ? lnf->theme() : AluTheme::get (ds::isDark());
    const auto lnfPc = lnf != nullptr ? lnf->getPluginColour() : AluTheme::aluIndigo();
    const auto pc = hasOnColour ? onColour : lnfPc;

    const auto b = getLocalBounds().toFloat();
    const bool on = getToggleState(), enabled = isEnabled();
    over = over && enabled;

    if (onWell)
    {
        const float size = jmin (b.getWidth(), b.getHeight());
        const auto circle = Rectangle<float> (size, size).withCentre (b.getCentre());
        if (over || down)
        {
            g.setColour (down ? t.cellFillOn.withMultipliedAlpha (1.6f) : t.cellFillOn);
            g.fillEllipse (circle);
        }

        const float iconSize = jmin (iconGrid, size - 6.0f);
        const auto iconArea = Rectangle<float> (iconSize, iconSize).withCentre (circle.getCentre());
        if (on && enabled)
            drawGlowIcon (g, icon, iconArea, pc, 1.5f);
        else
            drawIcon (g, icon, iconArea, ! enabled ? t.scale.withMultipliedAlpha (0.45f) : over ? t.readout : t.scale);

        if (hasKeyboardFocus (false))
        {
            g.setColour (lnfPc);
            g.drawEllipse (circle.reduced (1.0f), 1.5f);
        }
        return;
    }

    // auf der Platte: rund und erhaben, Platz für den Schatten unten
    const float size = jmin (b.getWidth() - 2.0f, b.getHeight() - 4.0f);
    const auto circle = Rectangle<float> (size, size).withCentre (b.getCentre().translated (0.0f, -1.0f));

    if (! enabled)
        g.beginTransparencyLayer (0.45f);

    if (drawBackground || on || over || down)
        alu::drawRaised (g, circle, size * 0.5f, t, on || down ? alu::State::pressed : over ? alu::State::hover : alu::State::normal);

    const float iconSize = jmin (iconGrid, size - 8.0f);
    const auto iconArea = Rectangle<float> (iconSize, iconSize).withCentre (circle.getCentre());
    if (on && enabled)
        drawGlowIcon (g, icon, iconArea, pc, 1.5f);
    else
        drawIcon (g, icon, iconArea, ! enabled ? t.textDisabled : over ? t.textTitle : t.textLabel);

    if (! enabled)
        g.endTransparencyLayer();

    if (hasKeyboardFocus (false))
        alu::drawFocusRing (g, circle, size * 0.5f, lnfPc);
}

//==============================================================================
// Fenster

namespace alu
{
void makeTitleBarSeamless (ResizableWindow& w)
{
    w.getProperties().set (aluWindowProperty, true);
    ds::makeTitleBarSeamless (w);
}

void themeWindow (ResizableWindow& w)
{
    w.getProperties().set (aluWindowProperty, true);
    ds::themeWindow (w);
}
}
}
