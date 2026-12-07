#include "AluControls.h"

using namespace juce;

namespace ds
{
namespace
{
    Path svg (const char* d, Rectangle<float> area, float viewW, float viewH)
    {
        auto p = Drawable::parseSVGPath (d);
        p.applyTransform (AffineTransform::scale (area.getWidth() / viewW, area.getHeight() / viewH).translated (area.getX(), area.getY()));
        return p;
    }

    AluLookAndFeel* aluOf (const Component& c)  { return dynamic_cast<AluLookAndFeel*> (&c.getLookAndFeel()); }
    const AluTheme& themeOf (const Component& c) { auto* l = aluOf (c); return l != nullptr ? l->theme() : AluTheme::get (ds::isDark()); }
    Colour pcOf (const Component& c)             { auto* l = aluOf (c); return l != nullptr ? l->getPluginColour() : AluTheme::aluIndigo(); }

    FontOptions optionFont (bool bold)  { return alu::font (11.5f, bold ? Weight::bold : Weight::medium); }
    FontOptions keyFont()               { return alu::font (11.0f, Weight::bold, false, 0.06f); }
    FontOptions syncFont()              { return alu::font (10.5f, Weight::bold, false, 0.07f); }

    float textWidth (const FontOptions& f, const String& s) { return GlyphArrangement::getStringWidth (Font (f), s); }

}


namespace alu
{
//==============================================================================
// Funktionen (§6.7)

namespace
{
    const std::pair<Function, const char*> functionNames[] = {
        { Function::none, "" },          { Function::mix, "mix" },         { Function::drive, "drive" },
        { Function::thresh, "thresh" },  { Function::spread, "spread" },   { Function::gain, "gain" },
        { Function::freq, "freq" },      { Function::time, "time" },       { Function::attack, "attack" },
        { Function::release, "release" },{ Function::hold, "hold" },       { Function::decay, "decay" },
        { Function::sustain, "sustain" },{ Function::rate, "rate" },       { Function::feedback, "feedback" },
        { Function::tone, "tone" }
    };

}

ScopedFade::ScopedFade (Graphics& gr, bool on) : g (gr), active (on)
{
    if (active) g.beginTransparencyLayer (aluMetrics::disabledAlpha);
}

ScopedFade::~ScopedFade()
{
    if (active) g.endTransparencyLayer();
}

String toString (Function f)
{
    for (auto& [fn, name] : functionNames)
        if (fn == f) return name;
    return {};
}

Function functionFromString (const String& s)
{
    for (auto& [fn, name] : functionNames)
        if (s == name) return fn;
    return Function::none;
}

Function functionForName (const String& rawName)
{
    const auto n = rawName.trim().toLowerCase();
    const auto is = [&n] (std::initializer_list<const char*> names)
    {
        for (auto* x : names)
            if (n == String::fromUTF8 (x)) return true;
        return false;
    };

    if (is ({ "mix", "dry/wet", "dry / wet", "parallel", "clip-mix", "clip mix", "band-mix", "band mix", "mischung" })) return Function::mix;
    if (is ({ "drive" }))                                                                       return Function::drive;
    if (is ({ "threshold", "low thresh", "high thresh", "ceiling", "schwelle" }))               return Function::thresh;
    if (is ({ "spread", "width", "breite", "stereo" }))                                         return Function::spread;
    if (is ({ "input", "output", "in", "out", "gain", "makeup", "mid", "side", "eingang", "ausgang",
              "pegel", "level", "mitte", "seite" }))                                            return Function::gain;
    if (is ({ "cutoff", "frequenz", "frequency", "freq", "sc hpf", "sc hp", "sc lp", "untergrenze", "obergrenze",
              "low freq", "high freq", "lower limit", "upper limit" }))                         return Function::freq;
    if (is ({ "zeit", "time", "zeit l", "zeit r", "time l", "time r", "länge", "length", "pre-delay", "predelay" })) return Function::time;
    if (is ({ "attack" }))   return Function::attack;
    if (is ({ "release" }))  return Function::release;
    if (is ({ "hold" }))     return Function::hold;
    if (is ({ "decay" }))    return Function::decay;
    if (is ({ "sustain" }))  return Function::sustain;
    if (is ({ "rate", "motion" }))   return Function::rate;
    if (is ({ "feedback" }))         return Function::feedback;
    if (is ({ "tone" }))             return Function::tone;
    return Function::none;
}

bool hasIcon (Function f)
{
    switch (f)
    {
        case Function::spread: case Function::time: case Function::attack: case Function::release: case Function::hold:
        case Function::decay: case Function::sustain: case Function::rate: case Function::feedback: case Function::tone:
            return true;
        default:
            return false;
    }
}

Path functionIcon (Function f, Rectangle<float> a)
{
    // SVG-Pfade 1:1 aus dem Mockup (Objekt ICON, viewBox 12 x 12)
    switch (f)
    {
        case Function::attack:   return svg ("M1 11 L4.5 2 H11", a, 12, 12);
        case Function::release:  return svg ("M1 2 H6.5 L11 11", a, 12, 12);
        case Function::hold:     return svg ("M1 11 V3 H11 V11", a, 12, 12);
        case Function::decay:    return svg ("M1 11 L3 2 L6 7 H11", a, 12, 12);
        case Function::sustain:  return svg ("M1 7 H11 M1 11 V7 M11 11 V7", a, 12, 12);
        case Function::rate:     return svg ("M1 6 C2.5 0.5 4.5 0.5 6 6 S9.5 11.5 11 6", a, 12, 12);
        case Function::feedback: return svg ("M9.2 4 A4 4 0 1 0 10 7 M9.6 1 V4.2 H6.4", a, 12, 12);
        case Function::tone:     return svg ("M1 9.5 L11 2.5 M1 11.5 H11", a, 12, 12);
        case Function::spread:   return svg ("M1 6 H11 M3.2 3.8 L1 6 L3.2 8.2 M8.8 3.8 L11 6 L8.8 8.2", a, 12, 12);
        case Function::time:
        {
            auto p = svg ("M6 3.2 V6 L8.2 7.2", a, 12, 12);
            const float sx = a.getWidth() / 12.0f, sy = a.getHeight() / 12.0f;
            p.addEllipse (a.getX() + 1.2f * sx, a.getY() + 1.2f * sy, 9.6f * sx, 9.6f * sy);
            return p;
        }
        default: return {};
    }
}

Path noteIcon (Rectangle<float> a)
{
    return svg ("M6.1 9 V1.5 L10.5 3.8", a, 12, 12);
}

void drawIcon (Graphics& g, const Path& p, Colour c, float strokeWidth, float glow)
{
    if (glow > 0.0f)
        strokeGlow (g, p, c, strokeWidth, glow);
    else
    {
        g.setColour (c);
        g.strokePath (p, PathStrokeType (strokeWidth, PathStrokeType::curved, PathStrokeType::rounded));
    }
}

void drawNote (Graphics& g, Rectangle<float> a, Colour c, bool glow)
{
    Path head;
    const float sx = a.getWidth() / 12.0f, sy = a.getHeight() / 12.0f;
    head.addEllipse (a.getX() + (3.8f - 2.4f) * sx, a.getY() + (9.2f - 1.8f) * sy, 4.8f * sx, 3.6f * sy);
    Path stem;
    PathStrokeType (1.5f, PathStrokeType::curved, PathStrokeType::rounded).createStrokedPath (stem, noteIcon (a));
    head.addPath (stem);
    if (glow) fillGlow (g, head, c, 1.0f);
    else      { g.setColour (c); g.fillPath (head); }
}

namespace
{
    FontOptions captionFontOf (float sizePx)
    {
        return sizePx >= 11.0f ? captionFont() : font (sizePx, Weight::semiBold, false, 0.06f);
    }
}

float captionWidth (const String& text, Function f, float sizePx)
{
    const float icon = sizePx >= 11.0f ? 16.0f : sizePx + 3.0f;
    return textWidth (captionFontOf (sizePx), upper (text)) + (hasIcon (f) ? icon : 0.0f);
}

void drawCaption (Graphics& g, const String& text, Rectangle<float> area, Function f, bool enabled, const AluTheme& t,
                  Justification just, float sizePx)
{
    const auto colour = enabled ? t.textLabel : t.textDisabled;
    const auto label = upper (text);
    const auto fnt = captionFontOf (sizePx);
    g.setFont (fnt);
    if (! hasIcon (f))
    {
        drawEngraved (g, label, area, just, colour, t);
        return;
    }

    // Symbol 12 px (kleines Label: Schriftgröße + 1), 4 px Abstand bzw. 2 px beim kleinen Label
    const float iconSize = sizePx >= 11.0f ? 12.0f : sizePx + 1.0f, iconGap = sizePx >= 11.0f ? 4.0f : 2.0f;
    const float tw = textWidth (fnt, label), total = tw + iconSize + iconGap;
    float x = just.testFlags (Justification::left) ? area.getX()
            : just.testFlags (Justification::right) ? area.getRight() - total
            : area.getCentreX() - total * 0.5f;
    x = jmax (area.getX(), x);
    const auto icon = Rectangle<float> (iconSize, iconSize).withPosition (x, area.getCentreY() - iconSize * 0.5f - 0.5f);
    drawIcon (g, functionIcon (f, icon), colour, sizePx >= 11.0f ? 1.5f : 1.25f);
    drawEngraved (g, label, Rectangle<float> (x + iconSize + iconGap, area.getY(), area.getRight() - x - iconSize - iconGap, area.getHeight()),
                  Justification::centredLeft, colour, t);
}

Colour lightColour (const Component& c, Colour pc, const AluTheme& t)
{
    if (! c.isEnabled()) return t.textDisabled;
    if (isDimmed (c))    return pc.withSaturation (0.0f);
    return pc;
}

int keyColumnWidth (const String& text)
{
    return jmax (aluMetrics::keyMinW, roundToInt (textWidth (captionFont(), upper (text)) + 16.0f + 0.5f));
}

int flatKeyWidth (const String& text, bool small)
{
    if (small)
        return 7 + 5 + 6 + roundToInt (textWidth (alu::font (10.0f, Weight::semiBold, false, 0.05f), upper (text)) + 0.5f) + 8;
    return 9 + 6 + 7 + roundToInt (textWidth (keyFont(), upper (text)) + 0.5f) + 10;
}

int syncKeyWidth (const String& text)
{
    return 6 + 5 + 5 + roundToInt (textWidth (syncFont(), upper (text)) + 0.5f) + 7;
}

Array<double> faderTicks (double lo, double hi)
{
    const double range = hi - lo;
    const double step = range > 40.0 ? 12.0 : range > 20.0 ? 6.0 : 5.0;
    Array<double> ticks;
    for (double v = std::ceil (lo / step) * step; v <= hi + 1.0e-6; v += step)
        ticks.add (v);
    if (lo < 0.0 && hi > 0.0 && ! ticks.contains (0.0))
        ticks.add (0.0);
    return ticks;
}

//==============================================================================
// Zeichenhelfer

void drawGlowText (Graphics& g, const String& text, const Font& f, Rectangle<float> area, Justification just, Colour c, float glow)
{
    GlyphArrangement ga;
    ga.addFittedText (f, text, area.getX(), area.getY(), area.getWidth(), area.getHeight(), just, 1, 0.8f);
    Path p;
    ga.createPath (p);
    fillGlow (g, p, c, glow);
}

void drawFlatKey (Graphics& g, Rectangle<float> r, const String& text, bool on, bool over, Colour pc, const AluTheme& t, bool enabled,
                  bool small)
{
    ScopedFade fade (g, ! enabled);
    if (small)
    {
        // kleine flache Taste (7e.1): Höhe 22, 10 px SemiBold, Laufweite 0,05 em, LED 5 px
        r = r.withSizeKeepingCentre (r.getWidth(), jmin (22.0f, r.getHeight()));
        drawRaised (g, r, 4.0f, t, on ? State::pressed : over && enabled ? State::hover : State::normal);
        drawLed (g, { r.getX() + 7.0f + 2.5f, r.getCentreY() }, on && enabled, pc, t, 5.0f);
        g.setFont (alu::font (10.0f, Weight::semiBold, false, 0.05f));
        drawEngraved (g, upper (text), r.withTrimmedLeft (7.0f + 5.0f + 6.0f), Justification::centredLeft,
                      enabled ? t.textTitle : t.textDisabled, t);
        return;
    }
    drawRaised (g, r, (float) aluMetrics::keyRadius, t, on ? State::pressed : over && enabled ? State::hover : State::normal);
    drawLed (g, { r.getX() + 9.0f + 3.0f, r.getCentreY() }, on && enabled, pc, t, 6.0f);
    g.setFont (keyFont());
    drawEngraved (g, upper (text), r.withTrimmedLeft (9.0f + 6.0f + 7.0f), Justification::centredLeft,
                  enabled ? t.textTitle : t.textDisabled, t);
}

void drawRowKey (Graphics& g, Rectangle<float> r, const String& text, bool on, bool over, Colour pc, const AluTheme& t, bool enabled)
{
    ScopedFade fade (g, ! enabled);
    r = r.withSizeKeepingCentre (r.getWidth(), jmin (24.0f, r.getHeight()));
    drawRaised (g, r, 4.0f, t, on ? State::pressed : over && enabled ? State::hover : State::normal);
    drawLed (g, { r.getX() + 7.0f + 2.5f, r.getCentreY() }, on && enabled, pc, t, 5.0f);
    g.setFont (alu::font (10.5f, Weight::bold, false, 0.05f));
    drawEngraved (g, upper (text), r.withTrimmedLeft (7.0f + 5.0f + 6.0f), Justification::centredLeft,
                  enabled ? t.textTitle : t.textDisabled, t);
}

void drawSyncKey (Graphics& g, Rectangle<float> r, const String& text, bool on, bool over, Colour pc, const AluTheme& t, bool enabled)
{
    ScopedFade fade (g, ! enabled);
    drawRaised (g, r, 4.0f, t, on ? State::pressed : over && enabled ? State::hover : State::normal);
    drawLed (g, { r.getX() + 6.0f + 2.5f, r.getCentreY() }, on && enabled, pc, t, 5.0f);
    g.setFont (syncFont());
    drawEngraved (g, upper (text), r.withTrimmedLeft (6.0f + 5.0f + 5.0f), Justification::centredLeft,
                  enabled ? t.textTitle : t.textDisabled, t);
}

void drawReadout (Graphics& g, Rectangle<float> r, const String& text, const AluTheme& t, bool faded, Colour noteColour)
{
    ScopedFade fade (g, faded);
    drawWell (g, r, (float) aluMetrics::readoutRadius, t);
    const auto shown = withRealMinus (text);
    g.setFont (readoutFont());
    if (noteColour.isTransparent())
    {
        g.setColour (t.readout);
        g.drawFittedText (shown, r.toNearestInt().reduced (4, 0), Justification::centred, 1, 0.8f);
        return;
    }
    const float tw = jmin (r.getWidth() - 24.0f, textWidth (readoutFont(), shown));
    const float x0 = r.getCentreX() - (12.0f + 3.0f + tw) * 0.5f;
    drawNote (g, Rectangle<float> (12.0f, 12.0f).withPosition (x0, r.getCentreY() - 6.5f), faded ? noteColour.withSaturation (0.0f) : noteColour, ! faded);
    g.setColour (t.readout);
    g.drawText (shown, Rectangle<float> (x0 + 15.0f, r.getY(), tw + 2.0f, r.getHeight()), Justification::centredLeft, false);
}

void drawLevelBar (Graphics& g, Rectangle<float> bar, float level, float hold, const AluTheme& t)
{
    g.setColour (t.ledOff);
    g.fillRoundedRectangle (bar, 2.0f);

    level = jlimit (0.0f, 1.0f, level);
    if (level > 0.0f)
    {
        Graphics::ScopedSaveState s (g);
        Path fill;
        fill.addRoundedRectangle (bar.withTop (bar.getBottom() - bar.getHeight() * level), 2.0f);
        g.reduceClipRegion (fill);
        const auto yAt = [&bar] (float v) { return bar.getBottom() - bar.getHeight() * v; };
        g.setColour (t.meterLow);
        g.fillRect (bar.withTop (yAt (0.75f)));
        g.setColour (t.meterMid);
        g.fillRect (Rectangle<float> (bar.getX(), yAt (0.88f), bar.getWidth(), yAt (0.75f) - yAt (0.88f)));
        g.setColour (t.meterHigh);
        g.fillRect (bar.withBottom (yAt (0.88f)));
    }

    if (hold >= 0.0f)
    {
        const float y = bar.getBottom() - bar.getHeight() * jlimit (0.0f, 1.0f, hold);
        g.setColour (hold >= 0.88f ? t.meterHigh : t.readout);
        g.fillRect (Rectangle<float> (bar.getX(), jlimit (bar.getY(), bar.getBottom() - 2.0f, y - 1.0f), bar.getWidth(), 2.0f));
    }
}

void drawReductionBar (Graphics& g, Rectangle<float> bar, float reduction, float hold, Colour pc, const AluTheme& t)
{
    g.setColour (t.ledOff);
    g.fillRoundedRectangle (bar, 2.0f);
    reduction = jlimit (0.0f, 1.0f, reduction);
    if (reduction > 0.0f)
    {
        Path fill;
        fill.addRoundedRectangle (bar.withHeight (bar.getHeight() * reduction), 2.0f);
        fillGlow (g, fill, pc, 2.2f);
    }
    if (hold > 0.0f)
    {
        const float y = bar.getY() + bar.getHeight() * jlimit (0.0f, 1.0f, hold);
        g.setColour (t.readout);
        g.fillRect (Rectangle<float> (bar.getX(), jlimit (bar.getY(), bar.getBottom() - 2.0f, y - 1.0f), bar.getWidth(), 2.0f));
    }
}

void drawGroupWell (Graphics& g, Rectangle<float> r, const AluTheme& t)
{
    Path shape;
    shape.addRoundedRectangle (r, 12.0f);
    // 1 px Lichtkante nur unter der Mulde (Sichel aus verschobener Form minus Form)
    Path edge (shape);
    edge.applyTransform (AffineTransform::translation (0.0f, 1.0f));
    edge.addPath (shape);
    edge.setUsingNonZeroWinding (false);
    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (r.withTrimmedTop (r.getHeight() * 0.5f).expanded (2.0f).toNearestInt());
        g.setColour (t.seamHi);
        g.fillPath (edge);
    }
    g.setGradientFill (ColourGradient (t.seamLo.withMultipliedAlpha (0.6f), 0.0f, r.getY(),
                                       t.seamLo.withAlpha (0.0f), 0.0f, r.getY() + r.getHeight() * 0.7f, false));
    g.fillPath (shape);
    Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (shape);
    Path ring;
    ring.addRectangle (r.expanded (10.0f));
    ring.addRoundedRectangle (r, 12.0f);
    ring.setUsingNonZeroWinding (false);
    DropShadow (t.seamLo, 2, { 0, 1 }).drawForPath (g, ring);
}

void drawVerticalSeam (Graphics& g, Rectangle<float> r, const AluTheme& t)
{
    g.setColour (t.seamLo);
    g.fillRect (r.withWidth (1.0f));
    g.setColour (t.seamHi);
    g.fillRect (r.withTrimmedLeft (1.0f).withWidth (1.0f));
}

Path curveIcon (Curve c, Rectangle<float> a)
{
    switch (c)
    {
        case Curve::lowPass:   return svg ("M1 4 H9 C12 4 13 12 19 12", a, 20, 14);
        case Curve::highPass:  return svg ("M1 12 C7 12 8 4 11 4 H19", a, 20, 14);
        case Curve::bandPass:  return svg ("M1 12 C6 12 8 3 10 3 C12 3 14 12 19 12", a, 20, 14);
        case Curve::notch:     return svg ("M1 4 H7 C9 4 9.5 12 10 12 C10.5 12 11 4 13 4 H19", a, 20, 14);
        case Curve::peak:      return svg ("M1 9 H6 C8 9 8.5 3 10 3 C11.5 3 12 9 14 9 H19", a, 20, 14);
        case Curve::lowShelf:  return svg ("M1 4 H5 C9 4 9 9 13 9 H19", a, 20, 14);
        case Curve::highShelf: return svg ("M1 9 H7 C11 9 11 4 15 4 H19", a, 20, 14);
        case Curve::none:      break;
    }
    return {};
}

String upperWords (const String& text)
{
    // Wörter in Großbuchstaben, Zahlen und Einheiten bleiben wie geschrieben
    static const StringArray units { "hz", "khz", "ms", "s", "db", "dbfs", "dbtp", "lufs", "ct", "%", "x", "bpm", "ips", "lu", "st" };
    String out;
    String word;
    const auto flush = [&]
    {
        if (word.isEmpty()) return;
        bool keep = units.contains (word.toLowerCase());
        for (auto c : word)
            if (CharacterFunctions::isDigit (c)) { keep = true; break; }
        out << (keep ? word : upper (word));
        word.clear();
    };
    for (auto p = text.getCharPointer(); ! p.isEmpty();)
    {
        const auto c = p.getAndAdvance();
        if (CharacterFunctions::isWhitespace (c) || c == 0x00B7 || c == '(' || c == ')' || c == ',' || c == '/')
        {
            flush();
            out << String::charToString (c);
        }
        else
            word << String::charToString (c);
    }
    flush();
    return out;
}

FontOptions statusFont()   { return font (11.0f, Weight::semiBold, true, 0.04f); }

void drawStatus (Graphics& g, Rectangle<float> area, const String& text, Colour pc, Justification just)
{
    g.setFont (statusFont());
    g.setColour (pc);
    g.drawText (withRealMinus (upperWords (text)), area, just, true);
}

Colour pluginColour (const String& name)
{
    static const std::pair<const char*, juce::uint32> table[] = {
        // §4 Essentials
        { "Bitcrush", 0xFFA3E635 }, { "Chorus", 0xFF7A5CFF }, { "Clipper", 0xFFFF8A5C }, { "Compressor", 0xFFFF6B4A },
        { "Delay", 0xFF3FA9FF }, { "Distortion", 0xFFEF4444 }, { "Dual Delay", 0xFF2FD0C0 }, { "Dynamics", 0xFFE0569B },
        { "Ensemble", 0xFFB06CFF }, { "Flanger", 0xFF4C8DFF }, { "Frequency Shifter", 0xFFFF9A3C }, { "Gate", 0xFF4CC9A6 },
        { "Leveler", 0xFFF5A524 }, { "Limiter", 0xFFFF3D5A }, { "Phase Distortion", 0xFFE879F9 }, { "Phaser", 0xFF22B8C8 },
        { "Reverb", 0xFF8F7BFF }, { "Ring Mod", 0xFFFF5C8A }, { "Saturation", 0xFFFB923C }, { "Shaper", 0xFFF59E0B },
        { "Tape Stop", 0xFFFFC23D }, { "Trance Gate", 0xFF3CC878 }, { "Transient Shaper", 0xFFD4E157 },
        // 7b
        { "Vocal Limiter", 0xFF38BDF8 }, { "Vocal Compressor", 0xFFB36BFF }, { "Vocal Gate", 0xFF5BD46B },
        { "Vocal Denoise", 0xFFFF9F43 }, { "Bass Control", 0xFFFF6A3D }, { "Low End", 0xFFFFB020 }, { "Unlimiter", 0xFF5B9DFF },
        { "Vintage Limiter", 0xFFF0643C }, { "Stereo 2", 0xFF2EC5E0 }, { "Tape", 0xFFFF7A45 },
        // 7c
        { "De-Esser", 0xFFA97BFF }, { "Match EQ", 0xFF22D3EE }, { "Rebalance", 0xFFF7A93B }, { "Vintage Comp", 0xFFF2A33A },
        { "Vintage EQ", 0xFFE8A23A }, { "Clarity", 0xFFB794F4 }, { "Stabilizer", 0xFF3DDC97 },
        // 7d
        { "Hummingbird", 0xFF14A88E }, { "Split", 0xFFF5A524 },
        // 7e
        { "Compressor 2", 0xFFFF5A3C }, { "Kick Duck", 0xFF4C8DFF }, { "Limiter 2", 0xFFFF3D5A }, { "Transient Shaper 2", 0xFFD4E157 },
        { "Gate 2", 0xFF4CC9A6 }, { "Maximizer", 0xFFFF7A1A }, { "Bass Control 2", 0xFFFF6A3D }, { "Master", 0xFF8C93FF },
        { "Multiband", 0xFF5BD46B }, { "Spectral", 0xFF38D4D9 }, { "EQ 2", 0xFF8C93FF }, { "Filter 2", 0xFF8C93FF },
        { "Stem EQ", 0xFFF5A524 }, { "Saturation 2", 0xFFFB923C }, { "Delay 2", 0xFF3FA9FF }, { "Reverb 2", 0xFF8F7BFF },
        { "Reverb 4D", 0xFFFF5FB0 }, { "Tune", 0xFF3CC878 }, { "Reverb 3D", 0xFF2FA8E8 },
    };
    auto n = name.trim();
    if (n.startsWithIgnoreCase ("PB ")) n = n.substring (3);
    for (auto& [key, colour] : table)
        if (n.equalsIgnoreCase (key))
            return Colour (colour);
    return AluTheme::aluIndigo();
}

PopupMenu::Options ledMenu (PopupMenu::Options o)   { return o.withMaximumNumColumns (1); }
bool isLedMenu (const PopupMenu::Options& o)          { return o.getMaximumNumColumns() == 1; }
}

