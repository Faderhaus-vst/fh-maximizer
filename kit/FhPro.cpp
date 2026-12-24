// FH Profi-Linie: Umsetzung (siehe FhPro.h). Maße und Farben aus profi-linie-handoff/mockups/quelle/lib2.js.

#include "FhPro.h"

using namespace juce;

namespace pb::pro
{
    namespace
    {
        Colour rgba (int r, int g, int b, float a)   { return Colour ((uint8) r, (uint8) g, (uint8) b, a); }
        Colour white (float a)                       { return Colours::white.withAlpha (a); }
        Colour ink (float a)                         { return rgba (20, 24, 30, a); }   // #14181E

        const String realMinusChar = String::charToString ((juce_wchar) 0x2212);

        float rad (float deg)                        { return degreesToRadians (deg); }
        Point<float> polar (Point<float> c, float r, float deg)
        {
            return { c.x + r * std::sin (rad (deg)), c.y - r * std::cos (rad (deg)) };
        }

        void strokeRound (Graphics& g, const Path& p, float w)
        {
            g.strokePath (p, PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded));
        }

        /** Radialer Verlauf wie SVG radialGradient cx/cy/r in Prozent der Box. */
        ColourGradient capGradient (Rectangle<float> box, Colour hi, Colour lo, float cx, float cy)
        {
            const Point<float> c (box.getX() + box.getWidth() * cx, box.getY() + box.getHeight() * cy);
            return ColourGradient (hi, c, lo, c.translated (box.getWidth() * 0.8f, 0.0f), true);
        }

        Path chevronDown (Rectangle<float> box)   // 12er Raster: M3 4.5l3 3 3-3
        {
            const float k = box.getWidth() / 12.0f;
            Path p;
            p.startNewSubPath (box.getX() + 3.0f * k, box.getY() + 4.5f * k);
            p.lineTo (box.getX() + 6.0f * k, box.getY() + 7.5f * k);
            p.lineTo (box.getX() + 9.0f * k, box.getY() + 4.5f * k);
            return p;
        }

