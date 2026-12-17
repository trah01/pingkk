#include "wave_painter.h"
#include "../window_style.h"

#include <QFontMetrics>
#include <QLinearGradient>
#include <QPainter>
#include <QPen>
#include <cmath>

namespace pingkk {
namespace gui {
namespace {

struct MetricPair {
    QString label;
    QString value;
    QColor color;
};

QString formatHoverTooltip(const WaveSample& sample, bool english) {
    if (sample.reachable) {
        return QString("#%1 · %2 ms").arg(sample.sequence).arg(sample.rttMs);
    }
    const QString status = !sample.definitive
        ? (english ? "Open|Filtered" : QString::fromUtf8("开放或被过滤"))
        : (sample.message.isEmpty()
               ? (english ? "Timed out" : QString::fromUtf8("连接超时"))
               : sample.message);
    return QString("#%1 · %2").arg(sample.sequence).arg(status);
}

QString subtitleStatus(const WaveSample& latest, bool english) {
    if (latest.isPing) {
        return latest.reachable
            ? (english ? "ICMP reachable" : QString::fromUtf8("ICMP 可达"))
            : (english ? "ICMP timeout" : QString::fromUtf8("ICMP 超时"));
    }
    if (latest.protocol == Protocol::Tcp) {
        if (latest.reachable) return english ? "TCP connected" : QString::fromUtf8("TCP 连通");
        if (latest.handshakeStage == TcpHandshakeStage::SynRefused) {
            return english ? "TCP refused (RST)" : QString::fromUtf8("TCP 拒绝 (RST)");
        }
        return english ? "TCP timed out" : QString::fromUtf8("TCP 超时");
    }
    if (latest.reachable) return english ? "UDP reply received" : QString::fromUtf8("UDP 连通");
    if (!latest.definitive) return english ? "UDP open|filtered" : QString::fromUtf8("UDP 开放或被过滤");
    return english ? "UDP closed" : QString::fromUtf8("UDP 未开放");
}

}  // namespace

long niceWaveAxisMaxMs(long maxObserved) {
    const long target = qMax(10L, static_cast<long>(std::ceil(maxObserved * 1.2)));
    if (target <= 20) return 20;
    if (target <= 40) return 40;
    if (target <= 60) return 60;
    if (target <= 80) return 80;
    if (target <= 100) return 100;
    const long step = target <= 400 ? 20 : (target <= 1500 ? 100 : 500);
    return ((target + step - 1) / step) * step;
}

QPainterPath buildMonotoneWavePath(const QVector<QPointF>& pts) {
    QPainterPath path;
    const int n = pts.size();
    if (n == 0) return path;
    path.moveTo(pts.at(0));
    if (n == 1) return path;
    if (n == 2) {
        path.lineTo(pts.at(1));
        return path;
    }

    QVector<qreal> dx(n - 1);
    QVector<qreal> m(n - 1);
    for (int i = 0; i < n - 1; ++i) {
        dx[i] = pts.at(i + 1).x() - pts.at(i).x();
        const qreal dy = pts.at(i + 1).y() - pts.at(i).y();
        m[i] = dx[i] > 1e-6 ? (dy / dx[i]) : 0.0;
    }
    QVector<qreal> c1(n);
    c1[0] = m[0];
    for (int i = 1; i < n - 1; ++i) {
        if (m[i - 1] * m[i] <= 0.0) {
            c1[i] = 0.0;
        } else {
            const qreal denom =
                ((2.0 * dx[i] + dx[i - 1]) / m[i - 1]) +
                ((dx[i] + 2.0 * dx[i - 1]) / m[i]);
            c1[i] = std::fabs(denom) > 1e-9 ? (3.0 * (dx[i - 1] + dx[i]) / denom) : 0.0;
        }
    }
    c1[n - 1] = m[n - 2];

    for (int i = 0; i < n - 1; ++i) {
        const qreal step = dx[i] / 3.0;
        const QPointF cp1(pts.at(i).x() + step, pts.at(i).y() + c1[i] * step);
        const QPointF cp2(pts.at(i + 1).x() - step, pts.at(i + 1).y() - c1[i + 1] * step);
        path.cubicTo(cp1, cp2, pts.at(i + 1));
    }
    return path;
}

void paintWaveHeader(QPainter& painter,
                     const QRect& bounds,
                     const QString& seriesLabel,
                     const WaveSample& latest,
                     const WaveSeriesStats& stats,
                     bool english,
                     bool forExport,
                     const QFont& uiFont,
                     const QFont& monoFont) {
    const ThemePalette& pal = forExport ? paletteForTheme(AppTheme::Light) : currentPalette();
    const QColor ink1(pal.ink1);
    const QColor ink2(pal.ink2);
    const QColor ink3(pal.ink3);
    const QColor err(pal.err);

    // 1. Primary hero readout (top-left)
    const int heroTop = bounds.top();
    if (latest.reachable) {
        QFont numFont = uiFont;
        numFont.setPixelSize(forExport ? 36 : 36);
        numFont.setWeight(QFont::Medium);
        painter.setFont(numFont);
        painter.setPen(ink1);
        const QString numText = QString::number(latest.rttMs);
        const int numW = QFontMetrics(numFont).boundingRect(numText).width() + 4;
        painter.drawText(QRect(bounds.left(), heroTop, numW, 40),
                         Qt::AlignLeft | Qt::AlignBottom, numText);

        QFont unitFont = uiFont;
        unitFont.setPixelSize(14);
        painter.setFont(unitFont);
        painter.setPen(ink3);
        painter.drawText(QRect(bounds.left() + numW + 4, heroTop + 18, 32, 20),
                         Qt::AlignLeft | Qt::AlignBottom, "ms");
    } else {
        QFont stateFont = uiFont;
        stateFont.setPixelSize(24);
        stateFont.setWeight(QFont::Medium);
        painter.setFont(stateFont);
        const bool isUnknown = !latest.definitive;
        painter.setPen(isUnknown ? ink1 : err);
        const QString stateText = isUnknown
            ? (english ? "Open | Filtered" : QString::fromUtf8("开放或被过滤"))
            : (english ? "Timed out" : QString::fromUtf8("连接超时"));
        painter.drawText(QRect(bounds.left(), heroTop + 6, 220, 34),
                         Qt::AlignLeft | Qt::AlignVCenter, stateText);
    }

    // 2. Quiet target + status + sample-count subtitle line
    QString endpoint = latest.targetIp;
    if (!latest.isPing && latest.port > 0) {
        endpoint = endpoint.isEmpty() ? QString(":%1").arg(latest.port)
                                      : QString("%1:%2").arg(endpoint).arg(latest.port);
    }
    if (endpoint.isEmpty()) endpoint = seriesLabel;

    const QString countText = english
        ? QString("%1 samples").arg(stats.total)
        : QString::fromUtf8("已采样 %1 次").arg(stats.total);
    const QString subLine = QString("%1  /  %2  /  %3")
        .arg(endpoint, subtitleStatus(latest, english), countText);

    QFont subFont = uiFont;
    subFont.setPixelSize(12);
    painter.setFont(subFont);
    painter.setPen(ink2);
    painter.drawText(QRect(bounds.left(), heroTop + 44, qMax(180, bounds.width() - 230), 18),
                     Qt::AlignLeft | Qt::AlignVCenter,
                     QFontMetrics(subFont).elidedText(subLine, Qt::ElideRight,
                                                      qMax(180, bounds.width() - 230)));

    // 3. Right-aligned calm baseline metrics (monochrome ink; red ONLY on loss/closed)
    const bool isUdp = !latest.isPing && latest.protocol == Protocol::Udp;
    QVector<MetricPair> pairs;
    if (isUdp) {
        pairs.push_back({english ? "Avg" : QString::fromUtf8("平均"),
                         stats.reachable ? QString("%1 ms").arg(stats.avgRtt, 0, 'f', 1)
                                         : QStringLiteral("--"),
                         ink1});
        pairs.push_back({english ? "Open" : QString::fromUtf8("连通"),
                         QString::number(stats.reachable), ink1});
        pairs.push_back({english ? "Open|Filt" : QString::fromUtf8("开放/过滤"),
                         QString::number(stats.unknown), ink1});
        if (bounds.width() >= 520) {
            pairs.push_back({english ? "Closed" : QString::fromUtf8("未开放"),
                             QString::number(stats.unreachable),
                             stats.unreachable > 0 ? err : ink1});
        }
    } else {
        const double lossRate = stats.total > 0
            ? (100.0 * (stats.total - stats.reachable) / stats.total) : 0.0;
        pairs.push_back({english ? "Avg" : QString::fromUtf8("平均"),
                         stats.reachable ? QString("%1 ms").arg(stats.avgRtt, 0, 'f', 1)
                                         : QStringLiteral("--"),
                         ink1});
        pairs.push_back({english ? "Jitter" : QString::fromUtf8("抖动"),
                         stats.reachable ? QString("%1 ms").arg(stats.jitterRtt, 0, 'f', 1)
                                         : QStringLiteral("--"),
                         ink1});
        pairs.push_back({english ? "Loss" : QString::fromUtf8("丢包"),
                         QString("%1%").arg(lossRate, 0, 'f',
                                            (lossRate > 0.0 && lossRate < 100.0) ? 1 : 0),
                         lossRate > 0.0 ? err : ink1});
    }

    QFont keyFont = uiFont;
    keyFont.setPixelSize(11);
    QFont valFont = uiFont;
    valFont.setPixelSize(15);
    valFont.setWeight(QFont::Medium);
    (void)monoFont;

    int rightCursor = bounds.right();
    for (int idx = pairs.size() - 1; idx >= 0; --idx) {
        const MetricPair& mp = pairs.at(idx);
        const int kw = QFontMetrics(keyFont).boundingRect(mp.label).width();
        const int vw = QFontMetrics(valFont).boundingRect(mp.value).width();
        const int colW = qMax(kw, vw) + 6;
        if (rightCursor - colW < bounds.left() + 180) break;

        painter.setFont(keyFont);
        painter.setPen(ink3);
        painter.drawText(QRect(rightCursor - colW, heroTop + 20, colW, 16),
                         Qt::AlignRight | Qt::AlignVCenter, mp.label);
        painter.setFont(valFont);
        painter.setPen(mp.color);
        painter.drawText(QRect(rightCursor - colW, heroTop + 38, colW, 22),
                         Qt::AlignRight | Qt::AlignVCenter, mp.value);
        rightCursor -= colW + 26;
    }
}

void paintWaveCurveAndTrack(QPainter& painter,
                            const QRect& plotRect,
                            const QVector<WaveSample>& samples,
                            int startOffset,
                            int visibleCount,
                            long yMax,
                            int hoveredIndex,
                            bool english,
                            bool forExport,
                            const QFont& uiFont,
                            const QFont& axisFont) {
    const ThemePalette& pal = forExport ? paletteForTheme(AppTheme::Light) : currentPalette();
    const QColor bg(pal.bg);
    const QColor line(pal.line);
    const QColor lineStrong(pal.lineStrong);
    const QColor ink1(pal.ink1);
    const QColor ink3(pal.ink3);
    const QColor accent(pal.accent);
    const QColor err(pal.err);
    const QColor warn(pal.warn);

    // 1. Two ultra-faint horizontal hairlines + quiet right scale
    painter.setFont(axisFont);
    for (int step = 0; step <= 2; ++step) {
        const int y = plotRect.top() + (plotRect.height() * step) / 2;
        if (step < 2) {
            painter.setPen(QPen(line, 1.0));
            painter.drawLine(plotRect.left(), y, plotRect.right(), y);
        }
        const long tickValue = yMax * (2 - step) / 2;
        painter.setPen(ink3);
        painter.drawText(QRect(plotRect.right() + 6, y - 7, 42, 14),
                         Qt::AlignRight | Qt::AlignVCenter,
                         QString("%1 ms").arg(tickValue));
    }

    const auto xForIndex = [&](int index) -> qreal {
        if (visibleCount <= 1) return plotRect.right() - 2.0;
        return plotRect.left() +
               (static_cast<qreal>(index) / (visibleCount - 1)) * plotRect.width();
    };
    const auto yForRtt = [&](long rttMs) -> qreal {
        const qreal clamped = qBound<qreal>(0.0, static_cast<qreal>(rttMs), static_cast<qreal>(yMax));
        return plotRect.bottom() - (clamped / yMax) * plotRect.height();
    };

    // 2. Collect reachable segments so gaps draw subtle dashed bridges
    QVector<QVector<QPointF>> segments;
    QVector<QPointF> current;
    for (int index = 0; index < visibleCount; ++index) {
        const WaveSample& item = samples.at(startOffset + index);
        if (item.reachable) {
            current.push_back(QPointF(xForIndex(index), yForRtt(item.rttMs)));
        } else if (!current.isEmpty()) {
            segments.push_back(current);
            current.clear();
        }
    }
    if (!current.isEmpty()) segments.push_back(current);

    // Dashed muted bridges across timeout gaps
    for (int s = 0; s + 1 < segments.size(); ++s) {
        const QPointF a = segments.at(s).last();
        const QPointF b = segments.at(s + 1).first();
        QPen bridgePen(lineStrong, 1.0);
        bridgePen.setDashPattern(QVector<qreal>() << 3.0 << 4.0);
        painter.setPen(bridgePen);
        painter.drawLine(a, b);
    }

    // Area mist + smooth monotone spline
    QColor mistTop = accent;
    mistTop.setAlpha(22);
    QColor mistBottom = accent;
    mistBottom.setAlpha(0);
    QLinearGradient fillGrad(0, plotRect.top(), 0, plotRect.bottom());
    fillGrad.setColorAt(0.0, mistTop);
    fillGrad.setColorAt(1.0, mistBottom);

    for (int s = 0; s < segments.size(); ++s) {
        const QVector<QPointF>& seg = segments.at(s);
        if (seg.size() >= 2) {
            const QPainterPath curve = buildMonotoneWavePath(seg);
            QPainterPath area = curve;
            area.lineTo(seg.last().x(), plotRect.bottom());
            area.lineTo(seg.first().x(), plotRect.bottom());
            area.closeSubpath();
            painter.setPen(Qt::NoPen);
            painter.setBrush(fillGrad);
            painter.drawPath(area);

            painter.setBrush(Qt::NoBrush);
            QPen curvePen(accent, 1.75);
            curvePen.setCapStyle(Qt::RoundCap);
            curvePen.setJoinStyle(Qt::RoundJoin);
            painter.setPen(curvePen);
            painter.drawPath(curve);
        } else if (seg.size() == 1) {
            painter.setPen(QPen(bg, 2.0));
            painter.setBrush(accent);
            painter.drawEllipse(seg.first(), 3.2, 3.2);
        }
    }

    // Crisp leading-edge dot
    if (!segments.isEmpty() && !segments.last().isEmpty()) {
        const QPointF lastPt = segments.last().last();
        painter.setPen(QPen(bg, 2.0));
        painter.setBrush(accent);
        painter.drawEllipse(lastPt, 3.4, 3.4);
    }

    // 3. Bottom whisper-thin status track (quiet baseline + subtle mark ONLY on loss)
    const qreal trackY = plotRect.bottom() + 14.0;
    QPen trackPen(line, 2.0);
    trackPen.setCapStyle(Qt::RoundCap);
    painter.setPen(trackPen);
    painter.drawLine(QPointF(plotRect.left(), trackY), QPointF(plotRect.right(), trackY));

    const qreal segHalf = qBound<qreal>(
        3.0, static_cast<qreal>(plotRect.width()) / qMax(14.0, visibleCount * 2.5), 6.0);
    for (int index = 0; index < visibleCount; ++index) {
        const WaveSample& item = samples.at(startOffset + index);
        if (item.reachable) continue;
        const qreal x = xForIndex(index);
        const qreal x1 = qMax<qreal>(plotRect.left(), x - segHalf);
        const qreal x2 = qMin<qreal>(plotRect.right(), x + segHalf);
        QPen markPen(!item.definitive ? warn : err, 2.6);
        markPen.setCapStyle(Qt::RoundCap);
        painter.setPen(markPen);
        painter.drawLine(QPointF(x1, trackY), QPointF(x2, trackY));
    }

    // 4. Interactive hover guide + crisp floating monochrome pill tooltip
    if (!forExport && hoveredIndex >= 0 && hoveredIndex < visibleCount) {
        const WaveSample& hovered = samples.at(startOffset + hoveredIndex);
        const qreal hx = xForIndex(hoveredIndex);
        painter.setPen(QPen(lineStrong, 1.0));
        painter.drawLine(QPointF(hx, plotRect.top()), QPointF(hx, plotRect.bottom()));
        if (hovered.reachable) {
            painter.setPen(QPen(bg, 2.0));
            painter.setBrush(accent);
            painter.drawEllipse(QPointF(hx, yForRtt(hovered.rttMs)), 3.6, 3.6);
        }

        const QString tipText = formatHoverTooltip(hovered, english);
        QFont tipFont = axisFont;
        tipFont.setPixelSize(11);
        const int tipW = QFontMetrics(tipFont).boundingRect(tipText).width() + 16;
        const int tipH = 22;
        const qreal tipX = qBound<qreal>(plotRect.left(), hx - tipW / 2.0,
                                         plotRect.right() - tipW);
        const QRectF tipRect(tipX, plotRect.top() - 4.0, tipW, tipH);
        painter.setPen(Qt::NoPen);
        painter.setBrush(ink1);
        painter.drawRoundedRect(tipRect, 5.0, 5.0);
        painter.setFont(tipFont);
        painter.setPen(bg);
        painter.drawText(tipRect, Qt::AlignCenter, tipText);
    }
    (void)uiFont;
}

}  // namespace gui
}  // namespace pingkk