//==============================================================================
// AluSlider: Mittelraste und Feinmodus

AluSlider::AluSlider() : Slider (RotaryHorizontalVerticalDrag, TextBoxBelow) { init(); }
AluSlider::AluSlider (SliderStyle style, TextEntryBoxPosition pos) : Slider (style, pos) { init(); }

void AluSlider::init()
{
    setRotaryParameters (aluMetrics::rotaryStart, aluMetrics::rotaryEnd, true);
    setVelocityModeParameters (0.25, 1, 0.0, false);
}

double AluSlider::snapValue (double attempted, DragMode mode)
{
    if (centreDetent && mode != notDragging && getMinimum() < 0.0 && getMaximum() > 0.0
        && ! ModifierKeys::currentModifiers.isShiftDown())
    {
        const double zero = valueToProportionOfLength (0.0);
        if (std::abs (valueToProportionOfLength (attempted) - zero) < 0.03)
            return 0.0;
    }
    return attempted;
}

void AluSlider::mouseDown (const MouseEvent& e)
{
    fine = e.mods.isShiftDown();
    if (isRotary()) setMouseDragSensitivity (fine ? 1000 : 250);
    else            setVelocityBasedMode (fine);
    Slider::mouseDown (e);
}

void AluSlider::mouseDrag (const MouseEvent& e)
{
    Slider::mouseDrag (e);
}

