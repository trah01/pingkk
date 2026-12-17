#ifndef PINGKK_GUI_TCP_HANDSHAKE_WIDGET_H
#define PINGKK_GUI_TCP_HANDSHAKE_WIDGET_H

#include "pingkk/probe_types.h"

#include <QMap>
#include <QRect>
#include <QString>
#include <QVector>
#include <QWidget>

class QPainter;
class QTimer;

namespace pingkk {
namespace gui {

struct TcpHandshakeSnapshot {
    unsigned short port;
    QString localIp;
    QString targetIp;
    bool inProgress;
    bool hasResult;
    ProbeOutcome outcome;
    TcpHandshakeStage stage;
    long rttMs;
    QString message;

    TcpHandshakeSnapshot()
        : port(0),
          inProgress(false),
          hasResult(false),
          outcome(ProbeOutcome::Error),
          stage(TcpHandshakeStage::None),
          rttMs(0) {}
};

class TcpHandshakeWidget : public QWidget {
    Q_OBJECT

public:
    explicit TcpHandshakeWidget(QWidget* parent = 0);

    void setEnglish(bool english);
    void clear();
    void setPending(unsigned short port, const QString& localIp, const QString& targetIp);
    void setResult(const TcpHandshakeSnapshot& snapshot);
    void inspectSnapshot(const TcpHandshakeSnapshot& snapshot);
    bool hasSnapshot() const { return activePort_ != 0 && snapshots_.contains(activePort_); }

    void paintDiagram(QPainter& painter, const QRect& bounds, bool forExport) const;

protected:
    void paintEvent(QPaintEvent* event);
    void mousePressEvent(QMouseEvent* event);
    void mouseMoveEvent(QMouseEvent* event);

private:
    struct PortTabHit {
        unsigned short port;
        QRect rect;
    };

    void updateAnimationState();
    QString summaryNote(const TcpHandshakeSnapshot& snapshot) const;
    QColor summaryColor(const TcpHandshakeSnapshot& snapshot) const;

    bool english_;
    QVector<unsigned short> portOrder_;
    QMap<unsigned short, TcpHandshakeSnapshot> snapshots_;
    unsigned short activePort_;
    bool userSelectedPort_;
    bool inspectingHistory_;
    TcpHandshakeSnapshot inspectedSnapshot_;
    QTimer* flowTimer_;
    qreal dashOffset_;
    mutable QVector<PortTabHit> portTabs_;
};

}  // namespace gui
}  // namespace pingkk

#endif
