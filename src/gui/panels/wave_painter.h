#ifndef PINGKK_GUI_WAVE_PAINTER_H
#define PINGKK_GUI_WAVE_PAINTER_H

#include "../output/wave_series_store.h"

#include <QFont>
#include <QPainterPath>
#include <QPointF>
#include <QRect>
#include <QVector>

class QPainter;

namespace pingkk {
namespace gui {

long niceWaveAxisMaxMs(long maxObserved);

QPainterPath buildMonotoneWavePath(const QVector<QPointF>& pts);

void paintWaveHeader(QPainter& painter,
                     const QRect& bounds,
                     const QString& seriesLabel,
                     const WaveSample& latest,
                     const WaveSeriesStats& stats,
                     bool english,
                     bool forExport,
                     const QFont& uiFont,
                     const QFont& monoFont);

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
                            const QFont& axisFont);

}  // namespace gui
}  // namespace pingkk

#endif
