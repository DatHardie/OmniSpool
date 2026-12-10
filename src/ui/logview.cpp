#include "logview.h"

#include <QMouseEvent>
#include <QTextBlock>

LogView::LogView(QWidget *parent)
    : QPlainTextEdit(parent)
{
    setReadOnly(true);
    viewport()->setMouseTracking(true);
    m_cursor = viewport()->cursor();
}

void LogView::appendLine(const QString &text, qsizetype linkStart, qsizetype linkLength,
                         const QString &href)
{
    appendPlainText(text);
    // Plain format, even after a click into a link
    const qsizetype lines = text.count(u'\n') + 1;
    QTextBlock block = document()->lastBlock();
    QTextCursor all(block);
    all.movePosition(QTextCursor::EndOfBlock);
    for (qsizetype i = 1; i < lines && block.previous().isValid(); ++i)
        block = block.previous();
    all.setPosition(block.position(), QTextCursor::KeepAnchor);
    all.setCharFormat(QTextCharFormat());

    // Links only in the last line
    const qsizetype lastLine = text.lastIndexOf(u'\n') + 1;
    if (href.isEmpty() || linkStart < lastLine || linkLength <= 0
        || linkStart + linkLength > text.size())
        return;
    const QTextBlock last = document()->lastBlock();
    QTextCursor link(last);
    link.setPosition(last.position() + int(linkStart - lastLine));
    link.setPosition(last.position() + int(linkStart - lastLine + linkLength),
                     QTextCursor::KeepAnchor);
    QTextCharFormat format;
    format.setAnchor(true);
    format.setAnchorHref(href);
    format.setForeground(palette().link());
    format.setFontUnderline(true);
    link.setCharFormat(format);
}

void LogView::mousePressEvent(QMouseEvent *event)
{
    m_pressed = event->button() == Qt::LeftButton ? anchorAt(event->position().toPoint())
                                                  : QString();
    QPlainTextEdit::mousePressEvent(event);
}

void LogView::mouseMoveEvent(QMouseEvent *event)
{
    const bool onLink = !anchorAt(event->position().toPoint()).isEmpty();
    viewport()->setCursor(onLink ? QCursor(Qt::PointingHandCursor) : m_cursor);
    QPlainTextEdit::mouseMoveEvent(event);
}

void LogView::mouseReleaseEvent(QMouseEvent *event)
{
    QPlainTextEdit::mouseReleaseEvent(event);
    const QString pressed = m_pressed;
    m_pressed.clear();
    // A drag to select text is no click
    if (event->button() != Qt::LeftButton || pressed.isEmpty() || textCursor().hasSelection()
        || anchorAt(event->position().toPoint()) != pressed)
        return;
    emit linkActivated(pressed);
}
