// PB Kit: Prüfung der Mehrsprachigkeit eines Plugins ("keine fehlende Übersetzung").
// Baut als <Target>I18nTest.exe (pb_add_plugin). Prüft:
//   1. Wörterbuch (Kit + Source/Strings.cpp): jeder Eintrag hat Schlüssel, Englisch und Deutsch, keine doppelten
//      Schlüssel, Englisch ohne Umlaute, gleiche Platzhalter {0} {1} in beiden Sprachen.
//   2. Quelltext des Plugins (Source/, ohne das Wörterbuch): jeder Schlüssel, der benutzt wird (tr ("..."),
//      setTextKey, setTooltipKey oder alles, was wie "abc.def" aussieht), steht im Wörterbuch; kein deutscher
//      Text mehr in Anführungszeichen (Umlaute, ß, „, typische deutsche Wörter, pb::de (...)).
// Aufruf ohne Argumente prüft den beim Konfigurieren eingetragenen Ordner, sonst: I18nTest.exe <Ordner>.
// Exit-Code 0 = grün. Kommentare werden übersprungen; Literale, die genau ein Schlüssel sind, sind erlaubt
// (z.B. bisherige deutsche Preset-Namen, die als Schlüssel bleiben).

#include "PbI18n.h"
#include <iostream>
#include <regex>
#include <set>

using namespace juce;

namespace
{
    int errors = 0;

    void fail (const String& where, const String& what)
    {
        ++errors;
        std::cout << "FEHLER  " << where.toStdString() << ": " << what.toStdString() << "\n";
    }

    bool hasGermanCharacters (const String& s)
    {
        for (auto c : { 0xe4, 0xf6, 0xfc, 0xc4, 0xd6, 0xdc, 0xdf, 0x201e })   // ä ö ü Ä Ö Ü ß „
            if (s.containsChar ((juce_wchar) c))
                return true;
        // als Escape im Quelltext ("\xc3\xa4" ...)
        return s.containsIgnoreCase ("\\xc3\\xa4") || s.containsIgnoreCase ("\\xc3\\xb6") || s.containsIgnoreCase ("\\xc3\\xbc")
            || s.containsIgnoreCase ("\\xc3\\x9f") || s.containsIgnoreCase ("\\u00e4") || s.containsIgnoreCase ("\\u00fc");
    }

    /** Eindeutig deutsche Wörter (ganze Wörter, ohne Groß-/Kleinschreibung - "PEGEL" zählt auch). Wörter, die es
        klein geschrieben auch im Englischen gibt (links, hell), nur in Großschreibung. Heuristik: findet die
        typischen Reste, nicht jeden deutschen Satz. */
    String germanWord (const String& s)
    {
        static const StringArray words {
            "und", "oder", "mit", "für", "nicht", "nur", "bei", "nach", "über", "unter", "vom", "zum", "zur", "im", "zu",
            "der", "das", "dem", "des", "eine", "einen", "kein", "keine", "ist", "sind", "wird", "werden", "beim", "auf",
            "aus", "ein", "jetzt", "letzten", "intern", "extern", "Pegel", "Quelle", "Absenkung", "Glocke", "Hochpass",
            "Tiefpass", "Eingang", "Ausgang", "Verlauf", "Kennlinie", "Regelung", "Latenz", "Speichern", "Laden", "Eigene",
            "Takte", "Stil", "Tiefe", "Zeit", "Raum", "Gesang", "Gitarre", "Kreativ", "Dunkel", "Mitte", "Rechts",
            "Menge", "Stufe", "Frequenz", "Anzeige", "Klang", "Breite", "Schwelle", "Verstärkung", "Lautstärke", "Kanal",
            "Spur", "Rauschen", "Ziehen", "Klick", "Doppelklick", "Mausrad", "Punkt", "Spitze", "Spitzen", "Erkennung",
            "Abschnitt", "Einstellungen", "Sprache", "Wert", "Werte", "Stärke", "Färbung", "Hören", "Güte", "Röhre",
            "ruhig", "flach", "kleben", "sanft", "vorn", "Zaum", "Pumpen", "Kompressor", "Akustik", "weich", "leise",
            "laut", "schnell", "langsam", "kurz", "lang", "breit", "eng", "voll", "trocken", "nass", "tief", "hoch",
            "dick", "dünn", "Takt", "Schlag", "Schläge", "Halbton", "Oktave", "Stimme", "Bewegung", "Dezent"
        };
        static const StringArray caseSensitive { "Hell", "Links" };
        // Wortgrenzen selbst prüfen (std::regex kennt keine Unicode-Buchstaben)
        const auto isLetter = [] (juce_wchar c) { return CharacterFunctions::isLetter (c); };
        for (int n = 0; n < words.size() + caseSensitive.size(); ++n)
        {
            const bool exact = n >= words.size();
            const auto& w = exact ? caseSensitive[n - words.size()] : words[n];
            int from = 0;
            for (;;)
            {
                const int i = exact ? s.indexOf (from, w) : s.indexOfIgnoreCase (from, w);
                if (i < 0)
                    break;
                const bool startOk = i == 0 || ! isLetter (s[i - 1]);
                const bool endOk = i + w.length() >= s.length() || ! isLetter (s[i + w.length()]);
                if (startOk && endOk)
                    return w;
                from = i + 1;
            }
        }
        return {};
    }

