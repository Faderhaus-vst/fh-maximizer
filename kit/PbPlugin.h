#pragma once

// PB Kit: gemeinsames Grundgerüst aller FH-Plugins (Hersteller Faderhaus).
// Kanonisch in "D:\Claude Projekte\PB Kit\kit", per sync.ps1 in jedes PB-Repo kopiert - nur dort ändern.
//
// Ein Plugin besteht dann nur aus:
//   - einer DSP-Klasse (ohne JUCE-Processor, damit der Test sie direkt messen kann)
//   - einer Unterklasse von pb::Processor (Parameter + DSP aufrufen)
//   - optional einer Anzeige (juce::Component) für den Editor
//
// Der Rahmen übernimmt: Stereo/Mono-Busse, Bypass ohne Knackser (auch bei Latenz), Latenz an den Host melden,
// Ein-/Ausgangspegel, Speichern/Laden, und den kompletten Editor (Kopf, Anzeige, Regler aus den Parametern).
//
// Aussehen: Designschema „Alu“ Version 2 (DESIGN-SCHEMA-ALU.md, freigegeben 25.11.2026,
// PB Inspect\design-ergebnisse\PB Alu (Standard)\pb-alu-v2\pb-alu). Theme, LookAndFeel und Bauteile liegen im
// Designsystem (design/AluTheme.h, AluLookAndFeel.h, AluControls.h), Rahmen und Parameter-Bindung hier.
// Wie ein Plugin umgestellt wird: "D:\Claude Projekte\PB Kit\ALU-V2.md" (Schritte, Kit-API, Checkliste).

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <optional>
#include "DesignSystem.h"
#include "AluLookAndFeel.h"
#include "AluControls.h"
#include "PbPresets.h"
#include "PbI18n.h"

namespace pb
{
    /** Text mit Umlauten (Quelltext ist UTF-8). Veraltet: Texte gehören ins Wörterbuch (pb::tr, I18N.md). */
    inline juce::String de (const char* utf8) { return juce::String::fromUTF8 (utf8); }

    using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;

    //==============================================================================
    // Parameter-Bausteine: Bereich, Standard, Einheit, und wo die Mitte des Reglers liegt.
    //
    // Mehrsprachig: name, unit und die Einträge von choiceParam sind Schlüssel des Wörterbuchs (PbI18n.h).
    // Host und Editor zeigen sie in der aktuellen Sprache; die IDs bleiben, gespeicherte Zustände laden
    // unverändert. Unbekannte Schlüssel erscheinen wörtlich (nicht umgestellte Plugins bleiben wie sie sind).
    // Bipolare Bereiche (min < 0 < max) zeigen Werte mit Vorzeichen, 0 ohne (Schema 7a: "+3.0 dB", "0.0 dB").

    /** Für eigene Parameterklassen: Name und Einheit über das Wörterbuch, z.B.
        std::make_unique<pb::Translated<juce::AudioParameterFloat>> (juce::ParameterID { "pan", 1 }, "param.pan", ...). */
    template <typename Base>
    struct Translated : Base
    {
        using Base::Base;
        juce::String getName (int maximumStringLength) const override  { return tr (this->name).substring (0, maximumStringLength); }
        juce::String getLabel() const override                         { return tr (this->label); }
    };

    /** Fließkomma-Parameter. centre > 0: Regler-Mitte liegt dort (z.B. 1000 Hz bei 20..20000). */
    std::unique_ptr<juce::AudioParameterFloat> floatParam (const juce::String& id, const juce::String& name,
                                                           float min, float max, float def,
                                                           const juce::String& unit = {}, float centre = 0.0f,
                                                           int decimals = 1);

    /** Prozent 0..100 (intern 0..1). */
    std::unique_ptr<juce::AudioParameterFloat> percentParam (const juce::String& id, const juce::String& name, float def01);

    /** Pegel in dB. */
    std::unique_ptr<juce::AudioParameterFloat> dbParam (const juce::String& id, const juce::String& name,
                                                        float minDb, float maxDb, float defDb);

    /** Frequenz in Hz, logarithmisch. */
    std::unique_ptr<juce::AudioParameterFloat> hzParam (const juce::String& id, const juce::String& name,
                                                        float minHz, float maxHz, float defHz);

    /** Zeit in ms, logarithmisch. */
    std::unique_ptr<juce::AudioParameterFloat> msParam (const juce::String& id, const juce::String& name,
                                                        float minMs, float maxMs, float defMs);

