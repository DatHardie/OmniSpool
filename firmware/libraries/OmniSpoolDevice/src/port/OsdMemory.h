#ifndef OSD_MEMORY_H
#define OSD_MEMORY_H

namespace osd {

// While one exists, small blocks go to PSRAM
// For long lists; any task may have one
class ListMemory
{
public:
    ListMemory();
    ~ListMemory();
    ListMemory(const ListMemory &) = delete;
    ListMemory &operator=(const ListMemory &) = delete;
};

// TLS there, too; before the first connection
void moveTls();

} // namespace osd

#endif // OSD_MEMORY_H