    StringArray placeholders (const String& s)
    {
        StringArray result;
        int i = 0;
        while ((i = s.indexOfChar (i, '{')) >= 0)
        {
            const int end = s.indexOfChar (i, '}');
            if (end < 0)
                break;
            result.addIfNotAlreadyThere (s.substring (i, end + 1));
            i = end + 1;
        }
        result.sort (false);
        return result;
    }

    bool looksLikeKey (const String& s)
    {
        static const std::wregex key (L"^[a-z][A-Za-z0-9]*(\\.[A-Za-z0-9_]+)+$");
        if (! std::regex_match (s.toWideCharPointer(), key))
            return false;
        static const StringArray fileTypes { "svg", "png", "jpg", "xml", "json", "txt", "wav", "pbpreset", "vst3", "exe",
                                             "dll", "cpp", "h", "md", "ttf", "otf", "log", "settings", "zip" };
        return ! fileTypes.contains (s.fromLastOccurrenceOf (".", false, false));
    }

    //==========================================================================
    void checkTable (const pb::i18n::Table& table, const String& name, std::set<String>& keys, bool isPlugin)
    {
        std::set<String> own;
        for (auto& e : table)
        {
            const auto key = String::fromUTF8 (e.key ? e.key : "");
            const auto en = String::fromUTF8 (e.en ? e.en : "");
            const auto de = String::fromUTF8 (e.de ? e.de : "");
            const auto where = name + " \"" + key + "\"";

            if (key.isEmpty())  fail (where, "leerer Schluessel");
            if (en.isEmpty())   fail (where, "englischer Text fehlt");
            if (de.isEmpty())   fail (where, "deutscher Text fehlt");
            if (! own.insert (key).second)
                fail (where, "Schluessel doppelt");
            if (hasGermanCharacters (en))
                fail (where, "englischer Text enthaelt Umlaute/ß/„: " + en);
            else if (auto w = germanWord (en); w.isNotEmpty() && en != de)
                fail (where, "englischer Text enthaelt das deutsche Wort \"" + w + "\": " + en);
            if (placeholders (en) != placeholders (de))
                fail (where, "Platzhalter unterschiedlich: \"" + en + "\" / \"" + de + "\"");

            if (isPlugin && keys.count (key) > 0)
                std::cout << "Hinweis " << where.toStdString() << ": ueberschreibt den Kit-Eintrag\n";
            keys.insert (key);
        }
    }

    //==========================================================================
    struct Literal
    {
        String text, before;   // before: Code der Zeile vor dem Literal (für tr ( ... )
        int line = 0;
    };

