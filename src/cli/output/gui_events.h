#ifndef PINGKK_CLI_GUI_EVENTS_H
#define PINGKK_CLI_GUI_EVENTS_H

#include "pingkk/core.h"
#include "pingkk/diagnostics.h"

#include <string>

namespace pingkk {
namespace cli {

std::string encodeEventValue(const std::string& value);

void emitTargetEvent(bool enabled,
                     const ResolvedTarget& target,
                     const std::string& localAddress);

void emitPingEvent(bool enabled,
                   unsigned short sequence,
                   const ResolvedTarget& target,
                   const PingResult& result);

void emitProbeStartEvent(bool enabled,
                         Protocol protocol,
                         const ResolvedTarget& target,
                         unsigned short port,
                         const std::string& localAddress,
                         UdpProbeKind udpKind);

void emitProbeEvent(bool enabled,
                    const ResolvedTarget& target,
                    unsigned short port,
                    const std::string& localAddress,
                    const ProbeResult& result);

}  // namespace cli
}  // namespace pingkk

#endif
