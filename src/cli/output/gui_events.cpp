#include "gui_events.h"

#include <cstdio>
#include <iostream>

namespace pingkk {
namespace cli {

std::string encodeEventValue(const std::string& value) {
    std::string encoded;
    encoded.reserve(value.size());
    for (std::size_t index = 0; index < value.size(); ++index) {
        const unsigned char ch = static_cast<unsigned char>(value[index]);
        if (ch == '%' || ch == ' ' || ch == '=' || ch == '\t' || ch == '\r' || ch == '\n') {
            char buffer[4];
            std::snprintf(buffer, sizeof(buffer), "%%%02X", static_cast<unsigned int>(ch));
            encoded.append(buffer);
        } else {
            encoded.push_back(static_cast<char>(ch));
        }
    }
    return encoded;
}

void emitTargetEvent(bool enabled,
                     const ResolvedTarget& target,
                     const std::string& localAddress) {
    if (!enabled) return;
    std::cout << "@@PINGKK_EVENT type=target"
              << " host=" << encodeEventValue(target.host)
              << " ip=" << encodeEventValue(target.ip)
              << " local=" << encodeEventValue(localAddress)
              << "\n";
}

void emitPingEvent(bool enabled,
                   unsigned short sequence,
                   const ResolvedTarget& target,
                   const PingResult& result) {
    if (!enabled) return;
    std::cout << "@@PINGKK_EVENT type=ping"
              << " seq=" << sequence
              << " ip=" << encodeEventValue(target.ip)
              << " ok=" << (result.reachable ? 1 : 0)
              << " rtt=" << result.elapsedMilliseconds
              << " ttl=" << result.ttl
              << " msg=" << encodeEventValue(result.reachable ? std::string() : result.error)
              << "\n";
}

void emitProbeStartEvent(bool enabled,
                         Protocol protocol,
                         const ResolvedTarget& target,
                         unsigned short port,
                         const std::string& localAddress,
                         UdpProbeKind udpKind) {
    if (!enabled) return;
    std::cout << "@@PINGKK_EVENT type=probe_start"
              << " proto=" << (protocol == Protocol::Tcp ? "tcp" : "udp")
              << " ip=" << encodeEventValue(target.ip)
              << " port=" << port
              << " local=" << encodeEventValue(localAddress)
              << " udp_kind=" << udpProbeKindCode(udpKind)
              << "\n";
}

void emitProbeEvent(bool enabled,
                    const ResolvedTarget& target,
                    unsigned short port,
                    const std::string& localAddress,
                    const ProbeResult& result) {
    if (!enabled) return;
    std::cout << "@@PINGKK_EVENT type=probe"
              << " proto=" << (result.protocol == Protocol::Tcp ? "tcp" : "udp")
              << " ip=" << encodeEventValue(target.ip)
              << " port=" << port
              << " local=" << encodeEventValue(localAddress)
              << " ok=" << (result.reachable ? 1 : 0)
              << " def=" << (result.definitive ? 1 : 0)
              << " outcome=" << probeOutcomeCode(result.outcome)
              << " stage=" << tcpHandshakeStageCode(result.handshakeStage)
              << " udp_kind=" << udpProbeKindCode(result.udpProbeKind)
              << " attempts=" << result.attempts
              << " rtt=" << result.elapsedMilliseconds
              << " msg=" << encodeEventValue(result.message)
              << "\n";
}

}  // namespace cli
}  // namespace pingkk
