#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DesignSystem.h"

/** Rahmen um den normalen Kit-Editor: Seitenwangen links und rechts.
      Holz  (Vintage)    - Nussbaum mit Maserung, lackiert
      Metall (Essentials) - sanft gebürstetes Aluminium, modern und ruhig
      Gold  (Vocal)      - gebürstetes Champagner-Gold
    Alles wird selbst gerechnet (Rauschen), kein fremdes Bild. Ein Kit-Plugin wählt den Rahmen in seiner CMakeLists.txt
    mit pb_add_plugin(... FRAME wood|metal|gold); ohne FRAME bleibt der Editor wie bisher.
    Eigenständige Plugins (z.B. die Vocal-Plugins) kopieren diese Datei und geben in createEditor()
    new pb::frame::Framed<MeinEditor> (*this, pb::frame::Kind::gold) zurück. Die Datei braucht nur JUCE und das Designsystem. */
namespace pb::frame
{
    enum class Kind { none = 0, wood = 1, metal = 2, gold = 3 };

    inline float hash (int x, int y, int seed)
    {
        uint32_t h = (uint32_t) x * 374761393u + (uint32_t) y * 668265263u + (uint32_t) seed * 2246822519u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return (float) ((h ^ (h >> 16)) & 0xffffff) / (float) 0xffffff;
    }

    inline float smooth (float t) { return t * t * (3.0f - 2.0f * t); }

    /** Wertrauschen 0..1 */
    inline float noise (float x, float y, int seed)
    {
        const int xi = (int) std::floor (x), yi = (int) std::floor (y);
        const float fx = smooth (x - (float) xi), fy = smooth (y - (float) yi);
        const float a = hash (xi, yi, seed), b = hash (xi + 1, yi, seed);
        const float c = hash (xi, yi + 1, seed), d = hash (xi + 1, yi + 1, seed);
        return juce::jmap (fy, juce::jmap (fx, a, b), juce::jmap (fx, c, d));
    }

    inline float fbm (float x, float y, int seed)
    {
        float v = 0.0f, amp = 0.5f;
        for (int o = 0; o < 4; ++o, amp *= 0.5f, x *= 2.0f, y *= 2.0f)
            v += amp * noise (x, y, seed + o * 17);
        return v;
    }

    /** Breite einer Wange in Logikpixeln */
    inline int cheekWidth (Kind k) { return k == Kind::wood ? 32 : 14; }

    /** Holzwange (Maserung senkrecht) */
    inline juce::Image renderWood (int w, int h, float scale, bool dark, int seed)
    {
        using namespace juce;
        const int pw = jmax (1, roundToInt ((float) w * scale)), ph = jmax (1, roundToInt ((float) h * scale));
        Image img (Image::ARGB, pw, ph, true);
        Image::BitmapData px (img, Image::BitmapData::writeOnly);

        // Nussbaum: dunkle Jahresringe, helles Frühholz
        const Colour late  = dark ? Colour (0xff2a170c) : Colour (0xff3e2414);
        const Colour early = dark ? Colour (0xff6b4325) : Colour (0xff94603a);

        for (int py = 0; py < ph; ++py)
            for (int pxx = 0; pxx < pw; ++pxx)
            {
                const float x = (float) pxx / scale, y = (float) py / scale;
                const float warp = 9.0f * fbm (x * 0.015f, y * 0.0045f, seed) + 3.0f * std::sin (y * 0.013f + (float) seed);
                const float knotDx = x - (float) w * 0.55f, knotDy = (y - (float) h * 0.62f) * 0.35f;
                const float knot = 9.0f * std::exp (-(knotDx * knotDx + knotDy * knotDy) / 260.0f);
                const float u = x + warp + knot;

                float ring = u * 0.16f + 0.8f * fbm (x * 0.03f, y * 0.004f, seed + 3);
                ring = std::pow (0.5f + 0.5f * std::sin (ring * MathConstants<float>::twoPi), 5.0f);
                ring *= 0.35f + 1.1f * fbm (x * 0.07f, y * 0.003f, seed + 5);
                const float fibre = fbm (x * 0.6f, y * 0.02f, seed + 9);
                const float t = jlimit (0.0f, 1.0f, 0.15f + 0.75f * (1.0f - ring) * 0.85f + 0.12f * (fibre - 0.5f) + 0.45f * (fbm (x * 0.012f, y * 0.0025f, seed + 7) - 0.5f));

                // Lack-Glanz: Wange leicht gewölbt, Licht von oben links
                const float across = (x / (float) w) * 2.0f - 1.0f;
                const float bulge = 1.0f - across * across;
                const float light = 0.82f + 0.22f * bulge - 0.10f * (y / (float) h);

                auto c = early.interpolatedWith (late, 1.0f - t);
                c = Colour::fromFloatRGBA (jmin (1.0f, c.getFloatRed() * light), jmin (1.0f, c.getFloatGreen() * light),
                                           jmin (1.0f, c.getFloatBlue() * light), 1.0f);
                px.setPixelColour (pxx, py, c);
            }
        return img;
    }

