#include "uihelpers.h"

#include "core/openspool.h"
#include "core/readerconnection.h"

#include <QAbstractSpinBox>
#include <QApplication>
#include <QColor>
#include <QColorDialog>
#include <QAbstractItemView>
#include <QComboBox>
#include <QCoreApplication>
#include <QDate>
#include <QDialog>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QLocale>
#include <QPainter>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyleOptionComboBox>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QUrlQuery>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

// Long entries: the name, or start and end
class CutCombo : public QComboBox
{
public:
    explicit CutCombo(QWidget *parent)
        : QComboBox(parent)
    {
        view()->setTextElideMode(Qt::ElideMiddle); // wider than the screen
    }
    // The list shows whole entries
    void showPopup() override
    {
        const int whole = view()->sizeHintForColumn(0) + view()->verticalScrollBar()->sizeHint().width()
                          + 2 * view()->frameWidth();
        view()->setMinimumWidth(qMin(whole, screen()->availableSize().width()));
        QComboBox::showPopup();
    }

protected:
    bool event(QEvent *event) override
    {
        if (event->type() == QEvent::ToolTip) {
            QStyleOptionComboBox option;
            initStyleOption(&option);
            if (toolTip() != m_cut)
                m_own = toolTip(); // set from outside
            m_cut = option.currentText == currentText() ? QString() : currentText();
            setToolTip(m_cut.isEmpty() ? m_own : m_cut);
        }
        return QComboBox::event(event);
    }
    void initStyleOption(QStyleOptionComboBox *option) const override
    {
        QComboBox::initStyleOption(option);
        const QRect field =
            style()->subControlRect(QStyle::CC_ComboBox, option, QStyle::SC_ComboBoxEditField, this);
        const QString name = currentData(ui::NameRole).toString();
        for (const QString &text : {option->currentText, name}) {
            if (text.isEmpty())
                continue;
            option->currentText = fontMetrics().elidedText(text, Qt::ElideMiddle, field.width() - 4);
            if (option->currentText == text)
                break; // fits
        }
    }

private:
    QString m_own; // tooltip while the entry fits
    QString m_cut;
};

// The wheel scrolls, it changes no field
class WheelGuard : public QObject
{
public:
    explicit WheelGuard(QWidget *content)
        : QObject(content)
        , m_content(content)
    {
        content->installEventFilter(this);
        watchFields();
    }

protected:
    bool eventFilter(QObject *object, QEvent *event) override
    {
        if (object == m_content && event->type() == QEvent::LayoutRequest)
            watchFields(); // perhaps new ones
        auto *field = qobject_cast<QWidget *>(object);
        if (event->type() != QEvent::Wheel || field == m_content || field->hasFocus())
            return QObject::eventFilter(object, event);
        event->ignore();
        return true;
    }

private:
    void watchFields()
    {
        for (QWidget *field : m_content->findChildren<QWidget *>()) {
            if (!qobject_cast<QComboBox *>(field) && !qobject_cast<QAbstractSpinBox *>(field))
                continue;
            if (field->focusPolicy() == Qt::WheelFocus)
                field->setFocusPolicy(Qt::StrongFocus);
            field->installEventFilter(this);
        }
    }

    QWidget *m_content;
};

// As high as its content; scrolls if needed
class ContentArea : public QScrollArea
{
public:
    explicit ContentArea(QWidget *content)
        : QScrollArea(content->parentWidget())
    {
        setFrameShape(QFrame::NoFrame);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setWidgetResizable(true);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
        setWidget(content);
        // Same background as around it
        content->setAutoFillBackground(false);
        viewport()->setAutoFillBackground(false);
    }
    QSize sizeHint() const override
    {
        // Texts wrap beside a scroll bar, too
        const int bar = verticalScrollBar()->sizeHint().width();
        const int least = minimumSizeHint().width();
        const int height = widget() ? widget()->heightForWidth(qMax(width(), least) - bar) : 0;
        const int most = height < 0 ? widget()->sizeHint().height() : height; // -1: no text wraps
        return {least, widget() ? qMax(most, widget()->minimumSizeHint().height()) : most};
    }
    QSize minimumSizeHint() const override
    {
        // Room for the scroll bar
        return {(widget() ? widget()->minimumSizeHint().width() : 0) + verticalScrollBar()->sizeHint().width(),
                fontMetrics().height() * 6};
    }

protected:
    bool eventFilter(QObject *object, QEvent *event) override
    {
        if (object == widget() && event->type() == QEvent::LayoutRequest)
            updateGeometry();
        return QScrollArea::eventFilter(object, event);
    }
    void resizeEvent(QResizeEvent *event) override
    {
        QScrollArea::resizeEvent(event);
        if (event->size().width() != event->oldSize().width())
            updateGeometry(); // texts wrap elsewhere
    }
};

