#include "tcp_handshake_widget.h"
#include "../window_style.h"

#include <QFontDatabase>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPolygonF>
#include <QTimer>

namespace pingkk {
namespace gui {
namespace {

QPoint mouseEventPos(const QMouseEvent* event) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return event->position().toPoint();
#else
    return event->pos();
#endif
}

QString elideMiddle(const QString& text, const QFontMetrics& metrics, int maxWidth) {
    if (text.isEmpty()) return QString::fromUtf8("—");
    return metrics.elidedText(text, Qt::ElideMiddle, maxWidth);
}

void drawMicroArrow(QPainter& painter,
                    qreal x1,
                    qreal x2,
                    qreal y,
                    const QColor& lineColor,
                    const QColor& tipColor,
                    bool dashed,
                    qreal dashOffset) {
    if (x2 - x1 < 12.0) return;
    QPen pen(lineColor, 1.0);
    if (dashed) {
        pen.setDashPattern(QVector<qreal>() << 3.0 << 3.0);
        pen.setDashOffset(dashOffset);
    }
    painter.setPen(pen);
    painter.drawLine(QPointF(x1, y), QPointF(x2, y));

    QPen tipPen(tipColor, 1.1);
    tipPen.setCapStyle(Qt::RoundCap);
    tipPen.setJoinStyle(Qt::RoundJoin);
    painter.setPen(tipPen);
    QPolygonF chevron;
    chevron << QPointF(x2 - 4.0, y - 3.0)
            << QPointF(x2, y)
            << QPointF(x2 - 4.0, y + 3.0);
    painter.drawPolyline(chevron);
}

void drawMicroNode(QPainter& painter,
                   qreal cx,
                   qreal cy,
                   const QColor& color,
                   const QColor& hollowFill,
                   bool filled) {
    painter.setPen(QPen(color, 1.35));
    painter.setBrush(filled ? color : hollowFill);
    painter.drawEllipse(QPointF(cx, cy), 3.3, 3.3);
}

}  // namespace

TcpHandshakeWidget::TcpHandshakeWidget(QWidget* parent)
    : QWidget(parent),
      english_(false),
      activePort_(0),
      userSelectedPort_(false),
      inspectingHistory_(false),
      flowTimer_(new QTimer(this)),
      dashOffset_(0.0) {
    setMouseTracking(true);
    setFixedHeight(50);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    flowTimer_->setInterval(80);
    connect(flowTimer_, &QTimer::timeout, this, [this]() {
        dashOffset_ -= 0.9;
        if (dashOffset_ < -60.0) dashOffset_ = 0.0;
        update();
    });
}

void TcpHandshakeWidget::setEnglish(bool english) {
    english_ = english;
    update();
}

void TcpHandshakeWidget::clear() {
    portOrder_.clear();
    snapshots_.clear();
    activePort_ = 0;
    userSelectedPort_ = false;
    inspectingHistory_ = false;
    portTabs_.clear();
    updateAnimationState();
    update();
}

void TcpHandshakeWidget::setPending(unsigned short port,
                                    const QString& localIp,
                                    const QString& targetIp) {
    if (port == 0) return;
    if (!snapshots_.contains(port)) portOrder_.push_back(port);
    TcpHandshakeSnapshot& snap = snapshots_[port];
    snap.port = port;
    if (!localIp.isEmpty()) snap.localIp = localIp;
    if (!targetIp.isEmpty()) snap.targetIp = targetIp;
    snap.inProgress = true;
    if (!userSelectedPort_ || activePort_ == 0) activePort_ = port;
    inspectingHistory_ = false;
    updateAnimationState();
    update();
}

void TcpHandshakeWidget::setResult(const TcpHandshakeSnapshot& snapshot) {
    if (snapshot.port == 0) return;
    if (!snapshots_.contains(snapshot.port)) portOrder_.push_back(snapshot.port);
    snapshots_[snapshot.port] = snapshot;
    if (!userSelectedPort_ || activePort_ == 0) activePort_ = snapshot.port;
    inspectingHistory_ = false;
    updateAnimationState();
    update();
}

void TcpHandshakeWidget::inspectSnapshot(const TcpHandshakeSnapshot& snapshot) {
    if (snapshot.port == 0) return;
    inspectedSnapshot_ = snapshot;
    inspectingHistory_ = true;
    activePort_ = snapshot.port;
    updateAnimationState();
    update();
}

void TcpHandshakeWidget::updateAnimationState() {
    bool anyPending = false;
    if (!inspectingHistory_ && activePort_ != 0 && snapshots_.contains(activePort_)) {
        const TcpHandshakeSnapshot& snap = snapshots_.value(activePort_);
        anyPending = snap.inProgress && !snap.hasResult;
    }
    if (anyPending && !flowTimer_->isActive()) flowTimer_->start();
    else if (!anyPending && flowTimer_->isActive()) flowTimer_->stop();
}

QString TcpHandshakeWidget::summaryNote(const TcpHandshakeSnapshot&) const {
    return QString();
}

QColor TcpHandshakeWidget::summaryColor(const TcpHandshakeSnapshot&) const {
    return QColor(currentPalette().ink2);
}

void TcpHandshakeWidget::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    paintDiagram(painter, rect(), false);
}

