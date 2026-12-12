#ifndef CLI_H
#define CLI_H

#include <QStringList>

class QIODevice;
class QTextStream;

// Command-line interface, see docs/CLI.md
namespace cli {

// Interface level, raised for every addition
inline constexpr int Level = 2;

// Exit codes: part of the interface
enum Exit { Ok = 0, Failed = 1, Usage = 2, Refused = 3, ReaderProblem = 4 };

// device and in replace port and stdin in tests
int run(const QStringList &arguments, QTextStream &out, QTextStream &err,
        QIODevice *device = nullptr, QTextStream *in = nullptr);

} // namespace cli

#endif // CLI_H
