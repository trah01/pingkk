#include "wave_series_store.h"

#include <cmath>

namespace pingkk {
namespace gui {

WaveSeriesStore::WaveSeriesStore(int maxStoredPoints)
    : maxStoredPoints_(maxStoredPoints),
      userSelected_(false) {}

void WaveSeriesStore::setMaxStoredPoints(int count) {
    if (count < 8) count = 8;
    maxStoredPoints_ = count;
}

void WaveSeriesStore::clear() {
    order_.clear();
    map_.clear();
    activeKey_.clear();
    userSelected_ = false;
}

void WaveSeriesStore::addSample(const WaveSample& sample) {
    const QString key = sample.seriesKey.isEmpty() ? QStringLiteral("Ping") : sample.seriesKey;
    if (!map_.contains(key)) {
        order_.push_back(key);
        map_.insert(key, WaveSeriesData());
    }
    WaveSeriesData& data = map_[key];
    ++data.total;
    if (sample.reachable) {
        ++data.reachable;
        data.latestRtt = sample.rttMs;
        data.hasLatestRtt = true;
        if (data.reachable == 1) {
            data.minRtt = sample.rttMs;
            data.maxRtt = sample.rttMs;
        } else {
            data.minRtt = qMin(data.minRtt, sample.rttMs);
            data.maxRtt = qMax(data.maxRtt, sample.rttMs);
        }
        const double rtt = static_cast<double>(sample.rttMs);
        data.sumRtt += rtt;
        data.sumSqRtt += rtt * rtt;
    } else if (!sample.definitive) {
        ++data.unknown;
    } else {
        ++data.unreachable;
    }

    WaveSample stored = sample;
    if (stored.sequence <= 0) stored.sequence = data.total;
    data.samples.push_back(stored);
    if (data.samples.size() > maxStoredPoints_) {
        data.samples.remove(0, data.samples.size() - maxStoredPoints_);
    }

    if (activeKey_.isEmpty() || !userSelected_) {
        activeKey_ = key;
    }
}

void WaveSeriesStore::selectKey(const QString& key) {
    if (!map_.contains(key)) return;
    activeKey_ = key;
    userSelected_ = true;
}

const WaveSeriesData* WaveSeriesStore::activeSeries() const {
    const QMap<QString, WaveSeriesData>::const_iterator it = map_.constFind(activeKey_);
    return it == map_.constEnd() ? nullptr : &it.value();
}

WaveSeriesStats WaveSeriesStore::statsFor(const QString& key) const {
    WaveSeriesStats stats;
    if (!map_.contains(key)) return stats;
    const WaveSeriesData& data = map_.value(key);
    stats.total = data.total;
    stats.reachable = data.reachable;
    stats.unreachable = data.unreachable;
    stats.unknown = data.unknown;
    stats.latestRtt = data.latestRtt;
    stats.hasLatestRtt = data.hasLatestRtt;
    stats.minRtt = data.minRtt;
    stats.maxRtt = data.maxRtt;
    if (data.reachable > 0) {
        stats.avgRtt = data.sumRtt / data.reachable;
        const double variance = qMax(0.0, (data.sumSqRtt / data.reachable) -
                                              (stats.avgRtt * stats.avgRtt));
        stats.jitterRtt = std::sqrt(variance);
    }
    return stats;
}

int WaveSeriesStore::sampleCountFor(const QString& key) const {
    return map_.contains(key) ? map_.value(key).samples.size() : 0;
}

}  // namespace gui
}  // namespace pingkk
