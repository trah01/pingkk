#ifndef PINGKK_PROBE_UDP_PAYLOADS_H
#define PINGKK_PROBE_UDP_PAYLOADS_H

#include "pingkk/probe_types.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace pingkk {
namespace detail {

struct UdpProbePacket {
    UdpProbeKind kind;
    std::vector<unsigned char> payload;
    std::vector<unsigned char> token;
};

UdpProbePacket buildUdpProbePacket(unsigned short port, std::uint32_t seed);

bool matchesUdpProbeResponse(const UdpProbePacket& request,
                             const unsigned char* data,
                             std::size_t size);

std::string udpResponseMessage(UdpProbeKind kind, bool protocolMatched);

}  // namespace detail
}  // namespace pingkk

#endif