//==============================================================================
// Auswahl-Basis

AluChoice::AluChoice()
{
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (false);
}

AluLookAndFeel* AluChoice::alu() const      { return aluOf (*this); }
const AluTheme& AluChoice::theme() const    { return themeOf (*this); }
Colour AluChoice::pc() const                { return pcOf (*this); }

void AluChoice::setOptions (const StringArray& texts)
{
    options = texts;
    selected = jlimit (0, jmax (0, options.size() - 1), selected);
    optionsChanged();
    repaint();
}

void AluChoice::setSelectedIndex (int index, NotificationType n)
{
    index = jlimit (0, jmax (0, options.size() - 1), index);
    if (index == selected) return;
    selected = index;
    repaint();
    if (n != dontSendNotification && onChange) onChange (selected);
}

void AluChoice::select (int index)
{
    if (! isEnabled()) return;
    setSelectedIndex (index, sendNotification);
}

void AluChoice::step (int delta, bool wrap)
{
    const int n = options.size();
    if (n == 0) return;
    int i = selected + delta;
    i = wrap ? (i % n + n) % n : jlimit (0, n - 1, i);
    select (i);
}

void AluChoice::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    wheelAccu += (std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : -w.deltaX) * (w.isReversed ? -1.0f : 1.0f);
    if (std::abs (wheelAccu) >= 0.07f)
    {
        // Mausrad nach oben = weiter (Rastregler) bzw. nach oben in der Liste
        const int dir = wheelAccu > 0.0f ? 1 : -1;
        wheelAccu = 0.0f;
        step (dynamic_cast<AluSwitch*> (this) != nullptr ? -dir : dir);
    }
}

bool AluChoice::keyPressed (const KeyPress& k)
{
    if (k == KeyPress::leftKey || k == KeyPress::upKey)    { step (-1); return true; }
    if (k == KeyPress::rightKey || k == KeyPress::downKey) { step (+1); return true; }
    return false;
}

//==============================================================================
// Wahlschalter

int AluSwitch::getIdealWidth() const
{
    float widest = 0.0f;
    for (auto& o : options)
        widest = jmax (widest, textWidth (optionFont (true), o));
    return 3 + aluMetrics::switchSlotW + aluMetrics::switchGap + 5 + 6 + roundToInt (widest + 1.5f);
}

