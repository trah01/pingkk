#include "segmented_control.h"
#include "../window_style.h"

#include <QFontMetrics>
#include <QHBoxLayout>
#include <QPainter>
#include <QPen>
#include <QPolygonF>
#include <QPushButton>
#include <QStyle>

namespace pingkk {
namespace gui {

SegmentedControl::SegmentedControl(const QStringList& labels, QWidget* parent)
    : QFrame(parent),
      layout_(new QHBoxLayout(this)),
      currentIndex_(0) {
    setObjectName("segmentedTrack");
    setFrameShape(QFrame::NoFrame);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

    layout_->setContentsMargins(3, 3, 3, 3);
    layout_->setSpacing(2);

    for (int index = 0; index < labels.size(); ++index) {
        QPushButton* button = new QPushButton(labels.at(index), this);
        button->setObjectName("segmentedItem");
        button->setFlat(true);
        button->setCursor(Qt::PointingHandCursor);
        button->setFocusPolicy(Qt::TabFocus);
        button->setMinimumWidth(50);
        connect(button, &QPushButton::clicked, this, [this, index]() {
            setCurrentIndex(index, true);
        });
        layout_->addWidget(button);
        buttons_.push_back(button);
    }
    refreshState();
}

void SegmentedControl::setCurrentIndex(int index, bool emitSignal) {
    if (index < 0 || index >= buttons_.size() || index == currentIndex_) return;
    currentIndex_ = index;
    refreshState();
    if (emitSignal) emit currentIndexChanged(currentIndex_);
}

void SegmentedControl::setLabels(const QStringList& labels) {
    const int count = qMin(labels.size(), buttons_.size());
    for (int index = 0; index < count; ++index) {
        buttons_.at(index)->setText(labels.at(index));
    }
}

void SegmentedControl::refreshState() {
    for (int index = 0; index < buttons_.size(); ++index) {
        QPushButton* button = buttons_.at(index);
        button->setProperty("active", index == currentIndex_);
        button->style()->unpolish(button);
        button->style()->polish(button);
        button->update();
    }
}

MinimalCheckBox::MinimalCheckBox(QWidget* parent) : QCheckBox(parent) {
    setCursor(Qt::PointingHandCursor);
}

MinimalCheckBox::MinimalCheckBox(const QString& text, QWidget* parent) : QCheckBox(text, parent) {
    setCursor(Qt::PointingHandCursor);
}

QSize MinimalCheckBox::sizeHint() const {
    const QFontMetrics fm(font());
    const int w = 16 + 8 + fm.boundingRect(text()).width() + 6;
    const int h = qMax(22, fm.height() + 4);
    return QSize(w, h);
}

void MinimalCheckBox::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    const ThemePalette& pal = currentPalette();
    const bool checked = isChecked();
    const bool enabled = isEnabled();

    const qreal boxSize = 16.0;
    const qreal y = (height() - boxSize) / 2.0;
    const QRectF boxRect(0.5, y, boxSize, boxSize);

    if (checked) {
        const QColor fill(enabled ? pal.accent : pal.lineStrong);
        painter.setPen(Qt::NoPen);
        painter.setBrush(fill);
        painter.drawRoundedRect(boxRect, 4.0, 4.0);

        QPen checkPen(QColor(pal.onAccent), 1.8);
        checkPen.setCapStyle(Qt::RoundCap);
        checkPen.setJoinStyle(Qt::RoundJoin);
        painter.setPen(checkPen);
        QPolygonF mark;
        mark << QPointF(boxRect.left() + 3.8, boxRect.top() + 8.3)
             << QPointF(boxRect.left() + 6.7, boxRect.top() + 11.2)
             << QPointF(boxRect.left() + 12.2, boxRect.top() + 5.2);
        painter.drawPolyline(mark);
    } else {
        painter.setPen(QPen(QColor(enabled ? pal.lineStrong : pal.line), 1.4));
        painter.setBrush(QColor(pal.bg));
        painter.drawRoundedRect(boxRect.adjusted(0.5, 0.5, -0.5, -0.5), 4.0, 4.0);
    }

    painter.setFont(font());
    painter.setPen(QColor(enabled ? pal.ink2 : pal.ink3));
    const QRect textRect(static_cast<int>(boxSize) + 9, 0,
                         qMax(0, width() - static_cast<int>(boxSize) - 9), height());
    painter.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, text());
}

}  // namespace gui
}  // namespace pingkk
