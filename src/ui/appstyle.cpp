#include "appstyle.h"

#include "icons.h"
#include "theme.h"
#include "widgets.h"

#include <QAbstractScrollArea>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QDateTime>
#include <QGroupBox>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QPushButton>
#include <QStyleOption>
#include <QTimer>

using namespace Qt::StringLiterals;

namespace {

constexpr int FieldExtra = 18; // height beyond the text
constexpr int BigExtra = 25;
constexpr int FieldRadius = 9;
constexpr int Side = 11; // left and right of a text
constexpr int ArrowWidth = 30;
#ifdef Q_OS_MACOS
constexpr int MoreText = 3; // drawn wider there than measured
#else
constexpr int MoreText = 0;
#endif
constexpr int StepWidth = 22;
constexpr int IconSize = 18;
constexpr int IconGap = 9;
constexpr int BoxSide = 18;
constexpr int BoxTop = 15;
constexpr int BusyMs = 1500;

bool is(const QWidget *widget, const char *property)
{
    return widget && widget->property(property).toBool();
}

bool isPrimary(const QStyleOptionButton *button, const QWidget *widget)
{
    return is(widget, "primary") || (button->features & QStyleOptionButton::DefaultButton)
           || (button->state & QStyle::State_On);
}

void roundedRect(QPainter *painter, const QRectF &rect, qreal radius, const QBrush &fill, const QPen &pen = Qt::NoPen)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(pen);
    painter->setBrush(fill);
    const qreal inset = pen.style() == Qt::NoPen ? 0 : pen.widthF() / 2;
    painter->drawRoundedRect(rect.adjusted(inset, inset, -inset, -inset), radius, radius);
    painter->restore();
}

QColor surface(const QStyleOption *option, const QColor &fill)
{
    const theme::Colors &c = theme::colors();
    if (!(option->state & QStyle::State_Enabled))
        return theme::mixed(fill, c.page, 0.35);
    if (option->state & QStyle::State_Sunken)
        return theme::mixed(fill, c.text, 0.14);
    return option->state & QStyle::State_MouseOver ? theme::mixed(fill, c.text, 0.07) : fill;
}

void field(QPainter *painter, const QStyleOption *option, const QWidget *widget)
{
    const bool focus = (option->state & QStyle::State_HasFocus) && (option->state & QStyle::State_Enabled);
    QColor fill = theme::fieldColor(widget);
    if (!(option->state & QStyle::State_Enabled))
        fill = theme::mixed(fill, theme::colors().page, 0.35);
    roundedRect(painter, option->rect, FieldRadius, fill, focus ? QPen(theme::colors().accent, 1.5) : QPen(Qt::NoPen));
}

// Inside a combo box, spin box or table
bool isInnerEdit(const QWidget *widget)
{
    const QWidget *parent = widget ? widget->parentWidget() : nullptr;
    return qobject_cast<const QComboBox *>(parent) || qobject_cast<const QAbstractSpinBox *>(parent);
}

bool isCellEdit(const QWidget *widget)
{
    const QWidget *parent = widget ? widget->parentWidget() : nullptr;
    return parent && qobject_cast<const QAbstractScrollArea *>(parent->parentWidget());
}

void indicator(QPainter *painter, const QStyleOption *option, const QRectF &rect, bool round)
{
    const theme::Colors &c = theme::colors();
    const bool on = option->state & (QStyle::State_On | QStyle::State_NoChange);
    const bool enabled = option->state & QStyle::State_Enabled;
    const QColor fill = on ? (enabled ? c.primary : c.line) : Qt::transparent;
    roundedRect(painter, rect, round ? rect.height() / 2 : 5, fill,
                QPen(on ? fill : enabled ? c.muted : c.line, 1.6));
    if (!on)
        return;
    if (round)
        roundedRect(painter, rect.adjusted(6, 6, -6, -6), rect.height(), Qt::white);
    else
        ui::paintIcon(painter, ui::Icon::Check, rect.adjusted(2, 2, -2, -2), Qt::white, 3);
}

