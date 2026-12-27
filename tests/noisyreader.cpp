#include "noisyreader.h"

#include "fakewires.h"
#include "sketchboard.h"

namespace {
SketchLine line;

template<class Wires>
std::shared_ptr<Wires> onSpi()
{
    const auto w = std::make_shared<Wires>();
    sim::spi[17] = w.get();
    return w;
}
} // namespace

NoisyReader::NoisyReader(Chip chip)
{
    sim::reset();
    const auto connect = [this](auto wires) {
        m_wires = wires;
        m_put = [w = wires.get()](std::shared_ptr<fake::Tag14A> t) { w->bus.chip.setTag(std::move(t)); };
    };
    if (chip == Chip::Mfrc522) {
        const auto w = onSpi<fake::Rc522Spi>();
        w->connect(20, false);
        connect(w);
    } else if (chip == Chip::Pn532) {
        connect(onSpi<fake::Pn532Spi>());
    } else {
        const auto w = onSpi<fake::Clrc663Spi>();
        connect(w);
        m_putV = [w = w.get()](std::shared_ptr<fake::TagV> t) { w->bus.chip.addTag(std::move(t)); };
    }
    setup();
    SketchLine::takeLines(); // "ready"
}

QJsonObject NoisyReader::request(const QJsonObject &command) { return line.request(command); }

void NoisyReader::put(std::shared_ptr<fake::Tag14A> tag) { m_put(std::move(tag)); }

void NoisyReader::put(std::shared_ptr<fake::TagV> tag) { m_putV(std::move(tag)); }
