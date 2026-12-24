#include "PbI18n.h"

using namespace juce;

namespace pb
{
    namespace i18n
    {
        //==========================================================================
        // Wörterbuch des Kits. Schlüssel "Standard", "Eigene" und die Preset-Kategorien sind die bisher
        // gespeicherten deutschen Namen - sie stehen so in Projekten und Presets und dürfen sich nicht ändern.
        const Table& kitStrings()
        {
            static const Table table {
                // Kopf
                { "kit.bypass",              "Bypass",                                   "Bypass" },
                { "kit.bypass.tip",          "Effect on/off (bypass without clicks)",    "Effekt an/aus (Bypass ohne Knackser)" },
                { "kit.latency",             "LATENCY",                                  "LATENZ" },
                { "kit.latency.tip",         "Latency the plugin reports to the host",   "Latenz, die das Plugin dem Host meldet" },
                { "pro.undo",                "Undo",                                     "Rückgängig" },
                { "pro.redo",                "Redo",                                     "Wiederholen" },
                { "pro.ab.tip",              "Compare two settings: A and B",            "Zwei Einstellungen vergleichen: A und B" },
                { "kit.settings.tip",        "Settings",                                 "Einstellungen" },
                { "kit.settings.language",   "Language",                                 "Sprache" },
                { "kit.language.english",    "English",                                  "English" },
                { "kit.language.german",     "Deutsch",                                  "Deutsch" },

                // Schalter-Werte für den Host
                { "kit.on",                  "On",                                       "An" },
                { "kit.off",                 "Off",                                      "Aus" },

                // Bauteile (Alu v2): Sync-Taste am Takt-Regler, Auswahl-Knopf Tonhöhe, Lautheit
                { "kit.sync",                "Sync",                                     "Sync" },
                { "kit.free",                "Free",                                     "Frei" },
                // Gemeinsame Anzeigen (PbDisplays.h)
                { "kit.history.in",          "In",                                       "Ein" },
                { "kit.history.out",         "Out",                                      "Aus" },
                { "kit.history.gain",        "Gain history",                             "Gain-Verlauf" },
                { "kit.history.signal",      "Signal",                                   "Signal" },
                { "kit.sync.tip",            "On: note value sets the time. Off: free time in ms",
                                             "An: Notenwert bestimmt die Zeit. Aus: freie Zeit in ms" },
                { "kit.octave",              "Octave",                                   "Oktave" },
                { "kit.followMidi",          "Follows MIDI note",                        "Folgt MIDI-Note" },
                { "kit.lufs.integrated",     "INT",                                      "INT" },
                { "kit.lufs.short",          "S",                                        "S" },
                { "kit.lufs.momentary",      "M",                                        "M" },
                { "kit.lufs.truePeak",       "TP",                                       "TP" },

                // Dialoge
                { "kit.cancel",              "Cancel",                                   "Abbrechen" },
                { "kit.delete",              "Delete",                                   "Löschen" },
                { "kit.replace",             "Replace",                                  "Ersetzen" },

                // Preset-Leiste
                { "Standard",                "Default",                                  "Standard" },
                { "Eigene",                  "User",                                     "Eigene" },
                { "preset.prev.tip",         "Previous preset",                          "Vorheriges Preset" },
                { "preset.next.tip",         "Next preset",                              "Nächstes Preset" },
                { "preset.bar.tip",          "Presets: click opens the list, saving and user presets",
                                             "Presets: Klick öffnet die Liste, Speichern und eigene Presets" },
                { "preset.save",             "Save",                                     "Speichern" },
                { "preset.saveAs",           "Save as …",                                "Speichern unter …" },
                { "preset.save.tip",         "Save preset (Ctrl+S)",                     "Preset speichern (Strg+S)" },
                { "preset.save.tip.mac",     "Save preset (Cmd+S)",                      "Preset speichern (Cmd+S)" },
                { "preset.delete",           "Delete user preset …",                     "Eigenes Preset löschen …" },
                { "preset.openFolder",       "Open preset folder",                       "Preset-Ordner öffnen" },
                { "preset.delete.title",     "Delete preset",                            "Preset löschen" },
                { "preset.delete.question",  "Move “{0}” to the recycle bin?", "„{0}“ in den Papierkorb verschieben?" },
                { "preset.save.title",       "Save preset",                              "Preset speichern" },
                { "preset.save.name",        "Name for the user preset:",                "Name für das eigene Preset:" },
                { "preset.replace.title",    "Replace preset",                           "Preset ersetzen" },
                { "preset.replace.question", "“{0}” already exists. Replace it?", "„{0}“ gibt es schon. Ersetzen?" },

                // Gängige Preset-Kategorien (Schlüssel = bisheriger deutscher Name)
                { "Kreativ",                 "Creative",                                 "Kreativ" },
                { "Gesang",                  "Vocals",                                   "Gesang" },
                { "Gitarre",                 "Guitar",                                   "Gitarre" },
                { "Raum",                    "Room",                                     "Raum" },
                { "Effekt",                  "Effect",                                   "Effekt" },
                { "Dezent",                  "Subtle",                                   "Dezent" },
                { "Bewegung",                "Movement",                                 "Bewegung" },
                { "Breite",                  "Width",                                    "Breite" },
                { "Sprache",                 "Speech",                                   "Sprache" },

                // Einheiten
                { "unit.bars",               "bars",                                     "Takte" },
                { "unit.beats",              "beats",                                    "Schläge" },
            };
            return table;
        }

