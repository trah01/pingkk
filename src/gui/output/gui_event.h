#ifndef PINGKK_GUI_EVENT_H
#define PINGKK_GUI_EVENT_H

#include "pingkk/probe_types.h"

#include <QString>

namespace pingkk {
namespace gui {

enum class GuiEventType {
    None,
    Target,
    Ping,
    ProbeStart,
    ProbeResult
};

struct GuiEvent {
    GuiEventType type;
    QString host;
    QString ip;
    QString localIp;
    Protocol protocol;
    unsigned short port;
    int sequence;
    bool reachable;
    bool definitive;
    ProbeOutcome outcome;
    TcpHandshakeStage handshakeStage;
    UdpProbeKind udpProbeKind;
    int attempts;
    long rttMs;
    int ttl;
    QString message;

    GuiEvent()
        : type(GuiEventType::None),
          protocol(Protocol::Tcp),
          port(0),
          sequence(0),
          reachable(false),
          definitive(true),
          outcome(ProbeOutcome::Error),
          handshakeStage(TcpHandshakeStage::None),
          udpProbeKind(UdpProbeKind::Generic),
          attempts(1),
          rttMs(0),
          ttl(-1) {}
};

QString decodeEventValue(const QString& encoded);
bool parseGuiEventLine(const QString& rawLine, GuiEvent& event);

}  // namespace gui
}  // namespace pingkk

#endif