    std::unique_ptr<juce::AudioParameterChoice> choiceParam (const juce::String& id, const juce::String& name,
                                                             const juce::StringArray& choices, int def);

    std::unique_ptr<juce::AudioParameterBool> boolParam (const juce::String& id, const juce::String& name, bool def);

    /** Text eines Werts mit Vorzeichen bei bipolaren Bereichen ("+3.0", "−3.0", "0.0"). */
    juce::String signedValue (float v, int decimals, bool bipolar);

    /** Panorama -100 ... +100 (Schema 7a): Anzeige "L 40", "C", "R 40"; Eingabe auch "L40", "-40", "C". */
    std::unique_ptr<juce::AudioParameterFloat> panParam (const juce::String& id, const juce::String& name, float def = 0.0f);
    juce::String panText (float v);

    /** Kopf-Bausteine (7b) für eigene Editoren und Kopf-Extras: Wertanzeige "LABEL [Mulde]" rechtsbündig in area,
        Statusanzeige (Mulde 24 px mit LED und Text). Breiten zum Platzieren. */
    namespace head
    {
        float readoutWidth (const juce::String& caption, int wellWidth = 52);
        void drawReadout (juce::Graphics&, juce::Rectangle<float> area, const juce::String& caption, const juce::String& value,
                          int wellWidth, const ds::AluTheme&);
        float statusWidth (const juce::String& offText, const juce::String& onText);
        void drawStatus (juce::Graphics&, juce::Rectangle<float> area, const juce::String& text, bool lit, juce::Colour pc,
                         const ds::AluTheme&);
    }

    /** Notenname (Deutsch H, sonst B; Kreuz als ♯) und Name mit Oktave (MIDI 48 = "C3"). */
    juce::String noteName (int pitchClass);
    juce::String noteText (int midiNote);

    //==============================================================================
    // Bauteile der Reglerzeile (Schema §6.2-6.8, 7g). Das Kit wählt sie selbst aus Typ und Namen des Parameters:
    //   Bool -> Taster C, Auswahl mit 2-4 Optionen -> Wahlschalter, 5-8 -> Tastenfeld, mehr -> Stepper,
    //   Takt/Notenwert -> Rastregler (mit Sync-Taste, wenn es "Frei" gibt), Pegel (Input, Output, Makeup ...) -> Fader,
    //   Nebenregler (Knee, Hysterese, Dither ...) -> Mini-Slider, alles andere -> Drehregler mit Funktion aus dem Namen.
    //   Mix steht immer ganz rechts hinter einer Naht.
    // Abweichungen liefert das Plugin über Processor::getControlStyle (id).

    using Function = ds::alu::Function;

    enum class Widget
    {
        automatic,
        knob,       // Drehregler (§6.2) - Funktion aus ControlStyle::function oder dem Namen
        fader,      // vertikaler Fader, nur für Pegel (§6.8)
        mini,       // Mini-Slider, zwei übereinander in einer Spalte (§6.8)
        key,        // Taster C (§6.4)
        flatKey,    // flache LED-Taste (7b)
        switcher,   // Wahlschalter 2-4 Optionen (§6.8)
        keypad,     // Tastenfeld 5-8 Optionen (§6.8)
        stepper,    // Stepper ‹ Wert › (7e)
        rast,       // Rastregler ohne Sync (Zahlen: Stimmen, Stufen)
        beat,       // Takt: Rastregler mit Notensymbol, Sync-Taste wenn es "Frei" gibt (§6.7)
        picker,     // Auswahl-Knopf mit Panel (7g)
        combo       // Aufklappmenü - nur als Notlösung (§6.8), nicht mehr verwenden
    };

    struct ControlStyle
    {
        Widget widget = Widget::automatic;
        std::optional<Function> function;            // leer = aus dem Namen (§6.7); Zeit nur mit Einheit ms/s
        juce::String captionKey;                     // eigene Beschriftung (Schlüssel), sonst der Parametername
        juce::String tooltipKey;                     // Tooltip am Bauteil (Schlüssel)

        /** Größe (7e.1): compact = Kappe 0,78 (Nut 50), Wertfeld 76 rechts, Zeile 74 (EQ 2);
            small = Nut 42, Label 9 px, Wertfeld 62 x 18, Zeile 84, flache Taste 22 px (Bass Control 2). */
        enum class Size { normal, compact, small } size = Size::normal;
        bool arcFromStart = false;                   // bipolarer Bereich, dessen Ende "Aus" ist: Bogen vom Anfang
        float knobScale = 1.0f;                      // großer Regler (Tune, Reverb 2 Decay): 1,3-1,6
        bool centreDetent = true;                    // Mittelraste bei bipolaren Reglern und Fadern (§6.11)