        //==========================================================================
        namespace
        {
            struct Texts { String en, de; };

            /** Schlüssel -> Texte, einmal aufgebaut (Plugin überschreibt Kit). Danach nur gelesen: threadsicher. */
            const std::unordered_map<String, Texts>& dictionary()
            {
                static const auto map = []
                {
                    std::unordered_map<String, Texts> m;
                    for (auto* table : { &kitStrings(), &pluginStrings() })
                        for (auto& e : *table)
                            m[String::fromUTF8 (e.key)] = { String::fromUTF8 (e.en), String::fromUTF8 (e.de) };
                    return m;
                }();
                return map;
            }

            std::atomic<int> currentLanguage { -1 };   // -1 = noch nicht gelesen
            std::mutex loadMutex;
            Time seenModification;
            int64 seenSize = -1;

            bool languageForced()   { return SystemStats::getEnvironmentVariable ("PB_LANG", {}).isNotEmpty(); }

            var readSettings()
            {
                const auto file = settingsFile();
                if (! file.existsAsFile())
                    return {};
                return JSON::parse (file.loadFileAsString());
            }

            Language readLanguage()
            {
                const auto forced = SystemStats::getEnvironmentVariable ("PB_LANG", {});
                if (forced.isNotEmpty())
                    return fromCode (forced);
                const auto file = settingsFile();
                seenModification = file.getLastModificationTime();
                seenSize = file.getSize();
                return fromCode (readSettings().getProperty ("pluginLanguage", "en").toString());
            }

            /** Deutsche Texte für die wenigen JUCE-eigenen Beschriftungen (Kontextmenü im Textfeld). */
            void applyJuceTexts (Language l)
            {
                if (l != Language::german)
                {
                    LocalisedStrings::setCurrentMappings (nullptr);
                    return;
                }
                LocalisedStrings::setCurrentMappings (new LocalisedStrings (String::fromUTF8 (
                    "language: Deutsch\n"
                    "\"Cut\" = \"Ausschneiden\"\n"
                    "\"Copy\" = \"Kopieren\"\n"
                    "\"Paste\" = \"Einfügen\"\n"
                    "\"Delete\" = \"Löschen\"\n"
                    "\"Select All\" = \"Alles auswählen\"\n"
                    "\"Undo\" = \"Rückgängig\"\n"
                    "\"Redo\" = \"Wiederholen\"\n"), false));
            }
        }