void buttonLabel(QPainter *painter, const QStyleOptionButton *button, const QWidget *widget, const QStyle *style)
{
    const theme::Colors &c = theme::colors();
    const bool enabled = button->state & QStyle::State_Enabled;
    const bool flat = button->features & QStyleOptionButton::Flat;
    const QColor color = !enabled                      ? button->palette.color(QPalette::Disabled, QPalette::ButtonText)
                         : flat                        ? c.accent
                         : isPrimary(button, widget) ? QColor(Qt::white)
                                                       : c.text;
    painter->save();
    painter->setPen(color);
    constexpr int Flags = Qt::AlignVCenter | Qt::AlignLeft | Qt::TextShowMnemonic;
    const int text = button->text.isEmpty()
                         ? 0
                         : button->fontMetrics.size(Qt::TextShowMnemonic, button->text).width();
    const bool icon = !button->icon.isNull();
    const int whole = text + (icon ? IconSize + (text ? IconGap : 0) : 0);
    QRect rest = button->rect;
    rest.setLeft(flat ? rest.left() : rest.left() + qMax(0, (rest.width() - whole) / 2));
    if (icon) {
        const QRect place(rest.left(), rest.center().y() - IconSize / 2 + 1, IconSize, IconSize);
        button->icon.paint(painter, style->visualRect(button->direction, button->rect, place));
        rest.setLeft(place.right() + 1 + IconGap);
    }
    if (text)
        painter->drawText(style->visualRect(button->direction, button->rect, rest), Flags, button->text);
    painter->restore();
}

void progress(QPainter *painter, const QStyleOptionProgressBar *bar, const QWidget *widget)
{
    const theme::Colors &c = theme::colors();
    QRect rect = bar->rect;
    if (bar->textVisible && bar->maximum > bar->minimum) {
        const int room = bar->fontMetrics.horizontalAdvance(u"100 %"_s) + 8;
        painter->save();
        painter->setPen(c.text);
        painter->drawText(rect, Qt::AlignRight | Qt::AlignVCenter, bar->text);
        painter->restore();
        rect.setRight(rect.right() - room);
    }
    QRectF groove(rect.left(), rect.center().y() - 3, rect.width(), 7);
    roundedRect(painter, groove, 3.5, c.line);
    if (bar->maximum > bar->minimum) {
        const qreal part = qreal(bar->progress - bar->minimum) / (bar->maximum - bar->minimum);
        if (part > 0)
            groove.setWidth(qMax(7.0, groove.width() * qMin(1.0, part)));
        else
            return;
    } else {
        // Unknown length: a part moves to and fro
        const qreal phase = qreal(QDateTime::currentMSecsSinceEpoch() % BusyMs) / BusyMs;
        const qreal width = groove.width() / 3;
        groove.moveLeft(groove.left() + (groove.width() - width) * (phase < 0.5 ? 2 * phase : 2 - 2 * phase));
        groove.setWidth(width);
        QTimer::singleShot(40, widget, qOverload<>(&QWidget::update));
    }
    roundedRect(painter, groove, 3.5, c.accent);
}

} // namespace

AppStyle::AppStyle()
    : QProxyStyle(u"Fusion"_s)
{
}

void AppStyle::polish(QWidget *widget)
{
    QProxyStyle::polish(widget);
    if (qobject_cast<QLineEdit *>(widget))
        widget->setAttribute(Qt::WA_Hover);
}

void AppStyle::drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *painter,
                             const QWidget *widget) const
{
    const theme::Colors &c = theme::colors();
    switch (element) {
    case PE_PanelLineEdit:
        if (isCellEdit(widget))
            painter->fillRect(option->rect, c.raised);
        else if (!isInnerEdit(widget))
            field(painter, option, widget);
        return;
    case PE_FrameLineEdit:
        return;
    case PE_Frame:
        if (const auto *area = qobject_cast<const QAbstractScrollArea *>(widget)) {
            if (area->frameShape() == QFrame::StyledPanel)
                roundedRect(painter, option->rect, FieldRadius, option->palette.base());
            return;
        }
        break;
    case PE_IndicatorCheckBox:
    case PE_IndicatorItemViewItemCheck:
        indicator(painter, option, option->rect, false);
        return;
    case PE_IndicatorRadioButton:
        indicator(painter, option, option->rect, true);
        return;
    case PE_FrameFocusRect:
        if (option->state & State_KeyboardFocusChange)
            roundedRect(painter, option->rect, 6, Qt::NoBrush, QPen(c.accent, 1.5));
        return;
    case PE_FrameGroupBox:
        roundedRect(painter, option->rect, 14, c.card);
        return;
    default:
        break;
    }
    QProxyStyle::drawPrimitive(element, option, painter, widget);
}