void TcpHandshakeWidget::paintDiagram(QPainter& painter,
                                      const QRect& bounds,
                                      bool forExport) const {
    portTabs_.clear();

    const ThemePalette& pal = forExport ? paletteForTheme(AppTheme::Light) : currentPalette();
    const QColor bg(pal.bg);
    const QColor ink1(pal.ink1);
    const QColor ink2(pal.ink2);
    const QColor ink3(pal.ink3);
    const QColor lineStrong(pal.lineStrong);
    const QColor accent(pal.accent);
    const QColor err(pal.err);

    QFont monoFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    monoFont.setPixelSize(11);
    QFont labelFont = monoFont;
    labelFont.setPixelSize(11);
    labelFont.setWeight(QFont::DemiBold);
    QFont metaFont = font();
    metaFont.setPixelSize(11);

    TcpHandshakeSnapshot snap;
    const bool valid = inspectingHistory_
        ? (inspectedSnapshot_.port != 0)
        : (activePort_ != 0 && snapshots_.contains(activePort_));
    if (valid) {
        snap = inspectingHistory_ ? inspectedSnapshot_ : snapshots_.value(activePort_);
    }

    const qreal cy = bounds.center().y();
    const bool showEndpoints = bounds.width() >= 540;
    const int epWidth = showEndpoints ? qMin(138, bounds.width() / 5) : 0;

    // 1. Quiet endpoints (left local IP, right target IP:port or port tabs)
    int pipeLeft = bounds.left();
    int pipeRight = bounds.right();
    if (showEndpoints) {
        const QFontMetrics mm(monoFont);
        const QString localStr = valid ? elideMiddle(snap.localIp, mm, epWidth)
                                       : (english_ ? "Local" : QString::fromUtf8("本机"));
        painter.setFont(monoFont);
        painter.setPen(ink3);
        painter.drawText(QRect(bounds.left(), bounds.top(), epWidth, bounds.height()),
                         Qt::AlignLeft | Qt::AlignVCenter, localStr);
        pipeLeft = bounds.left() + epWidth + 14;

        if (portOrder_.size() > 1) {
            int rightX = bounds.right();
            for (int idx = portOrder_.size() - 1; idx >= 0; --idx) {
                const unsigned short port = portOrder_.at(idx);
                const bool active = port == activePort_;
                const QString text = QString(":%1").arg(port);
                QFont pf = monoFont;
                pf.setWeight(active ? QFont::DemiBold : QFont::Normal);
                painter.setFont(pf);
                const int w = QFontMetrics(pf).boundingRect(text).width() + 10;
                const QRect tabRect(rightX - w, static_cast<int>(cy - 10), w, 20);
                painter.setPen(active ? ink1 : ink3);
                painter.drawText(tabRect, Qt::AlignCenter, text);
                if (active) {
                    painter.setPen(QPen(accent, 1.5));
                    painter.drawLine(tabRect.left() + 3, tabRect.bottom(),
                                     tabRect.right() - 3, tabRect.bottom());
                }
                if (!forExport) {
                    PortTabHit hit;
                    hit.port = port;
                    hit.rect = tabRect;
                    portTabs_.push_back(hit);
                }
                rightX -= w + 4;
                if (rightX < bounds.right() - epWidth) break;
            }
            pipeRight = rightX - 10;
        } else {
            const QString targetRaw = valid
                ? (snap.targetIp.isEmpty() ? QString(":%1").arg(snap.port)
                                           : QString("%1:%2").arg(snap.targetIp).arg(snap.port))
                : (english_ ? "Target" : QString::fromUtf8("目标"));
            painter.setFont(monoFont);
            painter.setPen(ink3);
            painter.drawText(QRect(bounds.right() - epWidth, bounds.top(), epWidth, bounds.height()),
                             Qt::AlignRight | Qt::AlignVCenter,
                             valid ? elideMiddle(targetRaw, mm, epWidth) : targetRaw);
            pipeRight = bounds.right() - epWidth - 14;
        }
    }

    // 2. Single-row architectural 3-step handshake pipeline
    const bool pending = valid && snap.inProgress && !snap.hasResult;
    const bool done = valid && snap.hasResult;
    const bool ok = done && snap.stage == TcpHandshakeStage::Established;
    const bool refused = done && snap.stage == TcpHandshakeStage::SynRefused;
    const bool timedOut = done && snap.stage == TcpHandshakeStage::SynTimedOut;
    const bool synFailed = done && (snap.stage == TcpHandshakeStage::SynFailed ||
                                    snap.stage == TcpHandshakeStage::None);

    struct StepSpec {
        QString label;
        QString meta;
        QColor dotColor;
        bool filled;
        QColor labelColor;
        QColor metaColor;
    };

    const QString s1Meta = !valid ? QString::fromUtf8("—")
                         : synFailed ? (english_ ? "Failed" : QString::fromUtf8("失败"))
                         : (english_ ? "Sent" : QString::fromUtf8("已发出"));
    const QString s2Label = refused ? "RST-ACK" : "SYN-ACK";
    const QString s2Meta = ok ? QString("%1 ms").arg(snap.rttMs)
                         : refused ? (english_ ? QString("Refused %1 ms").arg(snap.rttMs)
                                               : QString::fromUtf8("拒绝 %1 ms").arg(snap.rttMs))
                         : timedOut ? (english_ ? "Timeout" : QString::fromUtf8("超时"))
                         : pending ? (english_ ? "Waiting" : QString::fromUtf8("等待中"))
                         : QString::fromUtf8("—");
    const QString s3Meta = ok ? (english_ ? "Open" : QString::fromUtf8("已建连"))
                         : refused ? (english_ ? "Closed" : QString::fromUtf8("关闭"))
                         : (english_ ? "Not open" : QString::fromUtf8("未建连"));

    const StepSpec steps[3] = {
        {"SYN", s1Meta,
         synFailed ? err : (valid ? ink2 : lineStrong), synFailed,
         valid ? ink1 : ink3, synFailed ? err : ink3},
        {s2Label, s2Meta,
         (refused || timedOut) ? err : (ok ? ink2 : (pending ? accent : lineStrong)),
         refused || timedOut,
         (ok || refused || timedOut || pending) ? ink1 : ink3,
         (refused || timedOut) ? err : ink3},
        {"ACK", s3Meta,
         ok ? accent : lineStrong, ok,
         ok ? ink1 : ink3, ink3}
    };

    const QFontMetrics lm(labelFont);
    const QFontMetrics mf(metaFont);
    int stepW[3];
    for (int i = 0; i < 3; ++i) {
        stepW[i] = 12 + lm.boundingRect(steps[i].label).width() + 6 +
                   mf.boundingRect(steps[i].meta).width();
    }
    const int totalStepW = stepW[0] + stepW[1] + stepW[2];
    const int availW = qMax(totalStepW + 40, pipeRight - pipeLeft);
    const int arrowW = qBound(24, (availW - totalStepW - 36) / 2, 72);
    const int groupW = totalStepW + arrowW * 2 + 36;
    qreal x = pipeLeft + qMax(0, (pipeRight - pipeLeft - groupW) / 2);

    for (int i = 0; i < 3; ++i) {
        drawMicroNode(painter, x + 3.5, cy, steps[i].dotColor, bg, steps[i].filled);
        x += 13.0;

        const int lw = lm.boundingRect(steps[i].label).width() + 2;
        painter.setFont(labelFont);
        painter.setPen(steps[i].labelColor);
        painter.drawText(QRectF(x, bounds.top(), lw, bounds.height()),
                         Qt::AlignLeft | Qt::AlignVCenter, steps[i].label);
        x += lw + 5.0;

        const int mw = mf.boundingRect(steps[i].meta).width() + 2;
        painter.setFont(metaFont);
        painter.setPen(steps[i].metaColor);
        painter.drawText(QRectF(x, bounds.top(), mw, bounds.height()),
                         Qt::AlignLeft | Qt::AlignVCenter, steps[i].meta);
        x += mw;

        if (i < 2) {
            const bool dashed = (i == 0) ? (!ok && !refused) : (!ok);
            const qreal offset = (i == 0 && pending && !forExport) ? dashOffset_ : 0.0;
            drawMicroArrow(painter, x + 9.0, x + 9.0 + arrowW, cy,
                           lineStrong, ink3, dashed, offset);
            x += arrowW + 18.0;
        }
    }
}

void TcpHandshakeWidget::mousePressEvent(QMouseEvent* event) {
    const QPoint pos = mouseEventPos(event);
    for (int index = 0; index < portTabs_.size(); ++index) {
        if (portTabs_.at(index).rect.contains(pos)) {
            activePort_ = portTabs_.at(index).port;
            userSelectedPort_ = true;
            inspectingHistory_ = false;
            updateAnimationState();
            update();
            return;
        }
    }
}

void TcpHandshakeWidget::mouseMoveEvent(QMouseEvent* event) {
    const QPoint pos = mouseEventPos(event);
    for (int index = 0; index < portTabs_.size(); ++index) {
        if (portTabs_.at(index).rect.contains(pos)) {
            setCursor(Qt::PointingHandCursor);
            return;
        }
    }
    setCursor(Qt::ArrowCursor);
}

}  // namespace gui
}  // namespace pingkk
