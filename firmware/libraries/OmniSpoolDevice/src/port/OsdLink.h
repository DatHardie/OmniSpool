#ifndef OSD_LINK_H
#define OSD_LINK_H

#include <Stream.h>

#include "freertos/FreeRTOS.h"
#include "freertos/stream_buffer.h"

#include <cstdint>
#include <string>

namespace osd {

// Port between reader part and UI task
class Link : public Stream
{
public:
    // Before both sides use it
    bool begin();
    // Without a UI task: drops everything
    void end();

    // Reader part, loop()
    int available() override;
    int read() override;
    int peek() override;
    size_t write(std::uint8_t byte) override { return write(&byte, 1); }
    size_t write(const std::uint8_t *data, size_t size) override;
    using Print::write;

    // UI task: whole lines, without the line feed
    bool send(const std::string &line);
    bool receive(std::string *line);

private:
    StreamBufferHandle_t m_requests = nullptr;
    StreamBufferHandle_t m_replies = nullptr;
    int m_peeked = -1;
    std::string m_line; // reply so far
};

// The one between loop() and the UI task
Link &screenLink();

} // namespace osd

#endif // OSD_LINK_H