void AppStyle::drawControl(ControlElement element, const QStyleOption *option, QPainter *painter,
                           const QWidget *widget) const
{
    const theme::Colors &c = theme::colors();
    const auto *button = qstyleoption_cast<const QStyleOptionButton *>(option);
    switch (element) {
    case CE_PushButton: {
        if (!button)
            break;
        const bool flat = button->features & QStyleOptionButton::Flat;
        const bool strong = !flat && isPrimary(button, widget) && (option->state & State_Enabled);
        if (!flat) {
            roundedRect(painter, option->rect, is(widget, "big") ? 11 : FieldRadius,
                        surface(option, strong ? c.primary : theme::fieldColor(widget)));
        }
        if ((option->state & State_HasFocus) && (option->state & State_KeyboardFocusChange))
            ui::paintRing(painter, option->rect, is(widget, "big") ? 11 : FieldRadius, strong);
        buttonLabel(painter, button, widget, this);
        return;
    }
    case CE_ProgressBar:
        if (const auto *bar = qstyleoption_cast<const QStyleOptionProgressBar *>(option)) {
            progress(painter, bar, widget);
            return;
        }
        break;
    default:
        break;
    }
    QProxyStyle::drawControl(element, option, painter, widget);
}

void AppStyle::drawComplexControl(ComplexControl control, const QStyleOptionComplex *option, QPainter *painter,
                                  const QWidget *widget) const
{
    const theme::Colors &c = theme::colors();
    const QColor arrow = option->state & State_Enabled ? c.muted : c.line;
    switch (control) {
    case CC_ComboBox: {
        field(painter, option, widget);
        const QRect place = subControlRect(CC_ComboBox, option, SC_ComboBoxArrow, widget);
        ui::paintIcon(painter, ui::Icon::Down, QRectF(place.center().x() - 8, place.center().y() - 7, 16, 16), arrow, 2);
        return;
    }
    case CC_SpinBox: {
        field(painter, option, widget);
        const auto *box = qstyleoption_cast<const QStyleOptionSpinBox *>(option);
        if (!box || box->buttonSymbols == QAbstractSpinBox::NoButtons)
            return;
        for (const auto &[part, icon, step] :
             {std::tuple{SC_SpinBoxUp, ui::Icon::Up, QAbstractSpinBox::StepUpEnabled},
              std::tuple{SC_SpinBoxDown, ui::Icon::Down, QAbstractSpinBox::StepDownEnabled}}) {
            const QRect place = subControlRect(CC_SpinBox, option, part, widget);
            const bool on = box->stepEnabled & step;
            ui::paintIcon(painter, icon, QRectF(place.center().x() - 6, place.center().y() - 6, 13, 13),
                          on ? arrow : c.line, 2.2);
        }
        return;
    }
    case CC_ToolButton:
        if (const auto *tool = qstyleoption_cast<const QStyleOptionToolButton *>(option)) {
            roundedRect(painter, option->rect, FieldRadius, surface(option, theme::fieldColor(widget)));
            if ((option->state & State_HasFocus) && (option->state & State_KeyboardFocusChange))
                roundedRect(painter, option->rect, FieldRadius, Qt::NoBrush, QPen(c.accent, 1.5));
            painter->save();
            painter->setPen(option->state & State_Enabled ? c.text : c.line);
            QRect place(QPoint(), tool->iconSize);
            place.moveCenter(option->rect.center());
            tool->icon.paint(painter, place, Qt::AlignCenter,
                             option->state & State_Enabled ? QIcon::Normal : QIcon::Disabled);
            painter->restore();
            return;
        }
        break;
    case CC_GroupBox:
        if (const auto *box = qstyleoption_cast<const QStyleOptionGroupBox *>(option)) {
            roundedRect(painter, option->rect, 14, c.card);
            painter->save();
            QFont font = painter->font();
            font.setWeight(QFont::DemiBold);
            painter->setFont(font);
            painter->setPen(c.text);
            painter->drawText(subControlRect(CC_GroupBox, option, SC_GroupBoxLabel, widget),
                              Qt::AlignLeft | Qt::AlignVCenter | Qt::TextShowMnemonic, box->text);
            painter->restore();
            return;
        }
        break;
    case CC_ScrollBar:
        if (const auto *bar = qstyleoption_cast<const QStyleOptionSlider *>(option)) {
            if (bar->maximum <= bar->minimum)
                return;
            const QRect slider = subControlRect(CC_ScrollBar, option, SC_ScrollBarSlider, widget);
            const bool across = bar->orientation == Qt::Horizontal;
            const QRectF handle = across ? QRectF(slider).adjusted(0, 4, 0, -2) : QRectF(slider).adjusted(4, 0, -2, 0);
            const bool active = option->state & State_MouseOver || option->activeSubControls & SC_ScrollBarSlider;
            roundedRect(painter, handle, 4, active ? c.muted : c.line);
            return;
        }
        break;
    default:
        break;
    }
    QProxyStyle::drawComplexControl(control, option, painter, widget);
}

