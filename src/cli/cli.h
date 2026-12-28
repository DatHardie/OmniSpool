#ifndef CLI_H
#define CLI_H

#include <QJsonObject>
#include <QStringList>

#include <functional>
#include <memory>
#include <optional>

class QIODevice;
class QTextStream;
class SecretBackend;

// Command-line interface, see docs/CLI.md
namespace cli {

// Interface level, raised for every addition
inline constexpr int Level = 27;

// Exit codes: part of the interface
enum Exit { Ok = 0, Failed = 1, Usage = 2, Refused = 3, ReaderProblem = 4 };

// Tests replace port and stdin: device, in
// terminal: a person answers through in
int run(const QStringList &arguments, QTextStream &out, QTextStream &err,
        QIODevice *device = nullptr, QTextStream *in = nullptr, bool terminal = false);

// One entry of "ports"
QJsonObject portJson(const QString &name, const QString &location, const QString &description,
                     const QString &manufacturer, std::optional<quint16> vendor, std::optional<quint16> product);

// Signal that stopped a write, 0: none
int stopSignal();

// Tests: own secret store instead of the keychain
void setSecretsFactory(std::function<std::unique_ptr<SecretBackend>()> factory);

} // namespace cli

#endif // CLI_H
