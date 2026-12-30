#include "icons.h"

#include "theme.h"

#include <QIconEngine>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

using namespace Qt::StringLiterals;

namespace ui {

namespace {

// 24 x 24; M, L, C, Z: SVG
// O: circle (center, radius); R: rounded rectangle
const char *shape(Icon icon)
{
    switch (icon) {
    case Icon::Spool:
        return "O 12 12 9 O 12 12 3 M 12 3 L 12 9 M 12 15 L 12 21";
    case Icon::Tag:
        return "M 4 4 L 12 4 L 20 12 L 12 20 L 4 12 Z O 8.5 8.5 1.3";
    case Icon::Tools:
        return "M 14.5 6.5 C 15.4 4.64 17.57 3.78 19.5 4.5 L 16.9 7.1 L 18.9 9.1 L 21.5 6.5 C 22.04 "
               "8.01 21.63 9.7 20.45 10.78 C 19.28 11.87 17.56 12.15 16.1 11.5 L 8 19.6 C 7.14 20.46 "
               "5.76 20.46 4.9 19.6 C 4.04 18.74 4.04 17.36 4.9 16.5 L 13 8.4 C 13.29 7.63 13.82 "
               "6.96 14.5 6.5 Z";
    case Icon::Settings:
        return "O 12 12 3.2 M 12 2.8 L 12 5.8 M 12 18.2 L 12 21.2 M 2.8 12 L 5.8 12 M 18.2 12 L 21.2 "
               "12 M 5.5 5.5 L 7.6 7.6 M 16.4 16.4 L 18.5 18.5 M 5.5 18.5 L 7.6 16.4 M 16.4 7.6 L "
               "18.5 5.5";
    case Icon::Read:
        return "M 7 8.5 C 5.5 10.59 5.5 13.41 7 15.5 M 4 6 C 1.33 9.56 1.33 14.44 4 18 M 17 8.5 C "
               "18.5 10.59 18.5 13.41 17 15.5 M 20 6 C 22.67 9.56 22.67 14.44 20 18 O 12 12 1.6";
    case Icon::Write:
        return "M 4 20 L 5 16 L 16.5 4.5 L 19.5 7.5 L 8 19 Z";
    case Icon::Usb:
        return "M 12 21 L 12 4 M 9 7 L 12 4 L 15 7 M 12 15 L 17 12 L 17 9 M 12 18 L 7 15 L 7 12";
    case Icon::Down:
        return "M 6 9 L 12 15 L 18 9";
    case Icon::Up:
        return "M 6 15 L 12 9 L 18 15";
    case Icon::Right:
        return "M 9 6 L 15 12 L 9 18";
    case Icon::Check:
        return "M 5 12.5 L 9.5 17 L 19 7.5";
    case Icon::Shield:
        return "M 12 3 L 19 6 L 19 11 C 19 16 16 19 12 21 C 8 19 5 16 5 11 L 5 6 Z";
    case Icon::Scan:
        return "M 4 8 L 4 5 C 4 4.45 4.45 4 5 4 L 8 4 M 16 4 L 19 4 C 19.55 4 20 4.45 20 5 L 20 8 M "
               "20 16 L 20 19 C 20 19.55 19.55 20 19 20 L 16 20 M 8 20 L 5 20 C 4.45 20 4 19.55 4 19 "
               "L 4 16 M 8 12 L 16 12";
    case Icon::Reset:
        return "M 5 12 C 5 15.32 7.34 18.18 10.59 18.85 C 13.84 19.52 17.11 17.82 18.43 14.77 C "
               "19.74 11.72 18.74 8.17 16.02 6.26 C 13.3 4.36 9.62 4.62 7.2 6.9 M 5 4 L 5 8 L 9 8";
    case Icon::Copy:
        return "R 8.5 8.5 11 11 2 M 15.5 5.5 C 15.5 4.95 15.05 4.5 14.5 4.5 L 5.5 4.5 C 4.95 4.5 4.5 "
               "4.95 4.5 5.5 L 4.5 14.5 C 4.5 15.05 4.95 15.5 5.5 15.5";
    case Icon::Chip:
        return "R 7 7 10 10 1.5 M 10 3.5 L 10 7 M 14 3.5 L 14 7 M 10 17 L 10 20.5 M 14 17 L 14 20.5 "
               "M 3.5 10 L 7 10 M 3.5 14 L 7 14 M 17 10 L 20.5 10 M 17 14 L 20.5 14";
    case Icon::Key:
        return "O 8 15 3.5 M 10.5 12.5 L 19 4 M 15.5 7.5 L 18 10";
    case Icon::Console:
        return "M 5 8 L 9 12 L 5 16 M 12 16 L 19 16";
    case Icon::Link:
        return "M 10 14 C 10.75 14.76 11.78 15.19 12.85 15.19 C 13.92 15.19 14.95 14.76 15.7 14 L "
               "18.5 11.2 C 20.07 9.63 20.07 7.07 18.5 5.5 C 16.93 3.93 14.37 3.93 12.8 5.5 L 11.5 "
               "6.8 M 14 10 C 13.25 9.24 12.22 8.81 11.15 8.81 C 10.08 8.81 9.05 9.24 8.3 10 L 5.5 "
               "12.8 C 3.93 14.37 3.93 16.93 5.5 18.5 C 7.07 20.07 9.63 20.07 11.2 18.5 L 12.5 17.2";
    case Icon::Search:
        return "O 11 11 6 M 15.5 15.5 L 20 20";
    case Icon::Update:
        return "M 19 8 C 17.42 5.54 14.62 4.14 11.7 4.35 C 8.79 4.56 6.22 6.34 5 9 M 5 16 C 6.58 "
               "18.46 9.38 19.86 12.3 19.65 C 15.21 19.44 17.78 17.66 19 15 M 19 4 L 19 8 L 15 8 M 5 "
               "20 L 5 16 L 9 16";
    case Icon::Delete:
        return "M 5 7 L 19 7 M 9 7 L 9 4.5 L 15 4.5 L 15 7 M 7 7 L 8 19.5 L 16 19.5 L 17 7";
    case Icon::Add:
        return "M 12 5 L 12 19 M 5 12 L 19 12";
    case Icon::Wifi:
        return "M 4 9.5 C 8.56 5.43 15.44 5.43 20 9.5 M 7 13 C 9.85 10.45 14.15 10.45 17 13 O 12 17 "
               "1.3";
    case Icon::Display:
        return "R 6.5 3.5 11 17 2 M 10 17.5 L 14 17.5";
    case Icon::Scale:
        return "M 5 20 L 19 20 L 17.5 11 L 6.5 11 Z M 8 11 C 8 8.79 9.79 7 12 7 C 14.21 7 16 8.79 16 "
               "11 M 12 11 L 14 8.5";
    case Icon::Archive:
        return "M 4 7 L 20 7 L 20 10 L 4 10 Z M 5.5 10 L 5.5 19 L 18.5 19 L 18.5 10 M 10 13.5 L 14 13.5";
    case Icon::Close:
        return "M 6 6 L 18 18 M 18 6 L 6 18";
    }
    return "";
}

QPainterPath path(Icon icon)
{
    QPainterPath out;
    const QList<QByteArray> words = QByteArray(shape(icon)).split(' ');
    for (qsizetype i = 0; i < words.size();) {
        const char command = words.at(i++).front();
        const auto next = [&words, &i] { return words.at(i++).toDouble(); };
        const auto point = [&next] {
            const double x = next();
            return QPointF(x, next());
        };
        switch (command) {
        case 'M':
            out.moveTo(point());
            break;
        case 'L':
            out.lineTo(point());
            break;
        case 'C': {
            const QPointF first = point(), second = point();
            out.cubicTo(first, second, point());
            break;
        }
        case 'O': {
            const QPointF center = point();
            const double radius = next();
            out.addEllipse(center, radius, radius);
            break;
        }
        case 'R': {
            const QPointF corner = point(), size = point();
            const double radius = next();
            out.addRoundedRect(QRectF(corner, QSizeF(size.x(), size.y())), radius, radius);
            break;
        }
        default:
            out.closeSubpath();
        }
    }
    return out;
}

class LineIcon : public QIconEngine
{
public:
    explicit LineIcon(Icon icon)
        : m_icon(icon)
    {
    }
    QIconEngine *clone() const override { return new LineIcon(m_icon); }
    void paint(QPainter *painter, const QRect &rect, QIcon::Mode, QIcon::State) override
    {
        paintIcon(painter, m_icon, rect, painter->pen().color());
    }
    // Menus paint without a text color
    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State) override
    {
        QPixmap out(size);
        out.fill(Qt::transparent);
        QPainter painter(&out);
        paintIcon(&painter, m_icon, out.rect(), mode == QIcon::Disabled ? theme::colors().muted : theme::colors().text);
        return out;
    }

private:
    Icon m_icon;
};

} // namespace

QIcon icon(Icon icon)
{
    return QIcon(new LineIcon(icon));
}

void paintIcon(QPainter *painter, Icon icon, const QRectF &rect, const QColor &color, qreal width)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->translate(rect.topLeft());
    painter->scale(rect.width() / 24, rect.height() / 24);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter->drawPath(path(icon));
    painter->restore();
}

} // namespace ui
