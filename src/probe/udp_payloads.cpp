#include "udp_payloads.h"
#include "pingkk/language.h"

#include <cstring>

namespace pingkk {
namespace detail {
namespace {

void appendU16(std::vector<unsigned char>& buffer, unsigned short value) {
    buffer.push_back(static_cast<unsigned char>((value >> 8) & 0xff));
    buffer.push_back(static_cast<unsigned char>(value & 0xff));
}

void buildDnsQuery(UdpProbePacket& packet, std::uint32_t seed) {
    const unsigned short txId = static_cast<unsigned short>((seed ^ (seed >> 16)) & 0xffffu);
    packet.token.clear();
    appendU16(packet.token, txId);

    // 标准只读根域 NS 查询（RFC 1035），兼容递归与权威 DNS 服务器。
    appendU16(packet.payload, txId);
    appendU16(packet.payload, 0x0100);  // Standard query, RD=1
    appendU16(packet.payload, 1);       // QDCOUNT = 1
    appendU16(packet.payload, 0);       // ANCOUNT = 0
    appendU16(packet.payload, 0);       // NSCOUNT = 0
    appendU16(packet.payload, 0);       // ARCOUNT = 0
    packet.payload.push_back(0x00);     // Root label "."
    appendU16(packet.payload, 2);       // QTYPE = NS
    appendU16(packet.payload, 1);       // QCLASS = IN
}

void buildNtpRequest(UdpProbePacket& packet) {
    // 标准 48 字节 NTPv4 Client 请求（LI=0, VN=4, Mode=3 -> 0x23）。
    packet.payload.assign(48, 0x00);
    packet.payload[0] = 0x23;
}

void buildStunRequest(UdpProbePacket& packet, std::uint32_t seed) {
    // 标准 RFC 5389 20 字节 STUN Binding Request。
    packet.payload.reserve(20);
    appendU16(packet.payload, 0x0001);  // Binding Request
    appendU16(packet.payload, 0x0000);  // Message Length = 0
    // Magic Cookie: 0x2112A442
    packet.payload.push_back(0x21);
    packet.payload.push_back(0x12);
    packet.payload.push_back(0xa4);
    packet.payload.push_back(0x42);

    packet.token.resize(12);
    std::uint32_t state = seed ^ 0x504b4b31u;
    for (std::size_t index = 0; index < 12; ++index) {
        state = state * 1664525u + 1013904223u;
        const unsigned char byte = static_cast<unsigned char>((state >> 16) & 0xffu);
        packet.token[index] = byte;
        packet.payload.push_back(byte);
    }
}

void buildQuicProbe(UdpProbePacket& packet, std::uint32_t seed) {
    // RFC 9000 Section 14.1 要求触发包至少 1200 字节；使用 GREASE 版本触发 Version Negotiation。
    packet.payload.assign(1200, 0x00);
    packet.payload[0] = 0xc0;  // Long Header, Fixed Bit=1, Initial
    packet.payload[1] = 0x0a;
    packet.payload[2] = 0x0a;
    packet.payload[3] = 0x0a;
    packet.payload[4] = 0x0a;
    packet.payload[5] = 0x08;  // DCID length = 8
    std::uint32_t state = seed ^ 0x51554943u;
    for (std::size_t index = 0; index < 8; ++index) {
        state = state * 1664525u + 1013904223u;
        packet.payload[6 + index] = static_cast<unsigned char>((state >> 16) & 0xffu);
    }
    packet.payload[14] = 0x08;  // SCID length = 8
    packet.token.resize(8);
    for (std::size_t index = 0; index < 8; ++index) {
        state = state * 1664525u + 1013904223u;
        const unsigned char byte = static_cast<unsigned char>((state >> 16) & 0xffu);
        packet.payload[15 + index] = byte;
        packet.token[index] = byte;
    }
}

void buildGenericPayload(UdpProbePacket& packet) {
    static const unsigned char text[] = {'p', 'i', 'n', 'g', 'k', 'k', '\n'};
    packet.payload.assign(text, text + sizeof(text));
}

}  // namespace

UdpProbePacket buildUdpProbePacket(unsigned short port, std::uint32_t seed) {
    UdpProbePacket packet;
    packet.kind = pingkk::udpProbeKindForPort(port);
    switch (packet.kind) {
        case UdpProbeKind::Dns: buildDnsQuery(packet, seed); break;
        case UdpProbeKind::Ntp: buildNtpRequest(packet); break;
        case UdpProbeKind::Stun: buildStunRequest(packet, seed); break;
        case UdpProbeKind::Quic: buildQuicProbe(packet, seed); break;
        default: buildGenericPayload(packet); break;
    }
    return packet;
}

bool matchesUdpProbeResponse(const UdpProbePacket& request,
                             const unsigned char* data,
                             std::size_t size) {
    if (data == NULL || size == 0) return false;
    switch (request.kind) {
        case UdpProbeKind::Dns:
            return size >= 12 && request.token.size() == 2 &&
                   data[0] == request.token[0] &&
                   data[1] == request.token[1] &&
                   (data[2] & 0x80) != 0;
        case UdpProbeKind::Ntp: {
            if (size < 48) return false;
            const unsigned char mode = static_cast<unsigned char>(data[0] & 0x07);
            return mode == 4 || mode == 5;
        }
        case UdpProbeKind::Stun:
            return size >= 20 && request.token.size() == 12 &&
                   data[4] == 0x21 && data[5] == 0x12 &&
                   data[6] == 0xa4 && data[7] == 0x42 &&
                   std::memcmp(data + 8, &request.token[0], 12) == 0;
        case UdpProbeKind::Quic:
            return size >= 7 && (data[0] & 0x80) != 0;
        default:
            return true;
    }
}

std::string udpResponseMessage(UdpProbeKind kind, bool protocolMatched) {
    if (protocolMatched) {
        switch (kind) {
            case UdpProbeKind::Dns: return pingkk::text("收到 DNS 响应");
            case UdpProbeKind::Ntp: return pingkk::text("收到 NTP 响应");
            case UdpProbeKind::Stun: return pingkk::text("收到 STUN 响应");
            case UdpProbeKind::Quic: return pingkk::text("收到 QUIC 响应");
            default: break;
        }
    }
    return pingkk::text("收到目标响应");
}

}  // namespace detail

UdpProbeKind udpProbeKindForPort(unsigned short port) {
    switch (port) {
        case 53: return UdpProbeKind::Dns;
        case 123: return UdpProbeKind::Ntp;
        case 3478:
        case 19302: return UdpProbeKind::Stun;
        case 443: return UdpProbeKind::Quic;
        default: return UdpProbeKind::Generic;
    }
}

}  // namespace pingkk