QRect AppStyle::subElementRect(SubElement element, const QStyleOption *option, const QWidget *widget) const
{
    if (element == SE_LineEditContents) {
        const int side = isInnerEdit(widget) || isCellEdit(widget) ? 0 : Side - 2; // plus two of the field
        return option->rect.adjusted(side, 0, -side, 0);
    }
    return QProxyStyle::subElementRect(element, option, widget);
}

QRect AppStyle::subControlRect(ComplexControl control, const QStyleOptionComplex *option, SubControl subControl,
                               const QWidget *widget) const
{
    const QRect r = option->rect;
    const auto shown = [option, &r](const QRect &rect) { return visualRect(option->direction, r, rect); };
    if (control == CC_ComboBox) {
        const auto *combo = qstyleoption_cast<const QStyleOptionComboBox *>(option);
        const int side = combo && combo->editable ? Side - 2 : Side - 1;
        if (subControl == SC_ComboBoxEditField)
            return shown(r.adjusted(side, 0, -ArrowWidth, 0));
        if (subControl == SC_ComboBoxArrow)
            return shown(QRect(r.right() - ArrowWidth + 1, r.top(), ArrowWidth, r.height()));
        if (subControl == SC_ComboBoxFrame)
            return r;
    }
    if (control == CC_SpinBox) {
        const auto *box = qstyleoption_cast<const QStyleOptionSpinBox *>(option);
        const int steps = box && box->buttonSymbols != QAbstractSpinBox::NoButtons ? StepWidth : Side - 2;
        const int half = r.height() / 2;
        if (subControl == SC_SpinBoxFrame)
            return r;
        if (subControl == SC_SpinBoxEditField)
            return shown(r.adjusted(Side - 2, 0, -steps, 0));
        if (steps != StepWidth)
            return {};
        const int left = r.right() - StepWidth + 1;
        if (subControl == SC_SpinBoxUp)
            return shown(QRect(left, r.top() + 2, StepWidth - 4, half - 2));
        if (subControl == SC_SpinBoxDown)
            return shown(QRect(left, r.top() + half, StepWidth - 4, r.height() - half - 2));
    }
    if (control == CC_GroupBox) {
        const auto *box = qstyleoption_cast<const QStyleOptionGroupBox *>(option);
        const int title = box && !box->text.isEmpty() ? option->fontMetrics.height() : 0;
        if (subControl == SC_GroupBoxLabel)
            return QRect(r.left() + BoxSide, r.top() + BoxTop, r.width() - 2 * BoxSide, title);
        if (subControl == SC_GroupBoxContents)
            return r.adjusted(BoxSide, BoxTop + (title ? title + 11 : 0), -BoxSide, -BoxTop);
        if (subControl == SC_GroupBoxFrame)
            return r;
    }
    if (control == CC_ScrollBar) {
        const auto *bar = qstyleoption_cast<const QStyleOptionSlider *>(option);
        if (!bar)
            return {};
        const bool across = bar->orientation == Qt::Horizontal;
        const int length = across ? r.width() : r.height();
        const int range = bar->maximum - bar->minimum;
        const int handle = range > 0 ? qBound(28, int(qint64(length) * bar->pageStep / (range + bar->pageStep)), length)
                                     : length;
        const int start = sliderPositionFromValue(bar->minimum, bar->maximum, bar->sliderPosition, length - handle,
                                                  bar->upsideDown);
        const auto part = [across, &r, &shown](int from, int size) {
            return across ? shown(QRect(r.left() + from, r.top(), size, r.height()))
                          : QRect(r.left(), r.top() + from, r.width(), size);
        };
        switch (subControl) {
        case SC_ScrollBarGroove:
            return r;
        case SC_ScrollBarSlider:
            return part(start, handle);
        case SC_ScrollBarSubPage:
            return part(0, start);
        case SC_ScrollBarAddPage:
            return part(start + handle, length - start - handle);
        default: // no arrows
            return {};
        }
    }
    return QProxyStyle::subControlRect(control, option, subControl, widget);
}

