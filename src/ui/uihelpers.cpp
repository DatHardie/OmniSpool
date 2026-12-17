#include "uihelpers.h"

#include "core/readerconnection.h"

#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QFontDatabase>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStandardItemModel>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>

using namespace Qt::StringLiterals;

namespace ui {

QString plannedText(const QString &text)
{
    //: Suffix for features that are not implemented yet
    return QCoreApplication::translate("Planned", "%1 (planned)").arg(text);
}

QPushButton *plannedButton(const QString &text, QWidget *parent)
{
    auto *button = new QPushButton(plannedText(text), parent);
    button->setEnabled(false);
    button->setToolTip(QCoreApplication::translate("Planned", "Not implemented yet."));
    return button;
}

void addComboItem(QComboBox *combo, const QString &text, const QVariant &data, bool enabled)
{
    combo->addItem(enabled ? text : plannedText(text), data);
    if (enabled)
        return;
    auto *model = qobject_cast<QStandardItemModel *>(combo->model());
    if (model)
        model->item(combo->count() - 1)->setEnabled(false);
}

QPlainTextEdit *outputView(QWidget *parent)
{
    auto *view = new QPlainTextEdit(parent);
    view->setReadOnly(true);
    view->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    return view;
}

namespace {

LogLink linked(const QString &pattern, const QString &link, const QUrl &href)
{
    LogLink l;
    l.text = pattern.arg(link);
    l.start = pattern.indexOf(u"%1");
    l.length = l.start < 0 ? 0 : link.size();
    l.href = href.toString();
    return l;
}

bool inputFree()
{
    return QGuiApplication::mouseButtons() == Qt::NoButton && !QApplication::activeModalWidget()
           && !QApplication::activePopupWidget();
}

// A dialog opened during a press eats the release
class InputWaiter : public QObject
{
public:
    InputWaiter(QObject *context, std::function<void()> run)
        : QObject(context), m_run(std::move(run))
    {
        if (QGuiApplication::mouseButtons() != Qt::NoButton)
            qApp->installEventFilter(this);
        else
            QTimer::singleShot(PollMs, this, &InputWaiter::tryRun);
    }

protected:
    bool eventFilter(QObject *, QEvent *event) override
    {
        if (event->type() == QEvent::MouseButtonRelease
            && QGuiApplication::mouseButtons() == Qt::NoButton) {
            qApp->removeEventFilter(this);
            QTimer::singleShot(0, this, &InputWaiter::tryRun); // after the click
        }
        return false;
    }

private:
    static constexpr int PollMs = 100;

    void tryRun()
    {
        if (!inputFree()) {
            QTimer::singleShot(PollMs, this, &InputWaiter::tryRun);
            return;
        }
        const std::function<void()> run = std::move(m_run);
        deleteLater();
        run();
    }

    std::function<void()> m_run;
};

QUrl target(const char16_t *action)
{
    QUrl url;
    url.setScheme(QString::fromUtf16(LinkScheme));
    url.setPath(QString::fromUtf16(action));
    return url;
}

} // namespace

LogLink resetHint(const QString &uid)
{
    QUrl url = target(LinkReset);
    if (!uid.isEmpty())
        url.setQuery(QUrlQuery{{u"uid"_s, uid}});
    //: %1 = link to the reset
    return linked(QCoreApplication::translate("Hints", "Hint: %1 shows what is on the tag and resets "
                                                       "it where possible."),
                  QCoreApplication::translate("Hints", "Diagnostics → Tools → Reset tag"), url);
}

void whenInputFree(QObject *context, std::function<void()> run)
{
    if (inputFree())
        run();
    else
        new InputWaiter(context, std::move(run));
}

bool readerFree(const ReaderConnection *connection)
{
    return connection->isOpen() && !connection->isTaskRunning();
}

void needsReader(QWidget *widget, ReaderConnection *connection)
{
    const auto update = [widget, connection] { widget->setEnabled(readerFree(connection)); };
    QObject::connect(connection, &ReaderConnection::connectionChanged, widget, update);
    QObject::connect(connection, &ReaderConnection::busyChanged, widget, update);
    QObject::connect(connection->processes(), &ProcessTracker::changed, widget, update);
    update();
}

LogLink analysisHint()
{
    //: %1 = link to the analysis
    return linked(QCoreApplication::translate("Hints", "Hint: %1 shows what is on the tag."),
                  QCoreApplication::translate("Hints", "Diagnostics → Tag analysis → Analyse tag"),
                  target(LinkAnalyse));
}

LogLink linkFor(const Hint &hint)
{
    return hint.kind == Hint::Kind::Reset ? resetHint(hint.uid) : analysisHint();
}

} // namespace ui
