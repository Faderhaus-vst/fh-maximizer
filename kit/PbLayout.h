#pragma once

// PB Kit: Bausteine für eigene Layouts (Schema Alu v2, 7b/7c/7e.1) - für die großen Plugins mit frei gesetzter Fläche,
// Seitenleisten, Abschnitten und Meter-Panels. Ersetzt die plugin-lokalen Helfer BigUi.h (Große A), AluLayout.h
// (Große B), AluParamControl (Vocal) und die Meter-Panels aus Limiter/Clipper. Header-only, nur Kit + Designsystem.
//
//   pb::Plate          durchsichtige Fläche unter dem Kopf (Kit-Editor ohne Reglerzeile: getEditorParameters() = {},
//                      createDisplay() liefert die Plate). Layout in Editor-Koordinaten wie im Mockup (ed(), place()),
//                      zeichnet Nähte, Abschnittstitel, Gruppen-Mulden; Sprachwechsel und Aktiv-Zustand der eigenen
//                      ParamControls (Processor::isControlActive) passieren von selbst.
//   Plate::row()       Reglerzeile wie im Mockup (ROW): Spalten, Nähte, Mini-Paare, Tasten-Stapel, Textknöpfe.
//   pb::Flow           Spalten nebeneinander (Breite + Platzierung), für Abschnitte mit Titeln (Plate::sections).
//   pb::ChoiceBinding  bindet ds::AluStepper / AluKeypad / AluSwitch / AluRastKnob an einen Auswahl-, Bool- oder
//                      gerasterten Float-Parameter (Texte übersetzt, Sprachwechsel, umbinden).
//   pb::Bound<T>       Auswahl-Bauteil mit eingebauter Bindung, z.B. pb::Bound<ds::AluStepper> (state, "mode").
//   pb::SideRow        Zeile einer Seitenleiste (28 px): Name links 92 px, rechts Stepper, Mini-Slider + Wert, Taste.
//   pb::LabeledChoice  Auswahl mit Label darüber (Stepper oder Segment-Reihe).
//   pb::FlatKey        flache LED-Taste an einen Bool-Parameter; pb::UiKey ohne Parameter; pb::TextKey Textknopf.
//   pb::KeyCell        kleine Taste mit Label darüber als Spalte einer Reihe kleiner Regler (7e.1).
//   pb::spot::…        MiniSpot, ChoiceSpot, drawSegmentKey, keyTexts, layoutRow, placeBelowHead (früher lokale AluSpot.h).
//   Gemeinsame Anzeigen: kit/PbDisplays.h (pb::HistoryDisplay, pb::ResponseDisplay).
//   pb::themeOf, pb::pluginColourOf, pb::setParameterGesture   Helfer für eigene Panels.
//   pb::MeterPanel     Meter-Panel IN/OUT (LED-Ketten mit Peak-Hold und Skala, 96 px) als Mulde (§6.11).
//   pb::VuPanel        VU-Meter mit Messwert-Zufuhr (GR oder Ausgang) für Vintage Comp/Limiter, Tape.

#include "PbPlugin.h"
#include <functional>
#include <memory>
#include <vector>

namespace pb
{
    namespace layout_detail
    {
        inline ds::AluLookAndFeel* aluOf (const juce::Component& c) { return dynamic_cast<ds::AluLookAndFeel*> (&c.getLookAndFeel()); }
        inline const ds::AluTheme& themeOf (const juce::Component& c)
        {
            auto* l = aluOf (c);
            return l != nullptr ? l->theme() : ds::AluTheme::get (ds::isDark());
        }
        inline juce::Colour pcOf (const juce::Component& c)
        {
            auto* l = aluOf (c);
            return l != nullptr ? l->getPluginColour() : ds::AluTheme::aluIndigo();
        }
        inline void gesture (juce::RangedAudioParameter& p, float normalised)
        {
            p.beginChangeGesture();
            p.setValueNotifyingHost (normalised);
            p.endChangeGesture();
        }

        /** Breite eines Schlüssels in Großbuchstaben, die breitere der beiden Sprachen (Layout springt beim
            Sprachwechsel nicht). Unbekannte Schlüssel zählen wörtlich. */
        inline float widestText (const juce::Font& f, const juce::String& key)
        {
            float w = 0.0f;
            for (auto l : { Language::english, Language::german })
            {
                auto text = i18n::lookup (key, l);
                if (text.isEmpty()) text = key;
                w = juce::jmax (w, juce::GlyphArrangement::getStringWidth (f, ds::alu::upper (text)));
            }
            return w;
        }

        /** Schlüssel des Parameternamens (pb::Translated speichert den Schlüssel in name). */
        inline juce::String nameKeyOf (const juce::RangedAudioParameter* p)
        {
            return p != nullptr ? p->name : juce::String();
        }

        inline juce::String idOf (const juce::RangedAudioParameter* p)
        {
            return p != nullptr ? p->getParameterID() : juce::String();
        }
    }

    /** Öffentliche Helfer für eigene Panels: Theme und Plugin-Farbe des Alu-LookAndFeel einer Komponente,
        Parameter als ganze Geste setzen (normalisiert 0..1). */
    inline const ds::AluTheme& themeOf (const juce::Component& c)            { return layout_detail::themeOf (c); }
    inline juce::Colour pluginColourOf (const juce::Component& c)            { return layout_detail::pcOf (c); }
    inline void setParameterGesture (juce::RangedAudioParameter& p, float n) { layout_detail::gesture (p, n); }

    //==============================================================================
    /** Bindet ein Auswahl-Bauteil (ds::AluChoice) an einen Parameter: Auswahl (Index = Option), Bool (zwei Optionen
        aus textKeys) oder Float/Int mit Raster (Index = Schritt ab Untergrenze, Text = Werttext). */
    class ChoiceBinding : private juce::AudioProcessorParameter::Listener,
                          private juce::AsyncUpdater
    {
    public:
        ChoiceBinding (juce::AudioProcessorValueTreeState& s, const juce::String& id, ds::AluChoice& c, juce::StringArray textKeys = {})
            : state (s), choice (c), keys (std::move (textKeys))
        {
            choice.onChange = [this] (int i)
            {
                if (param != nullptr) layout_detail::gesture (*param, param->convertTo0to1 (valueFor (i)));
                if (onUserChange) onUserChange (i);
            };
            bind (id);
        }

        ~ChoiceBinding() override
        {
            cancelPendingUpdate();
            if (param != nullptr) param->removeListener (this);
        }

        /** An einen anderen Parameter binden (z.B. gewähltes Band). */
        void bind (const juce::String& id)
        {
            if (param != nullptr) param->removeListener (this);
            param = state.getParameter (id);
            jassert (param != nullptr);
            if (param == nullptr) return;
            param->addListener (this);
            updateTexts();
        }

        /** Optionstext umformen (z.B. "Band: aus"); danach updateTexts(). */
        std::function<juce::String (int index, const juce::String& text)> format;
        std::function<void (int)> onUserChange;

        void updateTexts()
        {
            if (param == nullptr) return;
            juce::StringArray texts;
            for (auto& k : keys)
                texts.add (tr (k));
            if (texts.isEmpty())
            {
                if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (param))
                    for (auto& k : c->choices)
                        texts.add (tr (k));
                else
                {
                    const auto& r = param->getNormalisableRange();
                    const float step = r.interval > 0.0f ? r.interval : 1.0f;
                    for (float v = r.start; v <= r.end + step * 0.5f; v += step)
                        texts.add (ds::alu::withRealMinus (param->getText (param->convertTo0to1 (v), 40)));
                }
            }
            if (format)
                for (int i = 0; i < texts.size(); ++i)
                    texts.set (i, format (i, texts[i]));
            choice.setOptions (texts);
            handleAsyncUpdate();
        }

        int index() const
        {
            const float v = param->convertFrom0to1 (param->getValue());
            if (dynamic_cast<juce::AudioParameterChoice*> (param) != nullptr || dynamic_cast<juce::AudioParameterBool*> (param) != nullptr)
                return juce::roundToInt (v);
            const auto& r = param->getNormalisableRange();
            return juce::roundToInt ((v - r.start) / (r.interval > 0.0f ? r.interval : 1.0f));
        }

        juce::RangedAudioParameter* getParameter() const { return param; }

