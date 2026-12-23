#include "rawcommand.h"

#include "readerconnection.h"

#include <QCoreApplication>
#include <QJsonDocument>

using namespace Qt::StringLiterals;

namespace rawcommand {

bool check(const QByteArray &line, QString *error)
{
    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(line, &parseError);
    if (parseError.error == QJsonParseError::NoError && doc.isObject())
        return true;
    *error = QCoreApplication::translate("Cli", "Not a JSON object: %1").arg(parseError.errorString());
    return false;
}

Question question(const QByteArray &line)
{
    return {u"reader-send"_s, Question::Kind::Warning, QCoreApplication::translate("Cli", "Raw command"),
            QCoreApplication::translate("Cli", "Send %1 to the reader as it is? Raw commands skip every check of "
                                               "OmniSpool and can change or lock tags.")
                .arg(QString::fromUtf8(ReaderConnection::shownLine(line))),
            {}, {}};
}

} // namespace rawcommand
