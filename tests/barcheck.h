#ifndef BARCHECK_H
#define BARCHECK_H

#include "core/processtracker.h"

#include <QObject>
#include <QTest>

#include <utility>

// The bar of the app never goes back
class BarCheck : public QObject
{
public:
    explicit BarCheck(ProcessTracker *processes)
    {
        connect(processes, &ProcessTracker::changed, this, [this, processes] {
            const QString name = processes->isShown() ? processes->name() : QString();
            const int done = processes->done(), total = processes->total();
            if (name != m_name)
                m_done = m_total = 0;
            else if (m_total > 0 && qint64(done) * m_total < qint64(m_done) * total + (total == 0))
                QTest::qFail(qPrintable(QStringLiteral("%1: bar went from %2/%3 to %4/%5").arg(name).arg(m_done).arg(m_total).arg(done)
                                            .arg(total)), __FILE__, __LINE__);
            m_done = done;
            m_total = total;
            if (std::exchange(m_name, name) != name && !name.isEmpty()) {
                last = name;
                steps.clear();
            }
            if (!name.isEmpty() && total > 0 && (steps.isEmpty() || steps.last() != done * 100 / total))
                steps << done * 100 / total;
        });
    }

    QString last;     // name shown last
    QList<int> steps; // its bar, percent

private:
    QString m_name;
    int m_done = 0;
    int m_total = 0;
};

#endif // BARCHECK_H
