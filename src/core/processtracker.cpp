#include "processtracker.h"

ProcessTracker::ProcessTracker(QObject *parent)
    : QObject(parent)
{
}

int ProcessTracker::begin(const QString &name, bool shown)
{
    m_entries.append({++m_next, name, 0, 0, {}, shown});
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
            e.shown = e.shown || total > 0;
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

bool ProcessTracker::isShown() const
{
    return isActive() && top().shown;
}

ProcessTracker::Entry ProcessTracker::top() const
{
    for (qsizetype i = m_entries.size(); i-- > 0;) {
        if (m_entries.at(i).shown)
            return m_entries.at(i);
    }
    return m_entries.value(m_entries.size() - 1);
}

QString ProcessTracker::name() const
{
    return top().name;
}

int ProcessTracker::done() const
{
    return top().done;
}

int ProcessTracker::total() const
{
    return top().total;
}

QString ProcessTracker::step() const
{
    return top().step;
}
