#ifndef NTAG_H
#define NTAG_H

#include <OscNtag.h>

#include <QByteArray>
#include <QJsonObject>
#include <QString>

// NTAG213/215/216: Antwort von "ntagread"
namespace ntag {

struct TagInfo
{
    QString uid;
    QString type;
    int pages = 0;
    QByteArray cc;   // Seite 3
    QByteArray lock; // statisch (2) + dynamisch (3)
    int auth0 = 0xFF;
    int access = 0;
    QByteArray data; // Nutzerbereich ab Seite 4

    bool isValid() const;
    bool isFormatted() const;
    bool isPasswordProtected() const;
    bool isReadOnly() const;
    int ndefCapacity() const;
};

TagInfo fromResponse(const QJsonObject &response);
osc::ntag::TagInfo toCore(const TagInfo &tag);
TagInfo fromCore(const osc::ntag::TagInfo &tag);
QByteArray defaultCc(const QString &type);
QString describe(const TagInfo &tag);

} // namespace ntag

#endif // NTAG_H
