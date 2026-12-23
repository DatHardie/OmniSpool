#ifndef RAWCOMMAND_H
#define RAWCOMMAND_H

#include "frontend.h"

#include <QByteArray>

// Commands sent to the reader as they are
namespace rawcommand {

// One JSON object; false: see error
bool check(const QByteArray &line, QString *error);
// "reader-send"; shows no passwords
Question question(const QByteArray &line);

} // namespace rawcommand

#endif // RAWCOMMAND_H