    /** String-Literale außerhalb von Kommentaren, Präprozessorzeilen und Zeichenkonstanten. */
    std::vector<Literal> literalsIn (const String& source)
    {
        std::vector<Literal> result;
        const auto chars = source.toUTF32();
        const auto* p = chars.getAddress();
        int line = 1;
        String lineCode;   // Code der aktuellen Zeile (ohne Kommentare/Literale)

        while (*p != 0)
        {
            const auto c = *p;
            if (c == '\n') { ++line; lineCode.clear(); ++p; continue; }

            if (c == '/' && p[1] == '/')   { while (*p != 0 && *p != '\n') ++p; continue; }
            if (c == '/' && p[1] == '*')
            {
                p += 2;
                while (*p != 0 && ! (*p == '*' && p[1] == '/')) { if (*p == '\n') ++line; ++p; }
                if (*p != 0) p += 2;
                continue;
            }
            if (c == '#' && lineCode.trim().isEmpty())   // Präprozessor (#include, #pragma ...)
            {
                while (*p != 0 && *p != '\n') ++p;
                continue;
            }
            if (c == '\'')   // Zeichenkonstante
            {
                ++p;
                while (*p != 0 && *p != '\'' && *p != '\n') { if (*p == '\\') ++p; ++p; }
                if (*p == '\'') ++p;
                lineCode << "'c'";
                continue;
            }
            if (c == 'R' && p[1] == '"')   // Rohstring R"(...)"
            {
                p += 2;
                String delim;
                while (*p != 0 && *p != '(') delim += (juce_wchar) *p++;
                const String end = ")" + delim + "\"";
                String text;
                const int startLine = line;
                ++p;
                while (*p != 0)
                {
                    if (*p == ')' && String (CharPointer_UTF32 (p)).startsWith (end)) { p += end.length(); break; }
                    if (*p == '\n') ++line;
                    text += (juce_wchar) *p++;
                }
                result.push_back ({ text, lineCode, startLine });
                lineCode << "\"\"";
                continue;
            }
            if (c == '"')
            {
                ++p;
                String text;
                while (*p != 0 && *p != '"' && *p != '\n')
                {
                    if (*p == '\\' && p[1] != 0) { text += (juce_wchar) *p++; }
                    text += (juce_wchar) *p++;
                }
                if (*p == '"') ++p;
                result.push_back ({ text, lineCode, line });
                lineCode << "\"\"";
                continue;
            }
            lineCode += (juce_wchar) c;
            ++p;
        }
        return result;
    }

    void checkSources (const File& folder, const StringArray& skipFiles)
    {
        static const std::wregex keyCall (L"\\b(tr|setTextKey|setTooltipKey)\\s*\\((\\s*[^,()]+,)?\\s*$");
        static const std::wregex deCall (L"\\bde\\s*\\(\\s*$");
        static const std::wregex devOnly (L"\\b(DBG|jassert|Logger::|getEnvironmentVariable)\\b");

        int files = 0, literals = 0;
        for (const auto& f : folder.findChildFiles (File::findFiles, true, "*.h;*.cpp;*.hpp"))
        {
            if (skipFiles.contains (f.getFullPathName(), true) || skipFiles.contains (f.getFileName(), true))
                continue;
            ++files;
            for (auto& lit : literalsIn (f.loadFileAsString()))
            {
                const auto where = f.getFileName() + ":" + String (lit.line);
                const auto& s = lit.text;
                if (s.length() < 2 || std::regex_search (lit.before.toWideCharPointer(), devOnly))
                    continue;
                ++literals;

                const bool known = pb::i18n::hasKey (s);
                const bool usedAsKey = std::regex_search (lit.before.toWideCharPointer(), keyCall);

                // Zusammengesetzter Schlüssel ("tip." + id): Präfix gilt, wenn das Wörterbuch Einträge damit hat
                if (! known && s.endsWithChar ('.') && looksLikeKey (s + "x"))
                {
                    bool any = false;
                    for (auto* table : { &pb::i18n::kitStrings(), &pb::i18n::pluginStrings() })
                        for (auto& e : *table)
                            any = any || String::fromUTF8 (e.key).startsWith (s);
                    if (! any)
                        fail (where, "kein Schluessel mit dem Praefix \"" + s + "\" im Woerterbuch");
                    continue;
                }

                if (std::regex_search (lit.before.toWideCharPointer(), deCall) && ! known)
                    fail (where, "pb::de (\"" + s + "\") -> Schluessel ins Woerterbuch, pb::tr (...)");
                else if (known)
                    continue;
                else if (usedAsKey || looksLikeKey (s))
                    fail (where, "Schluessel fehlt im Woerterbuch: \"" + s + "\"");
                else if (hasGermanCharacters (s))
                    fail (where, "deutscher Text: \"" + s + "\"");
                else if (auto w = germanWord (s); w.isNotEmpty())
                    fail (where, "deutscher Text? (Wort \"" + w + "\"): \"" + s + "\"");
            }
        }
        std::cout << files << " Dateien, " << literals << " Literale in " << folder.getFullPathName().toStdString() << " geprueft\n";
    }
}

