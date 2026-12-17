#ifndef PINGKK_GUI_LATENCY_WAVE_WIDGET_H
#define PINGKK_GUI_LATENCY_WAVE_WIDGET_H

#include "../output/wave_series_store.h"

#include <QRect>
#include <QString>
#include <QVector>
#include <QWidget>

class QPainter;

namespace pingkk {
namespace gui {

class LatencyWaveWidget : public QWidget {
    Q_OBJECT

public:
    explicit LatencyWaveWidget(QWidget* parent = 0);

    void setEnglish(bool english);
    void setMaxVisiblePoints(int count);
    void clear();
    void addSample(const WaveSample& sample);
    bool hasSamples() const { return !store_.isEmpty(); }
    QString activeSeriesKey() const { return store_.activeKey(); }
    WaveSeriesStats statsForSeries(const QString& key) const { return store_.statsFor(key); }
    int sampleCountForSeries(const QString& key) const { return store_.sampleCountFor(key); }

    void paintChart(QPainter& painter, const QRect& bounds, bool forExport) const;

signals:
    void sampleActivated(const pingkk::gui::WaveSample& sample);

protected:
    void paintEvent(QPaintEvent* event);
    void mouseMoveEvent(QMouseEvent* event);
    void mousePressEvent(QMouseEvent* event);
    void leaveEvent(QEvent* event);

private:
    struct SeriesTabHit {
        QString key;
        QRect rect;
    };

    QRect computePlotRect(const QRect& bounds) const;
    int sampleIndexAtX(int x, const QRect& plotRect, int visibleCount) const;
    QString formatHeaderSummary(const WaveSeriesData& data) const;
    QString formatHoverDetail(const WaveSample& sample) const;
    QString displaySeriesName(const QString& key, const WaveSeriesData& data) const;

    bool english_;
    int maxVisiblePoints_;
    WaveSeriesStore store_;
    int hoveredIndex_;
    mutable QVector<SeriesTabHit> seriesTabs_;
};

}  // namespace gui
}  // namespace pingkk

#endif