    private:
        float valueFor (int i) const
        {
            if (dynamic_cast<juce::AudioParameterChoice*> (param) != nullptr || dynamic_cast<juce::AudioParameterBool*> (param) != nullptr)
                return (float) i;
            const auto& r = param->getNormalisableRange();
            return r.start + (float) i * (r.interval > 0.0f ? r.interval : 1.0f);
        }

        void parameterValueChanged (int, float) override  { triggerAsyncUpdate(); }
        void parameterGestureChanged (int, bool) override {}
        void handleAsyncUpdate() override                 { if (param != nullptr) choice.setSelectedIndex (index()); }

        juce::AudioProcessorValueTreeState& state;
        ds::AluChoice& choice;
        juce::StringArray keys;
        juce::RangedAudioParameter* param = nullptr;
    };

    /** Auswahl-Bauteil mit eingebauter Bindung: pb::Bound<ds::AluStepper> stepper (processor.params, "mode"). */
    template <typename ChoiceComponent>
    class Bound : public ChoiceComponent
    {
    public:
        Bound (juce::AudioProcessorValueTreeState& s, const juce::String& id, juce::StringArray textKeys = {})
            : binding (s, id, *this, std::move (textKeys)) {}
        ChoiceBinding binding;
        void updateTexts()                     { binding.updateTexts(); }
        void bind (const juce::String& id)     { binding.bind (id); }
    };

    //==============================================================================
    /** Flache LED-Taste (7b) an einen Bool-Parameter; Text = Parametername oder Schlüssel. small = 22 px SemiBold
        (Modulkopf, 7e.1); für Tasten in Reglerreihen kleiner Regler ds::alu::setRowKey (24 px Bold) bzw. pb::KeyCell. */
    class FlatKey : public juce::ToggleButton
    {
    public:
        FlatKey (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& textKey = {}, bool small = false)
            : key (textKey), param (s.getParameter (id))
        {
            ds::alu::setFlatKey (*this);
            if (small) ds::alu::setSmall (*this);
            attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, id, *this);
            updateTexts();
        }

        void updateTexts()
        {
            setButtonText (key.isNotEmpty() ? tr (key) : param != nullptr ? param->getName (40) : juce::String());
        }

        int idealWidth() const { return ds::alu::flatKeyWidth (getButtonText(), ds::alu::isSmall (*this)); }

    private:
        juce::String key;
        juce::RangedAudioParameter* param = nullptr;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    };

    /** Flache LED-Taste ohne Parameter (Ansicht, Solo im Editor ...). */
    class UiKey : public juce::ToggleButton
    {
    public:
        explicit UiKey (const juce::String& textKey = {})
        {
            ds::alu::setFlatKey (*this);
            setClickingTogglesState (true);
            if (textKey.isNotEmpty())
                setTextKey (*this, textKey);
        }
        int idealWidth() const { return ds::alu::flatKeyWidth (getButtonText(), ds::alu::isSmall (*this)); }
    };

    /** Erhabener Textknopf wie im Mockup (Lernen, Löschen, + Ziel ...): 11 px Bold, Großbuchstaben. */
    class TextKey : public juce::TextButton
    {
    public:
        explicit TextKey (const juce::String& textKey = {})
        {
            ds::alu::setCapsButton (*this);
            if (textKey.isNotEmpty())
                setTextKey (*this, textKey);
        }
        int idealWidth() const
        {
            return juce::roundToInt (juce::GlyphArrangement::getStringWidth (juce::Font (ds::alu::font (11.0f, ds::Weight::bold, false, 0.06f)),
                                                                             ds::alu::upper (getButtonText()))) + 24;
        }
    };

    //==============================================================================
    /** Zeile einer Seitenleiste (7e.1, 28 px): Name links 92 px (10,5 px Label), rechts Stepper, Mini-Slider mit
        Wertfeld 64 px oder flache LED-Taste (oder ein eigenes Bauteil). */
    class SideRow : public juce::Component
    {
    public:
        enum class Kind { stepper, mini, key, custom };

        SideRow (juce::AudioProcessorValueTreeState& s, const juce::String& id, Kind k, juce::String nameKey = {})
            : kind (k), labelKey (std::move (nameKey))
        {
            param = id.isNotEmpty() ? s.getParameter (id) : nullptr;
            if (kind == Kind::stepper)
            {
                addAndMakeVisible (stepper);
                binding = std::make_unique<ChoiceBinding> (s, id, stepper);
            }
            else if (kind == Kind::mini)
            {
                ds::alu::setMini (slider);
                slider.onValueChange = [this] { repaint(); };
                sliderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
                slider.setDoubleClickReturnValue (true, (double) param->convertFrom0to1 (param->getDefaultValue()));
                slider.setWantsKeyboardFocus (true);
                slider.setMouseClickGrabsKeyboardFocus (false);
                addAndMakeVisible (slider);
            }
            else if (kind == Kind::key)
            {
                ds::alu::setFlatKey (toggle);
                buttonAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, id, toggle);
                addAndMakeVisible (toggle);
            }
            updateTexts();
        }

        void setCustom (juce::Component* c)        { custom = c; if (c != nullptr) addAndMakeVisible (c); resized(); }
        void setKeyTextKey (const juce::String& k) { keyTextKey = k; updateTexts(); }
        /** Name links zur Laufzeit wechseln (Schlüssel), z.B. Spezial-Regler je Raumart. */
        void setLabelKey (const juce::String& k)   { labelKey = k; repaint(); }
        /** Breite des Wertfelds (Mini-Slider), Standard 64 px; lange Werttexte z.B. 84. */
        void setReadoutWidth (int w)               { readoutW = juce::jmax (30, w); resized(); repaint(); }
        /** Gedimmt, aber bedienbar: alles mit 45 %. */
        void setDimmed (bool d)                    { ds::alu::setDimmed (*this, d); repaint(); }

        void updateTexts()
        {
            if (binding != nullptr) binding->updateTexts();
            if (kind == Kind::key)
                toggle.setButtonText (keyTextKey.isNotEmpty() ? tr (keyTextKey) : (param != nullptr ? param->getName (40) : juce::String()));
            resized();
            repaint();
        }

        juce::String caption() const { return labelKey.isNotEmpty() ? tr (labelKey) : (param != nullptr ? param->getName (40) : juce::String()); }
        void setActive (bool a)      { if (isEnabled() != a) { setEnabled (a); repaint(); } }
        /** Parameter-ID (für den Aktiv-Zustand der Plate). */
        juce::String getParameterId() const { return layout_detail::idOf (param); }

        void paint (juce::Graphics& g) override
        {
            const auto& t = layout_detail::themeOf (*this);
            const bool enabled = isEnabled();
            ds::alu::ScopedFade fade (g, ds::alu::isDimmed (*this));
            g.setFont (ds::alu::font (10.5f, ds::Weight::semiBold, false, 0.07f));
            ds::alu::drawEngraved (g, ds::alu::upper (caption()), getLocalBounds().toFloat().withWidth (labelW),
                                   juce::Justification::centredLeft, enabled ? t.textLabel : t.textDisabled, t);
            if (kind == Kind::mini)
                ds::alu::drawReadout (g, readoutArea(), ds::alu::withRealMinus (slider.getTextFromValue (slider.getValue())), t, ! enabled);
        }

        void resized() override
        {
            auto r = getLocalBounds().withTrimmedLeft ((int) labelW + 10);
            switch (kind)
            {
                case Kind::stepper: stepper.setBounds (r.withSizeKeepingCentre (r.getWidth(), ds::aluMetrics::stepperH + 2)); break;
                case Kind::mini:    slider.setBounds (r.withTrimmedRight (readoutW + 8).withSizeKeepingCentre (r.getWidth() - readoutW - 8, ds::aluMetrics::miniTrackH)); break;
                case Kind::key:
                {
                    const int w = ds::alu::flatKeyWidth (toggle.getButtonText());
                    toggle.setBounds (ds::AluLookAndFeel::boundsForRaised (juce::Rectangle<int> (r.getX(), r.getCentreY() - 12, w, 24)));
                    break;
                }
                case Kind::custom:  if (custom != nullptr) custom->setBounds (r); break;
            }
        }

        static constexpr int height = 28;
        static constexpr float labelW = 92.0f;

        ds::AluStepper stepper;
        ds::AluSlider slider;
        juce::ToggleButton toggle;

    private:
        juce::Rectangle<float> readoutArea() const
        {
            return juce::Rectangle<float> ((float) readoutW, (float) ds::aluMetrics::readoutH)
                       .withPosition ((float) (getWidth() - readoutW), ((float) getHeight() - ds::aluMetrics::readoutH) * 0.5f);
        }

        Kind kind;
        int readoutW = 64;
        juce::String labelKey, keyTextKey;
        juce::RangedAudioParameter* param = nullptr;
        juce::Component* custom = nullptr;
        std::unique_ptr<ChoiceBinding> binding;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAttachment;
    };

    //==============================================================================
    /** Auswahl mit Label darüber: Stepper (auch zwei übereinander, Mockup stp2col: Label, 3 px, Stepper 26 px) oder
        Segment-Reihe (2-4 Optionen, Spalte einer Reglerzeile: Label wie die Regler, Reihe 30 px mittig im 70-px-Block).
        Kompakt (Reihen kleiner Regler, 7e.1): Label 9 px, 15 px tiefer das Feld 22 px (Mockup-Maß). */
    class LabeledChoice : public juce::Component
    {
    public:
        enum class Kind { stepper, segments };

        LabeledChoice (juce::AudioProcessorValueTreeState& s, const juce::String& id, float fontPx = 10.0f, int labelHeight = 16,
                       juce::String nameKey = {}, Kind k = Kind::stepper)
            : param (s.getParameter (id)), labelKey (std::move (nameKey)), font (fontPx), captionH (labelHeight), kind (k)
        {
            if (kind == Kind::segments)
            {
                segmentRow.setSegmentRow (true);
                addAndMakeVisible (segmentRow);
                binding = std::make_unique<ChoiceBinding> (s, id, segmentRow);
            }
            else
            {
                addAndMakeVisible (stepper);
                binding = std::make_unique<ChoiceBinding> (s, id, stepper);
            }
        }

        /** Segment-Reihe als Spalte einer Reglerzeile (Label 11 px wie die Regler). */
        static std::unique_ptr<LabeledChoice> segments (juce::AudioProcessorValueTreeState& s, const juce::String& id, juce::String nameKey = {})
        {
            return std::make_unique<LabeledChoice> (s, id, 11.0f, ds::aluMetrics::labelH, std::move (nameKey), Kind::segments);
        }

        void updateTexts()           { binding->updateTexts(); resized(); repaint(); }
        juce::String caption() const { return labelKey.isNotEmpty() ? tr (labelKey) : param->getName (40); }
        void setLabelKey (const juce::String& k) { labelKey = k; repaint(); }
        void setActive (bool a)      { if (isEnabled() != a) { setEnabled (a); repaint(); } }
        void setDimmed (bool d)      { ds::alu::setDimmed (*this, d); repaint(); }

        /** Reihen kleiner Regler (7e.1, Mockup): Label 9 px (14 px hoch), Feld 24 px hoch ab 29 px unter der Oberkante. */
        void setCompact (bool c)
        {
            compact = c;
            if (c) { font = 9.0f; captionH = 14; gap = 12; stepperH = 24; }
            resized();
            repaint();
        }

        /** Parameter-ID (für den Aktiv-Zustand der Plate). */
        juce::String getParameterId() const { return layout_detail::idOf (param); }

        /** Rand links und rechts (nebeneinander stehende Stepper berühren sich sonst). */
        void setInset (int px)       { inset = px; resized(); }

        /** Breite für eine Segment-Reihe nach den Optionstexten (Spalte der Reglerzeile) - die breitere der beiden
            Sprachen, damit die Reihe beim Sprachwechsel nicht springt. */
        int getIdealWidth() const
        {
            if (kind != Kind::segments) return 0;
            const juce::Font f (ds::alu::font (11.0f, ds::Weight::bold, false, 0.06f));
            float w = 0.0f;
            int n = segmentRow.getOptions().size();
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param))
            {
                n = choice->choices.size();
                for (auto& key : choice->choices)
                    w = juce::jmax (w, layout_detail::widestText (f, key));
            }
            else
                for (auto& o : segmentRow.getOptions())
                    w = juce::jmax (w, juce::GlyphArrangement::getStringWidth (f, ds::alu::upper (o)));
            const float label = layout_detail::widestText (juce::Font (ds::alu::captionFont()),
                                                           labelKey.isNotEmpty() ? labelKey : layout_detail::nameKeyOf (param)) + 8.0f;
            return juce::roundToInt (juce::jmax (label, (w + 20.0f + 4.0f) * (float) n + 6.0f) + 8.0f);
        }

        void paint (juce::Graphics& g) override
        {
            const auto& t = layout_detail::themeOf (*this);
            ds::alu::ScopedFade fade (g, ! isEnabled() || ds::alu::isDimmed (*this));
            g.setFont (ds::alu::font (font, ds::Weight::semiBold, false, font < 10.5f ? 0.06f : 0.08f));
            ds::alu::drawEngraved (g, ds::alu::upper (caption()), getLocalBounds().toFloat().withHeight ((float) captionH),
                                   juce::Justification::centred, isEnabled() ? t.textLabel : t.textDisabled, t);
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (inset, 0);
            if (kind == Kind::segments)
            {
                // Reihe 30 px mittig im 70-px-Block unter dem Label (wie die Regler)
                segmentRow.setBounds (r.withTrimmedTop (captionH).withHeight (70).withSizeKeepingCentre (r.getWidth(), 30));
                return;
            }
            // Feld captionH + gap unter der Oberkante (kompakt: 14 + 12 = 26, sichtbares Feld 24 px ab 29 px)
            stepper.setBounds (r.withTrimmedTop (captionH + gap).withHeight (stepperH + 8));
        }

        int stepperH = ds::aluMetrics::stepperH;
        int gap = 3;
        ds::AluStepper stepper;
        ds::AluKeypad segmentRow;

    private:
        juce::RangedAudioParameter* param;
        juce::String labelKey;
        float font;
        int captionH;
        Kind kind;
        bool compact = false;
        int inset = 0;
        std::unique_ptr<ChoiceBinding> binding;
    };

    //==============================================================================
    /** Kleine flache LED-Taste mit Label darüber als Spalte einer Reihe kleiner Regler (7e.1, Bass Control 2):
        Label 9 px, Taste 24 px Bold ab 30 px unter der Oberkante (Mockup-Reihe). Text der Taste z.B. "An"/"Auto"
        (Schlüssel). Leerer nameKey = Taste ohne Label (die Taste sitzt trotzdem auf derselben Linie). */
    class KeyCell : public juce::Component
    {
    public:
        KeyCell (juce::AudioProcessorValueTreeState& s, const juce::String& id, juce::String nameKey = {}, const juce::String& keyTextKey = "kit.on")
            : param (s.getParameter (id)), labelKey (std::move (nameKey)), key (s, id, keyTextKey, true)
        {
            ds::alu::setRowKey (key);
            addAndMakeVisible (key);
        }

        juce::String caption() const { return labelKey.isNotEmpty() ? tr (labelKey) : juce::String(); }
        void updateTexts()           { key.updateTexts(); resized(); repaint(); }
        /** Parameter-ID (für den Aktiv-Zustand der Plate). */
        juce::String getParameterId() const { return layout_detail::idOf (param); }
        void setActive (bool a)      { if (isEnabled() != a) { setEnabled (a); repaint(); } }
        int getIdealWidth() const    { return juce::jmax (ds::alu::flatKeyWidth (key.getButtonText(), true) + 12,
                                                          juce::roundToInt (juce::GlyphArrangement::getStringWidth (juce::Font (ds::alu::font (9.0f, ds::Weight::semiBold, false, 0.06f)),
                                                                                                                  ds::alu::upper (caption()))) + 10); }

        void paint (juce::Graphics& g) override
        {
            const auto& t = layout_detail::themeOf (*this);
            ds::alu::ScopedFade fade (g, ! isEnabled());
            g.setFont (ds::alu::font (9.0f, ds::Weight::semiBold, false, 0.06f));
            ds::alu::drawEngraved (g, ds::alu::upper (caption()), getLocalBounds().toFloat().withHeight (14.0f), juce::Justification::centred,
                                   isEnabled() ? t.textLabel : t.textDisabled, t);
        }

        void resized() override
        {
            const int w = ds::alu::flatKeyWidth (key.getButtonText(), true) + 4;
            key.setBounds (ds::AluLookAndFeel::boundsForRaised (juce::Rectangle<int> (w, 24).withCentre ({ getWidth() / 2, keyTop + 12 })));
        }

        static constexpr int keyTop = 30;   // sichtbare Taste ab 30 px (Mockup .skk .hkey)

        FlatKey& getKey() { return key; }

    private:
        juce::RangedAudioParameter* param;
        juce::String labelKey;
        FlatKey key;
    };

    //==============================================================================
    /** Spalten nebeneinander mit Breite; zentriert oder ab x platziert. */
    class Flow
    {
    public:
        Flow& add (int w, std::function<void (int x)> place = {}) { items.push_back ({ w, std::move (place) }); return *this; }
        int width() const                    { int w = 0; for (auto& i : items) w += i.w; return w; }
        int run (int x) const                { for (auto& i : items) { if (i.place) i.place (x); x += i.w; } return x; }
        int centred (int x0, int span) const { return run (x0 + (span - width()) / 2); }
        bool empty() const                   { return items.empty(); }

    private:
        struct Item { int w; std::function<void (int)> place; };
        std::vector<Item> items;
    };

    //==============================================================================
    /** Bauteile für große Editoren (Schema 7e), API-gleich mit der früheren lokalen AluSpot.h (namespace aluspot):
        Umstellen = `#include "AluSpot.h"` weg, `aluspot::` durch `pb::spot::` ersetzen.

        - MiniSpot:   Mini-Slider (6.8) an der Stelle eines Drehreglers - Label oben, Bahn auf Höhe der Knopfmitte,
                      Werteanzeige unten auf der Linie der übrigen Werteanzeigen.
        - ChoiceSpot: Segment-Reihe oder Stepper mit Label, auf Knopfhöhe in einer Reglerzeile (Bindung: pb::ChoiceBinding).
        - drawSegmentKey: Taste einer Segment-Reihe, die eine Anzeige selbst zeichnet.
        - layoutRow:  Reglerzeile in einer Anzeige, die selbst eine Komponente ist (Plate::row setzt in Editor-Koordinaten).
        - placeBelowHead: Fläche wie eine Mulde (Rand 16 px), obwohl die Anzeige durchsichtig ist. */
    namespace spot
    {
        inline const ds::AluTheme& themeOf (juce::Component& c, juce::Colour& pc)
        {
            pc = layout_detail::pcOf (c);
            return layout_detail::themeOf (c);
        }

        /** Taste einer Segment-Reihe, die eine Anzeige selbst zeichnet (7e, wie ds::AluKeypad::setSegmentRow): erhaben,
            gewählt = gedrückt + Text in pc mit Glow, sonst textLabel. fontSize wird bei Bedarf verkleinert. */
        inline void drawSegmentKey (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, bool selected, bool over,
                                    const ds::AluTheme& t, juce::Colour pc, bool enabled = true, float fontSize = 11.0f)
        {
            ds::alu::drawRaised (g, r, (float) ds::aluMetrics::padKeyRadius, t,
                                 selected ? ds::alu::State::pressed : over && enabled ? ds::alu::State::hover : ds::alu::State::normal);
            const auto f = juce::Font (ds::alu::font (fontSize, ds::Weight::bold, false, 0.06f));
            const auto label = ds::alu::upper (text);
            if (selected && enabled)
                ds::alu::drawGlowText (g, label, f, r, juce::Justification::centred, pc, 1.2f);
            else
            {
                g.setFont (f);
                g.setColour (enabled ? t.textLabel : t.textDisabled);
                g.drawFittedText (label, r.toNearestInt(), juce::Justification::centred, 1, 0.8f);
            }
        }

        //==========================================================================
        class MiniSpot : public juce::Component,
                         public juce::SettableTooltipClient
        {
        public:
            MiniSpot (juce::AudioProcessorValueTreeState& s, const juce::String& parameterId)
                : parameter (s.getParameter (parameterId)), attachment (s, parameterId, slider)
            {
                ds::alu::setMini (slider);
                slider.onValueChange = [this] { repaint(); };
                if (parameter != nullptr)
                    slider.setDoubleClickReturnValue (true, (double) parameter->convertFrom0to1 (parameter->getDefaultValue()));
                slider.setWantsKeyboardFocus (true);
                slider.setMouseClickGrabsKeyboardFocus (false);
                addAndMakeVisible (slider);
            }
            MiniSpot (Processor& p, const juce::String& parameterId) : MiniSpot (p.params, parameterId) {}

            /** Beschriftung statt des Parameternamens (z.B. kürzer). */
            void setCaption (const juce::String& text)    { caption = text; repaint(); }
            juce::Slider& getSlider()                     { return slider; }
            juce::String getParameterId() const           { return layout_detail::idOf (parameter); }
            void setActive (bool a)                       { if (isEnabled() != a) { setEnabled (a); repaint(); } }

            void resized() override
            {
                namespace m = ds::aluMetrics;
                const int cy = m::labelH + 6 + m::knobGroove / 2;
                const int w = juce::jmin (getWidth() - 2 * m::colPad, m::readoutW + 4);
                slider.setBounds (juce::Rectangle<int> (w, m::miniTrackH).withCentre ({ getWidth() / 2, cy }));
            }

            void paint (juce::Graphics& g) override
            {
                namespace m = ds::aluMetrics;
                juce::Colour pc;
                const auto& t = themeOf (*this, pc);
                const bool enabled = isEnabled();
                const auto b = getLocalBounds().toFloat();
                const auto text = caption.isNotEmpty() ? caption : parameter != nullptr ? parameter->getName (40) : juce::String();
                ds::alu::drawCaption (g, text, b.withHeight ((float) m::labelH), ds::alu::Function::none, enabled, t);
                const auto readout = juce::Rectangle<float> ((float) m::readoutW, (float) m::readoutH)
                                         .withPosition (b.getCentreX() - (float) m::readoutW * 0.5f,
                                                        (float) (m::labelH + 6 + m::knobGroove + m::readoutGap));
                ds::alu::ScopedFade fade (g, ! enabled);
                ds::alu::drawReadout (g, readout, slider.getTextFromValue (slider.getValue()), t);
            }

        private:
            juce::RangedAudioParameter* parameter;
            ds::AluSlider slider;
            juce::AudioProcessorValueTreeState::SliderAttachment attachment;
            juce::String caption;
        };

        //==========================================================================
        /** pb::FlatKey: Text-Schlüssel auch für pb::applyLanguage (Sprachwechsel über den Kit-Rahmen), Tooltip, Fokus. */
        inline void keyTexts (FlatKey& k, const juce::String& textKey, const juce::String& tipKey = {})
        {
            setTextKey (k, textKey);
            if (tipKey.isNotEmpty())
                setTooltipKey (k, tipKey);
            k.setWantsKeyboardFocus (true);
            k.setMouseClickGrabsKeyboardFocus (false);
        }

        //==========================================================================
        /** Auswahl an einen Choice-Parameter gebunden: Segment-Reihe (7e) oder Stepper ‹ Wert ›. Ohne Label füllt das
            Bauteil die ganze Fläche; mit Label (Parametername oder setCaption) steht es darunter. */
        class ChoiceSpot : public juce::Component,
                           public juce::SettableTooltipClient
        {
        public:
            enum class Kind { segment, stepper };

            ChoiceSpot (juce::AudioProcessorValueTreeState& s, const juce::String& parameterId, Kind k, bool withLabel,
                        juce::StringArray optionKeys = {})
                : kind (k), labelled (withLabel), parameter (s.getParameter (parameterId)), choice (makeChoice (k)),
                  binding (s, parameterId, *choice, std::move (optionKeys))
            {
                addAndMakeVisible (*choice);
            }
            ChoiceSpot (Processor& p, const juce::String& parameterId, Kind k, bool withLabel, juce::StringArray optionKeys = {})
                : ChoiceSpot (p.params, parameterId, k, withLabel, std::move (optionKeys)) {}

            void setCaption (const juce::String& text)    { caption = text; repaint(); }
            void setKeys (std::vector<ds::AluKeypad::Key> keys)
            {
                if (auto* kp = dynamic_cast<ds::AluKeypad*> (choice.get()))
                    kp->setKeys (std::move (keys));
            }

            /** Optionstexte neu (Sprachwechsel). */
            void updateTexts()   { binding.updateTexts(); }

            juce::String getParameterId() const   { return layout_detail::idOf (parameter); }
            void setActive (bool a)               { if (isEnabled() != a) { setEnabled (a); repaint(); } }

            int getIdealWidth() const
            {
                if (auto* kp = dynamic_cast<ds::AluKeypad*> (choice.get()))
                    return kp->getIdealWidth();
                return ds::aluMetrics::readoutW + 2 * ds::aluMetrics::stepperArrowW + 8;
            }

            void resized() override
            {
                namespace m = ds::aluMetrics;
                auto r = getLocalBounds();
                if (labelled)
                    r.removeFromTop (m::labelH + 2);
                const int h = kind == Kind::segment ? 32 : m::stepperH + 8;
                if (getHeight() >= m::rowH)
                {
                    // in einer Reglerzeile: mittig auf Höhe der Knopfmitte
                    const int cy = m::labelH + 6 + m::knobGroove / 2;
                    choice->setBounds (juce::Rectangle<int> (r.getWidth(), h).withCentre ({ r.getCentreX(), cy }));
                    return;
                }
                choice->setBounds (r.withSizeKeepingCentre (r.getWidth(), juce::jmin (h, r.getHeight())).withY (r.getY()));
            }

            void paint (juce::Graphics& g) override
            {
                if (! labelled) return;
                juce::Colour pc;
                const auto& t = themeOf (*this, pc);
                const auto text = caption.isNotEmpty() ? caption : parameter != nullptr ? parameter->getName (40) : juce::String();
                ds::alu::drawCaption (g, text, getLocalBounds().toFloat().withHeight ((float) ds::aluMetrics::labelH),
                                      ds::alu::Function::none, isEnabled(), t);
            }

            ds::AluChoice& get()   { return *choice; }

        private:
            static std::unique_ptr<ds::AluChoice> makeChoice (Kind k)
            {
                if (k == Kind::stepper)
                    return std::make_unique<ds::AluStepper>();
                auto keypad = std::make_unique<ds::AluKeypad>();
                keypad->setSegmentRow (true);
                return keypad;
            }

            Kind kind;
            bool labelled;
            juce::RangedAudioParameter* parameter;
            std::unique_ptr<ds::AluChoice> choice;
            ChoiceBinding binding;
            juce::String caption;
        };

        //==========================================================================
        /** Reglerzeile (6.1/7e) in einem eigenen Editor: Spalten zentriert, flexible Spalten min (112, Rest / Anzahl),
            flache LED-Tasten mittig auf Höhe der Knopfmitte, Naht vor Mix 16 px. Gibt die Nähte zurück (zum Zeichnen mit
            ds::alu::drawVerticalSeam). */
        struct RowItem
        {
            enum class Kind { column, flatKey, seam };
            juce::Component* component = nullptr;
            int width = 0;                      // 0 = flexible Spalte
            Kind kind = Kind::column;
        };

        inline RowItem column (juce::Component& c, int fixedWidth = 0)  { return { &c, fixedWidth, RowItem::Kind::column }; }
        inline RowItem column (ParamControl& c)                         { return { &c, c.getFixedWidth(), RowItem::Kind::column }; }
        inline RowItem flat (FlatKey& k, int extra = 16)                { return { &k, k.idealWidth() + 12 + extra, RowItem::Kind::flatKey }; }
        inline RowItem seam()                                           { return { nullptr, ds::aluMetrics::mixSeamW, RowItem::Kind::seam }; }

        inline std::vector<juce::Rectangle<int>> layoutRow (juce::Rectangle<int> row, const std::vector<RowItem>& items,
                                                           int maxColumn = ds::aluMetrics::colW)
        {
            namespace m = ds::aluMetrics;
            int fixed = 0, flexible = 0;
            for (auto& i : items)
                if (i.width > 0) fixed += i.width; else ++flexible;
            const int colW = flexible > 0 ? juce::jmin (maxColumn, (row.getWidth() - fixed) / flexible) : 0;
            int total = fixed + flexible * colW;
            int x = row.getX() + juce::jmax (0, (row.getWidth() - total) / 2);
            std::vector<juce::Rectangle<int>> seams;
            const int cy = row.getY() + m::labelH + 6 + m::knobGroove / 2;
            for (auto& i : items)
            {
                const int w = i.width > 0 ? i.width : colW;
                switch (i.kind)
                {
                    case RowItem::Kind::seam:
                        seams.push_back ({ x + 7, row.getY() + m::mixSeamInset, 2, row.getHeight() - 2 * m::mixSeamInset });
                        break;
                    case RowItem::Kind::flatKey:
                        i.component->setBounds (juce::Rectangle<int> (w, m::flatKeyH + 8).withCentre ({ x + w / 2, cy }));
                        break;
                    case RowItem::Kind::column:
                        i.component->setBounds (x, row.getY(), w, row.getHeight());
                        break;
                }
                x += w;
            }
            return seams;
        }

        /** Durchsichtige Anzeige mit eigener Reglerzeile: Fläche wie eine Mulde unter dem Kopf (16 px Rand, unten 16 px
            über dem Fenster). In resized() zuerst aufrufen; true = neu gesetzt. */
        inline bool placeBelowHead (juce::Component& c)
        {
            namespace m = ds::aluMetrics;
            if (auto* parent = c.getParentComponent())
            {
                const juce::Rectangle<int> want (m::margin, m::headerH + m::displayGapTop, parent->getWidth() - 2 * m::margin,
                                                 parent->getHeight() - m::margin - m::headerH - m::displayGapTop);
                if (c.getBounds() != want)
                {
                    c.setBounds (want);
                    return true;
                }
            }
            return false;
        }
    }

    //==============================================================================
    /** Freie Fläche unter dem Kopf (Kit-Editor ohne Reglerzeile). Kinder in Editor-Koordinaten (wie im Mockup).
        Unterklasse überschreibt layout() oder setzt onLayout. */
    class Plate : public juce::Component,
                  private i18n::Listener
    {
    public:
        explicit Plate (Processor* p = nullptr) : processor (p)
        {
            setInterceptsMouseClicks (false, true);
            ticker.owner = this;
            ticker.startTimerHz (10);
        }
        ~Plate() override { ticker.stopTimer(); }

        /** Takt für onTick und den Aktiv-Zustand (Standard 10 Hz; Pegel/Spektren z.B. 30). Der Timer ist ein Member:
            Unterklassen dürfen selbst von juce::Timer erben. */
        void setTickRate (int hz)    { ticker.startTimerHz (juce::jmax (1, hz)); }

        /** Aktiv-Zustand aller eigenen ParamControls sofort setzen (passiert auch nach layout() und beim Anlegen). */
        void applyActiveStates()
        {
            if (processor == nullptr) return;
            forEachChild ([this] (juce::Component& c)
            {
                const auto apply = [this] (auto& part)
                {
                    const auto id = part.getParameterId();
                    if (id.isNotEmpty())
                        part.setActive (processor->isControlActive (id));
                };
                if (auto* pc = dynamic_cast<ParamControl*> (&c))        apply (*pc);
                else if (auto* r = dynamic_cast<SideRow*> (&c))         apply (*r);
                else if (auto* lc = dynamic_cast<LabeledChoice*> (&c))  apply (*lc);
                else if (auto* kc = dynamic_cast<KeyCell*> (&c))        apply (*kc);
                else if (auto* ms = dynamic_cast<spot::MiniSpot*> (&c)) apply (*ms);
                else if (auto* cs = dynamic_cast<spot::ChoiceSpot*> (&c)) apply (*cs);
            });
        }

        //--- Bauteile (gehören der Plate) -----------------------------------------
        template <typename C>
        C& own (std::unique_ptr<C> c)
        {
            auto& ref = *c;
            addAndMakeVisible (ref);
            owned.push_back (std::move (c));
            if (auto* pc = dynamic_cast<ParamControl*> (static_cast<juce::Component*> (&ref)); pc != nullptr && processor != nullptr)
                pc->setActive (processor->isControlActive (pc->getParameterId()));   // erstes Bild schon richtig
            applyActiveStates();
            return ref;
        }

        template <typename T, typename... Args>
        T& make (Args&&... args) { return own (std::make_unique<T> (std::forward<Args> (args)...)); }

        ParamControl& control (const juce::String& id)
        {
            jassert (processor != nullptr);
            return own (std::make_unique<ParamControl> (*processor, id));
        }
        ParamControl& control (const juce::String& id, ControlStyle s)
        {
            jassert (processor != nullptr);
            return own (std::make_unique<ParamControl> (*processor, id, std::move (s)));
        }

        //--- Platzieren in Editor-Koordinaten ------------------------------------
        juce::Rectangle<int> ed (int x, int y, int w, int h) const      { return { x, y - getY(), w, h }; }
        void place (juce::Component& c, int x, int y, int w, int h)     { c.setBounds (ed (x, y, w, h)); }
        void place (juce::Component& c, juce::Rectangle<int> r)         { place (c, r.getX(), r.getY(), r.getWidth(), r.getHeight()); }
        /** Erhabenes Teil: sichtbare Fläche r (Editor-Koordinaten), Bounds mit Platz für den Schatten. */
        void placeRaised (juce::Component& c, juce::Rectangle<int> r)   { place (c, ds::AluLookAndFeel::boundsForRaised (r)); }

        /** Spalte der Reglerzeile an x; Breite = feste Breite des Bauteils oder colW. Gibt die Breite zurück. */
        int placeColumn (ParamControl& c, int x, int y, int colW)
        {
            const int w = c.getColumnWidth (colW);
            place (c, x, y, w, c.getRowHeight());
            return w;
        }

        /** Mini-Slider (Kopf 16 + 4 + Bahn 16): erster 18 px unter der Zeile, zweiter 46 px darunter (§6.8). */
        void placeMini (ParamControl& c, int x, int rowTop, int colW, int index)
        {
            namespace m = ds::aluMetrics;
            place (c, x + m::colPad, rowTop + m::miniTop + m::miniGap + index * (m::miniHeadH + 4 + m::miniTrackH + m::miniGap),
                   colW - 2 * m::colPad, m::miniHeadH + 4 + m::miniTrackH);
        }

        //--- Reglerzeile wie im Mockup (ROW) -----------------------------------------
        struct Item
        {
            enum Kind { control, mini2, keys, button, seam, gap, custom } kind = control;
            juce::Component* c = nullptr;                      // control / mini2
            juce::Component* c2 = nullptr;                     // mini2: zweiter Slider (oder leer)
            int fixed = 0, height = ds::aluMetrics::rowH;      // control: feste Breite (0 = Spalte), Höhe
            std::vector<juce::Component*> stack;               // keys: flache Tasten untereinander
            juce::Component* comp = nullptr;                   // button / custom
            int width = 0;                                     // 0 = Spaltenbreite bzw. feste Breite des Bauteils
            std::function<void (juce::Rectangle<int>)> layout; // custom: Bounds der Spalte (Editor-Koordinaten)
        };

        static Item ctl (ParamControl& c, int width = 0) { Item i; i.c = &c; i.width = width; i.fixed = c.getFixedWidth(); i.height = c.getRowHeight(); return i; }
        static Item mini (juce::Component& a, juce::Component* b = nullptr, int width = 0) { Item i; i.kind = Item::mini2; i.c = &a; i.c2 = b; i.width = width; return i; }
        static Item keys (std::vector<juce::Component*> k, int width = 0) { Item i; i.kind = Item::keys; i.stack = std::move (k); i.width = width; return i; }
        static Item button (juce::Component& b, int width)               { Item i; i.kind = Item::button; i.comp = &b; i.width = width; return i; }
        static Item seam()                                               { Item i; i.kind = Item::seam; return i; }
        static Item gap (int w)                                          { Item i; i.kind = Item::gap; i.width = w; return i; }
        static Item custom (int w, std::function<void (juce::Rectangle<int>)> f) { Item i; i.kind = Item::custom; i.width = w; i.layout = std::move (f); return i; }

        enum class Justify { centre, spaceBetween, start };

        /** Zeile ab (x, y), Breite w, Höhe h. Spalten colW breit (feste Bauteile behalten ihre Breite). */
        void row (int x, int y, int w, const std::vector<Item>& items, int colW, int h = ds::aluMetrics::rowH, Justify justify = Justify::centre)
        {
            namespace m = ds::aluMetrics;
            std::vector<int> widths;
            int total = 0;
            for (auto& it : items)
            {
                int iw = it.width;
                if (iw == 0)
                {
                    switch (it.kind)
                    {
                        case Item::control: iw = it.fixed > 0 ? it.fixed : colW; break;
                        case Item::mini2:   iw = colW; break;
                        case Item::keys:
                        {
                            int kw = 0;
                            for (auto* k : it.stack) kw = juce::jmax (kw, flatWidth (*k));
                            iw = kw + 12;
                            break;
                        }
                        case Item::seam:    iw = m::mixSeamW; break;
                        default:            iw = colW; break;
                    }
                }
                widths.push_back (iw);
                total += iw;
            }

            float gapBetween = 0.0f, cx = (float) x;
            if (justify == Justify::centre)
                cx = (float) x + (float) (w - total) * 0.5f;
            else if (justify == Justify::spaceBetween && items.size() > 1)
                gapBetween = (float) (w - total) / (float) (items.size() - 1);

            for (size_t k = 0; k < items.size(); ++k)
            {
                const auto& it = items[k];
                const int cw = widths[k];
                const int left = juce::roundToInt (cx);
                const auto col = juce::Rectangle<int> (left, y, cw, h);
                switch (it.kind)
                {
                    case Item::control:
                    {
                        const int fw = it.fixed > 0 ? juce::jmin (it.fixed, cw) : cw;
                        place (*it.c, left + (cw - fw) / 2, y, fw, it.height);
                        break;
                    }
                    case Item::mini2:
                        place (*it.c, left + m::colPad, y + 18, cw - 2 * m::colPad, 36);
                        if (it.c2 != nullptr)
                            place (*it.c2, left + m::colPad, y + 64, cw - 2 * m::colPad, 36);
                        break;
                    case Item::keys:
                    {
                        const int n = (int) it.stack.size();
                        const int keyH = m::flatKeyH, gapY = 10;
                        int ky = y + (h - (n * keyH + (n - 1) * gapY)) / 2;
                        for (auto* key : it.stack)
                        {
                            placeRaised (*key, { left + 6, ky, cw - 12, keyH });
                            ky += keyH + gapY;
                        }
                        break;
                    }
                    case Item::button:
                        placeRaised (*it.comp, { left + 4, y + 38, cw - 8, 30 });
                        break;
                    case Item::seam:
                        seamV (left + 7, y + m::mixSeamInset, h - 2 * m::mixSeamInset);
                        break;
                    case Item::custom:
                        if (it.layout) it.layout (col);
                        break;
                    case Item::gap:
                        break;
                }
                cx += (float) cw + gapBetween;
            }
        }

        static int flatWidth (juce::Component& c)
        {
            if (auto* f = dynamic_cast<FlatKey*> (&c)) return f->idealWidth();
            if (auto* u = dynamic_cast<UiKey*> (&c))   return u->idealWidth();
            if (auto* p = dynamic_cast<ParamControl*> (&c)) return p->getFixedWidth() - 12;
            if (auto* b = dynamic_cast<juce::Button*> (&c)) return ds::alu::flatKeyWidth (b->getButtonText());
            return c.getWidth();
        }

        //--- Spalten für Flow (Editor-Koordinaten, y = Oberkante der Reglerzeile) ---------
        void col (Flow& f, ParamControl& c, int y, int colW)
        {
            f.add (c.getColumnWidth (colW), [this, &c, y, colW] (int x) { placeColumn (c, x, y, colW); });
        }
        /** Zeit + Takt in flacher Mulde (§6.7), 10 px breiter. */
        void group (Flow& f, ParamControl& a, ParamControl& b, int y, int colW)
        {
            namespace m = ds::aluMetrics;
            const int w = a.getColumnWidth (colW) + b.getColumnWidth (colW) + m::groupExtra;
            b.setTimePartner (&a);
            f.add (w, [this, &a, &b, y, colW, w] (int x)
            {
                groupWell ({ x + 1, y - 4, w - 2, a.getRowHeight() + 8 });
                placeColumn (b, x + m::groupPad + placeColumn (a, x + m::groupPad, y, colW), y, colW);
            });
        }
        /** Senkrechte Naht (16 px Spalte, 10 px kürzer oben und unten). */
        void seamCol (Flow& f, int y, int h = ds::aluMetrics::rowH)
        {
            f.add (ds::aluMetrics::mixSeamW, [this, y, h] (int x) { seamV (x + 7, y + ds::aluMetrics::mixSeamInset, h - 2 * ds::aluMetrics::mixSeamInset); });
        }
        /** Ein oder zwei Mini-Slider in einer Spalte; einzeln mit eigenem Abstand von oben. */
        void miniCol (Flow& f, ParamControl& a, ParamControl* b, int y, int w, int singleTop = 30)
        {
            f.add (w, [this, &a, b, y, w, singleTop] (int x)
            {
                namespace m = ds::aluMetrics;
                if (b == nullptr)
                    place (a, x + m::colPad, y + singleTop, w - 2 * m::colPad, m::miniHeadH + 4 + m::miniTrackH);
                else
                {
                    placeMini (a, x, y, w, 0);
                    placeMini (*b, x, y, w, 1);
                }
            });
        }
        /** Stapel flacher LED-Tasten (sichtbare Höhe 26, Abstand gap) ab y + top. */
        void keyStack (Flow& f, std::vector<juce::Component*> keysToStack, int y, int w, int top, int gap = 10)
        {
            f.add (w, [this, keysToStack, y, w, top, gap] (int x)
            {
                int ky = y + top;
                for (auto* k : keysToStack) { placeRaised (*k, { x + 6, ky, w - 12, ds::aluMetrics::flatKeyH }); ky += ds::aluMetrics::flatKeyH + gap; }
            });
        }
        /** Beliebiges Bauteil (Editor-Koordinaten relativ zur Spalte). */
        void comp (Flow& f, juce::Component& c, int y, int w, int h, int dx = 0, int dy = 0, int cw = -1)
        {
            f.add (w, [this, &c, y, w, h, dx, dy, cw] (int x) { place (c, x + dx, y + dy, cw < 0 ? w - dx : cw, h); });
        }

        struct Section { juce::String key; Flow flow; };
        /** Abschnitte mit Titel (18 px) in einer Zeile, zentriert in [x0, x0 + span]; Nähte dazwischen (7c, 7e.1).
            Die Spalten der Flows müssen mit y = top + 18 gebaut sein. */
        void sections (int x0, int span, int top, int height, const std::vector<Section>& secs, int pad = 7)
        {
            int total = 0;
            for (auto& s : secs) total += s.flow.width() + 2 * pad;
            int x = x0 + (span - total) / 2;
            for (size_t i = 0; i < secs.size(); ++i)
            {
                const int w = secs[i].flow.width() + 2 * pad;
                if (secs[i].key.isNotEmpty())
                    title (secs[i].key, { x, top, w, 18 });
                if (i > 0)
                    seamV (x - 1, top + 6, height - 12);
                secs[i].flow.run (x + pad);
                x += w;
            }
        }

        //--- Dekor in Editor-Koordinaten -------------------------------------------
        void seamV (int x, int y, int h)                  { vSeams.push_back ({ (float) x, (float) y, 2.0f, (float) h }); }
        void seamH (int x, int y, int w)                  { hSeams.push_back ({ (float) x, (float) y, (float) w, 2.0f }); }
        void groupWell (juce::Rectangle<int> r)           { wells.push_back (r.toFloat()); }
        /** Abschnittstitel: 11 px Bold, Großbuchstaben, textTitle (7e.1); side = 11,5 px ExtraBold (Seitenleiste).
            key ist ein Schlüssel (über tr) oder text liefert den Text (z.B. "Band 3 · Gesang"). */
        void title (const juce::String& key, juce::Rectangle<int> area, bool side = false, juce::Justification j = juce::Justification::centred)
        {
            titles.push_back ({ key, {}, area.toFloat(), side, j });
        }
        void title (std::function<juce::String()> text, juce::Rectangle<int> area, bool side = false, juce::Justification j = juce::Justification::centred)
        {
            titles.push_back ({ {}, std::move (text), area.toFloat(), side, j });
        }

        /** Eigenes Zeichnen auf der Platte (Editor-Koordinaten), nach Nähten/Titeln bzw. über den Kindern. */
        std::function<void (juce::Graphics&, const ds::AluTheme&, juce::Colour pc)> paintExtra, paintOverExtra;
        /** Layout (falls keine Unterklasse), Sprachwechsel und 10-Hz-Takt (eigene Zustände). */
        std::function<void()> onLayout, onLanguage, onTick;

        /** Alle Bauteile setzen (Editor-Koordinaten über ed()/place()). Standard: onLayout. */
        virtual void layout()       { if (onLayout) onLayout(); }
        /** Nach Sprachwechsel: eigene Texte neu. Standard: onLanguage. */
        virtual void textsChanged() { if (onLanguage) onLanguage(); }

        void paint (juce::Graphics& g) override
        {
            syncLooks();
            const auto& t = layout_detail::themeOf (*this);
            g.addTransform (juce::AffineTransform::translation (0.0f, (float) -getY()));
            for (auto& r : wells)  ds::alu::drawGroupWell (g, r, t);
            for (auto& r : hSeams) ds::alu::drawSeam (g, r.getY(), r.getX(), r.getRight(), t);
            for (auto& r : vSeams) ds::alu::drawVerticalSeam (g, r, t);
            for (auto& ti : titles)
            {
                g.setFont (ti.side ? ds::alu::font (11.5f, ds::Weight::extraBold, false, 0.1f)
                                   : ds::alu::font (11.0f, ds::Weight::bold, false, 0.1f));
                ds::alu::drawEngraved (g, ds::alu::upper (ti.text ? ti.text() : tr (ti.key)), ti.area, ti.just, t.textTitle, t);
            }
            if (paintExtra)
                paintExtra (g, t, layout_detail::pcOf (*this));
        }

        void paintOverChildren (juce::Graphics& g) override
        {
            if (paintOverExtra)
            {
                g.addTransform (juce::AffineTransform::translation (0.0f, (float) -getY()));
                paintOverExtra (g, layout_detail::themeOf (*this), layout_detail::pcOf (*this));
            }
        }

        void resized() override
        {
            vSeams.clear(); hSeams.clear(); wells.clear(); titles.clear();
            layout();
            applyActiveStates();
            repaint();
        }

        void parentHierarchyChanged() override { applyActiveStates(); }

    protected:
        void languageChanged() override
        {
            forEachChild ([] (juce::Component& c)
            {
                if (auto* pc = dynamic_cast<ParamControl*> (&c))  pc->updateTexts();
                if (auto* r = dynamic_cast<SideRow*> (&c))        r->updateTexts();
                if (auto* lc = dynamic_cast<LabeledChoice*> (&c)) lc->updateTexts();
                if (auto* f = dynamic_cast<FlatKey*> (&c))        f->updateTexts();
                if (auto* k = dynamic_cast<KeyCell*> (&c))        k->updateTexts();
                if (auto* cs = dynamic_cast<spot::ChoiceSpot*> (&c)) cs->updateTexts();
            });
            for (auto* b : bindings) b->updateTexts();
            textsChanged();
            applyLanguage (*this);
            resized();
        }

    public:
        /** Bindungen, die beim Sprachwechsel neu beschriftet werden (Bound<T> findet die Plate selbst nicht). */
        void watch (ChoiceBinding& b) { bindings.push_back (&b); }

    private:
        void tick()
        {
            applyActiveStates();
            if (onTick) onTick();
        }

        struct Ticker : juce::Timer
        {
            Plate* owner = nullptr;
            void timerCallback() override { owner->tick(); }
        } ticker;

        template <typename F>
        void forEachChild (F&& f)
        {
            std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
            {
                for (auto* child : c.getChildren())
                {
                    f (*child);
                    if (dynamic_cast<ParamControl*> (child) == nullptr && dynamic_cast<SideRow*> (child) == nullptr
                        && dynamic_cast<LabeledChoice*> (child) == nullptr && dynamic_cast<KeyCell*> (child) == nullptr
                        && dynamic_cast<spot::MiniSpot*> (child) == nullptr && dynamic_cast<spot::ChoiceSpot*> (child) == nullptr)
                        walk (*child);
                }
            };
            walk (*this);
        }

        /** Hell/Dunkel und pc an alle Mulden in der Plate (auch später hinzugekommene). */
        void syncLooks()
        {
            auto* l = layout_detail::aluOf (*this);
            if (l == nullptr) return;
            forEachChild ([l] (juce::Component& c)
            {
                if (auto* d = dynamic_cast<Display*> (&c))
                    d->setLook (l->isDark(), l->getPluginColour());
            });
        }

        struct Title { juce::String key; std::function<juce::String()> text; juce::Rectangle<float> area; bool side; juce::Justification just; };
        Processor* processor = nullptr;
        std::vector<std::unique_ptr<juce::Component>> owned;
        std::vector<ChoiceBinding*> bindings;
        std::vector<juce::Rectangle<float>> vSeams, hSeams, wells;
        std::vector<Title> titles;
    };

    //==============================================================================
    /** Meter-Panel (§6.6/6.11): Mulde mit Skala 0 ... floorDb links und je Kanal einer LED-Kette (12 px) mit Peak-Hold
        (1,5 s halten, dann 20 dB/s; Klick setzt zurück), Beschriftung unten (IN, OUT ...). Breite 96 px für zwei Kanäle.
        Pegel kommen über pollDb (dBFS), 30 Hz. */
    class MeterPanel : public Display,
                       public juce::SettableTooltipClient,
                       private juce::Timer
    {
    public:
        struct Channel
        {
            juce::String labelKey;                  // "IN", "OUT" oder Schlüssel
            std::function<float()> pollDb;          // aktueller Spitzenpegel in dBFS (z.B. aus getAndResetInputPeak)
        };

        explicit MeterPanel (std::vector<Channel> ch, float floorDb = -36.0f, float scaleStepDb = 6.0f)
            : channels (std::move (ch)), floor (floorDb), step (scaleStepDb)
        {
            for (auto& c : channels) { juce::ignoreUnused (c); state.push_back ({}); }
            startTimerHz (30);
        }

        /** IN/OUT aus den Spitzen des Processors (getAndResetInputPeak/OutputPeak). */
        static std::unique_ptr<MeterPanel> inOut (Processor& p, float floorDb = -36.0f)
        {
            const auto db = [] (float lin) { return juce::Decibels::gainToDecibels (lin, -100.0f); };
            return std::make_unique<MeterPanel> (std::vector<Channel> {
                { "IN",  [&p, db] { return db (p.getAndResetInputPeak()); } },
                { "OUT", [&p, db] { return db (p.getAndResetOutputPeak()); } } }, floorDb);
        }

        /** Werte direkt setzen (Editor-Bilder, PB_DEMO): Pegel und Hold je Kanal. */
        void setLevels (size_t channel, float levelDb, float holdDb)
        {
            if (channel >= state.size()) return;
            state[channel] = { levelDb, holdDb, juce::Time::getMillisecondCounterHiRes() + 1.0e9 };
            frozen = true;
            repaint();
        }

        /** Editor-Bilder aus einem eigenen Verlauf: value (k, kanal) für die letzten frames Werte (k = 0 älteste);
            Pegel = letzter Wert, Hold = Maximum (1,5 s bei 30 fps = 45 Werte). */
        void setLevelsFromHistory (std::function<float (int k, size_t channel)> value, int frames = 45)
        {
            for (size_t ch = 0; ch < channels.size(); ++ch)
            {
                float hold = -100.0f;
                for (int k = 0; k < frames; ++k)
                    hold = juce::jmax (hold, value (k, ch));
                setLevels (ch, value (frames - 1, ch), hold);
            }
        }

        void paintBackground (juce::Graphics& g, juce::Rectangle<float> area, const ds::AluTheme& t, juce::Colour) override
        {
            g.setFont (ds::alu::scaleFont());
            g.setColour (t.scale);
            const auto bars = barArea (area);
            for (float db = 0.0f; db >= floor - 0.01f; db -= step)
            {
                const float y = bars.getY() + bars.getHeight() * (db / floor);
                g.drawText (ds::alu::withRealMinus (juce::String (juce::roundToInt (db))),
                            juce::Rectangle<float> (area.getX() + 4.0f, y - 6.0f, scaleW - 6.0f, 12.0f), juce::Justification::centredRight, false);
            }
            g.setFont (ds::alu::font (10.0f, ds::Weight::semiBold, false, 0.08f));
            for (size_t i = 0; i < channels.size(); ++i)
                g.drawText (ds::alu::upper (tr (channels[i].labelKey)), barFor (area, i).withY (bars.getBottom() + 4.0f).withHeight (12.0f).expanded (10.0f, 0.0f),
                            juce::Justification::centred, false);
        }

        void paintContent (juce::Graphics& g, juce::Rectangle<float> area, const ds::AluTheme& t, juce::Colour) override
        {
            for (size_t i = 0; i < channels.size(); ++i)
                ds::alu::drawLevelBar (g, barFor (area, i), toLevel (state[i].level), state[i].hold > floor ? toLevel (state[i].hold) : -1.0f, t);
        }

        void mouseDown (const juce::MouseEvent&) override
        {
            for (auto& s : state) { s.hold = s.level; s.holdTime = juce::Time::getMillisecondCounterHiRes(); }
            repaint();
        }

    private:
        struct State { float level = -100.0f, hold = -100.0f; double holdTime = 0.0; };
        static constexpr float scaleW = 26.0f;

        juce::Rectangle<float> barArea (juce::Rectangle<float> area) const { return area.reduced (0.0f, 10.0f).withTrimmedBottom (14.0f).withTrimmedLeft (scaleW); }
        juce::Rectangle<float> barFor (juce::Rectangle<float> area, size_t i) const
        {
            const auto bars = barArea (area);
            const float slot = bars.getWidth() / (float) juce::jmax ((size_t) 1, channels.size());
            return juce::Rectangle<float> (12.0f, bars.getHeight()).withCentre ({ bars.getX() + slot * ((float) i + 0.5f), bars.getCentreY() });
        }
        float toLevel (float db) const { return juce::jlimit (0.0f, 1.0f, 1.0f - db / floor); }

        void timerCallback() override
        {
            if (frozen) return;
            const double now = juce::Time::getMillisecondCounterHiRes();
            for (size_t i = 0; i < channels.size(); ++i)
            {
                auto& s = state[i];
                const float db = channels[i].pollDb ? channels[i].pollDb() : -100.0f;
                s.level = juce::jmax (db, s.level - 20.0f / 30.0f * 2.0f);   // Rücklauf ~40 dB/s
                if (db >= s.hold) { s.hold = db; s.holdTime = now; }
                else if (now - s.holdTime > 1500.0) s.hold = juce::jmax (s.level, s.hold - 20.0f / 30.0f);
            }
            repaint();
        }

        std::vector<Channel> channels;
        std::vector<State> state;
        float floor, step;
        bool frozen = false;
    };

    //==============================================================================
    /** VU-Panel (§6.11): ds::AluVuMeter mit Messwert-Zufuhr, 30 Hz. Quelle: dBFS (Ausgang, 0 VU = -18 dBFS) oder
        direkt VU (Gain Reduction als negativer Wert). Breite 240-250 px. */
    class VuPanel : public juce::Component,
                    public juce::SettableTooltipClient,
                    private juce::Timer
    {
    public:
        enum class Source { dbfs, vu };
        VuPanel (const juce::String& captionKey, Source s, std::function<float()> poll)
            : key (captionKey), source (s), pollValue (std::move (poll))
        {
            addAndMakeVisible (meter);
            meter.setCaption (tr (key));
            startTimerHz (30);
        }

        void setValue (float v)   { if (source == Source::vu) meter.setVu (v); else meter.setDbfs (v); }
        void updateTexts()        { meter.setCaption (tr (key)); }
        ds::AluVuMeter& getMeter() { return meter; }

        void resized() override   { meter.setBounds (getLocalBounds()); }

    private:
        void timerCallback() override { if (pollValue) setValue (pollValue()); }
        juce::String key;
        Source source;
        std::function<float()> pollValue;
        ds::AluVuMeter meter;
    };
}
