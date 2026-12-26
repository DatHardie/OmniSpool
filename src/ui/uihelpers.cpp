#include "uihelpers.h"

#include "core/openspool.h"
#include "core/readerconnection.h"

#include <QApplication>
#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QCoreApplication>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QUrlQuery>

using namespace Qt::StringLiterals;

namespace ui {

void showStart(QComboBox *editable)
{
    QLineEdit *edit = editable->lineEdit();
    // Typing leaves the cursor alone
    QObject::connect(edit, &QLineEdit::textChanged, edit, [edit] {
        if (!edit->isModified())
            edit->setCursorPosition(0);
    });
}

QHBoxLayout *rangeRow(QWidget *from, QWidget *to)
{
    auto *row = new QHBoxLayout;
    row->addWidget(from, 1);
    row->addWidget(new QLabel(u"–"_s, from->parentWidget()));
    row->addWidget(to, 1);
    return row;
}

QToolButton *colorButton(QLineEdit *edit, bool alpha)
{
    const QString title = QCoreApplication::translate("OpenSpoolTab", "Choose a color");
    auto *button = new QToolButton(edit->parentWidget());
    button->setObjectName(edit->objectName() + u"Button"_s);
    button->setToolTip(title);
    button->setAccessibleName(title);
    // Invalid without a complete code
    const auto current = [edit] {
        const QString code = openspool::normalizeHex(edit->text());
        QColor color = code.isEmpty() ? QColor() : QColor::fromString(u'#' + code.left(6));
        if (code.size() == 8)
            color.setAlpha(code.mid(6).toInt(nullptr, 16));
        return color;
    };
    const auto show = [button, current] {
        const QColor color = current();
        if (!color.isValid()) {
            button->setIcon({});
            return;
        }
        QPixmap box(button->iconSize());
        box.fill(color.rgb());
        QPainter painter(&box);
        painter.setPen(Qt::gray);
        painter.drawRect(box.rect().adjusted(0, 0, -1, -1));
        painter.end();
        QIcon icon(box);
        icon.addPixmap(box, QIcon::Disabled); // not grayed
        button->setIcon(icon);
    };
    QObject::connect(edit, &QLineEdit::textChanged, button, show);
    QObject::connect(button, &QToolButton::clicked, edit, [edit, button, current, alpha, title] {
        const QColor before = current();
        const QColor color =
            QColorDialog::getColor(before.isValid() ? before : QColor(Qt::white), button->window(), title,
                                   alpha ? QColorDialog::ShowAlphaChannel : QColorDialog::ColorDialogOptions());
        if (!color.isValid())
            return;
        QString code = color.name().mid(1).toUpper();
        if (alpha && color.alpha() < 255)
            code += u"%1"_s.arg(color.alpha(), 2, 16, QChar(u'0')).toUpper();
        edit->setText(code);
        // Checked like a typed code
        emit edit->textEdited(code);
        emit edit->editingFinished();
    });
    show();
    return button;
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

// A dialog opened on press eats the release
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
    return linked(QCoreApplication::translate("Hints", "Reset the tag if possible: %1"),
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

std::function<void()> needsReader(QWidget *widget, ReaderConnection *connection, std::function<bool()> ready,
                                  const QString &missing)
{
    const std::function<void()> update = [widget, connection, ready = std::move(ready), missing,
                                          usual = widget->toolTip()] {
        const bool free = readerFree(connection);
        const bool on = free && (!ready || ready());
        widget->setEnabled(on);
        widget->setToolTip(on ? usual : free ? missing : connection->inUseMessage(true));
    };
    QObject::connect(connection, &ReaderConnection::connectionChanged, widget, update);
    QObject::connect(connection, &ReaderConnection::busyChanged, widget, update);
    QObject::connect(connection->processes(), &ProcessTracker::changed, widget, update);
    update();
    return update;
}

LogLink analysisHint()
{
    //: %1 = link to the analysis
    return linked(QCoreApplication::translate("Hints", "What is on the tag: %1"),
                  QCoreApplication::translate("Hints", "Diagnostics → Tag analysis → Analyse tag"),
                  target(LinkAnalyse));
}

LogLink linkFor(const Hint &hint)
{
    return hint.kind == Hint::Kind::Reset ? resetHint(hint.uid) : analysisHint();
}

} // namespace ui
