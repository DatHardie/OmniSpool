#ifndef LANGUAGE_H
#define LANGUAGE_H

#include <QString>

class QCoreApplication;

// Sprachwahl: "system", "en" oder "de"
namespace language {

QString setting();
void setSetting(const QString &value);
QString effective();
void installTranslators(QCoreApplication &app);

} // namespace language

#endif // LANGUAGE_H