        juce::String code (Language l)            { return l == Language::german ? "de" : "en"; }
        Language fromCode (const juce::String& c)  { return c.trim().toLowerCase().startsWith ("de") ? Language::german : Language::english; }

        File settingsFile()
        {
            const auto custom = SystemStats::getEnvironmentVariable ("PB_SETTINGS_FILE", {});
            if (custom.isNotEmpty())
                return File (custom);
            // Faderhaus-Datei; solange es sie nicht gibt, die Datei aus dem alten Ordner (Umzug)
            const auto appData = File::getSpecialLocation (File::userApplicationDataDirectory);
            const auto now = appData.getChildFile ("Faderhaus").getChildFile ("settings.json");
            const auto old = appData.getChildFile ("Patchbay").getChildFile ("settings.json");
            return now.existsAsFile() || ! old.existsAsFile() ? now : old;
        }

        Language current()
        {
            auto l = currentLanguage.load();
            if (l < 0)
            {
                std::lock_guard<std::mutex> lock (loadMutex);
                l = currentLanguage.load();
                if (l < 0)
                {
                    l = (int) readLanguage();
                    currentLanguage.store (l);
                    if (MessageManager::getInstanceWithoutCreating() != nullptr
                        && MessageManager::getInstanceWithoutCreating()->isThisTheMessageThread())
                        applyJuceTexts ((Language) l);
                }
            }
            return (Language) l;
        }

        String lookup (const String& key, Language l)
        {
            const auto& d = dictionary();
            const auto it = d.find (key);
            if (it == d.end())
                return {};
            return l == Language::german ? it->second.de : it->second.en;
        }

        bool hasKey (const String& key)   { return dictionary().count (key) > 0; }

        //==========================================================================
        /** Beobachtet die Einstellungsdatei (andere Plugins schalten um) und verteilt Wechsel an die Listener.
            Eine Instanz je Plugin-DLL, solange ein Listener lebt. */
        struct Listener::Watch : private Timer
        {
            Watch()
            {
                applyJuceTexts (current());
                if (MessageManager::getInstanceWithoutCreating() != nullptr)
                    startTimer (1000);
            }
            ~Watch() override   { stopTimer(); }

            static std::shared_ptr<Watch> get()
            {
                static std::weak_ptr<Watch> instance;
                auto w = instance.lock();
                if (w == nullptr)
                {
                    w = std::make_shared<Watch>();
                    instance = w;
                    active = w.get();
                }
                return w;
            }

            void notify()
            {
                listeners.call ([] (Listener& l) { l.languageChanged(); });
            }

            void timerCallback() override
            {
                if (languageForced())
                    return;
                const auto file = settingsFile();
                if (file.getLastModificationTime() == seenModification && file.getSize() == seenSize)
                    return;
                const auto l = readLanguage();
                if ((int) l != currentLanguage.load())
                    setLanguage (l, false);
            }

            ListenerList<Listener> listeners;
            static inline Watch* active = nullptr;
        };

        Listener::Listener() : watch (Watch::get())   { watch->listeners.add (this); }

        Listener::~Listener()
        {
            watch->listeners.remove (this);
            if (watch.use_count() == 1)
                Watch::active = nullptr;
        }

        void setLanguage (Language l, bool save)
        {
            currentLanguage.store ((int) l);
            applyJuceTexts (l);

            if (save)
            {
                const auto file = settingsFile();
                auto settings = readSettings();
                if (! settings.isObject())
                    settings = var (new DynamicObject());
                settings.getDynamicObject()->setProperty ("pluginLanguage", code (l));
                file.getParentDirectory().createDirectory();
                file.replaceWithText (JSON::toString (settings));
                seenModification = file.getLastModificationTime();
                seenSize = file.getSize();
            }

            if (Listener::Watch::active != nullptr)
                Listener::Watch::active->notify();
        }
    }

    //==============================================================================
    String tr (const String& key)
    {
        const auto text = i18n::lookup (key, i18n::current());
        return text.isNotEmpty() ? text : key;
    }