// A window alone ignores how texts wrap
class HeightGuard : public QObject
{
public:
    explicit HeightGuard(QDialog *dialog)
        : QObject(dialog)
        , m_dialog(dialog)
    {
        dialog->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *object, QEvent *event) override
    {
        if (event->type() == QEvent::LayoutRequest || event->type() == QEvent::Resize)
            // -1: no text wraps
            m_dialog->setMinimumHeight(m_dialog->layout()->hasHeightForWidth()
                                           ? m_dialog->layout()->totalHeightForWidth(m_dialog->width())
                                           : m_dialog->layout()->totalMinimumSize().height());
        return QObject::eventFilter(object, event);
    }

private:
    QDialog *m_dialog;
};

} // namespace

namespace ui {

QComboBox *cutCombo(QWidget *parent)
{
    return new CutCombo(parent);
}

QScrollArea *scrollArea(QWidget *content)
{
    scrollWithWheel(content);
    return new ContentArea(content);
}

void scrollWithWheel(QWidget *content)
{
    new WheelGuard(content);
}

void showStart(QComboBox *editable)
{
    QLineEdit *edit = editable->lineEdit();
    // Typing leaves the cursor alone
    QObject::connect(edit, &QLineEdit::textChanged, edit, [edit] {
        if (!edit->isModified())
            edit->setCursorPosition(0);
    });
}

int entryWidth(const QComboBox *combo, const QStringList &entries)
{
    const QFontMetrics metrics = combo->fontMetrics();
    int widest = 0;
    for (const QString &entry : entries)
        widest = std::max(widest, metrics.horizontalAdvance(entry));
    QStyleOptionComboBox option;
    option.initFrom(combo);
    const QSize text(widest + 4, metrics.height());
    return combo->style()->sizeFromContents(QStyle::CT_ComboBox, &option, text, combo).width();
}

QString breakable(QString text)
{
    // Zero-width spaces, not visible
    static const QRegularExpression longWord(u"(\\S{40})(?=\\S)"_s);
    return text.replace(longWord, u"\\1\u200B"_s);
}

QString dateText(const QDate &date)
{
    const QLocale locale;
    QString format = locale.dateFormat(QLocale::ShortFormat);
    if (!format.contains("yyyy"_L1))
        format.replace("yy"_L1, "yyyy"_L1);
    return locale.toString(date, format);
}

void fitHeight(QDialog *dialog)
{
    new HeightGuard(dialog);
}

QHBoxLayout *rangeRow(QWidget *from, QWidget *to)
{
    auto *row = new QHBoxLayout;
    row->addWidget(from, 1);
    row->addWidget(new QLabel(u"–"_s, from->parentWidget()));
    row->addWidget(to, 1);
    return row;
}

QColor codeColor(const QString &text)
{
    const QString code = openspool::normalizeHex(text);
    QColor color = code.isEmpty() ? QColor() : QColor::fromString(u'#' + code.left(6));
    if (code.size() == 8)
        color.setAlpha(code.mid(6).toInt(nullptr, 16));
    return color;
}

QToolButton *colorButton(QLineEdit *edit, bool alpha)
{
    const QString title = QCoreApplication::translate("OpenSpoolTab", "Choose a color");
    auto *button = new QToolButton(edit->parentWidget());
    button->setObjectName(edit->objectName() + u"Button"_s);
    button->setToolTip(title);
    button->setAccessibleName(title);
    const auto current = [edit] { return codeColor(edit->text()); };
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
    view->setFrameShape(QFrame::NoFrame);
    QPalette palette; // of the box around it
    palette.setColor(QPalette::Base, Qt::transparent);
    view->setPalette(palette);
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
                  QCoreApplication::translate("Hints", "Tools → Reset tag"), url);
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
                  QCoreApplication::translate("Hints", "Tools → Analyse tag"),
                  target(LinkAnalyse));
}

LogLink linkFor(const Hint &hint)
{
    return hint.kind == Hint::Kind::Reset ? resetHint(hint.uid) : analysisHint();
}

} // namespace ui
