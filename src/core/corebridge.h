#ifndef COREBRIDGE_H
#define COREBRIDGE_H

#include <OmniSpoolCore.h>

#include <QByteArray>
#include <QCoreApplication>
#include <QString>

// Qt types to OmniSpoolCore and back
namespace corebridge {

inline osc::Bytes toBytes(const QByteArray &data)
{
    return osc::Bytes(data.constData(), size_t(data.size()));
}

inline QByteArray toQByteArray(const osc::Bytes &bytes)
{
    return QByteArray(bytes.data(), qsizetype(bytes.size()));
}

// Translated with the app's translations, then filled
inline QString toQString(const osc::Text &text)
{
    return QString::fromStdString(text.render([](const char *context, const char *source) {
        return QCoreApplication::translate(context, source).toStdString();
    }));
}

} // namespace corebridge

#endif // COREBRIDGE_H
