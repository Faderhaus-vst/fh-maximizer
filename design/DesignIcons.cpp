// Outline-Icons des Designsystems (20 x 20, Strich 1,5 px). Eigene Datei, damit Produkte mit eigener
// Schrift und Farbe (Microwave, ShuffleFX) die Icons ohne den Rest des Designsystems nutzen können.

#include "DesignSystem.h"

using namespace juce;

namespace ds
{

void drawIcon (Graphics& g, Icon icon, Rectangle<float> area, Colour colour)
{
    const float size = jmin (area.getWidth(), area.getHeight());
    const float scale = size / iconGrid;
    const auto origin = area.getCentre() - Point<float> (size * 0.5f, size * 0.5f);

    Path p;          // Linien
    Path filled;     // kleine Punkte (i-Punkt, Ausrufezeichen)
    const float pi = MathConstants<float>::pi;

    auto line = [&p] (float x1, float y1, float x2, float y2) { p.startNewSubPath (x1, y1); p.lineTo (x2, y2); };
    auto poly = [&p] (std::initializer_list<Point<float>> pts)
    {
        bool first = true;
        for (auto pt : pts)
        {
            if (first) p.startNewSubPath (pt); else p.lineTo (pt);
            first = false;
        }
    };

    switch (icon)
    {
        case Icon::plus:         line (10, 4, 10, 16); line (4, 10, 16, 10); break;
        case Icon::close:        line (5, 5, 15, 15); line (15, 5, 5, 15); break;
        case Icon::check:        poly ({ { 4.5f, 10.5f }, { 8.5f, 14.5f }, { 15.5f, 5.5f } }); break;
        case Icon::chevronDown:  poly ({ { 5, 8 }, { 10, 13 }, { 15, 8 } }); break;
        case Icon::chevronUp:    poly ({ { 5, 12 }, { 10, 7 }, { 15, 12 } }); break;
        case Icon::chevronLeft:  poly ({ { 12, 5 }, { 7, 10 }, { 12, 15 } }); break;
        case Icon::chevronRight: poly ({ { 8, 5 }, { 13, 10 }, { 8, 15 } }); break;

        case Icon::power:
            p.addCentredArc (10, 10.5f, 6.5f, 6.5f, 0, pi * 0.22f, pi * 1.78f, true);
            line (10, 2.5f, 10, 9.5f);
            break;

        case Icon::save:
            p.addRoundedRectangle (3.5f, 3.5f, 13, 13, 2);
            poly ({ { 6.5f, 3.5f }, { 6.5f, 7.5f }, { 13.5f, 7.5f }, { 13.5f, 3.5f } });
            p.addRoundedRectangle (6.5f, 11, 7, 5.5f, 1);
            break;

        case Icon::settings:   // drei Schieberegler
        {
            const float ys[] = { 5.5f, 10, 14.5f }, xs[] = { 7, 13, 9 };
            for (int i = 0; i < 3; ++i)
            {
                line (3, ys[i], xs[i] - 2, ys[i]);
                line (xs[i] + 2, ys[i], 17, ys[i]);
                p.addEllipse (xs[i] - 2, ys[i] - 2, 4, 4);
            }
            break;
        }

        case Icon::headphones:
            p.addCentredArc (10, 11, 6.5f, 6.5f, 0, -pi * 0.5f, pi * 0.5f, true);
            p.addRoundedRectangle (3.5f, 11, 3.5f, 5.5f, 1.5f);
            p.addRoundedRectangle (13, 11, 3.5f, 5.5f, 1.5f);
            break;

        case Icon::window:
            p.addRoundedRectangle (3, 4, 14, 12, 2);
            line (3, 7.5f, 17, 7.5f);
            break;

        case Icon::refresh:
            p.addCentredArc (10, 10, 6, 6, 0, pi * 0.35f, pi * 2.0f, true);
            poly ({ { 6.5f, 3 }, { 10, 4 }, { 8.5f, 7.2f } });
            break;

        case Icon::download:
            line (10, 3.5f, 10, 12.5f);
            poly ({ { 6, 9 }, { 10, 13 }, { 14, 9 } });
            poly ({ { 4, 13 }, { 4, 16.5f }, { 16, 16.5f }, { 16, 13 } });
            break;

        case Icon::folder:
            poly ({ { 3, 5 }, { 8.5f, 5 }, { 10, 7.5f }, { 17, 7.5f }, { 17, 15.5f }, { 3, 15.5f } });
            p.closeSubPath();
            break;

        case Icon::play:
            poly ({ { 6.5f, 4.5f }, { 15.5f, 10 }, { 6.5f, 15.5f } });
            p.closeSubPath();
            break;

        case Icon::trash:
            line (4, 6, 16, 6);
            poly ({ { 8, 6 }, { 8, 4 }, { 12, 4 }, { 12, 6 } });
            poly ({ { 5.5f, 6 }, { 6.5f, 16.5f }, { 13.5f, 16.5f }, { 14.5f, 6 } });
            break;

        case Icon::info:
            p.addEllipse (3, 3, 14, 14);
            line (10, 9, 10, 14);
            filled.addEllipse (9.1f, 5.6f, 1.8f, 1.8f);
            break;

        case Icon::alert:
            poly ({ { 10, 3.5f }, { 17.5f, 16.5f }, { 2.5f, 16.5f } });
            p.closeSubPath();
            line (10, 8, 10, 11.5f);
            filled.addEllipse (9.1f, 13.2f, 1.8f, 1.8f);
            break;

        case Icon::speaker:
        case Icon::speakerMute:
            poly ({ { 3.5f, 8 }, { 6.5f, 8 }, { 10.5f, 4.5f }, { 10.5f, 15.5f }, { 6.5f, 12 }, { 3.5f, 12 } });
            p.closeSubPath();

            if (icon == Icon::speaker)
            {
                p.addCentredArc (10.5f, 10, 3, 3, 0, pi * 0.25f, pi * 0.75f, true);
                p.addCentredArc (10.5f, 10, 6, 6, 0, pi * 0.25f, pi * 0.75f, true);
            }
            else
            {
                line (13, 8, 17, 12);
                line (17, 8, 13, 12);
            }
            break;

        case Icon::menu:     line (4, 6, 16, 6); line (4, 10, 16, 10); line (4, 14, 16, 14); break;

        case Icon::more:     // drei Punkte (als kleine Kreise im Outline-Stil)
            p.addEllipse (3.25f, 8.75f, 2.5f, 2.5f);
            p.addEllipse (8.75f, 8.75f, 2.5f, 2.5f);
            p.addEllipse (14.25f, 8.75f, 2.5f, 2.5f);
            break;

        case Icon::external:
            poly ({ { 9, 4.5f }, { 4.5f, 4.5f }, { 4.5f, 15.5f }, { 15.5f, 15.5f }, { 15.5f, 11 } });
            poly ({ { 11.5f, 4 }, { 16, 4 }, { 16, 8.5f } });
            line (16, 4, 9.5f, 10.5f);
            break;

        case Icon::learn:   // Spektrum / Welle
            poly ({ { 2.5f, 10 }, { 5, 10 }, { 7, 4.5f }, { 9.5f, 15.5f }, { 11.5f, 6.5f }, { 13.5f, 13 }, { 15, 10 }, { 17.5f, 10 } });
            break;

        case Icon::link:
            p.addRoundedRectangle (2.5f, 7, 9, 6, 3);
            p.addRoundedRectangle (8.5f, 7, 9, 6, 3);
            break;

        case Icon::search:
            p.addEllipse (3.5f, 3.5f, 10, 10);
            line (12, 12, 16.5f, 16.5f);
            break;

        case Icon::bell:
            p.startNewSubPath (4.5f, 14.5f);
            p.lineTo (15.5f, 14.5f);
            p.quadraticTo (14, 13, 14, 10.5f);
            p.lineTo (14, 8.5f);
            p.cubicTo (14, 6, 12.2f, 4, 10, 4);
            p.cubicTo (7.8f, 4, 6, 6, 6, 8.5f);
            p.lineTo (6, 10.5f);
            p.quadraticTo (6, 13, 4.5f, 14.5f);
            p.closeSubPath();
            p.addCentredArc (10, 15.5f, 2, 2, 0, pi * 0.5f, pi * 1.5f, true);
            break;

        case Icon::help:
            p.addEllipse (3, 3, 14, 14);
            p.addCentredArc (10, 8.2f, 2.3f, 2.3f, 0, -pi * 0.5f, pi * 0.6f, true);
            p.lineTo (10, 11.5f);
            filled.addEllipse (9.1f, 13.2f, 1.8f, 1.8f);
            break;

        case Icon::home:
            poly ({ { 3, 9.5f }, { 10, 3.5f }, { 17, 9.5f } });
            poly ({ { 5, 8 }, { 5, 16.5f }, { 15, 16.5f }, { 15, 8 } });
            poly ({ { 8.5f, 16.5f }, { 8.5f, 12 }, { 11.5f, 12 }, { 11.5f, 16.5f } });
            break;

        case Icon::grid:
            p.addRoundedRectangle (3.5f, 3.5f, 5, 5, 1.2f);
            p.addRoundedRectangle (11.5f, 3.5f, 5, 5, 1.2f);
            p.addRoundedRectangle (3.5f, 11.5f, 5, 5, 1.2f);
            p.addRoundedRectangle (11.5f, 11.5f, 5, 5, 1.2f);
            break;

        case Icon::layers:
            poly ({ { 10, 3.5f }, { 17, 7.5f }, { 10, 11.5f }, { 3, 7.5f } });
            p.closeSubPath();
            poly ({ { 3, 11 }, { 10, 15 }, { 17, 11 } });
            break;

        case Icon::music:
            poly ({ { 8, 14.5f }, { 8, 4.5f }, { 16, 3 }, { 16, 13 } });
            p.addEllipse (3.5f, 12.5f, 4.5f, 4);
            p.addEllipse (11.5f, 11, 4.5f, 4);
            break;

        case Icon::star:
        {
            Path star;
            for (int k = 0; k < 10; ++k)
            {
                const float a = pi * (float) k / 5.0f - pi * 0.5f;
                const float rr = (k % 2 == 0) ? 7.5f : 3.2f;
                const Point<float> pt (10.0f + rr * std::cos (a), 10.5f + rr * std::sin (a));
                if (k == 0) star.startNewSubPath (pt); else star.lineTo (pt);
            }
            star.closeSubPath();
            p.addPath (star);
            break;
        }

        case Icon::filter:
            line (3.5f, 6, 16.5f, 6);
            line (5.5f, 10, 14.5f, 10);
            line (8, 14, 12, 14);
            break;
    }

    const auto transform = AffineTransform::scale (scale).translated (origin);
    g.setColour (colour);
    g.strokePath (p, PathStrokeType (iconStroke * scale, PathStrokeType::curved, PathStrokeType::rounded), transform);

    if (! filled.isEmpty())
        g.fillPath (filled, transform);
}

}
