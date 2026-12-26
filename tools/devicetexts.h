#ifndef DEVICETEXTS_H
#define DEVICETEXTS_H

#include <QByteArray>
#include <QList>
#include <QString>

// Device text table from a translations/*.ts file
namespace devicetexts {

struct Entry
{
    QByteArray context;
    QByteArray source;
    QByteArray translation; // UTF-8
    QByteArray guard;       // #if condition, empty: always built
};

// One OSC_TR("context", "text") in source code
struct Use
{
    QByteArray context;
    QByteArray source;
    QByteArray guard; // OSC_FEATURE_... around it, or empty
};

// Every OSC_TR with literal texts
QList<Use> scan(const QByteArray &code, QString *error);
// Finished texts of OmniSpoolCore and OmniSpoolDevice, sorted
QList<Entry> read(const QString &tsFile, QString *error);
// C++ source of the table, empty on error
QByteArray generate(const QString &tsFile, const char *table, QString *error);
// C string literal; octal escapes always end
QByteArray literal(const QByteArray &text);

} // namespace devicetexts

#endif // DEVICETEXTS_H
