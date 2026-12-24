#pragma once

// PB Kit: Presets für alle PB-Plugins. Vorbild PB Microwave: eigene, zum Plugin passende Namen, je Kategorie
// von zurückhaltend über die Arbeitseinstellung bis extrem, Werte in den Einheiten der Oberfläche.
//
//  Werks-Presets (im Plugin, Source/Presets.cpp):
//      std::vector<pb::Preset> MyProcessor::getFactoryPresets() const
//      {
//          return {
//              { "Drums", "preset.gentlePush", { { "threshold", -12.0f }, { "ratio", 2.0f }, { "mix", 100.0f } } },
//              ...
//          };
//      }
//    Kategorie und Name sind Schlüssel des Wörterbuchs (PbI18n.h): Anzeige in der aktuellen Sprache, gespeichert
//    wird der Schlüssel. Schlüssel nie ändern - bestehende Presets behalten ihren bisherigen (deutschen) Namen als
//    Schlüssel, neue bekommen "preset.<name>". Gängige Kategorien (Kreativ, Gesang, ...) stehen im Kit-Wörterbuch.
//    Nur Abweichungen vom Standardwert eintragen, alles andere setzt das Laden auf den Standard zurück.
//    Einheiten wie angezeigt: dB, Hz, ms, Prozent als 0..100, Auswahl als Index, Schalter 0/1.
//
//  Eigene Presets: Dokumente\Faderhaus\Presets\<Plugin>\<Name>.pbpreset (XML), Kategorie "Eigene".
//  Host: Werks-Presets sind auch Programme (Programm 0 = "Standard"), damit FL & Co. sie im Browser zeigen.
//  Oberfläche: der Kit-Editor zeigt die Preset-Leiste im Kopf, sobald es Werks-Presets gibt. Eigene Editoren
//  setzen pb::PresetBar selbst ein.

#include <juce_audio_processors/juce_audio_processors.h>
#include "AluLookAndFeel.h"
#include "AluControls.h"
#include "PbI18n.h"

namespace pb
{
    struct Preset
    {
        /** Parameter-ID und Wert in Anzeige-Einheit. */
        struct Value
        {
            Value (const char* parameterId, float v) : id (parameterId), value (v) {}
            juce::String id;
            float value;
        };

        /** Schlüssel als UTF-8-Literale (auch mit Umlauten, z.B. bisherige deutsche Namen). */
        Preset (const char* categoryKey, const char* nameKey, std::vector<Value> v)
            : category (juce::String::fromUTF8 (categoryKey)), name (juce::String::fromUTF8 (nameKey)), values (std::move (v)) {}
        Preset (juce::String categoryKey, juce::String nameKey, std::vector<Value> v)
            : category (std::move (categoryKey)), name (std::move (nameKey)), values (std::move (v)) {}

        juce::String category, name;   // Schlüssel (Anzeige über pb::tr)
        std::vector<Value> values;
    };

    //==============================================================================
    /** Lädt und speichert Presets eines Plugins. Alles auf dem Message-Thread. */
    class PresetManager
    {
    public:
        PresetManager (juce::AudioProcessorValueTreeState&, std::vector<Preset> factory, const juce::String& pluginName);

        /** Ein Eintrag der Gesamtliste: Standard, Werks-Presets, eigene Presets (in dieser Reihenfolge). */
        struct Entry
        {
            juce::String category, name;
            int factoryIndex = -1;   // -1 bei Standard und eigenen
            juce::File file;         // nur eigene
            bool isDefault() const   { return factoryIndex < 0 && file == juce::File(); }
            bool isUser() const      { return file != juce::File(); }
        };

        bool hasFactoryPresets() const                          { return ! factory.empty(); }
        const std::vector<Preset>& getFactoryPresets() const    { return factory; }

        /** Gesamtliste (eigene Presets werden bei jedem Aufruf neu von der Platte gelesen). */
        std::vector<Entry> getEntries() const;

        void loadDefault();
        void loadFactory (int index);
        bool loadUser (const juce::File&);
        void load (const Entry&);

        /** Vorheriges/nächstes Preset der Gesamtliste (rundum). */
        void step (int delta);

        /** Speichert den aktuellen Zustand als eigenes Preset (überschreibt gleichnamige). */
        bool saveUser (const juce::String& name);
        bool deleteUser (const juce::File&);

        juce::File getUserFolder() const;
        /** Ordner für eigene Presets eines Plugins unter <documents>. Liegt dort noch kein Ordner, werden eigene
            Presets aus dem alten Ordner übernommen (alter Plugin-Name "PB X" oder der jetzige Name). */
        static juce::File getUserFolder (const juce::File& documents, const juce::String& plugin);

        /** Name und Kategorie als Schlüssel (so gespeichert, unabhängig von der Sprache). */
        juce::String getCurrentName() const;
        juce::String getCurrentCategory() const;

        /** Angezeigter Name in der aktuellen Sprache (eigene Presets: Dateiname). */
        juce::String getCurrentDisplayName() const;
        static juce::String displayName (const Entry&);
        bool currentIsUser() const;
        juce::File getCurrentFile() const;

