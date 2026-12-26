#ifndef FAKESOCKETS_H
#define FAKESOCKETS_H

// Last header of port/OsdDevice.cpp with OSD_SCRIPT
// Files on the fake card, any free port
#include "fakeesp.h"

#include <arpa/inet.h>
#include <cstdio>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

std::FILE *sdFile(const char *path, const char *mode);
int sdMakeDir(const char *path, int mode);
int sdRename(const char *from, const char *to);
int sdUnlink(const char *path);
int fakeBind(int socket, const sockaddr *address, socklen_t size);

#define fopen sdFile
#define mkdir sdMakeDir
#define rename sdRename
#define bind fakeBind

namespace osd {
// No macro: Spoolman has an unlink()
inline int unlink(const char *path)
{
    return sdUnlink(path);
}
} // namespace osd

#endif // FAKESOCKETS_H
