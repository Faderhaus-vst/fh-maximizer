// PB Kit: leeres Wörterbuch für Plugins ohne eigenes Source/Strings.cpp (noch nicht umgestellt).
// pb_add_plugin(... STRINGS Source/Strings.cpp) ersetzt diese Datei. Siehe I18N.md.
#include "PbI18n.h"

const pb::i18n::Table& pb::i18n::pluginStrings()
{
    static const Table table;
    return table;
}