QSize AppStyle::sizeFromContents(ContentsType type, const QStyleOption *option, const QSize &contents,
                                 const QWidget *widget) const
{
    const int text = option ? option->fontMetrics.height() : 0;
    switch (type) {
    case CT_PushButton: {
        const auto *button = qstyleoption_cast<const QStyleOptionButton *>(option);
        const bool big = is(widget, "big");
        const int height = text + (big ? BigExtra : FieldExtra);
        if (button && button->features & QStyleOptionButton::Flat)
            return {contents.width() + (button->icon.isNull() ? 0 : IconGap), text + 6};
        if (button && button->text.isEmpty() && !button->icon.isNull())
            return {height, height};
        const int gap = button && !button->icon.isNull() ? IconGap : 0;
        return {contents.width() + gap + 2 * (is(widget, "half") ? 8 : big ? 18 : 14), height};
    }
    case CT_ToolButton:
        return {text + FieldExtra, text + FieldExtra};
    case CT_LineEdit:
        return {contents.width() + 2 * (Side - 2), text + FieldExtra};
    case CT_ComboBox:
        return {contents.width() + MoreText + Side + ArrowWidth, text + FieldExtra};
    case CT_SpinBox: {
        const auto *box = qstyleoption_cast<const QStyleOptionSpinBox *>(option);
        const int steps = box && box->buttonSymbols != QAbstractSpinBox::NoButtons ? StepWidth : Side - 2;
        return {contents.width() + Side + steps, text + FieldExtra};
    }
    case CT_ProgressBar:
        return {contents.width(), text + 4};
    case CT_ItemViewItem: {
        const QSize size = QProxyStyle::sizeFromContents(type, option, contents, widget);
        return {size.width() + 8, qMax(size.height(), text + 10)};
    }
    default:
        return QProxyStyle::sizeFromContents(type, option, contents, widget);
    }
}

int AppStyle::pixelMetric(PixelMetric metric, const QStyleOption *option, const QWidget *widget) const
{
    switch (metric) {
    case PM_ButtonIconSize:
        return IconSize;
    case PM_ScrollBarExtent:
        return 14;
    case PM_ScrollView_ScrollBarSpacing:
        return 0;
    case PM_IndicatorWidth:
    case PM_IndicatorHeight:
    case PM_ExclusiveIndicatorWidth:
    case PM_ExclusiveIndicatorHeight:
        return 20;
    case PM_CheckBoxLabelSpacing:
    case PM_RadioButtonLabelSpacing:
        return 10;
    case PM_LayoutHorizontalSpacing:
    case PM_LayoutVerticalSpacing:
        return 10;
    case PM_LayoutLeftMargin:
    case PM_LayoutTopMargin:
    case PM_LayoutRightMargin:
    case PM_LayoutBottomMargin:
        return widget && widget->isWindow() ? 18 : 0;
    case PM_DefaultFrameWidth:
        if (const auto *area = qobject_cast<const QAbstractScrollArea *>(widget))
            return area->frameShape() == QFrame::StyledPanel ? 6 : 1;
        break;
    case PM_ButtonShiftHorizontal:
    case PM_ButtonShiftVertical:
        return 0;
    default:
        break;
    }
    return QProxyStyle::pixelMetric(metric, option, widget);
}

int AppStyle::styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget, QStyleHintReturn *data) const
{
    switch (hint) {
    case SH_DialogButtonBox_ButtonsHaveIcons:
    case SH_ComboBox_Popup:
        return 0;
    case SH_ScrollBar_LeftClickAbsolutePosition:
        return 1;
    default:
        return QProxyStyle::styleHint(hint, option, widget, data);
    }
}