    namespace
    {
        const Identifier textKeyProp { "pbTextKey" }, textUpperProp { "pbTextUpper" }, tipKeyProp { "pbTipKey" },
                         choiceKeysProp { "pbChoiceKeys" };

        /** Großbuchstaben auch für Umlaute (toUpperCase hängt sonst vom Laufzeit-Locale ab). */
        String toUpper (const String& s)
        {
            return s.toUpperCase().replace (String::fromUTF8 ("ä"), String::fromUTF8 ("Ä"))
                                  .replace (String::fromUTF8 ("ö"), String::fromUTF8 ("Ö"))
                                  .replace (String::fromUTF8 ("ü"), String::fromUTF8 ("Ü"));
        }
    }

    void setTextKey (Label& l, const String& key, bool upper)
    {
        l.getProperties().set (textKeyProp, key);
        l.getProperties().set (textUpperProp, upper);
        const auto text = tr (key);
        l.setText (upper ? toUpper (text) : text, dontSendNotification);
    }

    void setTextKey (Button& b, const String& key)
    {
        b.getProperties().set (textKeyProp, key);
        b.setButtonText (tr (key));
    }

    void setTooltipKey (Component& c, const String& key)
    {
        c.getProperties().set (tipKeyProp, key);
        if (auto* t = dynamic_cast<SettableTooltipClient*> (&c))
            t->setTooltip (tr (key));
        else
            jassertfalse;   // Komponente hat keinen Tooltip
    }

    void fillChoices (ComboBox& box, const StringArray& keys)
    {
        box.getProperties().set (choiceKeysProp, keys.joinIntoString ("\n"));
        if (box.getNumItems() == keys.size())
        {
            for (int i = 0; i < keys.size(); ++i)
                box.changeItemText (i + 1, tr (keys[i]));
            box.setText (box.getItemText (box.getSelectedItemIndex()), dontSendNotification);
            return;
        }
        box.clear (dontSendNotification);
        for (int i = 0; i < keys.size(); ++i)
            box.addItem (tr (keys[i]), i + 1);
    }

    void showLanguageMenu (Component& target, int menuRowH)
    {
        // Überschrift zweisprachig, damit man das Menü auch in der fremden Sprache findet
        const auto now = i18n::current();
        PopupMenu menu;
        menu.addSectionHeader (now == Language::german ? String::fromUTF8 ("Sprache / Language") : "Language / Sprache");
        menu.addItem (1, tr ("kit.language.english"), true, now == Language::english);
        menu.addItem (2, tr ("kit.language.german"), true, now == Language::german);

        auto options = PopupMenu::Options().withTargetComponent (&target);
        if (menuRowH > 0)
            options = options.withStandardItemHeight (menuRowH);
        menu.showMenuAsync (options, [] (int result)
        {
            if (result == 1) i18n::setLanguage (Language::english);
            if (result == 2) i18n::setLanguage (Language::german);
        });
    }

    void applyLanguage (Component& c)
    {
        auto& props = c.getProperties();
        if (props.contains (textKeyProp))
        {
            const auto key = props[textKeyProp].toString();
            if (auto* l = dynamic_cast<Label*> (&c))
                setTextKey (*l, key, (bool) props[textUpperProp]);
            else if (auto* b = dynamic_cast<Button*> (&c))
                setTextKey (*b, key);
        }
        if (props.contains (tipKeyProp))
            setTooltipKey (c, props[tipKeyProp].toString());
        if (props.contains (choiceKeysProp))
            if (auto* box = dynamic_cast<ComboBox*> (&c))
                fillChoices (*box, StringArray::fromLines (props[choiceKeysProp].toString()));

        for (auto* child : c.getChildren())
            applyLanguage (*child);
        // Nach den Kindern: neue Textbreiten im Layout (z.B. LED-Taster nach Textbreite)
        c.resized();
        c.repaint();
    }
}