    /** Gebürstetes Metall (senkrecht gebürstet), sanft gewölbt. Für Metall und Gold. */
    inline juce::Image renderBrushed (int w, int h, float scale, juce::Colour hi, juce::Colour lo, float grain, int seed,
                                      float sheenAmount = 0.18f)
    {
        using namespace juce;
        const int pw = jmax (1, roundToInt ((float) w * scale)), ph = jmax (1, roundToInt ((float) h * scale));
        Image img (Image::ARGB, pw, ph, true);
        Image::BitmapData px (img, Image::BitmapData::writeOnly);

        for (int py = 0; py < ph; ++py)
            for (int pxx = 0; pxx < pw; ++pxx)
            {
                const float x = (float) pxx / scale, y = (float) py / scale;
                // Wölbung: Mitte etwas heller, Ränder weich abfallend
                const float across = (x / (float) w) * 2.0f - 1.0f;
                const float bulge = 1.0f - across * across;
                // Bürstspuren: fein quer, sehr lang längs
                const float streak = fbm (x * 1.6f, y * 0.012f, seed) - 0.5f;
                const float cloud = fbm (x * 0.05f, y * 0.004f, seed + 11) - 0.5f;
                float t = 0.30f + 0.62f * bulge - 0.18f * (y / (float) h) + grain * streak + 0.10f * cloud;
                // weicher Glanzstreifen links der Mitte
                const float sheen = std::exp (-std::pow ((across + 0.25f) / 0.22f, 2.0f));
                t += sheenAmount * sheen;
                t = jlimit (0.0f, 1.0f, t);
                px.setPixelColour (pxx, py, lo.interpolatedWith (hi, t));
            }
        return img;
    }

    inline juce::Image render (Kind k, int w, int h, float scale, bool dark, int seed)
    {
        using juce::Colour;
        switch (k)
        {
            case Kind::wood:  return renderWood (w, h, scale, dark, seed);
            case Kind::gold:  return dark ? renderBrushed (w, h, scale, Colour (0xffb8954a), Colour (0xff5a4520), 0.20f, seed)
                                          : renderBrushed (w, h, scale, Colour (0xffb08d4c), Colour (0xff2b2210), 0.10f, seed, 0.42f);
            case Kind::metal:
            case Kind::none:
            default:          return dark ? renderBrushed (w, h, scale, Colour (0xff8a8f97), Colour (0xff383b40), 0.16f, seed)
                                          : renderBrushed (w, h, scale, Colour (0xff5a5e65), Colour (0xff1c1e22), 0.10f, seed);
        }
    }

    /** Editor mit Seitenwangen um einen beliebigen Editor Inner (Konstruktor Inner (Prozessor&), feste Größe) */
    template <class Inner>
    class Framed : public juce::AudioProcessorEditor,
                   private juce::ChangeListener,
                   private juce::ComponentListener
    {
    public:
        template <class Proc>
        Framed (Proc& p, Kind k) : AudioProcessorEditor (p), kind (k), cheekW (cheekWidth (k)), inner (p)
        {
            addAndMakeVisible (inner);
            inner.addComponentListener (this);
            setSize (inner.getWidth() + 2 * cheekW, inner.getHeight());
            ds::Theme::get().addChangeListener (this);
        }

        ~Framed() override
        {
            inner.removeComponentListener (this);
            ds::Theme::get().removeChangeListener (this);
        }

        void resized() override { inner.setBounds (cheekW, 0, getWidth() - 2 * cheekW, getHeight()); }

        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            // Metall und Gold sehen in Hell und Dunkel gleich aus (Wunsch 05.12.); nur Holz folgt dem Modus
            const bool dark = (kind == Kind::metal || kind == Kind::gold) ? false : ds::isDark();
            const float scale = (float) g.getInternalContext().getPhysicalPixelScaleFactor();
            if (cache[0].isNull() || cacheDark != dark || cacheScale != scale || cacheH != getHeight())
            {
                cacheDark = dark; cacheScale = scale; cacheH = getHeight();
                cache[0] = render (kind, cheekW, getHeight(), scale, dark, 11);
                cache[1] = render (kind, cheekW, getHeight(), scale, dark, 29);
            }

            const bool isWood = kind == Kind::wood;
            const float radius = isWood ? 5.0f : 5.0f;
            g.fillAll (isWood ? Colour (0xff1a0f08) : (dark ? Colour (0xff17181b) : Colour (0xff8d9198)));
            for (int side = 0; side < 2; ++side)
            {
                const auto r = Rectangle<float> (side == 0 ? 0.0f : (float) (getWidth() - cheekW), 0.0f, (float) cheekW, (float) getHeight());
                Path p;
                // außen gerundet, innen gerade an der Platte
                p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), radius, radius,
                                       side == 0, side == 1, side == 0, side == 1);
                g.saveState();
                g.reduceClipRegion (p);
                g.drawImage (cache[side], r, RectanglePlacement::stretchToFit);

