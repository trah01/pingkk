#ifndef PINGKK_GUI_PROBE_VISUAL_PANEL_H
#define PINGKK_GUI_PROBE_VISUAL_PANEL_H

#include "../output/gui_event.h"

#include <QFrame>
#include <QString>

class QLabel;
class QPainter;
class QRect;

namespace pingkk {
namespace gui {

class LatencyWaveWidget;
class TcpHandshakeWidget;

class ProbeVisualPanel : public QFrame {
    Q_OBJECT

public:
    explicit ProbeVisualPanel(QWidget* parent = 0);

    void setEnglish(bool english);
    void setMode(int functionIndex);
    void setCollapsed(bool collapsed);
    bool isCollapsed() const { return collapsed_; }
    bool isPanelVisible() const { return !isHidden(); }
    void beginRun();
    bool supportsCurrentMode() const;
    bool hasData() const;

    void clearData();
    void handleEvent(const GuiEvent& event);

    int preferredReportHeight() const;
    void renderForReport(QPainter& painter, const QRect& bounds) const;

private:
    void updateVisibility();
    void updateProtocolStrip();

    bool english_;
    int functionIndex_;
    bool collapsed_;
    bool userToggled_;
    bool runActive_;
    int pingSequence_;
    QString lastLocalIp_;
    QString lastTargetIp_;
    UdpProbeKind lastUdpKind_;
    unsigned short lastUdpPort_;
    QString lastUdpSummary_;
    LatencyWaveWidget* waveWidget_;
    QFrame* topRule_;
    TcpHandshakeWidget* handshakeWidget_;
    QWidget* textStripWidget_;
    QLabel* stripLeftLabel_;
    QLabel* stripRightLabel_;
    QFrame* bottomRule_;
};

}  // namespace gui
}  // namespace pingkk

#endif