int AluSwitch::indexAt (float y) const
{
    return jlimit (0, jmax (0, options.size() - 1), (int) std::floor (y / (float) aluMetrics::switchRowH));
}

void AluSwitch::paint (Graphics& g)
{
    const auto& t = theme();
    const auto light = alu::lightColour (*this, pc(), t);
    const bool faded = alu::isFaded (*this);
    const int n = options.size();
    if (n == 0) return;

    const auto slot = Rectangle<float> (3.0f, 0.0f, (float) aluMetrics::switchSlotW, (float) (n * aluMetrics::switchRowH));
    {
        alu::ScopedFade fade (g, faded);
        alu::drawWell (g, slot, 6.0f, t);
        const auto lever = Rectangle<float> (0.0f, (float) (selected * aluMetrics::switchRowH + 2),
                                             (float) aluMetrics::switchLeverW, (float) aluMetrics::switchLeverH);
        alu::drawRaised (g, lever, 4.0f, t, isMouseButtonDown() ? alu::State::pressed
                                              : isMouseOver() && isEnabled() ? alu::State::hover : alu::State::normal);
        g.setColour (isEnabled() ? t.pointer : t.textDisabled);
        g.fillRoundedRectangle (lever.getX() + 4.0f, lever.getY() + 5.5f, lever.getWidth() - 8.0f, 2.0f, 1.0f);

        const float x0 = slot.getRight() + (float) aluMetrics::switchGap;
        for (int i = 0; i < n; ++i)
        {
            const float y = (float) (i * aluMetrics::switchRowH);
            const bool sel = i == selected;
            alu::drawLed (g, { x0 + 2.5f, y + aluMetrics::switchRowH * 0.5f }, sel, light, t, 5.0f);
            g.setFont (optionFont (sel));
            alu::drawEngraved (g, options[i], Rectangle<float> (x0 + 11.0f, y, (float) getWidth() - x0 - 11.0f, (float) aluMetrics::switchRowH),
                               Justification::centredLeft, ! isEnabled() ? t.textDisabled : sel ? t.textTitle : t.textLabel, t);
        }
    }

    if (hasKeyboardFocus (false))
        alu::drawFocusRing (g, slot, 6.0f, pc());
}

void AluSwitch::mouseDown (const MouseEvent& e)  { select (indexAt (e.position.y)); repaint(); }
void AluSwitch::mouseDrag (const MouseEvent& e)  { select (indexAt (e.position.y)); }

//==============================================================================
// Tastenfeld

void AluKeypad::setKeys (std::vector<Key> k)               { keys = std::move (k); repaint(); }
void AluKeypad::setLayout (int c, int kw, int kh)          { columns = jmax (1, c); keyW = kw; keyH = kh; repaint(); }
void AluKeypad::setSegmentRow (bool s)                     { segment = s; repaint(); }
void AluKeypad::setSoft (bool s)                           { soft = s; repaint(); }

int AluKeypad::getIdealWidth() const
{
    const int cols = segment ? jmax (1, options.size()) : columns;
    return 2 * aluMetrics::padInset + cols * keyW + (cols - 1) * aluMetrics::padGap;
}

int AluKeypad::getIdealHeight() const
{
    const int rows = segment ? 1 : (options.size() + columns - 1) / columns;
    return 2 * aluMetrics::padInset + rows * keyH + (rows - 1) * aluMetrics::padGap;
}

Rectangle<float> AluKeypad::keyBounds (int i) const
{
    if (segment)
    {
        const auto inner = getLocalBounds().toFloat().reduced (3.0f);
        const int n = jmax (1, options.size());
        const float w = (inner.getWidth() - 4.0f * (float) (n - 1)) / (float) n;
        return { inner.getX() + (float) i * (w + 4.0f), inner.getY(), w, inner.getHeight() };
    }
    const int c = i % columns, r = i / columns;
    return { (float) (aluMetrics::padInset + c * (keyW + aluMetrics::padGap)),
             (float) (aluMetrics::padInset + r * (keyH + aluMetrics::padGap)), (float) keyW, (float) keyH };
}

void AluKeypad::paint (Graphics& g)
{
    const auto& t = theme();
    const auto light = alu::lightColour (*this, pc(), t);
    const bool faded = alu::isFaded (*this);
    {
        alu::ScopedFade fade (g, faded);
        const float wellRadius = segment ? 7.0f : (float) aluMetrics::padRadius;
        if (soft)
        {
            // weiche helle Variante (7d): Rinne, gewählte Taste weiß erhaben, Schrift normal geschrieben
            g.setColour (t.softRail);
            g.fillRoundedRectangle (getLocalBounds().toFloat().withTrimmedBottom (1.0f), wellRadius);
            for (int i = 0; i < options.size(); ++i)
            {
                const auto r = keyBounds (i);
                const bool sel = i == selected;
                const bool over = isMouseOver() && isEnabled() && r.contains (getMouseXYRelative().toFloat());
                if (sel)
                    alu::drawRaised (g, r, (float) aluMetrics::padKeyRadius + 2.0f, t, over ? alu::State::hover : alu::State::normal);
                else if (over)
                {
                    g.setColour (t.textTitle.withAlpha (0.06f));
                    g.fillRoundedRectangle (r, (float) aluMetrics::padKeyRadius + 2.0f);
                }
                const auto& key = isPositiveAndBelow (i, (int) keys.size()) ? keys[(size_t) i] : Key { options[i] };
                g.setFont (alu::font (12.0f, Weight::semiBold));
                alu::drawEngraved (g, key.shortText.isNotEmpty() ? key.shortText : options[i], r, Justification::centred,
                                   ! isEnabled() ? t.textDisabled : sel ? t.textTitle : t.textLabel, t);
            }
        }
        else
            alu::drawWell (g, getLocalBounds().toFloat().withTrimmedBottom (1.0f), wellRadius, t);

        for (int i = 0; i < (soft ? 0 : options.size()); ++i)
        {
            const auto r = keyBounds (i);
            const bool sel = i == selected;
            const bool over = isMouseOver() && isEnabled() && r.contains (getMouseXYRelative().toFloat());
            alu::drawRaised (g, r, (float) aluMetrics::padKeyRadius, t, sel ? alu::State::pressed : over ? alu::State::hover : alu::State::normal);

            const auto& key = isPositiveAndBelow (i, (int) keys.size()) ? keys[(size_t) i] : Key { options[i] };
            const auto text = segment ? alu::upper (key.shortText.isNotEmpty() ? key.shortText : options[i])
                                      : (key.shortText.isNotEmpty() ? key.shortText : options[i]);
            const auto colour = sel ? light : isEnabled() ? t.textLabel : t.textDisabled;
            const bool glow = sel && ! faded;

            if (key.curve != alu::Curve::none)
            {
                const auto icon = Rectangle<float> (18.0f, 11.0f).withCentre ({ r.getCentreX(), r.getY() + r.getHeight() * 0.5f - 4.5f });
                alu::drawIcon (g, alu::curveIcon (key.curve, icon), colour, 1.6f, glow ? 1.0f : 0.0f);
                const auto f = Font (alu::font (8.5f, Weight::bold, false, 0.04f));
                const auto area = Rectangle<float> (r.getX(), icon.getBottom() + 0.5f, r.getWidth(), 10.0f);
                if (glow) alu::drawGlowText (g, text, f, area, Justification::centred, colour, 1.0f);
                else      { g.setFont (f); g.setColour (colour); g.drawText (text, area, Justification::centred, false); }
            }
            else
            {
                const auto f = Font (segment ? alu::font (11.0f, Weight::bold, false, 0.06f) : alu::font (11.0f, Weight::bold, false, 0.04f));
                if (glow) alu::drawGlowText (g, text, f, r, Justification::centred, colour, 1.2f);
                else      { g.setFont (f); g.setColour (colour); g.drawFittedText (text, r.toNearestInt(), Justification::centred, 1, 0.8f); }
            }
        }
    }

    if (hasKeyboardFocus (false))
        alu::drawFocusRing (g, getLocalBounds().toFloat().reduced (2.0f), (float) aluMetrics::padRadius - 2.0f, pc());
}

void AluKeypad::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < options.size(); ++i)
        if (keyBounds (i).contains (e.position))
            select (i);
}

//==============================================================================
// Rastregler

AluRastKnob::AluRastKnob()
{
    setMouseCursor (MouseCursor::UpDownLeftRightResizeCursor);
}

void AluRastKnob::paint (Graphics& g)
{
    auto* lnf = alu();
    const auto& t = theme();
    const bool faded = alu::isFaded (*this), dim = alu::isDimmed (*this) || ! isEnabled();
    const int n = jmax (1, options.size());
    const float groove = jmin ((float) aluMetrics::knobGroove, (float) getWidth(), (float) getHeight());
    const float k = groove / (float) aluMetrics::knobGroove;
    const auto c = getLocalBounds().toFloat().getCentre();
    const auto angleOf = [&] (int i) { return aluMetrics::rotaryStart + (aluMetrics::rotaryEnd - aluMetrics::rotaryStart) * (n > 1 ? (float) i / (float) (n - 1) : 0.0f); };

    {
        alu::ScopedFade fade (g, faded);
        alu::drawWellEllipse (g, Rectangle<float> (groove, groove).withCentre (c), t);

        for (int i = 0; i < n; ++i)
        {
            const float a = angleOf (i);
            const Point<float> p (c.x + aluMetrics::rastDotR * k * std::sin (a), c.y - aluMetrics::rastDotR * k * std::cos (a));
            const bool active = i <= selected && ! dim, sel = i == selected;
            const float r = (sel ? aluMetrics::rastDotOn : aluMetrics::rastDot) * k;
            Path dot;
            dot.addEllipse (Rectangle<float> (2.0f * r, 2.0f * r).withCentre (p));
            if (sel && active)     alu::fillGlow (g, dot, pc(), 1.25f);
            else if (active)       { g.setColour (pc()); g.fillPath (dot); }
            else                   { g.setColour (sel ? t.scale : t.scale.withMultipliedAlpha (0.55f)); g.fillPath (dot); }
        }

        if (lnf != nullptr)
            lnf->drawKnobTop (g, c, k, angleOf (selected), ! isEnabled(), isEnabled() && isMouseOverOrDragging());
    }

    if (hasKeyboardFocus (false))
        alu::drawFocusRing (g, Rectangle<float> (groove, groove).withCentre (c), groove * 0.5f, pc());
}