        // Tastenfeld: Spalten (0 = automatisch: bis 5 in einer Reihe, sonst 4 + Rest), Tastenbreite, Symbole/Kürzel
        int keypadColumns = 0, keyWidth = ds::aluMetrics::padKey;
        std::vector<ds::AluKeypad::Key> keys;
        bool noReadout = false;                      // keine Werteanzeige unter dem Tastenfeld (z.B. Vokal)

        // Takt (beat): Index der Option "Frei"; -2 = automatisch (Text "Frei"/"Free"/"Off"), -1 = keine Sync-Taste
        int freeIndex = -2;
        int beatShownWhenFree = -1;                  // Notenwert, den der Takt bei Frei zeigt (Option), -1 = Standard

        // Auswahl-Knopf (picker): Tonhöhe = Option i ist MIDI-Note firstMidiNote + i (Auswahl) bzw. der Wert selbst ist
        // die MIDI-Note (Float/Int mit Schritt 1); Akkord = Gruppen (Reihenfolge der Einträge = Reihenfolge der
        // Optionen). followParameter: Bool-Parameter für "Folgt MIDI-Note" (optional).
        enum class Picker { note, chord } picker = Picker::note;
        int firstMidiNote = 0;
        std::vector<ds::AluChordPanel::Group> chordGroups;
        juce::String followParameter;
    };

