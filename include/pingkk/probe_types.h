#ifndef PINGKK_PROBE_TYPES_H
#define PINGKK_PROBE_TYPES_H

#include <string>

namespace pingkk {

enum class Protocol {
    Tcp,
    Udp
};

enum class ProbeOutcome {
    Connected,
    ConnectionRefused,
    TimedOut,
    HostUnreachable,
    NetworkUnreachable,
    UdpResponded,
    UdpPortUnreachable,
    UdpOpenOrFiltered,
    Error
};

enum class TcpHandshakeStage {
    None,
    SynFailed,
    SynTimedOut,
    SynRefused,
    Established
};

enum class UdpProbeKind {
    Generic,
    Dns,
    Ntp,
    Stun,
    Quic
};

struct ProbeResult {
    Protocol protocol;
    bool reachable;
    bool definitive;
    long elapsedMilliseconds;
    std::string message;
    ProbeOutcome outcome;
    TcpHandshakeStage handshakeStage;
    UdpProbeKind udpProbeKind;
    int attempts;
    int systemError;

    ProbeResult()
        : protocol(Protocol::Tcp),
          reachable(false),
          definitive(true),
          elapsedMilliseconds(0),
          outcome(ProbeOutcome::Error),
          handshakeStage(TcpHandshakeStage::None),
          udpProbeKind(UdpProbeKind::Generic),
          attempts(1),
          systemError(0) {}
};

std::string protocolName(Protocol protocol);
std::string probeOutcomeCode(ProbeOutcome outcome);
std::string tcpHandshakeStageCode(TcpHandshakeStage stage);
std::string udpProbeKindCode(UdpProbeKind kind);
std::string udpProbeKindLabel(UdpProbeKind kind);
UdpProbeKind udpProbeKindForPort(unsigned short port);

}  // namespace pingkk

#endif
