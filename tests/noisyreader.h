// The unchanged firmware as a reader, with noise
#ifndef NOISYREADER_H
#define NOISYREADER_H

#include "noise.h"

#include <QJsonObject>

#include <memory>

class NoisyReader
{
public:
    enum class Chip { Mfrc522, Clrc663, Pn532 };

    // Switches the board on
    explicit NoisyReader(Chip chip);

    QJsonObject request(const QJsonObject &command);
    void put(std::shared_ptr<fake::Tag14A> tag);
    void put(std::shared_ptr<fake::TagV> tag); // CLRC663 only

    fake::Noise noise;

private:
    std::shared_ptr<void> m_wires;
    std::function<void(std::shared_ptr<fake::Tag14A>)> m_put;
    std::function<void(std::shared_ptr<fake::TagV>)> m_putV;
};

#endif // NOISYREADER_H
