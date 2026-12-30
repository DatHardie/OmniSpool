#include "usedtags.h"

#include <QSettings>
#include <QStringList>

using namespace Qt::StringLiterals;

namespace usedtags {

namespace {
const auto SettingKey = "tags/unused"_L1; // so that new types are on
}

QString id(Kind kind)
{
    return QLatin1StringView(osc::database::name(kind));
}

bool isUsed(const QString &id)
{
    return !QSettings().value(SettingKey).toStringList().contains(id);
}

void setUsed(const QString &id, bool used)
{
    QSettings settings;
    QStringList unused = settings.value(SettingKey).toStringList();
    unused.removeAll(id);
    if (!used)
        unused << id;
    settings.setValue(SettingKey, unused);
}

QList<Kind> kinds()
{
    QList<Kind> out;
    for (const Kind kind : osc::database::Kinds) {
        if (isUsed(id(kind)))
            out << kind;
    }
    return out;
}

} // namespace usedtags
