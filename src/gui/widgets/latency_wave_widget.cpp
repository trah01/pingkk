#include "latency_wave_widget.h"
#include "../panels/wave_painter.h"
#include "../window_style.h"

#include <QFontDatabase>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <cmath>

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

}  // namespace

LatencyWaveWidget::LatencyWaveWidget(QWidget* parent)
    : QWidget(parent),
      english_(false),
#ifdef Q_OS_ANDROID
      maxVisiblePoints_(30),
#else
      maxVisiblePoints_(48),
#endif
      store_(240),
      hoveredIndex_(-1) {
    setMouseTracking(true);
    setMinimumHeight(226);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void LatencyWaveWidget::setEnglish(bool english) {
    english_ = english;
    update();
}

void LatencyWaveWidget::setMaxVisiblePoints(int count) {
    if (count < 4) count = 4;
    maxVisiblePoints_ = count;
    store_.setMaxStoredPoints(qMax(240, count * 2));
    update();
}

void LatencyWaveWidget::clear() {
    store_.clear();
    hoveredIndex_ = -1;
    seriesTabs_.clear();
    update();
}

void LatencyWaveWidget::addSample(const WaveSample& sample) {
    store_.addSample(sample);
    update();
}

QRect LatencyWaveWidget::computePlotRect(const QRect& bounds) const {
    const int topOffset = store_.order().size() > 1 ? 100 : 80;
    const int rightAxisWidth = 48;
    const int bottomTrack = 22;
    return QRect(bounds.left() + 2,
                 bounds.top() + topOffset,
                 qMax(40, bounds.width() - rightAxisWidth - 2),
                 qMax(64, bounds.height() - topOffset - bottomTrack));
}

int LatencyWaveWidget::sampleIndexAtX(int x, const QRect& plotRect, int visibleCount) const {
    if (visibleCount <= 0 || x < plotRect.left() - 6 || x > plotRect.right() + 6) return -1;
    if (visibleCount == 1) return 0;
    const double ratio = static_cast<double>(x - plotRect.left()) / qMax(1, plotRect.width());
    const int index = static_cast<int>(std::floor(ratio * (visibleCount - 1) + 0.5));
    return qBound(0, index, visibleCount - 1);
}

QString LatencyWaveWidget::displaySeriesName(const QString& key, const WaveSeriesData& data) const {
    if (!data.samples.isEmpty()) {
        const WaveSample& latest = data.samples.last();
        if (!latest.isPing && latest.protocol == Protocol::Udp &&
            latest.udpProbeKind != UdpProbeKind::Generic) {
            return QString("%1 (%2)").arg(
                key, QString::fromStdString(udpProbeKindLabel(latest.udpProbeKind)));
        }
    }
    return key;
}

QString LatencyWaveWidget::formatHeaderSummary(const WaveSeriesData&) const {
    return QString();
}

QString LatencyWaveWidget::formatHoverDetail(const WaveSample& sample) const {
    if (sample.reachable) {
        return QString("#%1 · %2 ms").arg(sample.sequence).arg(sample.rttMs);
    }
    const QString status = !sample.definitive
        ? (english_ ? "Open|Filtered" : QString::fromUtf8("开放或被过滤"))
        : (sample.message.isEmpty()
               ? (english_ ? "Timed out" : QString::fromUtf8("超时"))
               : sample.message);
    return QString("#%1 · %2").arg(sample.sequence).arg(status);
}

void LatencyWaveWidget::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    paintChart(painter, rect().adjusted(0, 0, 0, -4), false);
}

