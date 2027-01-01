#include "language.h"

#include <QCoreApplication>
#include <QLibraryInfo>
#include <QLocale>
#include <QSettings>
#include <QTranslator>

using namespace Qt::StringLiterals;

namespace language {

namespace {
const auto SettingKey = "ui/language"_L1;
}

QString setting()
{
    return QSettings().value(SettingKey, u"system"_s).toString();
}

void setSetting(const QString &value)
{
    QSettings().setValue(SettingKey, value);
}

QString effective()
{
    const QString chosen = setting();
    if (chosen == u"en" || chosen == u"de")
        return chosen;
    return QLocale::system().language() == QLocale::German ? u"de"_s : u"en"_s;
}

bool loadQtTexts(QTranslator *translator, const QLocale &locale, const QString &folder)
{
    return translator->load(locale, u"qtbase"_s, u"_"_s, folder) || translator->load(locale, u"qt"_s, u"_"_s, folder);
}

void installTranslators(QCoreApplication &app)
{
    const QString lang = effective();
    const QLocale locale(lang);
    // English: only the forms for one and many
    auto *appTranslator = new QTranslator(&app);
    if (appTranslator->load(locale, u"OmniSpool"_s, u"_"_s, u":/i18n"_s))
        QCoreApplication::installTranslator(appTranslator);
    if (lang == u"en")
        return; // Qt's own texts are English
    auto *qtTranslator = new QTranslator(&app);
    if (loadQtTexts(qtTranslator, locale, QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        QCoreApplication::installTranslator(qtTranslator);
}

} // namespace language
