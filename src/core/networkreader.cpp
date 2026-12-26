#include "networkreader.h"

#include <QIODevice>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSettings>

using namespace Qt::StringLiterals;

namespace {

const auto Prefix = "wifi:"_L1, Group = "network/readers"_L1;
constexpr qsizetype MaxFirstLine = 16384;

// ADDRESS or ADDRESS:PORT; false: something else
bool parseAddress(const QString &text, NetworkReader *reader)
{
    const QHostAddress address(text.section(u':', 0, 0));
    bool ok = true;
    const int port = text.contains(u':') ? text.section(u':', 1).toInt(&ok) : SP_NET_PORT;
    if (!ok || port < 1 || port > 65535 || address.protocol() != QAbstractSocket::IPv4Protocol)
        return false;
    reader->address = address;
    reader->port = quint16(port);
    return true;
}

QString key(const QString &name)
{
    return Group + u'/' + name;
}

} // namespace

bool NetworkReader::isPort(const QString &port)
{
    return port.startsWith(Prefix);
}

QString NetworkReader::portOf(const QString &name)
{
    return Prefix + name;
}

QString NetworkReader::shownPort(const QString &port)
{
    return isPort(port) ? port.mid(Prefix.size()) : port;
}

NetworkReader NetworkReader::fromPort(const QString &port)
{
    NetworkReader reader;
    const QString text = port.mid(Prefix.size());
    if (!parseAddress(text, &reader) && isName(text)) {
        reader.name = text;
        parseAddress(QSettings().value(key(text)).toString(), &reader);
    }
    return reader;
}

NetworkReader NetworkReader::fromMessage(const QJsonObject &message)
{
    NetworkReader reader;
    const QString name = message.value(proto::str(SP_KEY_NAME)).toString();
    if (!isName(name))
        return reader;
    reader.name = name;
    reader.address = QHostAddress(message.value(proto::str(SP_KEY_ADDRESS)).toString());
    reader.mcu = message.value(proto::str(SP_KEY_MCU)).toString();
    reader.board = message.value(proto::str(SP_KEY_BOARD)).toString();
    reader.firmware = message.value(proto::str(SP_KEY_FW)).toInt();
    reader.protocol = message.value(proto::str(SP_KEY_PROTO)).toInt();
    return reader;
}

// From outside too: shown, part of settings keys
bool NetworkReader::isName(const QString &name)
{
    static const QRegularExpression label(u"^[A-Za-z0-9][A-Za-z0-9-]{0,62}$"_s);
    return label.match(name).hasMatch();
}

bool NetworkReader::readFirstLine(QIODevice *device, QByteArray *line)
{
    if (!device->canReadLine() && device->bytesAvailable() < MaxFirstLine)
        return false;
    *line = device->readLine(MaxFirstLine).trimmed();
    return true;
}

QList<NetworkReader> NetworkReader::known()
{
    QList<NetworkReader> readers;
    QSettings settings;
    settings.beginGroup(Group);
    const QStringList names = settings.childKeys();
    for (const QString &name : names) {
        NetworkReader reader;
        reader.name = name;
        if (isName(name) && parseAddress(settings.value(name).toString(), &reader))
            readers << reader;
    }
    return readers;
}

void NetworkReader::remember() const
{
    if (!isName(name) || address.protocol() != QAbstractSocket::IPv4Protocol)
        return;
    const QString text = address.toString() + (port == SP_NET_PORT ? QString() : u":%1"_s.arg(port));
    QSettings settings;
    if (settings.value(key(name)).toString() != text)
        settings.setValue(key(name), text);
}

void NetworkReader::forget() const
{
    if (isName(name)) // else all of them
        QSettings().remove(key(name));
}
