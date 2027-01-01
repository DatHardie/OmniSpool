#ifndef LANGUAGE_H
#define LANGUAGE_H

#include <QString>

class QCoreApplication;
class QLocale;
class QTranslator;

// Language setting: "system", "en" or "de"
namespace language {

QString setting();
void setSetting(const QString &value);
QString effective();
void installTranslators(QCoreApplication &app);
// Qt's own texts, in packages as one file
bool loadQtTexts(QTranslator *translator, const QLocale &locale, const QString &folder);

} // namespace language

#endif // LANGUAGE_H
