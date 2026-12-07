#pragma once

// PB Kit: Mehrsprachigkeit (Englisch Standard, Deutsch wählbar) für alle PB-Plugins.
// Anleitung zum Umstellen eines Plugins: "D:\Claude Projekte\PB Kit\I18N.md".
//
//  Wörterbuch: Einträge { Schlüssel, Englisch, Deutsch } (UTF-8). Das Kit bringt seine eigenen mit
//  (Preset-Leiste, Bypass, Latenz, Einstellungen, gängige Preset-Kategorien), jedes Plugin seine in
//  Source/Strings.cpp:
//
//      #include "PbI18n.h"
//      const pb::i18n::Table& pb::i18n::pluginStrings()
//      {
//          static const Table table {
//              { "param.drive",   "Drive",            "Färbung" },
//              { "tip.drive",     "Amount of {0}",    "Stärke der {0}" },
//          };
//          return table;
//      }
//
//  Nachschlagen: pb::tr ("param.drive"), mit Platzhaltern pb::tr ("tip.drive", x) -> {0}, {1} ...
//  Unbekannte Schlüssel kommen unverändert zurück: nicht umgestellte Plugins zeigen weiter ihre Texte.
//
//  Sprache: global für alle FH-Plugins des Nutzers, Datei %APPDATA%\Faderhaus\settings.json
//  ({ "pluginLanguage": "en" | "de" }, mit der Faderhaus-App abgestimmt; andere Einträge bleiben erhalten). Ohne: Englisch.
//  Für Tests: PB_SETTINGS_FILE = anderer Pfad der Datei, PB_LANG = en|de erzwingt die Sprache beim Start.
//  Offene Fenster aktualisieren sich nach dem Umschalten (auch in anderen Plugins: Datei wird beobachtet).

#include <juce_gui_basics/juce_gui_basics.h>

namespace pb
{
    enum class Language { english, german };

    namespace i18n
    {
        struct Entry
        {
            const char* key;
            const char* en;
            const char* de;
        };
        using Table = std::vector<Entry>;

        /** Wörterbuch des Kits (PbI18n.cpp). */
        const Table& kitStrings();

        /** Wörterbuch des Plugins (Source/Strings.cpp; ohne: kit/PbStringsNone.cpp, leer). */
        const Table& pluginStrings();

        /** Text zum Schlüssel in der Sprache, leer wenn unbekannt (erst Plugin, dann Kit). */
        juce::String lookup (const juce::String& key, Language);
        bool hasKey (const juce::String& key);

        Language current();
        juce::String code (Language);                    // "en" / "de"
        Language fromCode (const juce::String&);          // alles außer "de" -> Englisch

        /** Sprache umschalten (Message-Thread): speichert die Datei und benachrichtigt alle Listener. */
        void setLanguage (Language, bool save = true);

        /** %APPDATA%\Faderhaus\settings.json (vor dem Umzug die Datei im alten Ordner), oder PB_SETTINGS_FILE. */
        juce::File settingsFile();

        //==========================================================================
        /** Bekommt Sprachwechsel mit (Message-Thread). Meldet sich selbst an und ab. */
        class Listener
        {
        public:
            Listener();
            virtual ~Listener();
            virtual void languageChanged() = 0;

            struct Watch;

        private:
            std::shared_ptr<Watch> watch;
        };
    }

    /** Text zum Schlüssel in der aktuellen Sprache; unbekannte Schlüssel kommen unverändert zurück. */
    juce::String tr (const juce::String& key);

    /** Mit Platzhaltern {0}, {1}, ... */
    template <typename... Args>
    juce::String tr (const juce::String& key, const Args&... args)
    {
        auto text = tr (key);
        int index = 0;
        ((text = text.replace ("{" + juce::String (index++) + "}", juce::String (args))), ...);
        return text;
    }

    //==============================================================================
    // Bauteile, die beim Sprachwechsel von selbst neu beschriftet werden (pb::applyLanguage, der Kit-Editor
    // ruft es für die ganze Oberfläche auf). Der Schlüssel liegt in den Properties der Komponente.

    /** Text einer Label/Button-Beschriftung über einen Schlüssel setzen. upper = in Großbuchstaben. */
    void setTextKey (juce::Label&, const juce::String& key, bool upper = false);
    void setTextKey (juce::Button&, const juce::String& key);

    /** Tooltip über einen Schlüssel (Komponente muss ein SettableTooltipClient sein: Slider, Button, ComboBox ...). */
    void setTooltipKey (juce::Component&, const juce::String& key);

    /** Auswahlfeld mit übersetzten Einträgen füllen (Schlüssel z.B. aus AudioParameterChoice::choices),
        Item-IDs 1..n wie bei addItemList - passt zur ComboBoxAttachment. */
    void fillChoices (juce::ComboBox&, const juce::StringArray& keys);

    /** Menü "Language / Sprache" mit English / Deutsch an target (Zahnrad im Kit-Editor; eigene Editoren rufen es
        aus ihrem Einstellungsknopf auf). menuRowH = Zeilenhöhe (Alu: ds::aluMetrics::menuRowH). */
    void showLanguageMenu (juce::Component& target, int menuRowH = 0);

    /** Alle so beschrifteten Komponenten unterhalb von root neu beschriften, danach resized() und repaint()
        für jede Komponente (Layouts nach Textbreite passen sich an). */
    void applyLanguage (juce::Component& root);
}