        void showChoiceList (Component& target, ParamRef& param, std::function<void()> onClose = {})
        {
            const auto items = param.choices();
            const int current = roundToInt (param.plain());
            PopupMenu menu;
            for (int i = 0; i < items.size(); ++i)
                menu.addItem (i + 1, items[i], true, i == current);
            auto* lnf = dynamic_cast<LookAndFeel*> (&target.getLookAndFeel());
            if (lnf != nullptr)
                menu.setLookAndFeel (lnf);
            auto options = lnf != nullptr ? lnf->menuOptions (target) : PopupMenu::Options().withTargetComponent (&target);
            const String id = param.id();
            auto* state = param.get();
            menu.showMenuAsync (options, [safe = Component::SafePointer<Component> (&target), state, onClose] (int result)
            {
                if (onClose && safe != nullptr)
                    onClose();
                if (safe == nullptr || result <= 0 || state == nullptr)
                    return;
                state->beginChangeGesture();
                state->setValueNotifyingHost (state->convertTo0to1 ((float) (result - 1)));
                state->endChangeGesture();
            });
        }
    }

    //==============================================================================
    // Tokens

    const Tokens& Tokens::get (bool dark)
    {
        static const Tokens d = []
        {
            Tokens t;
            t.dark = true;
            t.bgTop = Colour (0xff17191d);   t.bgBottom = Colour (0xff0e1012);
            t.text = Colour (0xffeceef1);    t.muted = Colour (0xffa8aeb6);     t.faint = Colour (0xff878e97);
            t.line = white (0.08f);          t.line2 = white (0.14f);           t.grid = white (0.045f);   t.grid2 = white (0.09f);
            t.ctrl = white (0.06f);          t.ctrlHi = white (0.12f);          t.track = white (0.10f);
            t.capHi = Colour (0xff4a5059);   t.capLo = Colour (0xff1e2125);     t.capEdge = Colour (0xff0b0c0e);
            t.capRing = white (0.07f);       t.groove = Colour (0xfff2f4f6);    t.tick = white (0.16f);
            t.ink = Colour (0xff0f1113);     t.panel = rgba (10, 12, 14, 0.55f);
            t.footBg = Colours::black.withAlpha (0.25f);
            t.chipBg = Colour (0xff16181b);  t.glowBase = Colour (0xff0e1012);
            return t;
        }();
        static const Tokens l = []
        {
            Tokens t;
            t.dark = false;
            t.bgTop = Colour (0xfffafafb);   t.bgBottom = Colour (0xffeceef1);
            t.text = Colour (0xff202327);    t.muted = Colour (0xff50565e);     t.faint = Colour (0xff666c75);
            t.line = pro::ink (0.09f);            t.line2 = pro::ink (0.16f);             t.grid = pro::ink (0.055f);     t.grid2 = pro::ink (0.11f);
            t.ctrl = pro::ink (0.05f);            t.ctrlHi = Colours::white;         t.track = pro::ink (0.10f);
            t.capHi = Colours::white;        t.capLo = Colour (0xffdadde2);     t.capEdge = Colour (0xffb9bec5);
            t.capRing = pro::ink (0.06f);         t.groove = Colour (0xff202327);    t.tick = pro::ink (0.20f);
            t.ink = Colours::white;          t.panel = white (0.75f);
            t.footBg = white (0.55f);
            t.chipBg = Colours::white;       t.glowBase = Colour (0xffeceef1);
            return t;
        }();
        return dark ? d : l;
    }

    namespace
    {
        struct PaletteEntry { const char* name; uint32 dark, light, textLight; };
        const PaletteEntry palette[] = {
            { "Clarity",            0xff97bffe, 0xff3972cb, 0xff3469bb },
            { "Compressor 2",       0xfffda485, 0xffba4e25, 0xffb14a23 },
            { "De-Esser",           0xff99d175, 0xff4a8312, 0xff437710 },
            { "Delay 2",            0xffe6a0f2, 0xff9c52a8, 0xff944ea0 },
            { "EQ 2",               0xff0ed8db, 0xff128183, 0xff107577 },
            { "Filter 2",           0xff31dac2, 0xff138375, 0xff11776a },
            { "Gate 2",             0xffb6c95e, 0xff6e7e02, 0xff637102 },
            { "Limiter 2",          0xffff3b3b, 0xffd01a1a, 0xffd01a1a },
            { "Match EQ",           0xff21d4f0, 0xff058092, 0xff057485 },
            { "Maximizer",          0xffff5a24, 0xffc93208, 0xffc73208 },
            { "Multiband",          0xffc9d0da, 0xff4b5563, 0xff4b5563 },
            { "Rebalance",          0xffbdb2fd, 0xff7661c5, 0xff6f5bb9 },
            { "Reverb 2",           0xfff59bdd, 0xffaa4c93, 0xffa3498d },
            { "Reverb 3D",          0xffd2a8fd, 0xff8b59b9, 0xff8455b0 },
            { "Reverb 4D",          0xfffe99c5, 0xffb4487c, 0xffad4577 },
            { "Saturation 2",       0xfff72c2c, 0xffb8120f, 0xffb8120f },
            { "Spectral",           0xff7ad68e, 0xff0a883d, 0xff097a37 },
            { "Stabilizer",         0xff80c6fc, 0xff067bbd, 0xff0570ac },
            { "Stem EQ",            0xff56cdfd, 0xff1180a5, 0xff0f7394 },
            { "Stereo 2",           0xffaab9fe, 0xff5c69cb, 0xff5662bd },
            { "Transcribe",         0xfffda19b, 0xffbc4947, 0xffb44644 },
            { "Transient Shaper 2", 0xffcec14e, 0xffa36b00, 0xff936000 },
            { "Tune",               0xfffd9eaf, 0xffba4762, 0xffb3445e },
        };
    }

    Accent accentFor (const String& pluginName)
    {
        auto n = pluginName.upToLastOccurrenceOf (" (test)", false, false).trim();
        if (n.startsWith ("FH ") || n.startsWith ("PB "))
            n = n.substring (3);
        for (auto& e : palette)
            if (n.equalsIgnoreCase (e.name))
                return { Colour (e.dark), Colour (e.light), Colour (e.textLight) };
        return { Colour (0xffc9d0da), Colour (0xff4b5563), Colour (0xff4b5563) };
    }

    StringArray accentNames()
    {
        StringArray names;
        for (auto& e : palette)
            names.add (String ("FH ") + e.name);
        return names;
    }

    Colour mix (Colour a, Colour b, float t)
    {
        // gerundet wie Math.round in lib2.js (interpolatedWith schneidet ab)
        t = jlimit (0.0f, 1.0f, t);
        const auto ch = [t] (uint8 x, uint8 y) { return (uint8) jlimit (0, 255, roundToInt ((float) x * t + (float) y * (1.0f - t))); };
        return Colour (ch (a.getRed(), b.getRed()), ch (a.getGreen(), b.getGreen()), ch (a.getBlue(), b.getBlue()));
    }

    Colour Look::acc() const
    {
        const auto c = dark ? accent.dark : accent.light;
        return bypassed ? c.withMultipliedSaturation (0.2f) : c;
    }

    Colour Look::accText() const
    {
        const auto c = dark ? accent.dark : accent.textLight;
        return bypassed ? c.withMultipliedSaturation (0.2f) : c;
    }

    Colour Look::lineColour() const
    {
        // Compressor 2: dunkel #FFD9CB = mix (acc, weiß, 0,42), hell = Akzent
        return dark ? mix (acc(), Colours::white, 0.42f) : acc();
    }

    Look Look::make (bool isDark, Accent a, bool isBypassed)
    {
        Look l;
        l.t = &Tokens::get (isDark);
        l.accent = a;
        l.dark = isDark;
        l.bypassed = isBypassed;
        return l;
    }

    const Look& lookOf (const Component& c)
    {
        for (auto* p = &c; p != nullptr; p = p->getParentComponent())
            if (auto* h = dynamic_cast<const LookHolder*> (p))
                return h->look;
        static const Look fallback;
        return fallback;
    }

    //==============================================================================
    // Schrift

    Font font (float px, Weight w, float trackingEm, bool tabular)
    {
        const auto weight = w == Weight::bold ? ds::Weight::bold : w == Weight::semiBold ? ds::Weight::semiBold : ds::Weight::regular;
        auto options = ds::font (px, weight);
        if (tabular)
            options = options.withFeatureEnabled ("tnum");
        Font f (options);
        if (trackingEm != 0.0f)
            f.setExtraKerningFactor (trackingEm * f.getHeightToPointsFactor());   // Sperrung in em -> Anteil der Schrifthöhe
        return f;
    }

    float lineHeight (float px)
    {
        return Font (ds::font (px, ds::Weight::regular)).getHeight();
    }

    String upper (const String& s)
    {
        // juce::String::toUpperCase lässt ä, ö, ü unter Windows stehen
        return s.toUpperCase().replace (String::fromUTF8 ("ä"), String::fromUTF8 ("Ä"))
                              .replace (String::fromUTF8 ("ö"), String::fromUTF8 ("Ö"))
                              .replace (String::fromUTF8 ("ü"), String::fromUTF8 ("Ü"));
    }

    float textWidth (const Font& f, const String& s)
    {
        return GlyphArrangement::getStringWidth (f, s);
    }

    void drawText (Graphics& g, const String& s, Rectangle<float> r, const Font& f, Colour c, Justification j)
    {
        g.setColour (c);
        g.setFont (f);
        const float w = textWidth (f, s);
        if (w <= r.getWidth() + 0.5f)
            g.drawText (s, r, j, false);
        else
            g.drawFittedText (s, r.toNearestInt(), j, 1, 0.8f);
    }

    //==============================================================================
    // Zahlenformat

    namespace fmt
    {
        bool german()   { return i18n::current() == Language::german; }

        String realMinus (const String& s)   { return s.replace ("-", realMinusChar); }

        String number (double v, int decimals)
        {
            auto s = decimals <= 0 ? String ((int64) std::llround (v)) : String (v, decimals);
            if (s.startsWith ("-") && s.substring (1).containsOnly ("0."))
                s = s.substring (1);   // kein "−0.0"
            if (german())
                s = s.replace (".", ",");
            return realMinus (s);
        }

        String hz (float v)
        {
            if (v >= 999.5f)
                return number (v / 1000.0f, v >= 9999.5f ? 1 : 2) + " kHz";
            return number (v, 0) + " Hz";
        }

        String ms (float v)
        {
            if (v >= 999.5f)
                return number (v / 1000.0f, 2) + " s";
            return number (v, v < 9.95f ? 1 : 0) + " ms";
        }

        String db (float v)
        {
            const auto body = number (std::abs (v), 1) + " dB";
            return (v > 0.05f ? "+" : v < -0.05f ? realMinusChar : String()) + body;
        }

        String dbUnsigned (float v)   { return number (std::abs (v), 1) + " dB"; }
        String percent (float v)      { return number (v, 0) + " %"; }
        String ratio (float v)        { return number (v, v < 10.0f ? 1 : 0) + " : 1"; }
        String seconds (float v)      { return number (v, 2) + " s"; }

        String latency (double msValue)
        {
            return msValue < 0.05 ? String ("0 ms") : number (msValue, 1) + " ms";
        }

        String value (const RangedAudioParameter& p, float v)
        {
            if (auto* c = dynamic_cast<const AudioParameterChoice*> (&p))
                return tr (c->choices[jlimit (0, c->choices.size() - 1, roundToInt (v))]);
            if (dynamic_cast<const AudioParameterBool*> (&p) != nullptr)
                return tr (v > 0.5f ? "kit.on" : "kit.off");

            const auto unit = p.getLabel();
            const auto& r = p.getNormalisableRange();
            if (unit == "Hz")   return hz (v);
            if (unit == "ms")   return ms (v);
            if (unit == "s")    return seconds (v);
            if (unit == ":1")   return ratio (v);
            if (unit == "dB")   return r.start < 0.0f ? db (v) : dbUnsigned (v);   // Threshold -60..0 mit Vorzeichen, Knee 0..48 ohne
            if (unit == "%")    return percent (r.start == 0.0f && r.end == 1.0f ? v * 100.0f : v);
            auto text = p.getText (p.convertTo0to1 (v), 32);
            if (german() && text.containsOnly ("-+0123456789. "))
                text = text.replace (".", ",");
            return realMinus (text);
        }
    }

    //==============================================================================
    namespace interact
    {
        float dragDelta (float pixels, float fullRangePx, bool fine)
        {
            return pixels / jmax (1.0f, fullRangePx) * (fine ? fineFactor : 1.0f);
        }

        float wheelDelta (const MouseWheelDetails& w, bool fine)
        {
            const float notch = w.deltaY / 0.234375f;   // eine Raste unter Windows
            const float d = (w.isReversed ? -notch : notch) * wheelStep;
            return d * (fine ? fineFactor : 1.0f);
        }
    }

    //==============================================================================
    // ParamRef

    ParamRef::ParamRef (AudioProcessorValueTreeState& state, const String& id)
        : paramId (id), param (state.getParameter (id))
    {
        jassert (param != nullptr);   // Parameter-ID falsch geschrieben?
    }

    float ParamRef::value01() const               { return param != nullptr ? param->getValue() : 0.0f; }
    float ParamRef::plain() const                 { return param != nullptr ? param->convertFrom0to1 (param->getValue()) : 0.0f; }
    void ParamRef::begin()                        { if (param != nullptr) param->beginChangeGesture(); }
    void ParamRef::end()                          { if (param != nullptr) param->endChangeGesture(); }
    void ParamRef::set01 (float v)                { if (param != nullptr) param->setValueNotifyingHost (jlimit (0.0f, 1.0f, v)); }
    void ParamRef::setPlain (float v)             { if (param != nullptr) set01 (param->convertTo0to1 (v)); }
    void ParamRef::setOnce01 (float v)            { begin(); set01 (v); end(); }
    void ParamRef::setOncePlain (float v)         { begin(); setPlain (v); end(); }
    void ParamRef::reset()                        { if (param != nullptr) setOnce01 (param->getDefaultValue()); }
    String ParamRef::text() const                 { return param != nullptr ? fmt::value (*param, plain()) : String(); }
    String ParamRef::name() const                 { return param != nullptr ? param->getName (64) : String(); }

    bool ParamRef::isBipolar() const
    {
        if (param == nullptr) return false;
        const auto& r = param->getNormalisableRange();
        return r.start < 0.0f && r.end > 0.0f;
    }

    int ParamRef::numChoices() const
    {
        if (auto* c = dynamic_cast<AudioParameterChoice*> (param)) return c->choices.size();
        if (dynamic_cast<AudioParameterBool*> (param) != nullptr)  return 2;
        return 0;
    }

    StringArray ParamRef::choices() const
    {
        StringArray out;
        if (auto* c = dynamic_cast<AudioParameterChoice*> (param))
            for (auto& k : c->choices)
                out.add (tr (k));
        else if (dynamic_cast<AudioParameterBool*> (param) != nullptr)
            out = { tr ("kit.off"), tr ("kit.on") };
        return out;
    }

    //==============================================================================
    // Control

    Control::Control (AudioProcessorValueTreeState& state, const String& id) : param (state, id)
    {
        if (param.get() != nullptr)
            param.get()->addListener (this);
        setRepaintsOnMouseActivity (false);
    }

    Control::~Control()
    {
        cancelPendingUpdate();
        if (param.get() != nullptr)
            param.get()->removeListener (this);
    }

    String Control::caption() const     { return captionKey.isNotEmpty() ? tr (captionKey) : param.name(); }

    String Control::valueText() const
    {
        return formatter ? formatter (param.plain()) : param.text();
    }

    void Control::setTooltipKey (const String& key)   { pb::setTooltipKey (*this, key); }

    void Control::setActive (bool a)
    {
        if (a == active) return;
        active = a;
        setAlpha (a ? 1.0f : 0.4f);
        setInterceptsMouseClicks (a, a);
    }

    void Control::setTopCentre (int x, int top)
    {
        const auto s = preferredSize();
        setBounds (x - s.x / 2, top, s.x, s.y);
    }

    void Control::mouseDown (const MouseEvent& e)
    {
        dragging = hitsHandle (e.position);
        if (! dragging)
            return;
        startValue = param.value01();
        startPos = e.position;
        param.begin();
        repaint();
    }

    void Control::mouseDrag (const MouseEvent& e)
    {
        if (! dragging)
            return;
        const float px = axis == Axis::vertical ? startPos.y - e.position.y : e.position.x - startPos.x;
        // Shift während des Ziehens: ab hier fein weiter
        if (e.mods.isShiftDown() != fineMode)
        {
            fineMode = e.mods.isShiftDown();
            startValue = param.value01();
            startPos = e.position;
            return;
        }
        param.set01 (startValue + interact::dragDelta (px, fullRange, fineMode));
    }

    void Control::mouseUp (const MouseEvent&)
    {
        if (dragging)
            param.end();
        dragging = false;
        fineMode = false;
        repaint();
    }

    void Control::mouseDoubleClick (const MouseEvent& e)
    {
        if (hitsHandle (e.position))
            param.reset();
    }

    void Control::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
    {
        if (! hitsHandle (e.position))
            return;
        param.setOnce01 (param.value01() + interact::wheelDelta (w, e.mods.isShiftDown()));
    }

    //==============================================================================
    // Knob (lib2.js knob())

    Knob::Knob (AudioProcessorValueTreeState& state, const String& id, int s) : Control (state, id), size (s)
    {
        setDragAxis (Axis::vertical, 1.0f / interact::dragPerPixel);
    }

    Point<int> Knob::preferredSize() const
    {
        const int w = size + 12;
        const bool big = size >= 70;
        const float h = (float) w + 1.0f - 2.0f + lineHeight (big ? 11.5f : 10.5f) + 1.0f + lineHeight (big ? 13.0f : 12.0f);
        return { w + 24 + 40, (int) std::ceil (h) };   // Beschriftung darf bis Breite + 24 wachsen (Rand für lange Namen)
    }

    void Knob::drawKnob (Graphics& g, Rectangle<float> box, int s, float t, bool bip, bool act, bool hover, const Look& look)
    {
        const auto& T = look.tokens();
        const auto acc = look.acc();
        const Point<float> c = box.getCentre();
        const float r = (float) s * 0.46f, cr = (float) s * 0.34f;
        const float a = -135.0f + 270.0f * jlimit (0.0f, 1.0f, t), a0 = bip ? 0.0f : -135.0f;
        const float sw = s >= 80 ? 4.0f : s >= 56 ? 3.2f : 2.6f;

        if (hover)
        {
            g.setColour (T.dark ? white (0.05f) : white (0.7f));
            g.fillEllipse (Rectangle<float> (2.0f * (r + 9.0f), 2.0f * (r + 9.0f)).withCentre (c));
        }

        // Skalenstriche
        const int n = s >= 70 ? 11 : 7;
        Path ticks;
        for (int i = 0; i < n; ++i)
        {
            const float aa = -135.0f + 270.0f * (float) i / (float) (n - 1);
            const float r2 = r + (i % ((n - 1) / 2) == 0 ? 9.0f : 7.5f);
            ticks.startNewSubPath (polar (c, r + 5.0f, aa));
            ticks.lineTo (polar (c, r2, aa));
        }
        g.setColour (T.tick);
        strokeRound (g, ticks, 1.2f);

        // Spur und Wertebogen mit Lichtsaum
        g.setColour (T.track);
        strokeRound (g, arc (c, r, -135.0f, 135.0f), sw);
        if (std::abs (a - a0) >= 0.5f)
        {
            const auto v = arc (c, r, jmin (a0, a), jmax (a0, a));
            g.setColour (acc.withAlpha (act ? 0.38f : 0.18f));
            strokeRound (g, v, sw * 3.4f);
            g.setColour (acc);
            strokeRound (g, v, sw);
        }
        // Spitze
        g.setColour (T.dark ? Colours::white : acc);
        g.fillEllipse (Rectangle<float> (2.0f * sw * 0.85f, 2.0f * sw * 0.85f).withCentre (polar (c, r, a)));

        // Kappe mit Schatten
        const auto cap = Rectangle<float> (2.0f * cr, 2.0f * cr).withCentre (c);
        Path capPath;
        capPath.addEllipse (cap);
        if (T.dark) DropShadow (Colours::black.withAlpha (0.6f), 4, { 0, 3 }).drawForPath (g, capPath);
        else        DropShadow (rgba (16, 24, 40, 0.22f), 2, { 0, 2 }).drawForPath (g, capPath);
        g.setGradientFill (capGradient (cap, T.capHi, T.capLo, 0.38f, 0.28f));
        g.fillPath (capPath);
        g.setColour (T.capEdge);
        g.strokePath (capPath, PathStrokeType (1.0f));
        g.setColour (T.capRing);
        g.drawEllipse (Rectangle<float> (2.0f * cr * 0.8f, 2.0f * cr * 0.8f).withCentre (c), 1.0f);

        // Zeigerstrich
        Path groove;
        groove.startNewSubPath (polar (c, cr * 0.22f, a));
        groove.lineTo (polar (c, cr * 0.8f, a));
        g.setColour (T.groove);
        strokeRound (g, groove, s >= 80 ? 3.6f : s >= 56 ? 3.0f : 2.4f);
    }

    void Knob::paint (Graphics& g)
    {
        const auto& look = lookOf (*this);
        const auto& T = look.tokens();
        const float w = (float) size + 12.0f;
        const auto box = Rectangle<float> (w, w).withCentre ({ (float) getWidth() * 0.5f, w * 0.5f });
        drawKnob (g, box, size, ref().value01(), bipolar.value_or (ref().isBipolar()), isDragging(), isHovered(), look);

        const bool big = size >= 70;
        const float labelPx = big ? 11.5f : 10.5f, valuePx = big ? 13.0f : 12.0f;
        auto y = w + 1.0f - 2.0f;
        const auto full = (float) getWidth();
        drawText (g, upper (caption()), { 0.0f, y, full, lineHeight (labelPx) }, font (labelPx, Weight::bold, 0.13f), T.muted);
        y += lineHeight (labelPx) + 1.0f;
        drawText (g, valueText(), { 0.0f, y, full, lineHeight (valuePx) }, font (valuePx, Weight::semiBold, 0.0f, true),
                  isDragging() ? look.accText() : T.text);
    }

    //==============================================================================
    // RingKnob (lib2.js ringHero())

    RingKnob::RingKnob (AudioProcessorValueTreeState& state, const String& id) : Control (state, id)
    {
        setDragAxis (Axis::vertical, 1.0f / interact::dragPerPixel);
    }

    void RingKnob::setActivityDb (float db)
    {
        const float a = jlimit (0.0f, 12.0f, db);
        if (std::abs (a - activity) > 0.05f)
        {
            activity = a;
            repaint();
        }
    }

    Point<int> RingKnob::preferredSize() const
    {
        const float h = diameter + 2.0f + lineHeight (11.5f) + lineHeight (16.0f);
        return { roundToInt (diameter) + 60, (int) std::ceil (h) };
    }

    bool RingKnob::hitsHandle (Point<float> p) const
    {
        return p.y < diameter + 30.0f;
    }

    void RingKnob::paint (Graphics& g)
    {
        const auto& look = lookOf (*this);
        const auto& T = look.tokens();
        const auto acc = look.acc();
        const float t = jlimit (0.0f, 1.0f, ref().value01());
        const float a = -135.0f + 270.0f * t;

        g.saveState();
        const float k = diameter / 128.0f;
        g.addTransform (AffineTransform::scale (k).translated (((float) getWidth() - diameter) * 0.5f, 0.0f));
        const Point<float> c (64.0f, 64.0f);

        if (isHovered())
        {
            g.setColour (T.dark ? white (0.05f) : white (0.7f));
            g.fillEllipse (Rectangle<float> (128.0f, 128.0f).withCentre (c));
        }

        // Segmentring: Absenkung bis 12 dB = voll, Deckkraft 0,5 -> 1 nach außen
        constexpr int segments = 30;
        const float lit = activity / 12.0f * (float) segments;
        for (int i = 0; i < segments; ++i)
        {
            const float d0 = -135.0f + 270.0f * (float) i / segments + 1.6f;
            const float d1 = -135.0f + 270.0f * (float) (i + 1) / segments - 1.6f;
            const bool on = (float) i < lit;
            g.setColour (on ? acc.withAlpha (0.5f + 0.5f * (float) i / segments) : T.track);
            strokeRound (g, arc (c, 61.0f, d0, d1), 3.0f);
        }

        g.setColour (T.track);
        strokeRound (g, arc (c, 51.0f, -135.0f, 135.0f), 6.0f);
        if (a + 135.0f >= 0.3f)
        {
            const auto v = arc (c, 51.0f, -135.0f, a);
            g.setColour (acc.withAlpha (isDragging() ? 0.3f : 0.18f));
            strokeRound (g, v, 14.0f);
            g.setColour (acc);
            strokeRound (g, v, 6.0f);
        }

        const auto cap = Rectangle<float> (82.0f, 82.0f).withCentre (c);
        g.setGradientFill (capGradient (cap, T.capHi, T.capLo, 0.38f, 0.30f));
        g.fillEllipse (cap);
        g.setColour (T.capEdge);
        g.drawEllipse (cap, 1.0f);
        g.setColour (T.capRing);
        g.drawEllipse (Rectangle<float> (72.0f, 72.0f).withCentre (c), 1.0f);

        Path pointer;
        pointer.startNewSubPath (polar (c, 14.0f, a));
        pointer.lineTo (polar (c, 35.0f, a));
        g.setColour (look.dark ? Colours::white : look.mixAcc (Colours::black, 0.4f));
        strokeRound (g, pointer, 3.5f);
        g.restoreState();

        const float full = (float) getWidth();
        float y = diameter + 2.0f;
        drawText (g, upper (caption()), { 0.0f, y, full, lineHeight (11.5f) }, font (11.5f, Weight::bold, 0.16f), T.text);
        y += lineHeight (11.5f);
        drawText (g, valueText(), { 0.0f, y, full, lineHeight (16.0f) }, font (16.0f, Weight::bold, 0.0f, true),
                  look.dark ? acc : look.mixAcc (Colours::black, 0.2f));
    }

    //==============================================================================
    // ArcSlider (lib2.js arcS())

    namespace
    {
        Point<float> arcPoint (float w, float u)
        {
            const float x0 = 4.0f, x2 = w - 4.0f, y0 = 5.0f, y1 = 21.0f;
            return { (1 - u) * (1 - u) * x0 + 2 * (1 - u) * u * (w * 0.5f) + u * u * x2,
                     (1 - u) * (1 - u) * y0 + 2 * (1 - u) * u * y1 + u * u * y0 };
        }

        Path arcSegment (float w, float a, float b, Point<float> offset)
        {
            Path p;
            for (int i = 0; i <= 24; ++i)
            {
                const auto pt = arcPoint (w, a + (b - a) * (float) i / 24.0f) + offset;
                if (i == 0) p.startNewSubPath (pt);
                else        p.lineTo (pt);
            }
            return p;
        }
    }

    ArcSlider::ArcSlider (AudioProcessorValueTreeState& state, const String& id, int w) : Control (state, id), width (w) {}

    Point<int> ArcSlider::preferredSize() const
    {
        return { width + 60, (int) std::ceil (26.0f + 1.0f + lineHeight (10.0f) + lineHeight (11.5f)) };
    }

    void ArcSlider::resized()               { setDragAxis (Axis::horizontal, (float) width); }
    float ArcSlider::arcX() const           { return ((float) getWidth() - (float) width) * 0.5f; }
    bool ArcSlider::hitsHandle (Point<float> p) const
    {
        return p.y < 30.0f && p.x > arcX() - 6.0f && p.x < arcX() + (float) width + 6.0f;
    }

    void ArcSlider::paint (Graphics& g)
    {
        const auto& look = lookOf (*this);
        const auto& T = look.tokens();
        const auto acc = look.acc();
        const float w = (float) width;
        const Point<float> o (arcX(), 0.0f);
        const float t = jlimit (0.0f, 1.0f, ref().value01());
        const bool bip = bipolar.value_or (ref().isBipolar());

        g.setColour (T.track);
        strokeRound (g, arcSegment (w, 0.0f, 1.0f, o), 3.0f);
        const float from = bip ? jmin (0.5f, t) : 0.0f, to = bip ? jmax (0.5f, t) : t;
        if (to - from >= 0.005f)
        {
            const auto fill = arcSegment (w, from, to, o);
            g.setColour (acc.withAlpha (isDragging() ? 0.38f : 0.18f));
            strokeRound (g, fill, 7.0f);
            g.setColour (acc);
            strokeRound (g, fill, 3.0f);
        }
        const float thumbR = isHovered() || isDragging() ? 5.0f * 1.2f : 5.0f;
        const auto thumb = Rectangle<float> (2.0f * thumbR, 2.0f * thumbR).withCentre (arcPoint (w, t) + o);
        g.setColour (T.dark ? Colour (0xffe9ecf0) : Colours::white);
        g.fillEllipse (thumb);
        g.setColour (acc);
        g.drawEllipse (thumb, 2.0f);

        const float full = (float) getWidth();
        float y = 26.0f + 1.0f;
        drawText (g, upper (caption()), { 0.0f, y, full, lineHeight (10.0f) }, font (10.0f, Weight::bold, 0.13f), T.muted);
        y += lineHeight (10.0f);
        drawText (g, valueText(), { 0.0f, y, full, lineHeight (11.5f) }, font (11.5f, Weight::semiBold, 0.0f, true),
                  isDragging() ? look.accText() : T.text);
    }

    //==============================================================================
    // Rail (lib2.js rail())

    Rail::Rail (AudioProcessorValueTreeState& state, const String& id, int rw, int lw)
        : Control (state, id), railWidth (rw), labelWidth (lw) {}

    Point<int> Rail::preferredSize() const     { return { labelWidth + 8 + railWidth + 14 + 8 + 64, 24 }; }
    void Rail::resized()                       { setDragAxis (Axis::horizontal, (float) railWidth); }

    bool Rail::hitsHandle (Point<float> p) const
    {
        const float x0 = (float) (labelWidth + 8);
        return p.x >= x0 && p.x <= x0 + (float) railWidth + 14.0f;
    }

    void Rail::paint (Graphics& g)
    {
        const auto& look = lookOf (*this);
        const auto& T = look.tokens();
        const auto acc = look.acc();
        const float h = (float) getHeight();
        const float x0 = (float) (labelWidth + 8) + 7.0f, w = (float) railWidth;
        const float t = jlimit (0.0f, 1.0f, ref().value01()), z = ref().isBipolar() ? 0.5f : 0.0f;
        const float cy = h * 0.5f;

        drawText (g, upper (caption()), { 0.0f, 0.0f, (float) labelWidth, h }, font (10.5f, Weight::bold, 0.12f), T.muted,
                  Justification::centredLeft);

        g.setColour (T.track);
        g.fillRoundedRectangle ({ x0, cy - 1.0f, w, 2.0f }, 1.0f);
        const auto fill = Rectangle<float> (x0 + jmin (z, t) * w, cy - 1.0f, std::abs (t - z) * w, 2.0f);
        if (fill.getWidth() > 0.0f)
        {
            Path p;
            p.addRoundedRectangle (fill, 1.0f);
            DropShadow (acc.withAlpha (0.4f), 6, {}).drawForPath (g, p);
            g.setColour (acc);
            g.fillPath (p);
        }
        const float capD = isHovered() || isDragging() ? 12.0f * 1.2f : 12.0f;
        const auto cap = Rectangle<float> (capD, capD).withCentre ({ x0 + t * w, cy });
        Path capPath;
        capPath.addEllipse (cap);
        DropShadow (T.dark ? Colours::black.withAlpha (0.6f) : rgba (16, 24, 40, 0.25f), 2, { 0, 1 }).drawForPath (g, capPath);
        g.setColour (isDragging() ? acc : (T.dark ? Colour (0xffe6e8eb) : Colours::white));
        g.fillPath (capPath);
        g.setColour (T.dark ? Colour (0xff0b0c0e) : Colour (0xffaeb3ba));
        g.strokePath (capPath, PathStrokeType (1.0f));

        drawText (g, valueText(), { (float) getWidth() - 64.0f, 0.0f, 64.0f, h }, font (12.0f, Weight::semiBold, 0.0f, true),
                  isDragging() ? look.accText() : T.text, Justification::centredRight);
    }

    //==============================================================================
    // GlowTag

    GlowTag::GlowTag (AudioProcessorValueTreeState& state, const String& id, const String& key, Style s)
        : param (state, id), textKey (key), style (s)
    {
        if (param.get() != nullptr)
            param.get()->addListener (this);
        setMouseCursor (MouseCursor::PointingHandCursor);
    }

    GlowTag::~GlowTag()
    {
        cancelPendingUpdate();
        if (param.get() != nullptr)
            param.get()->removeListener (this);
    }

    void GlowTag::setTooltipKey (const String& key)   { pb::setTooltipKey (*this, key); }
    bool GlowTag::isOn() const                        { return param.value01() > 0.5f; }

    Point<int> GlowTag::preferredSize() const
    {
        const bool compact = style == Style::compact;
        const float pad = compact ? 7.0f : 12.0f, h = compact ? 18.0f : 24.0f, gap = compact ? 5.0f : 6.0f;
        const auto f = font (10.0f, Weight::bold, 0.14f);
        return { (int) std::ceil (2.0f * pad + 6.0f + gap + textWidth (f, upper (tr (textKey)))) + (compact ? 0 : 2), (int) h };
    }

    void GlowTag::setTopCentre (int x, int top)
    {
        const auto s = preferredSize();
        setBounds (x - s.x / 2, top, s.x, s.y);
    }

    void GlowTag::paint (Graphics& g)
    {
        const auto& look = lookOf (*this);
        const auto& T = look.tokens();
        const auto acc = look.acc();
        const bool on = isOn(), compact = style == Style::compact, hover = isMouseOver();
        auto b = getLocalBounds().toFloat();
        const float rr = b.getHeight() * 0.5f;

        if (compact)
        {
            if (on || hover)
            {
                g.setColour (on ? look.A (look.dark ? 0.16f : 0.12f) : T.ctrl);
                g.fillRoundedRectangle (b, rr);
            }
        }
        else
        {
            b = b.reduced (0.5f);
            if (on)
            {
                g.setColour (look.A (look.dark ? 0.16f : 0.12f));
                g.fillRoundedRectangle (b, rr);
            }
            else if (hover)
            {
                g.setColour (T.ctrl);
                g.fillRoundedRectangle (b, rr);
            }
            g.setColour (on ? acc : T.line2);
            g.drawRoundedRectangle (b, rr, 1.0f);
        }

        const float pad = compact ? 7.0f : 12.0f, gap = compact ? 5.0f : 6.0f;
        const auto dot = Rectangle<float> (6.0f, 6.0f).withCentre ({ b.getX() + pad + 3.0f, b.getCentreY() });
        if (on)
        {
            Path p;
            p.addEllipse (dot);
            DropShadow (acc, 6, {}).drawForPath (g, p);
            g.setColour (acc);
            g.fillPath (p);
        }
        else
        {
            g.setColour (T.faint);
            g.drawEllipse (dot.reduced (0.75f), 1.5f);
        }

        const Colour textColour = on ? (compact ? (look.dark ? acc : look.mixAcc (Colours::black, 0.25f))
                                                : (look.dark ? acc : T.text))
                                     : (compact ? T.faint : T.muted);
        drawText (g, upper (tr (textKey)), b.withTrimmedLeft (pad + 6.0f + gap).withTrimmedRight (pad - 2.0f),
                  font (10.0f, Weight::bold, 0.14f), textColour, Justification::centredLeft);
    }

    void GlowTag::mouseUp (const MouseEvent& e)
    {
        if (e.mouseWasClicked() && getLocalBounds().contains (e.getPosition()))
            param.setOnce01 (isOn() ? 0.0f : 1.0f);
    }

    //==============================================================================
    // Pills

    Pills::Pills (AudioProcessorValueTreeState& state, const String& id, int h, int px, float fs)
        : param (state, id), height (h), padX (px), fontPx (fs)
    {
        if (param.get() != nullptr)
            param.get()->addListener (this);
    }

    Pills::~Pills()
    {
        cancelPendingUpdate();
        if (param.get() != nullptr)
            param.get()->removeListener (this);
    }

    void Pills::setTooltipKey (const String& key)   { pb::setTooltipKey (*this, key); }

    StringArray Pills::items() const
    {
        if (itemKeys.isEmpty())
            return param.choices();
        StringArray out;
        for (auto& k : itemKeys)
            out.add (tr (k));
        return out;
    }

    int Pills::selected() const     { return roundToInt (param.plain()); }

    float Pills::itemWidth (const String& s, int px, float fs)
    {
        return std::ceil (textWidth (font (fs, Weight::bold), s) + 2.0f * (float) px + 2.0f);
    }

    Point<int> Pills::preferredSize() const
    {
        float w = 0.0f;
        for (auto& s : items())
            w += itemWidth (s, padX, fontPx) + 2.0f;
        return { (int) std::ceil (w - 2.0f), height };
    }

    std::vector<float> Pills::draw (Graphics& g, Rectangle<float> area, const StringArray& list, int sel, int h, int px,
                                    float fs, float gap, const Look& look)
    {
        const auto& T = look.tokens();
        std::vector<float> widths;
        float x = area.getX();
        const float y = area.getCentreY() - (float) h * 0.5f;
        for (int i = 0; i < list.size(); ++i)
        {
            const float w = itemWidth (list[i], px, fs);
            const auto r = Rectangle<float> (x, y, w, (float) h);
            const bool on = i == sel;
            if (on)
            {
                g.setColour (look.A (look.dark ? 0.15f : 0.10f));
                g.fillRoundedRectangle (r, (float) h * 0.5f);
                g.setColour (look.acc());
                g.drawRoundedRectangle (r.reduced (0.5f), (float) h * 0.5f - 0.5f, 1.0f);
            }
            drawText (g, list[i], r, font (fs, Weight::bold), on ? (look.dark ? look.acc() : T.text) : T.muted);
            widths.push_back (w);
            x += w + gap;
        }
        return widths;
    }

    void Pills::paint (Graphics& g)
    {
        draw (g, getLocalBounds().toFloat(), items(), selected(), height, padX, fontPx, 2.0f, lookOf (*this));
    }

    void Pills::mouseUp (const MouseEvent& e)
    {
        if (! e.mouseWasClicked())
            return;
        float x = 0.0f;
        const auto list = items();
        for (int i = 0; i < list.size(); ++i)
        {
            const float w = itemWidth (list[i], padX, fontPx);
            if (e.position.x >= x && e.position.x < x + w + 2.0f)
            {
                param.setOncePlain ((float) i);
                return;
            }
            x += w + 2.0f;
        }
    }

    //==============================================================================
    // Dropdown

    Dropdown::Dropdown (AudioProcessorValueTreeState& state, const String& id, const String& key, bool withArrows)
        : param (state, id), captionKey (key), arrows (withArrows)
    {
        if (param.get() != nullptr)
            param.get()->addListener (this);
        setMouseCursor (MouseCursor::PointingHandCursor);
    }

    Dropdown::~Dropdown()
    {
        cancelPendingUpdate();
        if (param.get() != nullptr)
            param.get()->removeListener (this);
    }

    void Dropdown::setTooltipKey (const String& key)   { pb::setTooltipKey (*this, key); }

    Rectangle<float> Dropdown::arrowArea (bool right) const
    {
        const auto b = getLocalBounds().toFloat();
        return right ? b.withTrimmedLeft (b.getWidth() - 26.0f) : b.withWidth (26.0f);
    }

    void Dropdown::paint (Graphics& g)
    {
        const auto& look = lookOf (*this);
        const auto& T = look.tokens();
        auto b = getLocalBounds().toFloat().reduced (0.5f);
        const float rr = b.getHeight() * 0.5f;
        g.setColour (open || isMouseOver() ? T.ctrlHi.withMultipliedAlpha (T.dark ? 0.7f : 1.0f) : T.ctrl);
        g.fillRoundedRectangle (b, rr);
        g.setColour (open ? look.acc() : T.line2);
        g.drawRoundedRectangle (b, rr, 1.0f);

        auto inner = b.reduced (12.0f, 0.0f);
        if (arrows)
        {
            inner = b.reduced (6.0f, 0.0f);
            for (bool right : { false, true })
            {
                const auto a = arrowArea (right).withSizeKeepingCentre (12.0f, 12.0f);
                Path p;
                const float k = 1.0f;
                if (right) { p.startNewSubPath (a.getX() + 4.5f * k, a.getY() + 2.5f); p.lineTo (a.getX() + 8.0f, a.getCentreY()); p.lineTo (a.getX() + 4.5f, a.getBottom() - 2.5f); }
                else       { p.startNewSubPath (a.getX() + 7.5f * k, a.getY() + 2.5f); p.lineTo (a.getX() + 4.0f, a.getCentreY()); p.lineTo (a.getX() + 7.5f, a.getBottom() - 2.5f); }
                g.setColour (T.muted);
                strokeRound (g, p, 1.6f);
            }
            inner = b.reduced (26.0f, 0.0f);
        }

        const auto chevron = inner.removeFromRight (10.0f).withSizeKeepingCentre (10.0f, 10.0f);
        g.setColour (T.text);
        strokeRound (g, chevronDown (chevron), 1.6f);

        const auto capFont = font (10.5f, Weight::bold, 0.13f);
        const auto valueFont = font (valueFontPx, Weight::bold);
        const auto cap = captionKey.isNotEmpty() ? upper (tr (captionKey)) : String();
        const auto value = param.text();
        const float cw = cap.isNotEmpty() ? textWidth (capFont, cap) : 0.0f;
        if (cap.isNotEmpty())
            drawText (g, cap, inner.withWidth (cw + 2.0f), capFont, T.muted, Justification::centredLeft);

        // Wert mittig zwischen Beschriftung und Chevron (justify-content: space-between)
        const float vw = textWidth (valueFont, value);
        const float left = inner.getX() + (cap.isNotEmpty() ? cw + 8.0f : 0.0f), right = inner.getRight() - 8.0f;
        const float x = cap.isNotEmpty() ? left + jmax (0.0f, (right - left - vw) * 0.5f) : left;
        const Colour vc = valueAccent ? (look.dark ? look.acc() : T.text) : T.text;
        drawText (g, value, { x, b.getY(), jmin (vw + 2.0f, right - x), b.getHeight() }, valueFont, vc, Justification::centredLeft);
    }

    void Dropdown::stepBy (int delta)
    {
        const int n = param.numChoices();
        if (n > 0)
            param.setOncePlain ((float) jlimit (0, n - 1, roundToInt (param.plain()) + delta));
    }

    void Dropdown::showList()
    {
        open = true;
        repaint();
        showChoiceList (*this, param, [this] { open = false; repaint(); });
    }

    void Dropdown::mouseUp (const MouseEvent& e)
    {
        if (! e.mouseWasClicked())
            return;
        if (arrows && arrowArea (false).contains (e.position)) { stepBy (-1); return; }
        if (arrows && arrowArea (true).contains (e.position))  { stepBy (+1); return; }
        showList();
    }

    //==============================================================================
    // Switch

    Switch::Switch (AudioProcessorValueTreeState& state, const String& id, const String& key)
        : param (state, id), captionKey (key)
    {
        if (param.get() != nullptr)
            param.get()->addListener (this);
        setMouseCursor (MouseCursor::PointingHandCursor);
    }

    Switch::~Switch()
    {
        cancelPendingUpdate();
        if (param.get() != nullptr)
            param.get()->removeListener (this);
    }

    Point<int> Switch::preferredSize() const
    {
        const auto text = captionKey.isNotEmpty() ? tr (captionKey) : param.name();
        return { (int) std::ceil (textWidth (font (12.0f, Weight::semiBold), text)) + 8 + 30 + 14, 22 };
    }

    void Switch::drawSwitch (Graphics& g, Rectangle<float> track, bool on, const Look& look)
    {
        const auto& T = look.tokens();
        Path p;
        p.addRoundedRectangle (track, track.getHeight() * 0.5f);
        if (on)
            DropShadow (look.acc().withAlpha (0.4f), 8, {}).drawForPath (g, p);
        g.setColour (on ? look.acc() : T.track);
        g.fillPath (p);
        const auto knob = Rectangle<float> (12.0f, 12.0f).withPosition (track.getX() + (on ? 16.0f : 2.0f), track.getY() + 2.0f);
        Path k;
        k.addEllipse (knob);
        DropShadow (Colours::black.withAlpha (0.25f), 1, { 0, 1 }).drawForPath (g, k);
        g.setColour (on ? T.ink : (T.dark ? Colour (0xff8d949d) : Colours::white));
        g.fillPath (k);
    }

    void Switch::paint (Graphics& g)
    {
        const auto& look = lookOf (*this);
        auto b = getLocalBounds().toFloat().reduced (7.0f, 0.0f);
        const auto track = b.removeFromRight (30.0f).withSizeKeepingCentre (30.0f, 16.0f);
        drawText (g, captionKey.isNotEmpty() ? tr (captionKey) : param.name(), b.withTrimmedRight (8.0f),
                  font (12.0f, Weight::semiBold), look.tokens().muted, Justification::centredLeft);
        drawSwitch (g, track, param.value01() > 0.5f, look);
    }

    void Switch::mouseUp (const MouseEvent& e)
    {
        if (e.mouseWasClicked())
            param.setOnce01 (param.value01() > 0.5f ? 0.0f : 1.0f);
    }

    //==============================================================================
    // Zeichenhilfen

    Rectangle<float> chipBounds (Point<float> topLeft, const String& text, ChipStyle style, float h)
    {
        const bool plain = style == ChipStyle::plain;
        const auto f = font (plain ? 11.5f : 11.5f, plain ? Weight::semiBold : Weight::bold, 0.0f, true);
        const float pad = plain ? 9.0f : 10.0f;
        return { topLeft.x, topLeft.y, std::ceil (textWidth (f, text) + 2.0f * pad + (plain ? 0.0f : 2.0f)), h };
    }

    Rectangle<float> drawChip (Graphics& g, Point<float> topLeft, const String& text, const Look& look, ChipStyle style, float h)
    {
        const auto& T = look.tokens();
        const auto r = chipBounds (topLeft, text, style, h);
        const float rr = h * 0.5f;
        const bool plain = style == ChipStyle::plain;
        if (plain)
        {
            g.setColour (T.ctrl);
            g.fillRoundedRectangle (r, rr);
            drawText (g, text, r, font (11.5f, Weight::semiBold, 0.0f, true), T.muted);
            return r;
        }
        Path p;
        p.addRoundedRectangle (r.reduced (0.5f), rr);
        if (style == ChipStyle::accent)
            DropShadow (look.A (0.25f), 10, {}).drawForPath (g, p);
        g.setColour (T.chipBg.withAlpha (style == ChipStyle::accent ? 1.0f : 0.85f));
        g.fillPath (p);
        g.setColour (style == ChipStyle::accent ? look.acc() : T.line2);
        g.strokePath (p, PathStrokeType (1.0f));
        drawText (g, text, r, font (11.5f, Weight::bold, 0.0f, true), T.text);
        return r;
    }

    void drawPanel (Graphics& g, Rectangle<float> r, const Look& look, float radius)
    {
        g.setColour (look.tokens().panel);
        g.fillRoundedRectangle (r, radius);
        g.setColour (look.tokens().line2);
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
    }

    void strokeGlow (Graphics& g, const Path& p, Colour c, float w, float glowW, float glowAlpha)
    {
        g.setColour (c.withAlpha (glowAlpha * c.getFloatAlpha()));
        g.strokePath (p, PathStrokeType (glowW, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (c);
        g.strokePath (p, PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded));
    }

    Path arc (Point<float> c, float r, float fromDeg, float toDeg)
    {
        Path p;
        p.addCentredArc (c.x, c.y, r, r, 0.0f, rad (fromDeg), rad (toDeg), true);
        return p;
    }

    void ConsoleShade::paint (Graphics& g)
    {
        const auto& look = lookOf (*this);
        const auto base = look.dark ? Colour (0xff0e1012) : Colour (0xfff0f2f5);
        const float h = (float) getHeight();
        ColourGradient grad (base.withAlpha (0.0f), 0.0f, 0.0f, base.withAlpha (look.dark ? 0.96f : 0.97f), 0.0f, h, false);
        grad.addColour (0.34, base.withAlpha (look.dark ? 0.86f : 0.9f));
        g.setGradientFill (grad);
        g.fillRect (getLocalBounds());
    }

    //==============================================================================
    // LookAndFeel

    LookAndFeel::LookAndFeel()     { setLook (Look(), 1.0f); }

    Typeface::Ptr LookAndFeel::getTypefaceForFont (const Font& f)
    {
        if (f.getTypefaceName() == Font::getDefaultSansSerifFontName() || f.getTypefaceName().isEmpty())
            if (auto t = ds::typeface (f.isBold() ? ds::Weight::bold : ds::Weight::regular))
                return t;
        return LookAndFeel_V4::getTypefaceForFont (f);
    }

    void LookAndFeel::setLook (const Look& l, float s)
    {
        look = l;
        scale = s;
        const auto& T = look.tokens();
        const auto menuBg = T.dark ? Colour (0xff1b1e22) : Colour (0xfffbfbfc);
        setColour (PopupMenu::backgroundColourId, menuBg);
        setColour (PopupMenu::textColourId, T.text);
        setColour (PopupMenu::highlightedBackgroundColourId, look.A (look.dark ? 0.16f : 0.10f));
        setColour (PopupMenu::highlightedTextColourId, T.text);
        setColour (TooltipWindow::backgroundColourId, menuBg);
        setColour (TooltipWindow::textColourId, T.text);
        setColour (TooltipWindow::outlineColourId, T.line2);
        setColour (AlertWindow::backgroundColourId, menuBg);
        setColour (AlertWindow::textColourId, T.text);
        setColour (AlertWindow::outlineColourId, T.line2);
        setColour (TextEditor::backgroundColourId, T.dark ? Colour (0xff111316) : Colours::white);
        setColour (TextEditor::textColourId, T.text);
        setColour (TextEditor::outlineColourId, T.line2);
        setColour (TextEditor::focusedOutlineColourId, look.acc());
        setColour (TextButton::buttonColourId, T.dark ? Colour (0xff2a2e34) : Colour (0xffe6e8eb));
        setColour (TextButton::textColourOffId, T.text);
    }

    void LookAndFeel::drawPopupMenuBackground (Graphics& g, int width, int height)
    {
        const auto& T = look.tokens();
        g.fillAll (findColour (PopupMenu::backgroundColourId));
        g.setColour (T.line2);
        g.drawRect (0, 0, width, height, 1);
    }

    void LookAndFeel::drawPopupMenuItem (Graphics& g, const Rectangle<int>& area, bool isSeparator, bool isActive,
                                         bool isHighlighted, bool isTicked, bool hasSubMenu, const String& text,
                                         const String& shortcutKeyText, const Drawable* icon, const Colour* textColour)
    {
        const auto& T = look.tokens();
        auto r = area.toFloat();
        if (isSeparator)
        {
            g.setColour (T.line);
            g.fillRect (r.withSizeKeepingCentre (r.getWidth() - 16.0f * scale, 1.0f));
            return;
        }
        if (isHighlighted && isActive)
        {
            g.setColour (findColour (PopupMenu::highlightedBackgroundColourId));
            g.fillRoundedRectangle (r.reduced (3.0f * scale, 1.0f * scale), 5.0f * scale);
        }
        const float pad = 12.0f * scale;
        auto inner = r.reduced (pad, 0.0f);
        // Häkchen-Spalte: gewählter Eintrag mit Akzent-Punkt
        auto tick = inner.removeFromLeft (14.0f * scale);
        if (isTicked)
        {
            g.setColour (look.acc());
            g.fillEllipse (Rectangle<float> (6.0f * scale, 6.0f * scale).withCentre (tick.getCentre()));
        }
        else if (icon != nullptr)
        {
            auto ic = tick.withSizeKeepingCentre (12.0f * scale, 12.0f * scale);
            auto copy = icon->createCopy();
            copy->replaceColour (Colours::black, T.muted);
            copy->drawWithin (g, ic, RectanglePlacement::centred, 1.0f);
        }
        inner.removeFromLeft (6.0f * scale);
        if (hasSubMenu)
        {
            const auto a = inner.removeFromRight (10.0f * scale).withSizeKeepingCentre (8.0f * scale, 8.0f * scale);
            Path p;
            p.startNewSubPath (a.getX() + 2.0f * scale, a.getY());
            p.lineTo (a.getRight() - 1.0f * scale, a.getCentreY());
            p.lineTo (a.getX() + 2.0f * scale, a.getBottom());
            g.setColour (T.muted);
            strokeRound (g, p, 1.4f * scale);
        }
        const Colour c = textColour != nullptr ? *textColour : (isActive ? (isTicked ? (look.dark ? look.acc() : T.text) : T.text) : T.faint);
        g.setColour (c);
        g.setFont (getPopupMenuFont());
        g.drawFittedText (text, inner.toNearestInt(), Justification::centredLeft, 1);
        if (shortcutKeyText.isNotEmpty())
        {
            g.setColour (T.muted);
            g.drawText (shortcutKeyText, inner, Justification::centredRight);
        }
    }

    void LookAndFeel::drawCornerResizer (Graphics& g, int w, int h, bool isMouseOver, bool isMouseDragging)
    {
        // drei kleine Punkte in faint statt der Schraffur
        g.setColour (look.tokens().faint.withAlpha (isMouseOver || isMouseDragging ? 0.9f : 0.45f));
        const float d = 2.0f * scale, step = 4.0f * scale;
        const float x = (float) w - 4.0f * scale, y = (float) h - 4.0f * scale;
        for (auto [dx, dy] : { std::pair<int, int> { 0, 0 }, { 1, 0 }, { 0, 1 } })
            g.fillEllipse (x - (float) dx * step - d * 0.5f, y - (float) dy * step - d * 0.5f, d, d);
    }

    Font LookAndFeel::getPopupMenuFont()    { return font (13.0f * scale, Weight::semiBold); }

    void LookAndFeel::getIdealPopupMenuItemSize (const String& text, bool isSeparator, int standardMenuItemHeight,
                                                 int& idealWidth, int& idealHeight)
    {
        if (isSeparator)
        {
            idealWidth = 50;
            idealHeight = roundToInt (9.0f * scale);
            return;
        }
        idealHeight = standardMenuItemHeight > 0 ? standardMenuItemHeight : roundToInt (28.0f * scale);
        idealWidth = roundToInt (textWidth (getPopupMenuFont(), text) + 60.0f * scale);
    }

    Rectangle<int> LookAndFeel::getTooltipBounds (const String& text, Point<int> pos, Rectangle<int> parent)
    {
        const auto f = font (12.0f * scale, Weight::regular);
        const int maxW = roundToInt (320.0f * scale);
        AttributedString s;
        s.append (text, f, Colours::white);
        TextLayout tl;
        tl.createLayoutWithBalancedLineLengths (s, (float) maxW);
        const int w = (int) std::ceil (tl.getWidth() + 20.0f * scale), h = (int) std::ceil (tl.getHeight() + 12.0f * scale);
        return Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 18,
                               pos.y > parent.getCentreY() ? pos.y - (h + 6) : pos.y + 18, w, h)
                   .constrainedWithin (parent);
    }

    void LookAndFeel::drawTooltip (Graphics& g, const String& text, int width, int height)
    {
        const auto& T = look.tokens();
        const auto r = Rectangle<int> (width, height).toFloat();
        g.setColour (findColour (TooltipWindow::backgroundColourId));
        g.fillRoundedRectangle (r, 6.0f * scale);
        g.setColour (T.line2);
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f * scale, 1.0f);
        AttributedString s;
        s.append (text, font (12.0f * scale, Weight::regular), T.text);
        TextLayout tl;
        tl.createLayoutWithBalancedLineLengths (s, (float) width - 20.0f * scale);
        tl.draw (g, r.reduced (10.0f * scale, 6.0f * scale));
    }

    PopupMenu::Options LookAndFeel::menuOptions (Component& target) const
    {
        return PopupMenu::Options().withTargetComponent (&target)
                                   .withMinimumWidth (target.getScreenBounds().getWidth())
                                   .withStandardItemHeight (roundToInt (28.0f * scale))
                                   .withMaximumNumColumns (1);
    }

    //==============================================================================
    // Session (A/B, Undo)

    Session::Session (AudioProcessor& p) : processor (p)
    {
        const auto* bypass = p.getBypassParameter();
        for (auto* param : p.getParameters())
            if (auto* r = dynamic_cast<RangedAudioParameter*> (param); r != nullptr && param != bypass)
            {
                params.push_back (r);
                r->addListener (this);
            }
    }

    Session::~Session()
    {
        for (auto* r : params)
            r->removeListener (this);
    }

    Session& Session::of (pb::Processor& p)
    {
        if (p.proSession == nullptr)
            p.proSession = std::make_shared<Session> (p);
        return *static_cast<Session*> (p.proSession.get());
    }

    std::vector<float> Session::capture() const
    {
        std::vector<float> v;
        v.reserve (params.size());
        for (auto* r : params)
            v.push_back (r->getValue());
        return v;
    }

    void Session::apply (const std::vector<float>& v)
    {
        const ScopedValueSetter<bool> guard (applying, true);
        for (size_t i = 0; i < params.size() && i < v.size(); ++i)
            if (std::abs (params[i]->getValue() - v[i]) > 1.0e-6f)
            {
                params[i]->beginChangeGesture();
                params[i]->setValueNotifyingHost (v[i]);
                params[i]->endChangeGesture();
            }
    }

    void Session::commit (std::vector<float> previous)
    {
        if (previous.empty() || previous == capture())
            return;
        undoStack.push_back (std::move (previous));
        if (undoStack.size() > maxSteps)
            undoStack.erase (undoStack.begin());
        redoStack.clear();
    }

    void Session::parameterGestureChanged (int, bool starting)
    {
        if (applying || ! MessageManager::existsAndIsCurrentThread())
            return;
        if (starting)
        {
            if (gestures++ == 0)
                before = capture();
        }
        else if (gestures > 0 && --gestures == 0)
        {
            commit (std::move (before));
            before.clear();
        }
    }

    void Session::perform (const std::function<void()>& action)
    {
        auto previous = capture();
        {
            const ScopedValueSetter<bool> guard (applying, true);
            action();
        }
        commit (std::move (previous));
    }

    void Session::undo()
    {
        if (undoStack.empty())
            return;
        redoStack.push_back (capture());
        auto v = std::move (undoStack.back());
        undoStack.pop_back();
        apply (v);
    }

    void Session::redo()
    {
        if (redoStack.empty())
            return;
        undoStack.push_back (capture());
        auto v = std::move (redoStack.back());
        redoStack.pop_back();
        apply (v);
    }

    void Session::selectSlot (int slot)
    {
        slot = jlimit (0, 1, slot);
        if (slot == active)
            return;
        slots[active] = capture();
        if (slots[slot].empty())
            slots[slot] = slots[active];
        apply (slots[slot]);
        active = slot;
    }

    //==============================================================================
    // PresetCapsule

    bool isSaveShortcut (const KeyPress& k)
    {
        return k == KeyPress ('s', ModifierKeys::commandModifier, 0);
    }

    PresetCapsule::PresetCapsule (PresetManager& m, Session& s) : manager (m), session (s), menu (m, *this)
    {
        menu.setSaveShortcut (KeyPress ('s', ModifierKeys::commandModifier, 0));
        setTooltipKey (*this, "preset.bar.tip");
        startTimerHz (8);
        timerCallback();
    }

    // Von links: Pfeil zurück, Abstand, Kapsel, Abstand, Pfeil vor, kleiner Abstand, Speichern
    Rectangle<float> PresetCapsule::prevBox() const
    {
        return { 0.0f, (float) getHeight() * 0.5f - 14.0f, (float) arrowW, 28.0f };
    }

    Rectangle<float> PresetCapsule::nextBox() const
    {
        return prevBox().withX ((float) (arrowW + gap + capsuleW + gap));
    }

    Rectangle<float> PresetCapsule::saveBox() const
    {
        return prevBox().withWidth ((float) saveW).withX ((float) (getWidth() - saveW));
    }

    Rectangle<float> PresetCapsule::capsule() const
    {
        return { (float) (arrowW + gap), (float) getHeight() * 0.5f - (float) capsuleH * 0.5f, (float) capsuleW, (float) capsuleH };
    }

    String PresetCapsule::getTooltip()
    {
        if (saveBox().contains (getMouseXYRelative().toFloat()))
           #if JUCE_MAC
            return tr ("preset.save.tip.mac");
           #else
            return tr ("preset.save.tip");
           #endif
        return SettableTooltipClient::getTooltip();
    }

    void PresetCapsule::save()
    {
        // Tastenwiederholung / Doppelklick: nicht erst überschreiben und gleich danach "Speichern unter" öffnen
        const auto now = Time::getMillisecondCounter();
        if (lastSave != 0 && now - lastSave < 500)
            return;
        lastSave = now;
        menu.save();
        repaint();
    }

    void PresetCapsule::timerCallback()
    {
        const auto text = manager.getCurrentDisplayName();
        const bool modified = manager.isModified();
        if (text != shown || modified != shownModified)
        {
            shown = text;
            shownModified = modified;
            repaint();
        }
    }

    void PresetCapsule::paint (Graphics& g)
    {
        const auto& look = lookOf (*this);
        const auto& T = look.tokens();
        const auto mouse = getMouseXYRelative().toFloat();
        const bool over = isMouseOver();

        for (bool right : { false, true })
        {
            const auto box = right ? nextBox() : prevBox();
            if (over && box.contains (mouse))
            {
                g.setColour (T.ctrl);
                g.fillRoundedRectangle (box, 6.0f);
            }
            const auto a = box.withSizeKeepingCentre (12.0f, 12.0f);
            Path p;
            if (right) { p.startNewSubPath (a.getX() + 4.5f, a.getY() + 2.5f); p.lineTo (a.getX() + 8.0f, a.getY() + 6.0f); p.lineTo (a.getX() + 4.5f, a.getY() + 9.5f); }
            else       { p.startNewSubPath (a.getX() + 7.5f, a.getY() + 2.5f); p.lineTo (a.getX() + 4.0f, a.getY() + 6.0f); p.lineTo (a.getX() + 7.5f, a.getY() + 9.5f); }
            g.setColour (T.muted);
            strokeRound (g, p, 1.6f);
        }

        // Speichern: Diskette im Strichstil der Kopfzeile (Symbol 14 im Raster 16), muted, Hover in Akzent
        {
            const auto box = saveBox();
            const bool hot = over && box.contains (mouse);
            if (hot)
            {
                g.setColour (T.ctrl);
                g.fillRoundedRectangle (box, 6.0f);
            }
            const auto ic = box.withSizeKeepingCentre (14.0f, 14.0f);
            Path disk = Drawable::parseSVGPath ("M3 2.5h8l2.5 2.5v7.5a1 1 0 0 1-1 1h-9a1 1 0 0 1-1-1v-9a1 1 0 0 1 1-1z"
                                                "M5.5 2.5v3h4.5v-3M5 13.5v-4h6v4");
            disk.applyTransform (AffineTransform::scale (14.0f / 16.0f).translated (ic.getX(), ic.getY()));
            g.setColour (hot ? look.acc() : T.muted);
            g.strokePath (disk, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
        }

        const auto c = capsule();
        g.setColour (over && c.contains (mouse) ? T.ctrlHi.withMultipliedAlpha (T.dark ? 0.6f : 1.0f) : T.ctrl);
        g.fillRoundedRectangle (c, c.getHeight() * 0.5f);
        g.setColour (open ? look.acc() : T.line);
        g.drawRoundedRectangle (c.reduced (0.5f), c.getHeight() * 0.5f - 0.5f, 1.0f);

        auto inner = c.reduced (12.0f, 0.0f);
        const auto chevron = inner.removeFromRight (10.0f).withSizeKeepingCentre (10.0f, 10.0f);
        g.setColour (T.text);
        strokeRound (g, chevronDown (chevron), 1.6f);
        inner.removeFromRight (8.0f);
        auto name = shown;
        if (shownModified)
            name << " *";
        drawText (g, name, inner, font (13.0f, Weight::semiBold), T.text, Justification::centredLeft);
    }

    void PresetCapsule::mouseUp (const MouseEvent& e)
    {
        if (! e.mouseWasClicked())
            return;
        if (e.position.x < (float) arrowW)
            session.perform ([this] { manager.step (-1); });
        else if (nextBox().contains (e.position))
            session.perform ([this] { manager.step (+1); });
        else if (saveBox().contains (e.position))
            save();
        else if (capsule().contains (e.position))
            showMenu();
    }

    void PresetCapsule::showMenu()
    {
        auto* lnf = dynamic_cast<LookAndFeel*> (&getLookAndFeel());
        const float s = lnf != nullptr ? lnf->getScale() : 1.0f;
        const auto area = localAreaToGlobal (capsule().toNearestInt());
        open = true;
        repaint();
        menu.show (PopupMenu::Options().withTargetScreenArea (area.withY (area.getBottom() + 4).withHeight (1))
                                       .withMinimumWidth (area.getWidth())
                                       .withMaximumNumColumns (1)
                                       .withStandardItemHeight (roundToInt (28.0f * s)),
                   [safe = self]
                   {
                       if (auto* c = safe.getComponent())
                       {
                           c->open = false;
                           c->repaint();
                       }
                   },
                   lnf);
    }

    //==============================================================================
    // Editor: Root (960 x 600, skaliert), Kopf, Inhalt, Fuß

    class Editor::Content : public Component, public LookHolder
    {
    public:
        Content() { setInterceptsMouseClicks (false, true); }
    };

    class Editor::Header : public Component, public SettableTooltipClient
    {
    public:
        explicit Header (Editor& e)
            : editor (e), presets (e.processor.presets(), e.sessionRef)
        {
            addAndMakeVisible (presets);
            setInterceptsMouseClicks (true, true);
        }

        void resized() override
        {
            presets.setBounds (presetArea().toNearestInt());
        }

        // Rechte Gruppe von rechts nach links: Bypass 30, Latenz-Chip, Redo, Undo, A/B (je 10 Abstand)
        Rectangle<float> bypassBox() const     { return { (float) designW - 12.0f - 30.0f, 9.0f, 30.0f, 30.0f }; }
        Rectangle<float> latencyBox() const
        {
            if (! editor.processor.showsLatency())
                return bypassBox().withWidth (0.0f).translated (-10.0f, 0.0f);
            // Feste Breite (Platz für "888.8 ms"), sonst verschiebt eine längere Latenz die ganze Kopfzeile
            const auto f = font (11.5f, Weight::semiBold, 0.0f, true);
            const float w = std::ceil (jmax (textWidth (f, "888.8 ms"), textWidth (f, latencyText)) + 18.0f);
            return { bypassBox().getX() - 10.0f - w, 13.0f, w, 22.0f };
        }
        Rectangle<float> redoBox() const       { return { latencyBox().getX() - 10.0f - 28.0f, 10.0f, 28.0f, 28.0f }; }
        Rectangle<float> undoBox() const       { return { redoBox().getX() - 10.0f - 28.0f, 10.0f, 28.0f, 28.0f }; }
        Rectangle<float> abBox() const
        {
            const float w = Pills::itemWidth ("A", 8, 12.0f) + 2.0f + Pills::itemWidth ("B", 8, 12.0f);
            return { undoBox().getX() - 10.0f - w, 13.0f, w, 22.0f };
        }
        float leftEnd() const
        {
            const float fh = textWidth (font (12.0f, Weight::bold, 0.2f), "FH");
            return 16.0f + 20.0f + 10.0f + fh + 7.0f + textWidth (font (21.0f, Weight::bold, -0.01f), headName());
        }
        Rectangle<float> presetArea() const
        {
            const float l = leftEnd() + 10.0f, r = abBox().getX() - 10.0f;
            const float w = (float) PresetCapsule::width;
            return { l + jmax (0.0f, (r - l - w) * 0.5f), 0.0f, w, (float) headH };
        }

        static String headName()
        {
            auto n = String (JucePlugin_Name).upToLastOccurrenceOf (" (test)", false, false);
            if (n.startsWith ("FH ") || n.startsWith ("PB "))
                n = n.substring (3);
            return n;
        }

        void paint (Graphics& g) override
        {
            const auto& look = editor.look();
            const auto& T = look.tokens();
            const auto mouse = getMouseXYRelative().toFloat();
            const bool over = isMouseOver (true);

            // Bildmarke 20 x 20 in text, "FH" 12/700 Sperrung 0,2 em muted, Name 21/700 in Akzent
            static const Path mark = Drawable::parseSVGPath (
                "M2.5 8.35C2.5 7.88 2.83 7.3 3.23 7.06L9.38 3.37C9.72 3.17 10.28 3.17 10.62 3.37L16.77 7.06C17.17 7.3 17.5 7.88 17.5 8.35"
                "V14.35C17.5 15.26 16.76 16 15.85 16H4.15C3.24 16 2.5 15.26 2.5 14.35ZM7 10.5C6.45 10.5 6 10.95 6 11.5C6 12.05 6.45 12.5 7 12.5"
                "H13C13.55 12.5 14 12.05 14 11.5C14 10.95 13.55 10.5 13 10.5ZM11 17.25V18.5C11 19.05 10.55 19.5 10 19.5C9.45 19.5 9 19.05 9 18.5"
                "V17.25ZM10 0.5C10.55 0.5 11 0.95 11 1.5V2.02L10.81 1.9C10.37 1.61 9.63 1.61 9.19 1.9L9 2.02V1.5C9 0.95 9.45 0.5 10 0.5Z");
            g.setColour (T.text);
            g.fillPath (mark, AffineTransform::translation (16.0f, 14.0f));

            const auto fhFont = font (12.0f, Weight::bold, 0.2f);
            const auto nameFont = font (21.0f, Weight::bold, -0.01f);
            const float fhW = textWidth (fhFont, "FH");
            // gemeinsame Grundlinie (align-items: baseline)
            const float baseline = 24.0f + (nameFont.getAscent() - nameFont.getDescent()) * 0.5f;
            g.setFont (fhFont);
            g.setColour (T.muted);
            g.drawSingleLineText ("FH", 46, roundToInt (baseline));
            g.setFont (nameFont);
            g.setColour (look.accText());
            g.drawSingleLineText (headName(), roundToInt (46.0f + fhW + 7.0f), roundToInt (baseline));

            // A/B
            const auto ab = abBox();
            Pills::draw (g, ab, { "A", "B" }, editor.sessionRef.activeSlot(), 22, 8, 12.0f, 2.0f, look);

            // Undo / Redo (Geister-Knöpfe 28 x 28, Symbol 14)
            for (int i = 0; i < 2; ++i)
            {
                const auto box = i == 0 ? undoBox() : redoBox();
                const bool can = i == 0 ? editor.sessionRef.canUndo() : editor.sessionRef.canRedo();
                if (over && can && box.contains (mouse))
                {
                    g.setColour (T.ctrl);
                    g.fillRoundedRectangle (box, 6.0f);
                }
                const auto ic = box.withSizeKeepingCentre (14.0f, 14.0f);
                const float k = 14.0f / 16.0f;
                Path p = Drawable::parseSVGPath (i == 0 ? "M5 4L2.5 6.5 5 9M3 6.5h6.5a3.5 3.5 0 0 1 0 7H7"
                                                        : "M11 4l2.5 2.5L11 9M13 6.5H6.5a3.5 3.5 0 0 0 0 7H9");
                p.applyTransform (AffineTransform::scale (k).translated (ic.getX(), ic.getY()));
                g.setColour (can ? T.muted : T.muted.withMultipliedAlpha (0.45f));
                g.strokePath (p, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
            }

            // Latenz-Chip
            if (editor.processor.showsLatency())
            {
                const auto lb = latencyBox();
                g.setColour (T.ctrl);
                g.fillRoundedRectangle (lb, 11.0f);
                drawText (g, latencyText, lb, font (11.5f, Weight::semiBold, 0.0f, true), T.muted);
            }

            // Bypass: Kreis 30, Rand 1,5 Akzent, Füllung A(.14), Schein; bei Bypass line2, kein Schein, Symbol faint
            const auto bb = bypassBox();
            const bool bypassed = contentBypassed;
            const auto acc = Look::make (look.dark, look.accent).acc();
            Path circle;
            circle.addEllipse (bb.reduced (0.75f));
            if (! bypassed)
            {
                DropShadow (acc.withAlpha (0.35f), 10, {}).drawForPath (g, circle);
                g.setColour (acc.withAlpha (look.dark ? 0.14f : 0.10f));
                g.fillPath (circle);
            }
            g.setColour (bypassed ? T.line2 : acc);
            g.strokePath (circle, PathStrokeType (1.5f));
            Path power = Drawable::parseSVGPath ("M8 2v5.5M4.4 4.6a5 5 0 1 0 7.2 0");
            const auto pi = bb.withSizeKeepingCentre (14.0f, 14.0f);
            power.applyTransform (AffineTransform::scale (14.0f / 16.0f).translated (pi.getX(), pi.getY()));
            g.setColour (bypassed ? T.faint : acc);
            g.strokePath (power, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));
        }

        void mouseMove (const MouseEvent&) override   { repaint(); }
        void mouseExit (const MouseEvent&) override   { repaint(); }

        void mouseUp (const MouseEvent& e) override
        {
            if (! e.mouseWasClicked())
                return;
            const auto p = e.position;
            if (bypassBox().expanded (2.0f).contains (p))
            {
                if (auto* b = editor.processor.getBypassParameter())
                {
                    b->beginChangeGesture();
                    b->setValueNotifyingHost (b->getValue() > 0.5f ? 0.0f : 1.0f);
                    b->endChangeGesture();
                }
            }
            else if (undoBox().contains (p))   editor.sessionRef.undo();
            else if (redoBox().contains (p))   editor.sessionRef.redo();
            else if (abBox().contains (p))
                editor.sessionRef.selectSlot (p.x < abBox().getX() + Pills::itemWidth ("A", 8, 12.0f) + 1.0f ? 0 : 1);
            repaint();
        }

        String getTooltip() override
        {
            const auto p = getMouseXYRelative().toFloat();
            if (bypassBox().contains (p))   return tr ("kit.bypass.tip");
            if (latencyBox().contains (p))  return tr ("kit.latency.tip");
            if (undoBox().contains (p))     return tr ("pro.undo");
            if (redoBox().contains (p))     return tr ("pro.redo");
            if (abBox().contains (p))       return tr ("pro.ab.tip");
            return {};
        }

        Editor& editor;
        PresetCapsule presets;
        String latencyText { "0 ms" };
        bool contentBypassed = false;
    };

    class Editor::Footer : public Component, public SettableTooltipClient
    {
    public:
        explicit Footer (Editor& e) : editor (e) {}

        struct Item
        {
            FooterItem def;
            std::unique_ptr<ParamRef> param;
            Rectangle<float> box;
        };

        void setItems (std::vector<FooterItem> list)
        {
            items.clear();
            for (auto& d : list)
            {
                Item it;
                it.def = d;
                it.param = std::make_unique<ParamRef> (editor.processor.params, d.parameterId);
                items.push_back (std::move (it));
            }
            repaint();
        }

        void layout()
        {
            float x = 10.0f;
            const auto f = font (12.0f, Weight::semiBold);
            const auto vf = font (12.0f, Weight::bold, 0.0f, true);
            for (auto& it : items)
            {
                const auto cap = caption (it);
                float w = 7.0f + textWidth (f, cap) + 4.0f;
                if (it.def.asSwitch)
                    w += 8.0f + 30.0f + 7.0f;
                else
                    w += textWidth (vf, it.param->text()) + 6.0f + 10.0f + 7.0f;
                it.box = { x, 4.0f, std::ceil (w), 22.0f };
                x += it.box.getWidth() + 4.0f;
            }
            hintX = x + (items.empty() ? 0.0f : 6.0f);
        }

        String caption (const Item& it) const
        {
            return it.def.captionKey.isNotEmpty() ? tr (it.def.captionKey) : it.param->name();
        }

        void paint (Graphics& g) override
        {
            const auto& look = editor.look();
            const auto& T = look.tokens();
            layout();
            const auto f = font (12.0f, Weight::semiBold);
            const auto vf = font (12.0f, Weight::bold, 0.0f, true);
            const auto mouse = getMouseXYRelative().toFloat();
            for (auto& it : items)
            {
                auto b = it.box;
                if (isMouseOver() && b.contains (mouse))
                {
                    g.setColour (T.ctrl);
                    g.fillRoundedRectangle (b, 5.0f);
                }
                b.removeFromLeft (7.0f);
                const auto cap = caption (it);
                drawText (g, cap, b.removeFromLeft (textWidth (f, cap) + 1.0f), f, T.muted, Justification::centredLeft);
                b.removeFromLeft (4.0f);
                if (it.def.asSwitch)
                {
                    b.removeFromLeft (4.0f);
                    Switch::drawSwitch (g, b.removeFromLeft (30.0f).withSizeKeepingCentre (30.0f, 16.0f), it.param->value01() > 0.5f, look);
                }
                else
                {
                    const auto v = it.param->text();
                    drawText (g, v, b.removeFromLeft (textWidth (vf, v) + 1.0f), vf, T.text, Justification::centredLeft);
                    b.removeFromLeft (6.0f);
                    g.setColour (T.muted);
                    strokeRound (g, chevronDown (b.removeFromLeft (10.0f).withSizeKeepingCentre (10.0f, 10.0f)), 1.6f);
                }
            }

            if (hintKey.isNotEmpty())
                drawText (g, tr (hintKey), { hintX, 0.0f, meterX() - hintX - 12.0f, (float) getHeight() }, font (12.0f), T.muted,
                          Justification::centredLeft);

            // Pegel In/Out: zwei Balken 44 x 3 mit 3 px Abstand, In = faint, Out = Akzent
            for (int i = 0; i < 2; ++i)
            {
                const auto track = Rectangle<float> (meterX(), (float) getHeight() * 0.5f - 4.5f + (float) i * 6.0f, 44.0f, 3.0f);
                g.setColour (T.track);
                g.fillRoundedRectangle (track, 1.5f);
                const float level = jlimit (0.0f, 1.0f, ((i == 0 ? inDb : outDb) + 60.0f) / 60.0f);
                if (level > 0.0f)
                {
                    g.setColour (i == 0 ? T.faint : look.acc());
                    g.fillRoundedRectangle (track.withWidth (jmax (2.0f, 44.0f * level)), 1.5f);
                }
            }
        }

        float meterX() const   { return (float) getWidth() - 10.0f - 44.0f; }

        Item* itemAt (Point<float> p)
        {
            for (auto& it : items)
                if (it.box.contains (p))
                    return &it;
            return nullptr;
        }

        void mouseMove (const MouseEvent&) override  { repaint(); }
        void mouseExit (const MouseEvent&) override  { repaint(); }

        void mouseDown (const MouseEvent& e) override
        {
            dragItem = itemAt (e.position);
            if (dragItem != nullptr && dragItem->param->numChoices() == 0)
            {
                dragStart = dragItem->param->value01();
                dragItem->param->begin();
            }
        }

        void mouseDrag (const MouseEvent& e) override
        {
            if (dragItem != nullptr && dragItem->param->numChoices() == 0)
                dragItem->param->set01 (dragStart + interact::dragDelta ((float) -e.getDistanceFromDragStartY(),
                                                                         1.0f / interact::dragPerPixel, e.mods.isShiftDown()));
        }

        void mouseUp (const MouseEvent& e) override
        {
            if (dragItem == nullptr)
                return;
            auto& p = *dragItem->param;
            if (p.numChoices() == 0)
                p.end();
            else if (e.mouseWasClicked())
            {
                if (dragItem->def.asSwitch || p.numChoices() == 2 && dynamic_cast<AudioParameterBool*> (p.get()) != nullptr)
                    p.setOnce01 (p.value01() > 0.5f ? 0.0f : 1.0f);
                else
                {
                    menuTarget.setBounds (dragItem->box.toNearestInt());
                    showChoiceList (menuTarget, p);
                }
            }
            dragItem = nullptr;
            repaint();
        }

        void mouseDoubleClick (const MouseEvent& e) override
        {
            if (auto* it = itemAt (e.position); it != nullptr && it->param->numChoices() == 0)
                it->param->reset();
        }

        String getTooltip() override
        {
            if (auto* it = itemAt (getMouseXYRelative().toFloat()))
                return it->param->name();
            return {};
        }

        Editor& editor;
        std::vector<Item> items;
        Item* dragItem = nullptr;
        float dragStart = 0.0f, hintX = 10.0f;
        String hintKey;
        float inDb = -100.0f, outDb = -100.0f;
        Component menuTarget;
    };

    class Editor::Root : public Component, public LookHolder
    {
    public:
        explicit Root (Editor& e) : editor (e), header (e), footer (e)
        {
            setSize (designW, designH);
            addAndMakeVisible (content);
            addAndMakeVisible (header);
            addAndMakeVisible (footer);
            footer.addChildComponent (footer.menuTarget);
            content.setBounds (0, contentY, designW, contentH);
            header.setBounds (0, 0, designW, headH);
            footer.setBounds (0, designH - footH, designW, footH);
        }

        void paint (Graphics& g) override
        {
            const auto& T = look.tokens();
            const auto acc = Look::make (look.dark, look.accent).acc();
            const auto b = getLocalBounds().toFloat();
            g.setGradientFill (ColourGradient::vertical (T.bgTop, 0.0f, T.bgBottom, b.getHeight()));
            g.fillRect (b);

            // Schimmer: radialer Verlauf 90 % x 70 % bei 50 % / -10 %, Akzent 16 % (hell 12 %) bis 60 %
            {
                const float rx = 0.9f * b.getWidth(), ry = 0.7f * b.getHeight();
                const Point<float> c (b.getCentreX(), -0.1f * b.getHeight());
                Graphics::ScopedSaveState s (g);
                g.addTransform (AffineTransform::scale (1.0f, ry / rx, c.x, c.y));
                ColourGradient glow (acc.withAlpha (look.dark ? 0.16f : 0.12f), c, acc.withAlpha (0.0f), c.translated (rx, 0.0f), true);
                glow.addColour (0.6, acc.withAlpha (0.0f));
                g.setGradientFill (glow);
                g.fillRect (Rectangle<float> (c.x - rx, c.y - rx, 2.0f * rx, 2.0f * rx));
            }

            // Leuchtschiene 2 px: transparent -> Akzent (30 %) -> Akzent (70 %) -> transparent, Deckkraft 0,9
            ColourGradient rail (acc.withAlpha (0.0f), 0.0f, 0.0f, acc.withAlpha (0.0f), b.getWidth(), 0.0f, false);
            rail.addColour (0.3, acc.withAlpha (0.9f));
            rail.addColour (0.7, acc.withAlpha (0.9f));
            g.setGradientFill (rail);
            g.fillRect (0.0f, 0.0f, b.getWidth(), 2.0f);

            // Linien: Kopf unten, Fuß oben; Fuß-Hintergrund
            g.setColour (T.line);
            g.fillRect (0.0f, (float) headH, b.getWidth(), 1.0f);
            g.setColour (T.footBg);
            g.fillRect (0.0f, (float) (designH - footH), b.getWidth(), (float) footH);
            g.setColour (T.line);
            g.fillRect (0.0f, (float) (designH - footH - 1), b.getWidth(), 1.0f);
        }

        Editor& editor;
        Content content;
        Header header;
        Footer footer;
    };

    //==============================================================================
    Editor::Editor (pb::Processor& p, Accent a)
        : AudioProcessorEditor (p), processor (p), accent (a), sessionRef (Session::of (p))
    {
        root = std::make_unique<Root> (*this);
        addAndMakeVisible (*root);
        setLookAndFeel (&lookAndFeel);
        updateLook();
        ds::Theme::get().addChangeListener (this);

        const int saved = (int) p.params.state.getProperty ("proEditorWidth", designW);
        setResizable (true, true);
        setResizeLimits (minW, minW * designH / designW, maxW, maxW * designH / designW);
        if (auto* c = getConstrainer())
            c->setFixedAspectRatio ((double) designW / (double) designH);
        const int w = jlimit (minW, maxW, saved);
        setSize (w, w * designH / designW);
        timerCallback();
        startTimerHz (30);

        // Tastatur (Strg+S): Klicks irgendwo im Editor holen den Fokus hierher, Tasten aus Kindern steigen auf
        setWantsKeyboardFocus (true);
    }

    bool Editor::keyPressed (const KeyPress& key)
    {
        // In der FH Kette steckt der Editor in einem anderen: dort speichert die Kette ihr eigenes Preset
        if (isSaveShortcut (key) && findParentComponentOfClass<AudioProcessorEditor>() == nullptr)
        {
            savePreset();
            return true;
        }
        return false;
    }

    void Editor::savePreset()   { root->header.presets.save(); }

    Editor::~Editor()
    {
        stopTimer();
        ds::Theme::get().removeChangeListener (this);
        root = nullptr;
        setLookAndFeel (nullptr);
    }

    Component& Editor::content()                 { return root->content; }
    const Look& Editor::look() const             { return root->look; }

    void Editor::setHintKey (const String& key)
    {
        root->footer.hintKey = key;
        root->footer.repaint();
    }

    void Editor::setFooterItems (std::vector<FooterItem> items)   { root->footer.setItems (std::move (items)); }

    void Editor::resized()
    {
        const float s = getScale();
        root->setTransform (AffineTransform::scale (s));
        root->setBounds (0, 0, designW, designH);
        lookAndFeel.setLook (root->look, s);
        if (getWidth() >= minW)
            processor.params.state.setProperty ("proEditorWidth", getWidth(), nullptr);
    }

    void Editor::paint (Graphics& g)
    {
        g.fillAll (root->look.tokens().bgBottom);
    }

    void Editor::updateLook()
    {
        bool bypassed = false;
        if (auto* b = processor.getBypassParameter())
            bypassed = b->getValue() > 0.5f;
        const bool dark = ds::isDark();
        root->look = Look::make (dark, accent, false);
        root->content.look = Look::make (dark, accent, bypassed);
        root->content.setAlpha (bypassed ? 0.4f : 1.0f);
        root->header.contentBypassed = bypassed;
        lookAndFeel.setLook (root->look, getScale());
    }

    void Editor::changeListenerCallback (ChangeBroadcaster*)
    {
        updateLook();
        lookChanged();
        root->repaint();
    }

    void Editor::languageChanged()
    {
        applyLanguage (*root);
        layoutContent();
        root->repaint();
    }

    void Editor::timerCallback()
    {
        // Bypass dimmt den Inhalt
        bool bypassed = false;
        if (auto* b = processor.getBypassParameter())
            bypassed = b->getValue() > 0.5f;
        if (bypassed != root->content.look.bypassed || ds::isDark() != root->look.dark)
        {
            updateLook();
            root->repaint();
        }

        // Latenz
        const auto sr = processor.getProcessingSampleRate();
        const double ms = processor.getLatencySamples() > 0 && sr > 0.0 ? processor.getLatencySamples() * 1000.0 / sr : 0.0;
        const auto text = fmt::latency (ms);
        if (text != root->header.latencyText)
        {
            root->header.latencyText = text;
            root->header.resized();
            root->header.repaint();
        }

        // Pegel In/Out: schneller Anstieg, Abfall ~300 ms
        const auto follow = [] (float& shown, float peak)
        {
            const float db = Decibels::gainToDecibels (peak, -100.0f);
            shown = db >= shown ? db : jmax (db, shown - 60.0f / 9.0f);   // 30 Hz: ~20 dB in 300 ms
        };
        follow (root->footer.inDb, processor.getAndResetInputPeak());
        follow (root->footer.outDb, processor.getAndResetOutputPeak());
        root->footer.repaint (Rectangle<int> (roundToInt (root->footer.meterX()) - 2, 0, 50, footH));

        // Undo/Redo/A-B können sich durch Gesten ändern
        root->header.repaint (root->header.abBox().getUnion (root->header.redoBox()).toNearestInt().expanded (2));

        tick();
    }
}