void AluRastKnob::mouseDown (const MouseEvent&)   { dragStartIndex = selected; repaint(); }

void AluRastKnob::mouseDrag (const MouseEvent& e)
{
    const int n = jmax (2, options.size());
    const float stepPx = jlimit (8.0f, 30.0f, 220.0f / (float) (n - 1)) * (e.mods.isShiftDown() ? 2.0f : 1.0f);
    const float delta = (float) e.getDistanceFromDragStartX() - (float) e.getDistanceFromDragStartY();
    select (jlimit (0, options.size() - 1, dragStartIndex + roundToInt (delta / stepPx)));
}

void AluRastKnob::mouseDoubleClick (const MouseEvent&) { select (defaultIndex); }

//==============================================================================
// Pfeiltaste

AluArrowButton::AluArrowButton (bool pointsRight) : Button ({}), right (pointsRight)
{
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (false);
}

Rectangle<float> AluArrowButton::raisedShape() const
{
    if (raisedW <= 0 || raisedH <= 0)
        return AluLookAndFeel::raisedArea (getLocalBounds());
    const auto b = getLocalBounds().toFloat();
    const float w = jmin ((float) raisedW, b.getWidth()), h = jmin ((float) raisedH, b.getHeight());
    return Rectangle<float> (w, h).withCentre (b.getCentre()).withY (jmax (b.getY(), b.getCentreY() - h * 0.5f));
}

void AluArrowButton::paintButton (Graphics& g, bool over, bool down)
{
    const auto& t = themeOf (*this);
    const auto r = raisedShape();
    alu::ScopedFade fade (g, ! isEnabled());
    alu::drawRaised (g, r, (float) aluMetrics::presetRadius, t, down ? alu::State::pressed : over && isEnabled() ? alu::State::hover : alu::State::normal);
    const auto icon = Rectangle<float> (12.0f, 12.0f).withCentre (r.getCentre());
    Path p = svg (right ? "M4.5 3 L7.5 6 L4.5 9" : "M7.5 3 L4.5 6 L7.5 9", icon, 12, 12);
    g.setColour (isEnabled() ? (over ? t.textTitle : t.textLabel) : t.textDisabled);
    g.strokePath (p, PathStrokeType (1.75f, PathStrokeType::curved, PathStrokeType::rounded));
    if (hasKeyboardFocus (false))
        alu::drawFocusRing (g, r, (float) aluMetrics::presetRadius, pcOf (*this));
}

//==============================================================================
// Stepper

namespace
{
    /** Panel über einem Auswahl-Bauteil: Rückmeldung beim Schließen (Klick daneben). */
    struct PanelWatcher : ComponentListener
    {
        std::function<void()> onClose;
        void componentBeingDeleted (Component& c) override { c.removeComponentListener (this); if (onClose) onClose(); delete this; }
    };

    CallOutBox& launchPanel (std::unique_ptr<Component> content, Component& anchor, std::function<void()> onClose)
    {
        auto* top = anchor.getTopLevelComponent();
        auto& box = CallOutBox::launchAsynchronously (std::move (content), top->getLocalArea (&anchor, anchor.getLocalBounds()), top);
        auto* w = new PanelWatcher();
        w->onClose = std::move (onClose);
        box.addComponentListener (w);
        return box;
    }
}

AluStepper::AluStepper()
{
    prev.onClick = [this] { step (-1, wrap); };
    next.onClick = [this] { step (+1, wrap); };
    addChildComponent (prev);
    addChildComponent (next);
    setMouseCursor (MouseCursor::PointingHandCursor);
}

Rectangle<float> AluStepper::wellBounds() const
{
    auto b = getLocalBounds().toFloat();
    const float h = jmin ((float) aluMetrics::stepperH, b.getHeight() - 2.0f);
    b = b.withSizeKeepingCentre (b.getWidth(), h).translated (0.0f, -1.0f);
    if (! compact())
        b = b.reduced ((float) (aluMetrics::stepperArrowW + 4), 0.0f);
    return b;
}

void AluStepper::resized()
{
    const bool full = ! compact();
    prev.setVisible (full);
    next.setVisible (full);
    if (full)
    {
        const auto w = wellBounds().toNearestInt();
        prev.setBounds (AluLookAndFeel::boundsForRaised ({ 0, w.getY(), aluMetrics::stepperArrowW, w.getHeight() }));
        next.setBounds (AluLookAndFeel::boundsForRaised ({ getWidth() - aluMetrics::stepperArrowW, w.getY(), aluMetrics::stepperArrowW, w.getHeight() }));
    }
}

void AluStepper::paint (Graphics& g)
{
    const auto& t = theme();
    const bool faded = alu::isFaded (*this);
    const auto w = wellBounds();
    {
        alu::ScopedFade fade (g, faded);
        if (light)
        {
            // heller Stepper (7d): weißes Feld, leicht abgesetzt
            Path field;
            field.addRoundedRectangle (w, 6.0f);
            DropShadow (t.drop.withMultipliedAlpha (0.5f), 3, { 0, 1 }).drawForPath (g, field);
            g.setGradientFill (ColourGradient (Colours::white, 0.0f, w.getY(), t.raisedBottom, 0.0f, w.getBottom(), false));
            g.fillPath (field);
            g.setColour (t.raisedBorder);
            g.strokePath (field, PathStrokeType (1.0f));
        }
        else
            alu::drawWell (g, w, (float) aluMetrics::presetRadius, t);
        const auto valueColour = light ? t.textTitle : t.readout;
        const auto arrowColour = light ? t.textLabel : t.scale;
        auto text = w.reduced (6.0f, 0.0f);
        if (compact())
        {
            for (bool right : { false, true })
            {
                const auto icon = Rectangle<float> (9.0f, 9.0f).withCentre ({ right ? w.getRight() - 8.0f : w.getX() + 8.0f, w.getCentreY() });
                g.setColour (arrowColour);
                g.strokePath (svg (right ? "M4.5 3 L7.5 6 L4.5 9" : "M7.5 3 L4.5 6 L7.5 9", icon, 12, 12),
                              PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));
            }
            text = w.reduced (14.0f, 0.0f);
        }
        const auto value = options[selected];
        const auto f = alu::font (compact() ? 10.5f : 12.5f, Weight::semiBold, true);
        g.setFont (f);
        if (noteIcon)
        {
            const float tw = jmin (text.getWidth() - 15.0f, textWidth (f, value));
            const float x0 = text.getCentreX() - (tw + 15.0f) * 0.5f;
            alu::drawNote (g, Rectangle<float> (12.0f, 12.0f).withPosition (x0, w.getCentreY() - 6.5f),
                           alu::lightColour (*this, pc(), t), ! faded);
            g.setColour (valueColour);
            g.drawText (value, Rectangle<float> (x0 + 15.0f, w.getY(), tw + 2.0f, w.getHeight()), Justification::centredLeft, false);
        }
        else
        {
            g.setColour (valueColour);
            g.drawFittedText (alu::withRealMinus (value), text.toNearestInt(), Justification::centred, 1, 0.75f);
        }
    }

    if (panelOpen)
    {
        g.setColour (pc());
        g.drawRoundedRectangle (w.expanded (1.0f), (float) aluMetrics::presetRadius + 1.0f, 2.0f);
    }
    else if (hasKeyboardFocus (false))
        alu::drawFocusRing (g, w, (float) aluMetrics::presetRadius, pc());
}

void AluStepper::mouseDown (const MouseEvent& e)
{
    if (! isEnabled()) return;
    const auto w = wellBounds();
    if (compact() && e.position.x < w.getX() + 16.0f)       step (-1, wrap);
    else if (compact() && e.position.x > w.getRight() - 16.0f) step (+1, wrap);
    else if (w.contains (e.position))
    {
        if (panelEnabled) showPanel();
        else              step (+1, true);
    }
}

void AluStepper::setTooltip (const String& text)
{
    SettableTooltipClient::setTooltip (text);
    prev.setTooltip (text);
    next.setTooltip (text);
}

void AluStepper::showPanel()
{
    // Raster-Panel mit allen Optionen (wie ein Tastenfeld, über dem Inhalt)
    auto grid = std::make_unique<AluKeypad>();
    grid->setOptions (options);
    grid->setSelectedIndex (selected);
    float widest = 0.0f;
    for (auto& o : options)
        widest = jmax (widest, textWidth (alu::font (11.0f, Weight::bold), o));
    const int cols = jlimit (1, 6, options.size() <= 8 ? options.size() : (int) std::ceil (std::sqrt ((double) options.size() * 1.5)));
    grid->setLayout (cols, jmax (34, roundToInt (widest) + 16), 26);
    grid->setSize (grid->getIdealWidth(), grid->getIdealHeight());
    grid->setLookAndFeel (&getLookAndFeel());
    SafePointer<AluStepper> self (this);
    auto* raw = grid.get();
    panelOpen = true;
    repaint();
    auto& box = launchPanel (std::move (grid), *this, [self] { if (self != nullptr) { self->panelOpen = false; self->repaint(); } });
    SafePointer<CallOutBox> safeBox (&box);
    raw->onChange = [self, safeBox] (int i)
    {
        if (self != nullptr) self->select (i);
        if (safeBox != nullptr) safeBox->dismiss();
    };
}

