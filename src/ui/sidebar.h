#ifndef SIDEBAR_H
#define SIDEBAR_H

#include "icons.h"

#include <QMap>
#include <QWidget>

class QAbstractButton;
class QButtonGroup;
class QVBoxLayout;
class ReaderButton;

// Pages at the left, the reader below them
class SideBar : public QWidget
{
    Q_OBJECT

public:
    enum class Reader { Off, Busy, Ready };

    explicit SideBar(QWidget *parent = nullptr);

    void addPage(int id, ui::Icon icon, const QString &name);
    void addLine();
    // The reader at the bottom opens this page
    void addReader(int id);
    void showReader(Reader state, const QString &title, const QString &detail);
    void setPageVisible(int id, bool visible);
    bool isPageVisible(int id) const;
    void setCurrent(int id);
    int current() const;
    // Visible pages from top to bottom
    QList<int> pages() const;

signals:
    void chosen(int id);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QButtonGroup *m_group;
    QVBoxLayout *m_layout;
    ReaderButton *m_reader = nullptr;
    QList<int> m_order;
};

#endif // SIDEBAR_H
