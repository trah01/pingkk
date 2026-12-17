#include "probe_visual_panel.h"
#include "latency_wave_widget.h"
#include "tcp_handshake_widget.h"
#include "../window_style.h"

#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPen>
#include <QVBoxLayout>

namespace pingkk {
namespace gui {

ProbeVisualPanel::ProbeVisualPanel(QWidget* parent)
    : QFrame(parent),
      english_(false),
      functionIndex_(1),
      collapsed_(false),
      userToggled_(false),
      runActive_(false),
      pingSequence_(0),
      lastUdpKind_(UdpProbeKind::Generic),
      lastUdpPort_(0),
      waveWidget_(new LatencyWaveWidget(this)),
      topRule_(new QFrame(this)),
      handshakeWidget_(new TcpHandshakeWidget(this)),
      textStripWidget_(new QWidget(this)),
      stripLeftLabel_(new QLabel(textStripWidget_)),
      stripRightLabel_(new QLabel(textStripWidget_)),
      bottomRule_(new QFrame(this)) {
    setObjectName("visualPanel");
    setFrameShape(QFrame::NoFrame);

    topRule_->setObjectName("hairlineRule");
    topRule_->setFrameShape(QFrame::NoFrame);
    topRule_->setFixedHeight(1);

    bottomRule_->setObjectName("hairlineRule");
    bottomRule_->setFrameShape(QFrame::NoFrame);
    bottomRule_->setFixedHeight(1);

    textStripWidget_->setFixedHeight(44);
    QHBoxLayout* stripLayout = new QHBoxLayout(textStripWidget_);
    stripLayout->setContentsMargins(0, 0, 0, 0);
    stripLayout->setSpacing(12);
    stripLeftLabel_->setObjectName("udpNoteLabel");
    stripRightLabel_->setObjectName("mutedLabel");
    stripRightLabel_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    stripLayout->addWidget(stripLeftLabel_, 1);
    stripLayout->addWidget(stripRightLabel_);

    QVBoxLayout* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(waveWidget_);
    root->addSpacing(10);
    root->addWidget(topRule_);
    root->addWidget(handshakeWidget_);
    root->addWidget(textStripWidget_);
    root->addWidget(bottomRule_);

    connect(waveWidget_, &LatencyWaveWidget::sampleActivated,
            this, [this](const WaveSample& sample) {
        if (sample.isPing || sample.protocol != Protocol::Tcp) return;
        TcpHandshakeSnapshot snap;
        snap.port = sample.port;
        snap.localIp = sample.localIp.isEmpty() ? lastLocalIp_ : sample.localIp;
        snap.targetIp = sample.targetIp.isEmpty() ? lastTargetIp_ : sample.targetIp;
        snap.inProgress = false;
        snap.hasResult = true;
        snap.outcome = sample.outcome;
        snap.stage = sample.handshakeStage;
        snap.rttMs = sample.rttMs;
        snap.message = sample.message;
        handshakeWidget_->inspectSnapshot(snap);
    });

    updateProtocolStrip();
    updateVisibility();
}

void ProbeVisualPanel::setEnglish(bool english) {
    english_ = english;
    waveWidget_->setEnglish(english);
    handshakeWidget_->setEnglish(english);
    updateProtocolStrip();
}

void ProbeVisualPanel::setMode(int functionIndex) {
    functionIndex_ = functionIndex;
    updateProtocolStrip();
    updateVisibility();
}

void ProbeVisualPanel::setCollapsed(bool collapsed) {
    collapsed_ = collapsed;
    userToggled_ = true;
    updateVisibility();
}

void ProbeVisualPanel::beginRun() {
    runActive_ = true;
    if (!userToggled_) collapsed_ = false;
    updateVisibility();
}

bool ProbeVisualPanel::supportsCurrentMode() const {
    return functionIndex_ >= 0 && functionIndex_ <= 3;
}

bool ProbeVisualPanel::hasData() const {
    return waveWidget_->hasSamples() || handshakeWidget_->hasSnapshot();
}

void ProbeVisualPanel::clearData() {
    pingSequence_ = 0;
    runActive_ = false;
    lastLocalIp_.clear();
    lastTargetIp_.clear();
    lastUdpKind_ = UdpProbeKind::Generic;
    lastUdpPort_ = 0;
    lastUdpSummary_.clear();
    waveWidget_->clear();
    handshakeWidget_->clear();
    updateProtocolStrip();
    updateVisibility();
}

void ProbeVisualPanel::handleEvent(const GuiEvent& event) {
    if (event.type == GuiEventType::Target) {
        if (!event.localIp.isEmpty()) lastLocalIp_ = event.localIp;
        if (!event.ip.isEmpty()) lastTargetIp_ = event.ip;
        return;
    }

    if (event.type == GuiEventType::Ping) {
        WaveSample sample;
        sample.sequence = event.sequence > 0 ? event.sequence : ++pingSequence_;
        sample.seriesKey = QStringLiteral("Ping");
        sample.isPing = true;
        sample.reachable = event.reachable;
        sample.definitive = true;
        sample.rttMs = event.rttMs;
        sample.localIp = lastLocalIp_;
        sample.targetIp = event.ip.isEmpty() ? lastTargetIp_ : event.ip;
        sample.message = event.reachable
            ? (event.ttl >= 0 ? QString("TTL %1").arg(event.ttl) : QString())
            : event.message;
        waveWidget_->addSample(sample);
        updateProtocolStrip();
        return;
    }

    if (event.type == GuiEventType::ProbeStart) {
        if (!event.localIp.isEmpty()) lastLocalIp_ = event.localIp;
        if (!event.ip.isEmpty()) lastTargetIp_ = event.ip;
        if (event.protocol == Protocol::Tcp) {
            handshakeWidget_->setPending(event.port, lastLocalIp_, lastTargetIp_);
        } else {
            lastUdpPort_ = event.port;
            lastUdpKind_ = event.udpProbeKind;
            updateProtocolStrip();
        }
        return;
    }

    if (event.type == GuiEventType::ProbeResult) {
        if (!event.localIp.isEmpty()) lastLocalIp_ = event.localIp;
        if (!event.ip.isEmpty()) lastTargetIp_ = event.ip;
        const QString proto = event.protocol == Protocol::Tcp ? "TCP" : "UDP";

        WaveSample sample;
        sample.sequence = 0;
        sample.seriesKey = QString("%1:%2").arg(proto).arg(event.port);
        sample.isPing = false;
        sample.protocol = event.protocol;
        sample.port = event.port;
        sample.reachable = event.reachable;
        sample.definitive = event.definitive;
        sample.outcome = event.outcome;
        sample.handshakeStage = event.handshakeStage;
        sample.udpProbeKind = event.udpProbeKind;
        sample.rttMs = event.rttMs;
        sample.localIp = lastLocalIp_;
        sample.targetIp = lastTargetIp_;
        sample.message = event.message;
        waveWidget_->addSample(sample);

        if (event.protocol == Protocol::Tcp) {
            TcpHandshakeSnapshot snap;
            snap.port = event.port;
            snap.localIp = lastLocalIp_;
            snap.targetIp = lastTargetIp_;
            snap.inProgress = false;
            snap.hasResult = true;
            snap.outcome = event.outcome;
            snap.stage = event.handshakeStage;
            snap.rttMs = event.rttMs;
            snap.message = event.message;
            handshakeWidget_->setResult(snap);
        } else {
            lastUdpPort_ = event.port;
            lastUdpKind_ = event.udpProbeKind;
            lastUdpSummary_ = event.message;
            updateProtocolStrip();
        }
    }
}

int ProbeVisualPanel::preferredReportHeight() const {
    if (!hasData() || !supportsCurrentMode()) return 0;
    const bool showHandshake = (functionIndex_ == 1 || functionIndex_ == 3) &&
                               handshakeWidget_->hasSnapshot();
    return showHandshake ? 290 : 236;
}

void ProbeVisualPanel::renderForReport(QPainter& painter, const QRect& bounds) const {
    painter.save();
    painter.setPen(QPen(QColor("#dfe3ea"), 1));
    painter.setBrush(QColor("#ffffff"));
    painter.drawRoundedRect(bounds, 10, 10);

    const bool showHandshake = (functionIndex_ == 1 || functionIndex_ == 3) &&
                               handshakeWidget_->hasSnapshot();
    const QRect inner = bounds.adjusted(20, 14, -20, -12);
    if (showHandshake) {
        const int hsHeight = 46;
        const QRect waveRect(inner.left(), inner.top(),
                             inner.width(), inner.height() - hsHeight - 10);
        const int ruleY = waveRect.bottom() + 6;
        const QRect hsRect(inner.left(), ruleY + 2, inner.width(), hsHeight);
        waveWidget_->paintChart(painter, waveRect, true);
        painter.setPen(QPen(QColor("#eef0f3"), 1));
        painter.drawLine(inner.left(), ruleY, inner.right(), ruleY);
        handshakeWidget_->paintDiagram(painter, hsRect, true);
    } else {
        waveWidget_->paintChart(painter, inner, true);
    }
    painter.restore();
}

void ProbeVisualPanel::updateVisibility() {
    const bool hasContent = runActive_ || hasData() || (userToggled_ && !collapsed_);
    const bool showPanel = supportsCurrentMode() && !collapsed_ && hasContent;
    setVisible(showPanel);

    const bool showHandshake = (functionIndex_ == 1 || functionIndex_ == 3);
    handshakeWidget_->setVisible(showHandshake);
    textStripWidget_->setVisible(!showHandshake);
}

void ProbeVisualPanel::updateProtocolStrip() {
    if (functionIndex_ == 0) {
        const WaveSeriesStats st = waveWidget_->statsForSeries(QStringLiteral("Ping"));
        stripLeftLabel_->setText(
            english_ ? "ICMP Echo connectivity probe"
                     : QString::fromUtf8("ICMP Echo 连通性监测"));
        stripRightLabel_->setText(
            st.reachable > 0
                ? (english_ ? QString("Min %1 ms · Max %2 ms").arg(st.minRtt).arg(st.maxRtt)
                            : QString::fromUtf8("最小 %1 ms · 最大 %2 ms").arg(st.minRtt).arg(st.maxRtt))
                : QString());
        return;
    }

    if (functionIndex_ == 2) {
        const QString proto = lastUdpKind_ != UdpProbeKind::Generic
            ? QString::fromStdString(udpProbeKindLabel(lastUdpKind_))
            : (english_ ? "Generic" : QString::fromUtf8("通用"));
        if (lastUdpPort_ > 0) {
            stripLeftLabel_->setText(
                english_
                    ? QString("%1 probe (:%2)%3").arg(proto).arg(lastUdpPort_)
                          .arg(lastUdpSummary_.isEmpty() ? QString() : " · " + lastUdpSummary_)
                    : QString::fromUtf8("%1 报文探测 (:%2)%3").arg(proto).arg(lastUdpPort_)
                          .arg(lastUdpSummary_.isEmpty() ? QString() : QString::fromUtf8(" · ") + lastUdpSummary_));
        } else {
            stripLeftLabel_->setText(
                english_
                    ? "Auto protocol probe for 53 (DNS), 123 (NTP), 3478 (STUN), 443 (QUIC)"
                    : QString::fromUtf8("53(DNS)、123(NTP)、3478(STUN)、443(QUIC) 自动发送常规报文"));
        }
        stripRightLabel_->setText(
            lastTargetIp_.isEmpty() ? QString() : QString("%1:%2").arg(lastTargetIp_).arg(lastUdpPort_));
    }
}

}  // namespace gui
}  // namespace pingkk
