#ifndef FAKESDCARD_H
#define FAKESDCARD_H

// Last header of port/OsdSd.cpp, for FakeEsp::sdDir
#include "fakeesp.h"

#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

struct sdStat : stat
{
};

int sdOpen(const char *path, int flags, int mode = 0);
ssize_t sdRead(int file, void *data, std::size_t size);
ssize_t sdWrite(int file, const void *data, std::size_t size);
int sdSync(int file);
int sdUnlink(const char *path);
int sdMakeDir(const char *path, int mode);
int sdRename(const char *from, const char *to);
int sdStat(const char *path, struct sdStat *info);
DIR *sdOpenDir(const char *path);

#define open sdOpen
#define read sdRead
#define write sdWrite
#define fsync sdSync
#define unlink sdUnlink
#define mkdir sdMakeDir
#define rename sdRename
#define opendir sdOpenDir
#define stat sdStat

#endif // FAKESDCARD_H