//==============================================================================
// Auswahl-Knopf (7g)

//==============================================================================
// Taste mit Symbol und LED

AluKey::AluKey() : Button ({})
{
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (false);
}

FontOptions AluKey::keyFont()   { return alu::font (12.0f, Weight::semiBold, false, 0.06f); }

int AluKey::getPreferredWidth() const
{
    const auto caption = alu::upper (getButtonText());
    int w = 12;
    if (led) w += 7 + 8;
    if (hasIcon || iconPath) w += 18 + (caption.isNotEmpty() ? 6 : 0);
    if (caption.isNotEmpty()) w += GlyphArrangement::getStringWidthInt (Font (keyFont()), caption);
    w += 12;
    return jmax (w, 34) + AluLookAndFeel::insetSide * 2;
}

void AluKey::paintButton (Graphics& g, bool over, bool down)
{
    const auto& t = themeOf (*this);
    const auto pc = pcOf (*this);
    const bool enabled = isEnabled();
    const auto field = AluLookAndFeel::raisedArea (getLocalBounds());
    const auto state = (down || (getToggleState() && ! led)) ? alu::State::pressed
                     : (over && enabled) ? alu::State::hover : alu::State::normal;
    {
        alu::ScopedFade fade (g, ! enabled);
        alu::drawRaised (g, field, (float) aluMetrics::comboRadius, t, state);

        const auto caption = alu::upper (getButtonText());
        float contentW = 0.0f;
        if (led) contentW += 7.0f + 8.0f;
        if (hasIcon || iconPath) contentW += 18.0f + (caption.isNotEmpty() ? 6.0f : 0.0f);
        if (caption.isNotEmpty()) contentW += (float) GlyphArrangement::getStringWidthInt (Font (keyFont()), caption);
        float x = field.getCentreX() - contentW * 0.5f;
        const float cy = field.getCentreY() + (down ? 0.5f : 0.0f);

        if (led)
        {
            alu::drawLed (g, { x + 3.5f, cy }, getToggleState() && enabled, ledColour.isTransparent() ? pc : ledColour, t,
                          (float) aluMetrics::ledSize);
            x += 7.0f + 8.0f;
        }
        const auto ink = enabled ? t.textTitle : t.textDisabled;
        if (hasIcon || iconPath)
        {
            const Rectangle<float> box (x, cy - 9.0f, 18.0f, 18.0f);
            if (iconPath)
            {
                g.setColour (ink);
                g.strokePath (iconPath (box.reduced (2.0f)), PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
            }
            else
                ds::drawIcon (g, icon, box, ink);
            x += 18.0f + (caption.isNotEmpty() ? 6.0f : 0.0f);
        }
        if (caption.isNotEmpty())
        {
            g.setFont (Font (keyFont()));
            alu::drawEngraved (g, caption, Rectangle<float> (x, field.getY(), field.getRight() - x, field.getHeight()).translated (0.0f, down ? 0.5f : 0.0f),
                               Justification::centredLeft, ink, t);
        }
    }
    if (hasKeyboardFocus (false))
        alu::drawFocusRing (g, field, (float) aluMetrics::comboRadius, pc);
}

void drawIntervalDots (Graphics& g, Rectangle<float> area, const Array<int>& semitones, Colour pc, const AluTheme& t)
{
    const float total = 12.0f * 4.0f + 11.0f * 2.0f;
    float x = area.getCentreX() - total * 0.5f;
    for (int i = 0; i < 12; ++i, x += 6.0f)
    {
        Path dot;
        dot.addEllipse (x, area.getCentreY() - 2.0f, 4.0f, 4.0f);
        if (semitones.contains (i)) alu::fillGlow (g, dot, pc, 0.6f);
        else                        { g.setColour (t.dotOff); g.fillPath (dot); }
    }
}

AluPicker::AluPicker()
{
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (false);
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void AluPicker::setValue (const String& b, const String& s)    { big = b; sub = s; showIntervals = false; repaint(); }
void AluPicker::setIntervals (const Array<int>& iv)             { intervals = iv; showIntervals = true; repaint(); }

void AluPicker::paint (Graphics& g)
{
    const auto& t = themeOf (*this);
    const auto pc = pcOf (*this);
    const auto r = Rectangle<float> ((float) aluMetrics::pickerW, (float) aluMetrics::pickerH)
                       .withCentre (getLocalBounds().toFloat().getCentre()).translated (0.0f, -2.0f);
    const bool open = box != nullptr, faded = alu::isFaded (*this);
    {
        alu::ScopedFade fade (g, faded);
        alu::drawRaised (g, r, (float) aluMetrics::pickerRadius, t,
                         open ? alu::State::pressed : isMouseOver() && isEnabled() ? alu::State::hover : alu::State::normal);
        const auto win = Rectangle<float> (r.getX() + 5.0f, r.getY() + 5.0f, r.getWidth() - 5.0f - 6.0f - 12.0f - 6.0f, r.getHeight() - 10.0f);
        alu::drawWell (g, win, 6.0f, t);
        const float bigH = 19.0f, subH = 11.0f, gap = 3.0f, top = win.getCentreY() - (bigH + gap + subH) * 0.5f;
        g.setFont (alu::font (19.0f, Weight::extraBold, true));
        g.setColour (t.readout);
        g.drawText (big, Rectangle<float> (win.getX(), top, win.getWidth(), bigH), Justification::centred, false);
        const auto subArea = Rectangle<float> (win.getX(), top + bigH + gap, win.getWidth(), subH);
        if (showIntervals)
            drawIntervalDots (g, subArea, intervals, alu::lightColour (*this, pc, t), t);
        else
        {
            g.setFont (alu::font (10.5f, Weight::regular, true));
            g.setColour (t.scale);
            g.drawText (sub, subArea, Justification::centred, false);
        }
        const auto chev = Rectangle<float> (12.0f, 12.0f).withCentre ({ r.getRight() - 6.0f - 6.0f, r.getCentreY() });
        g.setColour (isEnabled() ? t.textLabel : t.textDisabled);
        g.strokePath (svg ("M3 4.5 L6 7.5 L9 4.5", chev, 12, 12), PathStrokeType (1.75f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    if (open)
    {
        g.setColour (pc);
        g.drawRoundedRectangle (r.expanded (1.0f), (float) aluMetrics::pickerRadius + 1.0f, 2.0f);
    }
    else if (hasKeyboardFocus (false))
        alu::drawFocusRing (g, r, (float) aluMetrics::pickerRadius, pc);
}

void AluPicker::mouseDown (const MouseEvent&)
{
    if (isEnabled()) showPanel();
}

void AluPicker::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    wheelAccu += w.deltaY * (w.isReversed ? -1.0f : 1.0f);
    if (std::abs (wheelAccu) >= 0.07f && onWheel)
    {
        onWheel (wheelAccu > 0.0f ? 1 : -1, e.mods.isShiftDown());
        wheelAccu = 0.0f;
    }
}

void AluPicker::showPanel()
{
    if (! createPanel || box != nullptr) return;
    auto content = createPanel();
    if (content == nullptr) return;
    content->setLookAndFeel (&getLookAndFeel());
    SafePointer<AluPicker> self (this);
    box = &launchPanel (std::move (content), *this, [self] { if (self != nullptr) self->repaint(); });
    repaint();
}

void AluPicker::closePanel()
{
    if (box != nullptr) box->dismiss();
}

//==============================================================================
// Panel Tonhöhe

namespace
{
    const char* const defaultNames[] = { "C", "C\xe2\x99\xaf", "D", "D\xe2\x99\xaf", "E", "F", "F\xe2\x99\xaf", "G",
                                         "G\xe2\x99\xaf", "A", "A\xe2\x99\xaf", "B" };
    constexpr int whiteKeys[] = { 0, 2, 4, 5, 7, 9, 11 };
    constexpr std::pair<int, int> blackKeys[] = { { 1, 0 }, { 3, 1 }, { 6, 3 }, { 8, 4 }, { 10, 5 } };   // Ton, weiße Taste links davon
}

AluNotePanel::AluNotePanel (int midiNote, int lo, int hi, const String& octave, const String& follow, bool isFollowing)
    : note (midiNote), minNote (lo), maxNote (hi), octaveText (octave), followText (follow),
      following (isFollowing), shownOctave (midiNote / 12)
{
    octDown.onClick = [this] { shownOctave = jmax (minNote / 12, shownOctave - 1); repaint(); };
    octUp.onClick   = [this] { shownOctave = jmin (maxNote / 12, shownOctave + 1); repaint(); };
    addAndMakeVisible (octDown);
    addAndMakeVisible (octUp);
    setSize (300, followText.isNotEmpty() ? 162 : 140);
}

void AluNotePanel::setPitchClassOnly (bool b)
{
    pitchOnly = b;
    octDown.setVisible (! b);
    octUp.setVisible (! b);
    setSize (getWidth(), (followText.isNotEmpty() ? 162 : 140) - (b ? 38 : 0));
    repaint();
}

void AluNotePanel::resized()
{
    // Oktave-Zeile: Label, ‹ Feld 54 ›, Frequenz rechts
    const float labelW = textWidth (alu::captionFont(), alu::upper (octaveText)) + 2.0f;
    const int x0 = 8 + 4 + roundToInt (labelW) + 8;
    octDown.setBounds (AluLookAndFeel::boundsForRaised ({ x0, 10, aluMetrics::presetArrowW, 28 }));
    octUp.setBounds (AluLookAndFeel::boundsForRaised ({ x0 + aluMetrics::presetArrowW + 4 + 54 + 4, 10, aluMetrics::presetArrowW, 28 }));
}

Rectangle<float> AluNotePanel::keyBounds (int pitchClass, bool& black) const
{
    const auto keys = Rectangle<float> (10.0f, keysTop(), (float) getWidth() - 20.0f, 84.0f);
    const float ww = (keys.getWidth() - 6.0f * 2.0f) / 7.0f;
    for (auto [pcls, left] : blackKeys)
        if (pcls == pitchClass)
        {
            black = true;
            return { keys.getX() + (float) (left + 1) * (ww + 2.0f) - 11.0f - 1.0f, keys.getY(), 22.0f, 52.0f };
        }
    black = false;
    for (int i = 0; i < 7; ++i)
        if (whiteKeys[i] == pitchClass)
            return { keys.getX() + (float) i * (ww + 2.0f), keys.getY(), ww, keys.getHeight() };
    return {};
}

void AluNotePanel::paint (Graphics& g)
{
    const auto& t = themeOf (*this);
    const auto pc = pcOf (*this);
    const auto nameOf = [this] (int pcls) { return noteName ? noteName (pcls) : String::fromUTF8 (defaultNames[pcls]); };

    // Oktave (nicht bei reiner Tonklasse)
    if (! pitchOnly)
    {
    g.setFont (alu::captionFont());
    alu::drawEngraved (g, alu::upper (octaveText), Rectangle<float> (12.0f, 10.0f, 80.0f, 28.0f), Justification::centredLeft, t.textLabel, t);
    const auto field = Rectangle<float> ((float) octDown.getRight() - 5.0f + 4.0f, 10.0f, 54.0f, 28.0f);
    alu::drawWell (g, field, (float) aluMetrics::presetRadius, t);
    g.setFont (alu::font (13.0f, Weight::semiBold, true));
    g.setColour (t.readout);
    g.drawText (String (shownOctave - 1), field, Justification::centred, false);
    if (frequencyText)
    {
        g.setFont (alu::font (11.5f, Weight::regular, true));
        g.setColour (t.textLabel);
        g.drawText (frequencyText (note), Rectangle<float> (field.getRight() + 30.0f, 10.0f, (float) getWidth() - field.getRight() - 42.0f, 28.0f),
                    Justification::centredRight, false);
    }
    }

    // Klaviatur: weiße Tasten Elfenbein, schwarze Graphit, gewählte leuchtet in pc
    const int selectedClass = pitchOnly ? ((note % 12) + 12) % 12 : note / 12 == shownOctave ? note % 12 : -1;
    for (int i = 0; i < 7; ++i)
    {
        bool black = false;
        const auto r = keyBounds (whiteKeys[i], black);
        const bool on = whiteKeys[i] == selectedClass;
        Path key;
        key.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 5.0f, 5.0f, false, false, true, true);
        DropShadow (t.drop, 2, { 0, 1 }).drawForPath (g, key);
        if (on)
        {
            DropShadow (pc, 10, {}).drawForPath (g, key);
            g.setGradientFill (ColourGradient (pc.interpolatedWith (Colours::white, 0.45f), r.getX(), r.getY(), pc, r.getX(), r.getBottom(), false));
        }
        else
            g.setGradientFill (ColourGradient (t.keyWhiteTop, r.getX(), r.getY(), t.keyWhiteBottom, r.getX(), r.getBottom(), false));
        g.fillPath (key);
        g.setColour (Colours::black.withAlpha (0.18f));
        g.fillRect (r.withTop (r.getBottom() - 3.0f).reduced (2.0f, 0.0f));
        if (highlighted.contains (whiteKeys[i]) && ! on)
        {
            g.setColour (pc);
            g.fillEllipse (Rectangle<float> (5.0f, 5.0f).withCentre ({ r.getCentreX(), r.getBottom() - 24.0f }));
        }
        g.setFont (alu::font (9.5f, Weight::bold));
        g.setColour (on ? t.keyOnText : t.keyWhiteText);
        g.drawText (nameOf (whiteKeys[i]) + (pitchOnly ? String() : String (shownOctave - 1)), r.withTrimmedBottom (5.0f),
                    Justification::centredBottom, false);
    }
    for (auto [pcls, left] : blackKeys)
    {
        ignoreUnused (left);
        bool black = true;
        const auto r = keyBounds (pcls, black);
        Path key;
        key.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 4.0f, 4.0f, false, false, true, true);
        DropShadow (Colours::black.withAlpha (0.5f), 3, { 0, 2 }).drawForPath (g, key);
        if (pcls == selectedClass)
            alu::fillGlow (g, key, pc, 5.0f);
        else
        {
            g.setGradientFill (ColourGradient (t.keyBlackTop, r.getX(), r.getY(), t.keyBlackBottom, r.getX(), r.getBottom(), false));
            g.fillPath (key);
            if (highlighted.contains (pcls))
            {
                g.setColour (pc);
                g.fillEllipse (Rectangle<float> (5.0f, 5.0f).withCentre ({ r.getCentreX(), r.getBottom() - 9.0f }));
            }
        }
    }

    // Folgt MIDI-Note
    if (followText.isNotEmpty())
    {
        followArea = Rectangle<float> (10.0f, keysTop() + 88.0f, (float) getWidth() - 20.0f, 20.0f);
        alu::drawLed (g, { followArea.getX() + 4.0f, followArea.getCentreY() }, following, pc, t, 6.0f);
        g.setFont (alu::font (11.0f, Weight::semiBold, false, 0.05f));
        alu::drawEngraved (g, alu::upper (followText), followArea.withTrimmedLeft (14.0f), Justification::centredLeft, t.textLabel, t);
    }
}

void AluNotePanel::mouseDown (const MouseEvent& e)
{
    if (followText.isNotEmpty() && followArea.contains (e.position))
    {
        following = ! following;
        repaint();
        if (onFollow) onFollow (following);
        return;
    }
    // schwarze Tasten liegen oben auf
    for (bool wantBlack : { true, false })
        for (int pcls = 0; pcls < 12; ++pcls)
        {
            bool black = false;
            const auto r = keyBounds (pcls, black);
            if (black == wantBlack && r.contains (e.position))
            {
                note = pitchOnly ? pcls : jlimit (minNote, maxNote, shownOctave * 12 + pcls);
                repaint();
                if (onSelect) onSelect (note);
                if (auto* box = findParentComponentOfClass<CallOutBox>()) box->dismiss();
                return;
            }
        }
}

//==============================================================================
// Panel Akkord

AluChordPanel::AluChordPanel (std::vector<Group> g, int sel) : groups (std::move (g)), selected (sel)
{
    int numColumns = 1;
    for (auto& gr : groups) numColumns = jmax (numColumns, gr.column + 1);
    const float colW = 207.0f;
    std::vector<float> y ((size_t) numColumns, 8.0f);
    int index = 0;
    for (auto& gr : groups)
    {
        auto& yy = y[(size_t) gr.column];
        const float x = 8.0f + (float) gr.column * (colW + 8.0f);
        titles.push_back ({ Rectangle<float> (x + 8.0f, yy + 6.0f, colW - 16.0f, 12.0f), gr.title });
        yy += 21.0f;
        for (auto& e : gr.entries)
        {
            rows.push_back ({ Rectangle<float> (x, yy, colW, 24.0f), index++, &e });
            yy += 24.0f;
        }
    }
    float h = 0.0f;
    for (auto v : y) h = jmax (h, v);
    setSize (roundToInt (16.0f + (float) numColumns * colW + (float) (numColumns - 1) * 8.0f), roundToInt (h + 8.0f));
}

void AluChordPanel::paint (Graphics& g)
{
    const auto& t = themeOf (*this);
    const auto pc = pcOf (*this);
    for (auto& [r, title] : titles)
    {
        g.setFont (alu::font (10.0f, Weight::bold, false, 0.1f));
        alu::drawEngraved (g, alu::upper (title), r, Justification::centredLeft, t.textLabel, t);
    }
    for (auto& row : rows)
    {
        const bool sel = row.index == selected;
        if (sel)
            alu::drawRaised (g, row.bounds, 5.0f, t, alu::State::pressed);
        else if (row.index == hover)
        {
            g.setColour (t.textTitle.withAlpha (0.10f));
            g.fillRoundedRectangle (row.bounds, 5.0f);
        }
        alu::drawLed (g, { row.bounds.getX() + 8.0f + 3.0f, row.bounds.getCentreY() }, sel, pc, t, 6.0f);
        const auto dots = Rectangle<float> (80.0f, 12.0f).withPosition (row.bounds.getRight() - 8.0f - 80.0f, row.bounds.getCentreY() - 6.0f);
        g.setFont (alu::font (12.5f, sel ? Weight::bold : Weight::medium));
        alu::drawEngraved (g, row.entry->name, Rectangle<float> (row.bounds.getX() + 22.0f, row.bounds.getY(), dots.getX() - row.bounds.getX() - 26.0f, row.bounds.getHeight()),
                           Justification::centredLeft, t.textTitle, t);
        g.setColour (t.wellBottom);
        g.fillRoundedRectangle (dots, 4.0f);
        drawIntervalDots (g, dots, row.entry->intervals, pc, t);
    }
}

void AluChordPanel::mouseMove (const MouseEvent& e)
{
    int h = -1;
    for (auto& row : rows)
        if (row.bounds.contains (e.position)) h = row.index;
    if (h != hover) { hover = h; repaint(); }
}

void AluChordPanel::mouseDown (const MouseEvent& e)
{
    for (auto& row : rows)
        if (row.bounds.contains (e.position))
        {
            selected = row.index;
            repaint();
            if (onSelect) onSelect (selected);
            if (auto* box = findParentComponentOfClass<CallOutBox>()) box->dismiss();
            return;
        }
}

//==============================================================================
// Meter

AluLevelMeter::AluLevelMeter (Mode m, float lo, float hi) : mode (m), floorDb (lo), topDb (hi)
{
    if (mode == Mode::reduction) current = hold = 0.0f;
    startTimerHz (30);
}

float AluLevelMeter::toLevel (float db) const
{
    if (mode == Mode::reduction)
        return jlimit (0.0f, 1.0f, db / jmax (1.0f, topDb - floorDb));
    return jlimit (0.0f, 1.0f, (db - floorDb) / (topDb - floorDb));
}

void AluLevelMeter::setDb (float db)
{
    current = db;
    if (db >= hold)
    {
        hold = db;
        holdTime = Time::getMillisecondCounterHiRes();
    }
    repaint();
}

void AluLevelMeter::setHoldDb (float db)
{
    hold = db;
    holdTime = Time::getMillisecondCounterHiRes();
    repaint();
}

void AluLevelMeter::resetHold()
{
    hold = current;
    holdTime = Time::getMillisecondCounterHiRes();
    repaint();
}

void AluLevelMeter::timerCallback()
{
    // Hold 1,5 s halten, dann mit 20 dB/s fallen (nie unter den aktuellen Wert)
    const double now = Time::getMillisecondCounterHiRes();
    if (now - holdTime > 1500.0 && hold > current)
    {
        hold = jmax (current, hold - 20.0f / 30.0f);
        repaint();
    }
}

void AluLevelMeter::paint (Graphics& g)
{
    const auto& t = themeOf (*this);
    const auto bar = getLocalBounds().toFloat();
    if (mode == Mode::reduction)
        alu::drawReductionBar (g, bar, toLevel (current), toLevel (hold), pcOf (*this), t);
    else
        alu::drawLevelBar (g, bar, toLevel (current), hold > floorDb ? toLevel (hold) : -1.0f, t);
}

//------------------------------------------------------------------------------
AluVuMeter::AluVuMeter (const String& c) : caption (c) { startTimerHz (30); }

void AluVuMeter::timerCallback()
{
    // Ballistik ca. 300 ms bis zum Zielwert
    const float before = shown;
    shown += (jmax (-60.0f, target) - shown) * (1.0f - std::exp (-1.0f / (30.0f * 0.065f)));
    if (std::abs (shown - before) > 0.01f) repaint();
}

void AluVuMeter::paint (Graphics& g)
{
    const auto& t = themeOf (*this);
    const auto pc = pcOf (*this);
    const auto r = getLocalBounds().toFloat().withTrimmedBottom (1.0f);
    alu::drawWellBase (g, r, aluMetrics::displayRadius, t);

    // warmer Schimmer von unten
    g.setGradientFill (ColourGradient (pc.withAlpha (0.14f), r.getCentreX(), r.getY() + r.getHeight() * 0.85f,
                                       pc.withAlpha (0.0f), r.getCentreX() + r.getWidth() * 0.45f, r.getY() + r.getHeight() * 0.85f, true));
    g.fillRoundedRectangle (r, aluMetrics::displayRadius);

    // Skala -20 ... +3 VU, linear in der Spannung
    const auto pos = [] (float vu) { const auto v = [] (float x) { return std::pow (10.0f, x / 20.0f); };
                                     return (v (vu) - v (-20.0f)) / (v (3.0f) - v (-20.0f)); };
    const Point<float> pivot (r.getCentreX(), r.getBottom() - 12.0f);
    const float radius = jmin (r.getHeight() - 58.0f, r.getWidth() * 0.45f);
    const float sweep = degreesToRadians (48.0f);
    const auto angleOf = [&] (float vu) { return -sweep + 2.0f * sweep * jlimit (0.0f, 1.0f, pos (vu)); };
    const auto at = [&] (float a, float rr) { return pivot + Point<float> (rr * std::sin (a), -rr * std::cos (a)); };

    Path red;
    red.addCentredArc (pivot.x, pivot.y, radius - 3.5f, radius - 3.5f, 0.0f, angleOf (0.0f), angleOf (3.0f), true);
    g.setColour (t.negative);
    g.strokePath (red, PathStrokeType (5.0f));
    Path arc;
    arc.addCentredArc (pivot.x, pivot.y, radius, radius, 0.0f, angleOf (-20.0f), angleOf (3.0f), true);
    g.setColour (t.readout.withAlpha (0.8f));
    g.strokePath (arc, PathStrokeType (1.0f));

    g.setFont (alu::font (10.0f, Weight::medium, true));
    for (float vu : { -20.0f, -10.0f, -7.0f, -5.0f, -3.0f, -2.0f, -1.0f, 0.0f, 1.0f, 2.0f, 3.0f })
    {
        const float a = angleOf (vu);
        g.setColour (vu > 0.0f ? t.negative : t.readout);
        g.drawLine (Line<float> (at (a, radius), at (a, radius + 6.0f)), 1.2f);
        if (vu != -2.0f && vu != 1.0f)
            g.drawText (vu < 0.0f ? String::fromUTF8 ("\xe2\x88\x92") + String ((int) -vu) : vu > 0.0f ? "+" + String ((int) vu) : String ("0"),
                        Rectangle<float> (26.0f, 12.0f).withCentre (at (a, radius + 14.0f)), Justification::centred, false);
    }

    g.setFont (alu::font (11.0f, Weight::semiBold, false, 0.08f));
    g.setColour (t.scale);
    g.drawText (alu::upper (caption), r.reduced (10.0f, 8.0f).withHeight (13.0f), Justification::centredLeft, false);
    g.setColour (pc);
    g.drawText ("VU", r.reduced (10.0f, 8.0f).withHeight (13.0f), Justification::centredRight, false);

    // Nadel weiß 1,8 px mit Schatten, Drehpunkt-Kappe
    const float a = angleOf (shown - referenceDbfs);
    const Line<float> needle (pivot, at (a, radius + 4.0f));
    g.setColour (Colours::black.withAlpha (0.5f));
    g.drawLine (needle.withShortenedStart (0.0f).toFloat(), 2.6f);
    g.setColour (t.needle);
    g.drawLine (needle, 1.8f);
    const auto cap = Rectangle<float> (14.0f, 14.0f).withCentre (pivot);
    g.setGradientFill (ColourGradient (t.capRimTop, cap.getX(), cap.getY(), t.capRimBottom, cap.getX(), cap.getBottom(), false));
    g.fillEllipse (cap);

    alu::drawWellOverlay (g, r, aluMetrics::displayRadius, t);
    alu::drawGlass (g, r, aluMetrics::displayRadius);
}

//------------------------------------------------------------------------------
AluLoudnessMeter::AluLoudnessMeter() = default;

void AluLoudnessMeter::setValues (float mom, float st, float integ, float peak)
{
    m = mom; s = st; i = integ; tp = peak;
    repaint();
}

void AluLoudnessMeter::paint (Graphics& g)
{
    const auto& t = themeOf (*this);
    const auto pc = pcOf (*this);
    const auto r = getLocalBounds().toFloat().withTrimmedBottom (1.0f);
    alu::drawWell (g, r, aluMetrics::displayRadius, t);

    auto inner = r.reduced (10.0f, 10.0f);
    auto bars = inner.removeFromLeft (64.0f);
    const auto scaleArea = bars.removeFromLeft (22.0f);
    const float lo = -36.0f, hi = 0.0f;
    const auto yOf = [&] (float lufs) { return bars.getBottom() - bars.getHeight() * jlimit (0.0f, 1.0f, (lufs - lo) / (hi - lo)); };

    g.setFont (alu::scaleFont());
    for (float v = hi; v >= lo; v -= 6.0f)
    {
        g.setColour (t.scale);
        g.drawText (alu::withRealMinus (String ((int) v)), Rectangle<float> (scaleArea.getX(), yOf (v) - 6.0f, scaleArea.getWidth() - 4.0f, 12.0f),
                    Justification::centredRight, false);
    }
    const auto barM = Rectangle<float> (bars.getX() + 4.0f, bars.getY(), 12.0f, bars.getHeight());
    const auto barS = barM.translated (18.0f, 0.0f);
    alu::drawLevelBar (g, barM, (m - lo) / (hi - lo), -1.0f, t);
    alu::drawLevelBar (g, barS, (s - lo) / (hi - lo), -1.0f, t);
    g.setColour (pc);
    g.fillRect (Rectangle<float> (barM.getX() - 2.0f, yOf (targetLufs) - 1.0f, barS.getRight() - barM.getX() + 4.0f, 2.0f));

    const auto value = [] (float v, const char* unit) { return v <= -99.0f ? String::fromUTF8 ("\xe2\x80\x93") : alu::withRealMinus (String (v, 1)) + " " + unit; };
    const std::pair<String, String> rows[] = { { labels.integrated, value (i, "LUFS") }, { labels.shortTerm, value (s, "LUFS") },
                                               { labels.momentary, value (m, "LUFS") }, { labels.truePeak, value (tp, "dBTP") } };
    inner.removeFromLeft (10.0f);
    const float rowH = jmin (30.0f, inner.getHeight() / 4.0f);
    for (int k = 0; k < 4; ++k)
    {
        auto row = inner.removeFromTop (rowH);
        g.setFont (alu::font (11.0f, Weight::semiBold, false, 0.08f));
        g.setColour (t.scale);
        g.drawText (alu::upper (rows[k].first), row.removeFromLeft (40.0f), Justification::centredLeft, false);
        g.setFont (alu::font (k == 0 ? 18.0f : 13.0f, k == 0 ? Weight::extraBold : Weight::medium, true));
        g.setColour (k == 3 && tp > -1.0f ? t.negative : k == 0 ? pc : t.readout);
        g.drawText (rows[k].second, row, Justification::centredRight, false);
    }
}
}
