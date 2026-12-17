#ifndef PINGKK_GUI_WAVE_SERIES_STORE_H
#define PINGKK_GUI_WAVE_SERIES_STORE_H

#include "pingkk/probe_types.h"

#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>

namespace pingkk {
namespace gui {

struct WaveSample {
    int sequence;
    QString seriesKey;
    bool isPing;
    Protocol protocol;
    unsigned short port;
    bool reachable;
    bool definitive;
    ProbeOutcome outcome;
    TcpHandshakeStage handshakeStage;
    UdpProbeKind udpProbeKind;
    long rttMs;
    QString localIp;
    QString targetIp;
    QString message;

    WaveSample()
        : sequence(0),
          isPing(false),
          protocol(Protocol::Tcp),
          port(0),
          reachable(false),
          definitive(true),
          outcome(ProbeOutcome::Error),
          handshakeStage(TcpHandshakeStage::None),
          udpProbeKind(UdpProbeKind::Generic),
          rttMs(0) {}
};

struct WaveSeriesStats {
    int total;
    int reachable;
    int unreachable;
    int unknown;
    long latestRtt;
    bool hasLatestRtt;
    long minRtt;
    long maxRtt;
    double avgRtt;
    double jitterRtt;

    WaveSeriesStats()
        : total(0),
          reachable(0),
          unreachable(0),
          unknown(0),
          latestRtt(0),
          hasLatestRtt(false),
          minRtt(0),
          maxRtt(0),
          avgRtt(0.0),
          jitterRtt(0.0) {}
};

struct WaveSeriesData {
    QVector<WaveSample> samples;
    int total;
    int reachable;
    int unreachable;
    int unknown;
    long latestRtt;
    bool hasLatestRtt;
    long minRtt;
    long maxRtt;
    double sumRtt;
    double sumSqRtt;

    WaveSeriesData()
        : total(0),
          reachable(0),
          unreachable(0),
          unknown(0),
          latestRtt(0),
          hasLatestRtt(false),
          minRtt(0),
          maxRtt(0),
          sumRtt(0.0),
          sumSqRtt(0.0) {}
};

class WaveSeriesStore {
public:
    explicit WaveSeriesStore(int maxStoredPoints = 240);

    void setMaxStoredPoints(int count);
    void clear();
    void addSample(const WaveSample& sample);

    bool isEmpty() const { return order_.isEmpty(); }
    const QStringList& order() const { return order_; }
    QString activeKey() const { return activeKey_; }
    void selectKey(const QString& key);
    bool contains(const QString& key) const { return map_.contains(key); }
    const WaveSeriesData* activeSeries() const;
    WaveSeriesStats statsFor(const QString& key) const;
    int sampleCountFor(const QString& key) const;

private:
    int maxStoredPoints_;
    QStringList order_;
    QMap<QString, WaveSeriesData> map_;
    QString activeKey_;
    bool userSelected_;
};

}  // namespace gui
}  // namespace pingkk

#endif