        /** Wurde seit dem Laden etwas verstellt? (Vergleich der normalisierten Werte, ohne Bypass) */
        bool isModified() const;

        /** Nach setStateInformation: Vergleichsstand neu nehmen (der gespeicherte Zustand gilt als "geladen"). */
        void stateRestored();

        /** Wird beim Speichern des Zustands mitgeschrieben, damit "*" nach dem Neuladen erhalten bleibt. */
        void writeModifiedFlag();

        std::function<void()> onChange;   // Name/Liste geändert (Editor zeichnet neu)

        /** Setzt einen Wert in Anzeige-Einheit (Prozent 0..100) - auch für Tests nützlich. */
        static float toNormalised (juce::RangedAudioParameter&, float displayValue);

    private:
        void apply (const std::vector<Preset::Value>& values);
        void setCurrent (const juce::String& category, const juce::String& name, const juce::File& file);
        void takeSnapshot();
        std::vector<float> currentValues() const;

        juce::AudioProcessorValueTreeState& state;
        std::vector<Preset> factory;
        juce::String pluginName;
        std::vector<float> snapshot;
    };

    //==============================================================================
    /** Preset-Liste als Menü (Standard, Werks-Presets nach Kategorie, eigene Presets, Speichern/Speichern unter/
        Löschen/Ordner) - von der Alu-Leiste (pb::PresetBar) und der Profi-Linie (pb::pro::PresetCapsule) benutzt.
        owner: Komponente für Dialoge (Speichern unter, Nachfragen) und deren LookAndFeel. */
    class PresetMenu
    {
    public:
        PresetMenu (PresetManager&, juce::Component& owner);
        ~PresetMenu();

        /** Öffnet das Menü (options: Zielbereich, Breite, Zeilenhöhe). onClosed: nach dem Schließen (auch Abbruch).
            lookAndFeel: für das Menü selbst (nullptr = das des Ziels bzw. Standard). */
        void show (juce::PopupMenu::Options options, std::function<void()> onClosed = {},
                   juce::LookAndFeel* lookAndFeel = nullptr);

        /** Dialog "Speichern unter". */
        void saveAs();

        /** Speichern-Symbol/Strg+S: ist ein eigenes Preset geladen und geändert, wird es überschrieben (wie
            "Speichern"), sonst öffnet "Speichern unter". Bei offenem Dialog nichts. */
        void save();

        /** Taste für save(): erscheint im Menü neben dem Eintrag, den sie auslöst. */
        void setSaveShortcut (juce::KeyPress k)   { saveShortcut = k; }

    private:
        PresetManager& manager;
        juce::Component::SafePointer<juce::Component> owner;
        std::unique_ptr<juce::AlertWindow> dialog;
        juce::KeyPress saveShortcut;
        std::shared_ptr<PresetMenu*> alive { std::make_shared<PresetMenu*> (this) };

        JUCE_DECLARE_NON_COPYABLE (PresetMenu)
    };

    //==============================================================================
    /** Preset-Leiste im Alu-Look (Schema §6.9): Pfeiltaste ‹ (erhaben 22 x 26, Radius 5), Preset-Feld (Mulde 26 px,
        Radius 5, Name 13 px SemiBold in readout, Chevron in scale; Klick: Menü, offen mit 2-px-Ring in pc), Pfeiltaste ›.
        Die Komponente ist links und rechts je 5 px breiter als die sichtbare Leiste (Platz für die Schatten) und
        am besten so hoch wie der Kopf (48 px): das Menü öffnet an ihrer Unterkante. */
    class PresetBar : public juce::Component,
                      public juce::SettableTooltipClient,
                      private juce::Timer,
                      private i18n::Listener
    {
    public:
        explicit PresetBar (PresetManager&);
        ~PresetBar() override;

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override   { repaint(); }
        void mouseExit (const juce::MouseEvent&) override    { repaint(); }

        /** Maße: Pfeile 22 x 26, 4 px Abstand, Feld 220 / 170 / 116 px je nach Fensterbreite (ds::aluMetrics). */
        static constexpr int arrowSize = 26, arrowW = 22, gap = 4, wellH = 26, preferredWellW = 220, minWellW = 96;
        static constexpr int margin = 5;   // links/rechts für die Schatten
        int getPreferredWidth() const   { return 2 * (margin + arrowW + gap) + preferredWellW; }
        /** Breite der Komponente für eine Feldbreite (z.B. ds::aluMetrics::presetFieldW (fensterBreite)). */
        static int widthForField (int fieldW)  { return 2 * (margin + arrowW + gap) + fieldW; }

        void showMenu();

        /** Feld wie bei offenem Menü zeichnen (2-px-Ring in pc) - für Vorschaubilder. */
        void showOpenState (bool open)   { menuOpen = open; repaint(); }

    private:
        void timerCallback() override;
        void languageChanged() override   { applyLanguage (*this); }
        juce::Rectangle<float> wellBounds() const;

        PresetManager& manager;
        ds::AluArrowButton prev { false }, next { true };
        juce::String shownText;
        bool shownModified = false, menuOpen = false;
        PresetMenu menu;
        juce::Component::SafePointer<PresetBar> self { this };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetBar)
    };
}