    //==============================================================================
    /** Basis aller PB-Plugins. Unterklasse: Parameter im Konstruktor übergeben, prepareDsp/processDsp füllen. */
    class Processor : public juce::AudioProcessor,
                      private i18n::Listener
    {
    public:
        /** layout ohne "bypass" - den legt der Rahmen selbst an. */
        explicit Processor (Layout layout);
        ~Processor() override = default;

        //--- für die Unterklasse ------------------------------------------------------
        virtual void prepareDsp (double sampleRate, int maxBlockSize, int numChannels) = 0;

        /** Verarbeitet den Block an Ort und Stelle (1 oder 2 Kanäle). */
        virtual void processDsp (juce::AudioBuffer<float>&) = 0;

        virtual void resetDsp() {}

        /** Editor: Parameter-IDs für die Reglerzeile (Reihenfolge = Anzeige; "|" beginnt eine neue Reihe, §6.1)
            und optional eine Anzeige. Die Anzeige ist ein pb::Display (eine Mulde) oder eine durchsichtige
            juce::Component, die mehrere pb::Display und eigene Regler auf der Platte enthält - Hell/Dunkel und pc
            bekommen alle pb::Display darin. */
        virtual juce::StringArray getEditorParameters() const = 0;
        virtual std::unique_ptr<juce::Component> createDisplay() { return {}; }
        virtual juce::Point<int> getEditorSize() const { return { 560, 340 }; }

        /** Bauteil einer Spalte abweichend von der Automatik (z.B. Gain als Fader, Tone als Frequenz). */
        virtual ControlStyle getControlStyle (const juce::String& /*parameterId*/) const { return {}; }

        /** false = Regler inaktiv: 45 % Deckkraft, entsättigt, nicht bedienbar (z.B. Ratio, solange Expander aus ist).
            Wird vom Editor laufend abgefragt (Message-Thread). */
        virtual bool isControlActive (const juce::String& /*parameterId*/) const { return true; }

        /** Kopf-Extras (7b) zwischen Preset-Leiste und Latenz: Wertanzeigen, flache Taste, Statuslampe. */
        struct HeadItem
        {
            enum class Kind { readout, key, status } kind = Kind::readout;
            juce::String captionKey;                  // readout: Beschriftung ("GR"); status: Text, wenn aus (optional)
            std::function<juce::String()> value;      // readout: Wert ("−5.9 dB"); status: Text, wenn an
            juce::String parameterId;                 // key: Bool-Parameter
            std::function<bool()> lit;                // status: Lampe an
            int wellWidth = 52;                       // readout: Breite der Mulde
        };
        virtual std::vector<HeadItem> getHeadItems() const { return {}; }

        /** Latenz im Kopf zeigen (Vocal-artige Plugins ohne Latenz: false). */
        virtual bool showsLatency() const { return true; }

        /** Werks-Presets (PbPresets.h): Kategorie, Name, nur Abweichungen vom Standard in Anzeige-Einheiten.
            Leer = keine Preset-Leiste. Wird einmal beim ersten Zugriff gelesen. */
        virtual std::vector<Preset> getFactoryPresets() const { return {}; }

        /** Presets laden/speichern (Message-Thread). */
        PresetManager& presets();

        /** Plugin-Farbe pc (Schema §4): Kennstreifen, Reglerbogen, LEDs, Bypass-Symbol, Anzeige. */
        virtual juce::Colour getPluginColour() const { return ds::AluTheme::aluIndigo(); }

        /** Latenz in Samples melden (z.B. Lookahead). Auf dem Audio-Thread erlaubt; Host wird asynchron informiert. */
        void setDspLatency (int samples);

        /** Parameterwert (roh, wie angezeigt: dB, Hz, ms, 0..1 bei Prozent, Index bei Auswahl, 0/1 bei Schaltern). */
        float param (const juce::String& id) const;

        //--- fertig ---------------------------------------------------------------------
        juce::AudioProcessorValueTreeState params;

        /** Profi-Linie (FhPro.h): Sitzungsdaten des Editors (A/B, Undo), überleben das Schließen des Fensters. */
        std::shared_ptr<void> proSession;

        float getAndResetInputPeak() noexcept  { return inputPeak.exchange (0.0f); }
        float getAndResetOutputPeak() noexcept { return outputPeak.exchange (0.0f); }
        double getProcessingSampleRate() const noexcept { return sampleRate; }

        void prepareToPlay (double sampleRate, int samplesPerBlock) override;
        void releaseResources() override {}
        bool isBusesLayoutSupported (const BusesLayout&) const override;
        void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
        using AudioProcessor::processBlock;
        void reset() override;

        juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

        juce::AudioProcessorEditor* createEditor() override;
        bool hasEditor() const override                     { return true; }
        const juce::String getName() const override         { return JucePlugin_Name; }
        bool acceptsMidi() const override                   { return false; }
        bool producesMidi() const override                  { return false; }
        bool isMidiEffect() const override                  { return false; }
        double getTailLengthSeconds() const override        { return 0.0; }
        // Programme = Standard + Werks-Presets (für den Preset-Browser des Hosts)
        int getNumPrograms() override;
        int getCurrentProgram() override;
        void setCurrentProgram (int) override;
        const juce::String getProgramName (int) override;
        void changeProgramName (int, const juce::String&) override {}
        void getStateInformation (juce::MemoryBlock&) override;
        void setStateInformation (const void* data, int sizeInBytes) override;

    private:
        static Layout withBypass (Layout);
        void languageChanged() override;

        juce::AudioParameterBool* bypassParam = nullptr;
        std::unique_ptr<PresetManager> presetManager;
        double sampleRate = 44100.0;
        int latency = 0;
        juce::AudioBuffer<float> dry;
        juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 1 << 16 };
        juce::SmoothedValue<float> wet { 1.0f };   // 1 = Effekt, 0 = Bypass; weicher Übergang gegen Knackser
        std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f };

        JUCE_DECLARE_WEAK_REFERENCEABLE (Processor)
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Processor)
    };

    //==============================================================================
    /** Anzeige im Alu-Look (Schema §6.6): dunkle Mulde mit Radius 8 und Glasreflex - zeichnet der Rahmen.
        Unterklasse liefert nur den Inhalt. area = Innenfläche der Mulde (lokale Koordinaten). */
    class Display : public juce::Component
    {
    public:
        /** Statischer Teil (Raster, Skalen, feste Beschriftung): gecacht, neu bei Größe, Hell/Dunkel, pc oder
            invalidateBackground(). */
        virtual void paintBackground (juce::Graphics&, juce::Rectangle<float> /*area*/, const ds::AluTheme&, juce::Colour /*pc*/) {}

        /** Inhalt (Kurven, Werte, Griffe): bei jedem repaint(), auf die Mulde geclippt. */
        virtual void paintContent (juce::Graphics&, juce::Rectangle<float> area, const ds::AluTheme&, juce::Colour pc) = 0;

        /** Statuszeile oben rechts (7a): pc, 11 px SemiBold, Großbuchstaben (Einheiten bleiben), 8 px Innenabstand. */
        void drawStatus (juce::Graphics&, juce::Rectangle<float> area, const juce::String& text,
                         juce::Justification = juce::Justification::topRight) const;

        /** Statischen Teil neu zeichnen lassen (z.B. andere Skala). */
        void invalidateBackground()                 { background = {}; repaint(); }

        const ds::AluTheme& theme() const           { return ds::AluTheme::get (lookDark); }
        juce::Colour pluginColour() const           { return lookColour; }
        juce::Rectangle<float> wellArea() const     { return getLocalBounds().toFloat().withTrimmedBottom (1.0f); }

        /** Vom Editor: Modus und Plugin-Farbe. */
        void setLook (bool isDark, juce::Colour pluginColour);

        void paint (juce::Graphics&) final;
        void resized() override                     { background = {}; }

    private:
        bool lookDark = false;
        juce::Colour lookColour = ds::AluTheme::aluIndigo();
        juce::Image background, overlay;   // Mulde + Raster, darüber Innenschatten + Glas
        float cachedScale = 0.0f;
    };

    //==============================================================================
    /** Eine Spalte der Reglerzeile für einen Parameter (Label mit Symbol, Bauteil, Werteanzeige), an den Parameter
        gebunden (Automation, Gesten, Doppelklick = Standard). Der Kit-Editor legt sie selbst an; eigene Editoren
        setzen sie genauso ein:

            auto c = std::make_unique<pb::ParamControl> (processor, "threshold");
            addAndMakeVisible (*c);
            c->setBounds (x, rowTop, c->getColumnWidth (104), ds::aluMetrics::rowH);   // Spalte 118 px hoch

        Mini-Slider sind nur 36 px hoch (Kopf 16 + 4 + Bahn 16): zwei übereinander in einer Spalte, 18 px unter
        der Zeilenoberkante, 10 px Abstand (getHeightForRow). */
    class ParamControl : public juce::Component,
                         public juce::SettableTooltipClient,
                         private juce::AudioProcessorParameter::Listener,
                         private juce::AsyncUpdater
    {
    public:
        /** Stil aus Processor::getControlStyle (wird beim Sprachwechsel neu abgefragt: Kürzel, Beschriftung). */
        ParamControl (Processor&, const juce::String& parameterId);
        ParamControl (Processor&, const juce::String& parameterId, ControlStyle);
        /** Ohne pb::Processor, an einen beliebigen AudioProcessorValueTreeState (Vocal-Plugins, eigene Prozessoren). */
        ParamControl (juce::AudioProcessorValueTreeState&, const juce::String& parameterId, ControlStyle = {});
        ~ParamControl() override;

        const juce::String& getParameterId() const   { return id; }
        juce::RangedAudioParameter* getParameter() const { return parameter; }
        Widget getWidget() const                       { return widget; }
        Function getFunction() const                   { return function; }
        bool isMix() const                             { return function == Function::mix && widget == Widget::knob; }
        bool isTime() const                            { return function == Function::time && widget == Widget::knob; }

        /** Feste Breite (Taster, Fader, Wahlschalter, Tastenfeld, Auswahl-Knopf, flache Taste) oder 0 = flexible Spalte. */
        int getFixedWidth() const;
        int getColumnWidth (int flexibleWidth) const   { const int f = getFixedWidth(); return f > 0 ? f : flexibleWidth; }

        /** Zeilenhöhe: 118 px, beim großen Regler mehr (nur Nut und Kappe wachsen), kompakt 74, klein 84, Mini 36. */
        int getRowHeight() const;

        /** Eigene Beschriftung (statt Parametername bzw. captionKey), z.B. "Threshold" statt "Band 2 Threshold". */
        void setCaption (const juce::String& text);

        /** Auf einen anderen Parameter umbinden (gleiches Bauteil), z.B. gewähltes Band. */
        void rebind (const juce::String& parameterId);

        /** Tooltip (Schlüssel) am Bauteil selbst (Regler, Taste, Schalter ...). */
        void setTooltipKey (const juce::String& key);

        /** Inneres Bauteil (z.B. für eigene Eigenschaften); nullptr, wenn es keins gibt. */
        juce::Slider* getSlider() const;
        juce::Button* getButton() const;

        /** Inaktiv: 45 %, entsättigt, nicht bedienbar. */
        void setActive (bool);
        /** Gedimmt, aber bedienbar (Zeit-Regler bei Sync an). */
        void setDimmed (bool);

        /** Takt mit Sync: Zeit-Regler, der bei Sync an gedimmt wird (§6.7, Gruppe Zeit + Takt). */
        void setTimePartner (ParamControl* time)       { timePartner = time; updateSync(); }
        bool hasSync() const                           { return freeIndex >= 0; }
        void updateSync();

        /** Als flache LED-Taste in einem Stapel (7b), statt Taster C. */
        void setFlatKey (bool);

        /** Texte neu (Sprachwechsel). */
        void updateTexts();

        void paint (juce::Graphics&) override;
        void resized() override;

        // Maße der kleinen und kompakten Regler (7e.1)
        static constexpr int compactGroove = 50, compactReadoutW = 76, compactColW = 6 + 56 + compactReadoutW + 6, compactRowH = 74;
        static constexpr int smallGroove = 42, smallReadoutW = 62, smallReadoutH = 18, smallRowH = 84;

    private:
        void parameterValueChanged (int, float) override  { triggerAsyncUpdate(); }
        void parameterGestureChanged (int, bool) override {}
        void handleAsyncUpdate() override;
        void init();
        void build();
        void attach();
        void setChoice (int index);
        int choiceIndex() const;
        int numSteps() const;
        int firstNote() const;
        float captionHeight() const;
        juce::String caption() const;
        juce::StringArray optionTexts() const;

        juce::AudioProcessorValueTreeState& state;
        Processor* processor = nullptr;
        bool styleFromProcessor = false;
        juce::String id, captionOverride;
        ControlStyle style;
        juce::RangedAudioParameter* parameter = nullptr;
        Widget widget = Widget::knob;
        Function function = Function::none;

        std::unique_ptr<ds::AluSlider> slider;
        std::unique_ptr<juce::ToggleButton> toggle, syncKey;
        std::unique_ptr<ds::AluSwitch> switcher;
        std::unique_ptr<ds::AluKeypad> keypad;
        std::unique_ptr<ds::AluStepper> stepper;
        std::unique_ptr<ds::AluRastKnob> rast;
        std::unique_ptr<ds::AluPicker> picker;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachment;

        std::vector<int> rastToChoice;   // Takt: Rastpunkt -> Option (ohne "Frei")
        int freeIndex = -1, lastNote = -1;
        ParamControl* timePartner = nullptr;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParamControl)
    };

    //==============================================================================
    /** Editor aller PB-Plugins: Platte, Kopf (Kennstreifen, Name, Preset-Leiste, Latenz, Bypass), Naht, Anzeige-Mulde,
        Reglerzeilen aus den Parametern (pb::ParamControl je Spalte, Mix rechts hinter einer Naht, Zeit + Takt als
        Gruppe, Mini-Slider paarweise, lange Taster bei Platznot als flache LED-Tasten gestapelt). */
    class Editor : public juce::AudioProcessorEditor,
                   private juce::Timer,
                   private i18n::Listener
    {
    public:
        explicit Editor (Processor&);
        ~Editor() override;

        void paint (juce::Graphics&) override;
        void resized() override;

        /** Hell/Dunkel und pc an alle pb::Display in der Anzeige geben (auch verschachtelte). Passiert beim
            Öffnen und bei jedem Moduswechsel von selbst; nur nötig, wenn eine Mulde später dazukommt. */
        void refreshDisplayLook();

    private:
        struct Column;
        struct Row;
        void timerCallback() override;
        void themeChanged();
        void languageChanged() override;
        void updateControlTexts();

        Processor& processor;
        ds::AluLookAndFeel lookAndFeel;
        juce::TooltipWindow tooltips { this, 500 };
        std::unique_ptr<juce::Component> display;
        juce::OwnedArray<ParamControl> controls;
        std::vector<std::unique_ptr<Row>> rows;
        ds::AluPowerButton bypassButton { "Bypass" };
        std::unique_ptr<PresetBar> presetBar;
        juce::String latencyText;
        bool compactLatency = false;   // unter 700 px Fensterbreite nur die Mulde ohne "LATENZ" (§6.1)
        float titleWidth() const;
        juce::Rectangle<float> latencyWell() const;
        void layoutRow (Row&, int top);
        std::vector<juce::Rectangle<float>> mixSeams, groupWells, rowSeams;
        std::vector<std::pair<juce::Rectangle<float>, juce::String>> sectionTitles;

        // Kopf-Extras (7b)
        std::vector<Processor::HeadItem> headItems;
        juce::OwnedArray<ParamControl> headKeys;
        std::vector<juce::Rectangle<float>> headItemAreas;
        float headExtrasWidth() const;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Editor)
    };
}