int main (int argc, char** argv)
{
    std::set<String> keys;
    checkTable (pb::i18n::kitStrings(), "Kit", keys, false);
    checkTable (pb::i18n::pluginStrings(), "Plugin", keys, true);

    // Nachschlagen: Plugin-Einträge kommen in beiden Sprachen so zurück, wie sie im Wörterbuch stehen
    for (auto& e : pb::i18n::pluginStrings())
        if (pb::i18n::lookup (String::fromUTF8 (e.key), pb::Language::english) != String::fromUTF8 (e.en)
            || pb::i18n::lookup (String::fromUTF8 (e.key), pb::Language::german) != String::fromUTF8 (e.de))
            fail (String ("Plugin \"") + e.key + "\"", "Nachschlagen liefert einen anderen Text");
    if (pb::tr ("unbekannt.schluessel") != "unbekannt.schluessel")
        fail ("tr", "unbekannter Schluessel kommt nicht unveraendert zurueck");
    pb::i18n::setLanguage (pb::Language::german, false);
    if (pb::tr ("preset.delete.question", "X") != String::fromUTF8 ("\xe2\x80\x9e" "X\xe2\x80\x9c in den Papierkorb verschieben?"))
        fail ("tr", "Platzhalter {0} (Deutsch)");
    pb::i18n::setLanguage (pb::Language::english, false);
    if (pb::tr ("kit.on") != "On" || pb::tr ("Standard") != "Default")
        fail ("tr", "Englisch");

   #ifdef PB_I18N_SOURCE_DIR
    File folder (argc > 1 ? String (argv[1]) : String (PB_I18N_SOURCE_DIR));
   #else
    if (argc < 2) { std::cout << "Aufruf: I18nTest <Source-Ordner>\n"; return 2; }
    File folder (argv[1]);
   #endif
    StringArray skip;
   #ifdef PB_I18N_STRINGS_FILES
    skip.addTokens (PB_I18N_STRINGS_FILES, "|", {});
    skip.removeEmptyStrings();
    for (auto& s : skip)
        s = File (s).getFullPathName();
   #endif
    if (folder.isDirectory())
        checkSources (folder, skip);
    else
        fail (folder.getFullPathName(), "Ordner nicht gefunden");

    std::cout << (keys.size()) << " Schluessel (Kit " << pb::i18n::kitStrings().size() << ", Plugin "
              << pb::i18n::pluginStrings().size() << ")\n";
    std::cout << (errors == 0 ? "i18n: GRUEN - keine fehlende Uebersetzung\n" : "i18n: ROT - " + std::to_string (errors) + " Fehler\n");
    return errors == 0 ? 0 : 1;
}
