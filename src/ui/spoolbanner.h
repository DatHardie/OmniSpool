#ifndef SPOOLBANNER_H
#define SPOOLBANNER_H

#include <QStringList>
#include <QWidget>

class QLabel;

// The page is filled for a Spoolman spool
class SpoolBanner : public QWidget
{
    Q_OBJECT

public:
    explicit SpoolBanner(QWidget *parent);

    int spool() const { return m_spool; } // 0: none
    // names: of its filament, as in the form
    void setSpool(int id, const QStringList &names);
    // No link, also none of a running write
    // The names stay, for replacedBy()
    void end();
    // Gaps filled in are no other filament
    // Once per spool, also without its link
    bool replacedBy(const QStringList &names);
    void writeStarted() { m_writing = m_spool; }
    int writeEnded(bool ok); // spool to link, 0: none

signals:
    void changed();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void show(int id);

    int m_spool = 0;
    int m_writing = 0; // its data is being written
    QStringList m_names;
    QLabel *m_text;
};

#endif // SPOOLBANNER_H
