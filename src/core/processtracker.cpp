#include "processtracker.h"

ProcessTracker::ProcessTracker(QObject *parent)
    : QObject(parent)
{
}

int ProcessTracker::begin(const QString &name)
{
    m_entries.append({++m_next, name, 0, 0, {}});
    emit changed();
    return m_next;
}

void ProcessTracker::progress(int token, int done, int total)
{
    if (done < 0 || total < 0 || (total > 0 && done > total))
        return;
    for (Entry &e : m_entries) {
        if (e.token == token) {
            e.done = done;
            e.total = total;
            emit changed();
            return;
        }
    }
}

void ProcessTracker::setStep(int token, const QString &text)
{
    for (Entry &e : m_entries) {
        if (e.token == token) {
            if (e.step != text) {
                e.step = text;
                emit changed();
            }
            return;
        }
    }
}

void ProcessTracker::end(int token)
{
    for (qsizetype i = 0; i < m_entries.size(); ++i) {
        if (m_entries.at(i).token == token) {
            m_entries.removeAt(i);
            emit changed();
            return;
        }
    }
}

bool ProcessTracker::isActive() const
{
    return !m_entries.isEmpty();
}

QString ProcessTracker::name() const
{
    return m_entries.isEmpty() ? QString() : m_entries.last().name;
}

int ProcessTracker::done() const
{
    return m_entries.isEmpty() ? 0 : m_entries.last().done;
}

int ProcessTracker::total() const
{
    return m_entries.isEmpty() ? 0 : m_entries.last().total;
}

QString ProcessTracker::step() const
{
    return m_entries.isEmpty() ? QString() : m_entries.last().step;
}