void LatencyWaveWidget::paintChart(QPainter& painter, const QRect& bounds, bool forExport) const {
    seriesTabs_.clear();

    const ThemePalette& pal = forExport ? paletteForTheme(AppTheme::Light) : currentPalette();
    QFont uiFont = font();
    uiFont.setPixelSize(12);
    QFont monoFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    monoFont.setPixelSize(11);

    const WaveSeriesData* active = store_.activeSeries();
    if (!active || active->samples.isEmpty()) {
        painter.setFont(uiFont);
        painter.setPen(QColor(pal.ink3));
        painter.drawText(bounds, Qt::AlignCenter,
                         english_ ? "Waiting for first probe..."
                                  : QString::fromUtf8("正在等待首次探测响应……"));
        return;
    }

    const WaveSeriesData& data = *active;
    const WaveSeriesStats stats = store_.statsFor(store_.activeKey());
    const int totalSamples = data.samples.size();
    const int startOffset = qMax(0, totalSamples - maxVisiblePoints_);
    const int visibleCount = totalSamples - startOffset;

    paintWaveHeader(painter, bounds, displaySeriesName(store_.activeKey(), data),
                    data.samples.last(), stats, english_, forExport, uiFont, monoFont);

    const QStringList& order = store_.order();
    if (order.size() > 1) {
        int tabX = bounds.left();
        const int tabY = bounds.top() + 70;
        QFont tabFont = monoFont;
        tabFont.setPixelSize(11);
        for (int index = 0; index < order.size(); ++index) {
            const QString& key = order.at(index);
            const bool isCurrent = key == store_.activeKey();
            tabFont.setWeight(isCurrent ? QFont::DemiBold : QFont::Normal);
            painter.setFont(tabFont);
            const int w = QFontMetrics(tabFont).boundingRect(key).width() + 12;
            const QRect tabRect(tabX, tabY, w, 18);
            painter.setPen(isCurrent ? QColor(pal.ink1) : QColor(pal.ink3));
            painter.drawText(tabRect, Qt::AlignCenter, key);
            if (isCurrent) {
                painter.setPen(QPen(QColor(pal.accent), 1.5));
                painter.drawLine(tabRect.left() + 3, tabRect.bottom(),
                                 tabRect.right() - 3, tabRect.bottom());
            }
            if (!forExport) {
                SeriesTabHit hit;
                hit.key = key;
                hit.rect = tabRect;
                seriesTabs_.push_back(hit);
            }
            tabX += w + 6;
            if (tabX > bounds.right() - 40) break;
        }
    }

    const QRect plotRect = computePlotRect(bounds);
    long windowMax = 0;
    int reachableCount = 0;
    for (int index = 0; index < visibleCount; ++index) {
        const WaveSample& item = data.samples.at(startOffset + index);
        if (item.reachable) {
            windowMax = qMax(windowMax, item.rttMs);
            ++reachableCount;
        }
    }

    const WaveSample& latest = data.samples.last();
    if (reachableCount == 0 && !latest.isPing && latest.protocol == Protocol::Udp && !latest.definitive) {
        const int midY = plotRect.center().y();
        QPen dashPen(QColor(pal.line), 1.0);
        dashPen.setDashPattern(QVector<qreal>() << 4.0 << 4.0);
        painter.setPen(dashPen);
        painter.drawLine(plotRect.left(), midY, bounds.right(), midY);
        QFont noteFont = uiFont;
        noteFont.setPixelSize(12);
        painter.setFont(noteFont);
        painter.setPen(QColor(pal.ink2));
        painter.drawText(QRect(plotRect.left(), midY - 26, bounds.width(), 20), Qt::AlignCenter,
                         english_ ? "No application reply or ICMP Port Unreachable received"
                                  : QString::fromUtf8("目标未返回应用层应答，也未收到 ICMP 端口不可达"));
        noteFont.setPixelSize(11);
        painter.setFont(noteFont);
        painter.setPen(QColor(pal.ink3));
        painter.drawText(QRect(plotRect.left(), midY + 8, bounds.width(), 20), Qt::AlignCenter,
                         english_ ? "UDP cannot distinguish silent accept from firewall drop"
                                  : QString::fromUtf8("UDP 无连接特性导致无法区分静默放行与防火墙丢弃"));
        return;
    }

    const long yMax = niceWaveAxisMaxMs(qMax(10L, windowMax));
    QFont axisFont = monoFont;
    axisFont.setPixelSize(10);
    paintWaveCurveAndTrack(painter, plotRect, data.samples, startOffset, visibleCount,
                           yMax, hoveredIndex_, english_, forExport, uiFont, axisFont);
}

void LatencyWaveWidget::mouseMoveEvent(QMouseEvent* event) {
    const QPoint pos = mouseEventPos(event);
    for (int index = 0; index < seriesTabs_.size(); ++index) {
        if (seriesTabs_.at(index).rect.contains(pos)) {
            setCursor(Qt::PointingHandCursor);
            if (hoveredIndex_ != -1) {
                hoveredIndex_ = -1;
                update();
            }
            return;
        }
    }
    setCursor(Qt::ArrowCursor);

    const WaveSeriesData* active = store_.activeSeries();
    if (!active) return;
    const int visibleCount = qMin(active->samples.size(), maxVisiblePoints_);
    const QRect plotRect = computePlotRect(rect().adjusted(0, 0, 0, -4));
    const int index = sampleIndexAtX(pos.x(), plotRect, visibleCount);
    if (index != hoveredIndex_) {
        hoveredIndex_ = index;
        update();
    }
}

void LatencyWaveWidget::mousePressEvent(QMouseEvent* event) {
    const QPoint pos = mouseEventPos(event);
    for (int index = 0; index < seriesTabs_.size(); ++index) {
        if (seriesTabs_.at(index).rect.contains(pos)) {
            store_.selectKey(seriesTabs_.at(index).key);
            hoveredIndex_ = -1;
            update();
            return;
        }
    }

    const WaveSeriesData* active = store_.activeSeries();
    if (!active) return;
    const int totalSamples = active->samples.size();
    const int startOffset = qMax(0, totalSamples - maxVisiblePoints_);
    const int visibleCount = totalSamples - startOffset;
    const QRect plotRect = computePlotRect(rect().adjusted(0, 0, 0, -4));
    const int index = sampleIndexAtX(pos.x(), plotRect, visibleCount);
    if (index >= 0 && index < visibleCount) {
        hoveredIndex_ = index;
        update();
        emit sampleActivated(active->samples.at(startOffset + index));
    }
}

void LatencyWaveWidget::leaveEvent(QEvent*) {
    if (hoveredIndex_ != -1) {
        hoveredIndex_ = -1;
        update();
    }
}

}  // namespace gui
}  // namespace pingkk