                const float outerX = side == 0 ? r.getX() : r.getRight() - (isWood ? 2.0f : 1.0f);
                const float innerX = side == 0 ? r.getRight() - (isWood ? 2.0f : 1.0f) : r.getX();
                if (isWood)
                {
                    // gefaste Außenkante (Licht), dunkle Fuge innen, Stirnholz oben/unten dunkler
                    g.setColour (Colours::white.withAlpha (dark ? 0.10f : 0.18f));
                    g.fillRect (Rectangle<float> (outerX, 0.0f, 2.0f, r.getHeight()));
                    g.setColour (Colours::black.withAlpha (0.45f));
                    g.fillRect (Rectangle<float> (innerX, 0.0f, 2.0f, r.getHeight()));
                    g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.0f), 0.0f, 10.0f,
                                                       Colours::black.withAlpha (0.25f), 0.0f, 0.0f, false));
                    g.fillRect (r.withHeight (10.0f));
                    g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.0f), 0.0f, r.getBottom() - 10.0f,
                                                       Colours::black.withAlpha (0.3f), 0.0f, r.getBottom(), false));
                    g.fillRect (r.withTop (r.getBottom() - 10.0f));
                }
                else
                {
                    // Metall: feine helle Fase außen, zarte Fuge innen, weiche Enden oben/unten
                    g.setColour (Colours::white.withAlpha (dark ? 0.16f : 0.55f));
                    g.fillRect (Rectangle<float> (outerX, 0.0f, 1.0f, r.getHeight()));
                    g.setColour (Colours::black.withAlpha (dark ? 0.60f : 0.38f));
                    g.fillRect (Rectangle<float> (innerX, 0.0f, 1.0f, r.getHeight()));
                    g.setGradientFill (ColourGradient (Colours::white.withAlpha (dark ? 0.10f : 0.35f), 0.0f, 0.0f,
                                                       Colours::white.withAlpha (0.0f), 0.0f, 8.0f, false));
                    g.fillRect (r.withHeight (8.0f));
                    g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.0f), 0.0f, r.getBottom() - 8.0f,
                                                       Colours::black.withAlpha (dark ? 0.30f : 0.14f), 0.0f, r.getBottom(), false));
                    g.fillRect (r.withTop (r.getBottom() - 8.0f));
                }
                g.restoreState();
            }
        }

        void paintOverChildren (juce::Graphics& g) override
        {
            using namespace juce;
            // Schatten der Wangen auf die Platte; beim Metall zarter
            const float h = (float) getHeight(), s = kind == Kind::wood ? 7.0f : 5.0f;
            const float a = kind == Kind::wood ? 0.28f : (ds::isDark() ? 0.22f : 0.10f);
            const float l = (float) cheekW, rr = (float) (getWidth() - cheekW);
            g.setGradientFill (ColourGradient (Colours::black.withAlpha (a), l, 0.0f, Colours::transparentBlack, l + s, 0.0f, false));
            g.fillRect (Rectangle<float> (l, 0.0f, s, h));
            g.setGradientFill (ColourGradient (Colours::black.withAlpha (a), rr, 0.0f, Colours::transparentBlack, rr - s, 0.0f, false));
            g.fillRect (Rectangle<float> (rr - s, 0.0f, s, h));
        }

    private:
        void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint(); }

        // Der Kit-Editor ändert seine Größe selbst (z.B. Reglerzeilen); der Rahmen wächst mit
        void componentMovedOrResized (juce::Component& c, bool, bool wasResized) override
        {
            if (! wasResized || &c != &inner) return;
            const int w = inner.getWidth() + 2 * cheekW, h = inner.getHeight();
            if (w != getWidth() || h != getHeight()) setSize (w, h);
        }

        Kind kind;
        int cheekW;
        Inner inner;
        juce::Image cache[2];
        bool cacheDark = false;
        float cacheScale = 0.0f;
        int cacheH = 0;
    };
}
