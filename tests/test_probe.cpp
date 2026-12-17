#include "pingkk/core.h"
#include "pingkk/language.h"
#include "probe/socket_utils.h"
#include "probe/udp_payloads.h"
#include "cli/output/gui_events.h"

#include <atomic>
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

namespace {

using pingkk::ProbeOutcome;
using pingkk::ProbeResult;
using pingkk::Protocol;
using pingkk::ResolvedTarget;
using pingkk::TcpHandshakeStage;
using pingkk::UdpProbeKind;
using pingkk::detail::SocketRuntime;
using pingkk::detail::UdpProbePacket;
using pingkk::detail::buildUdpProbePacket;
using pingkk::detail::closeSocket;
using pingkk::detail::matchesUdpProbeResponse;

int g_passed = 0;

void check(bool condition, const char* name) {
    if (!condition) {
        std::cerr << "[FAIL] " << name << "\n";
        std::exit(1);
    }
    ++g_passed;
    std::cout << "[PASS] " << name << "\n";
}

bool bindLoopbackSocket(int type, int protocol, SocketHandle& outSocket, unsigned short& outPort) {
    outSocket = ::socket(AF_INET, type, protocol);
    if (outSocket == kInvalidSocket) return false;

    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;
    if (::bind(outSocket, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        closeSocket(outSocket);
        outSocket = kInvalidSocket;
        return false;
    }
    sockaddr_in bound;
    AddressLength len = sizeof(bound);
    std::memset(&bound, 0, sizeof(bound));
    if (getsockname(outSocket, reinterpret_cast<sockaddr*>(&bound), &len) != 0) {
        closeSocket(outSocket);
        outSocket = kInvalidSocket;
        return false;
    }
    outPort = ntohs(bound.sin_port);
    return true;
}

void testUdpPayloadBuilders() {
    const UdpProbePacket dns = buildUdpProbePacket(53, 0x12345678u);
    check(dns.kind == UdpProbeKind::Dns, "port 53 selects DNS probe");
    check(dns.payload.size() == 17, "DNS root NS query has expected 17-byte length");
    std::vector<unsigned char> dnsReply = dns.payload;
    dnsReply[2] |= 0x80;  // QR=1 response bit
    check(matchesUdpProbeResponse(dns, &dnsReply[0], dnsReply.size()), "DNS response matches txid and QR");
    dnsReply[0] ^= 0xff;
    check(!matchesUdpProbeResponse(dns, &dnsReply[0], dnsReply.size()), "DNS response rejects mismatched txid");

    const UdpProbePacket ntp = buildUdpProbePacket(123, 0x42u);
    check(ntp.kind == UdpProbeKind::Ntp, "port 123 selects NTP probe");
    check(ntp.payload.size() == 48 && ntp.payload[0] == 0x23, "NTP request is 48-byte NTPv4 client packet");
    std::vector<unsigned char> ntpReply(48, 0);
    ntpReply[0] = 0x24;  // VN=4, Mode=4 Server
    check(matchesUdpProbeResponse(ntp, &ntpReply[0], ntpReply.size()), "NTP server response validates");

    const UdpProbePacket stun = buildUdpProbePacket(3478, 0xabcdef01u);
    check(stun.kind == UdpProbeKind::Stun, "port 3478 selects STUN probe");
    check(stun.payload.size() == 20, "STUN Binding Request is 20 bytes");
    std::vector<unsigned char> stunReply = stun.payload;
    stunReply[0] = 0x01;
    stunReply[1] = 0x01;  // Binding Success Response
    check(matchesUdpProbeResponse(stun, &stunReply[0], stunReply.size()), "STUN response matches cookie and txid");

    const UdpProbePacket quic = buildUdpProbePacket(443, 0x13572468u);
    check(quic.kind == UdpProbeKind::Quic, "port 443 selects QUIC probe");
    check(quic.payload.size() == 1200, "QUIC probe satisfies RFC 9000 1200-byte minimum");
    unsigned char quicReply[16] = {0x80, 0x00, 0x00, 0x00, 0x00, 0x08, 0x01};
    check(matchesUdpProbeResponse(quic, quicReply, sizeof(quicReply)), "QUIC Version Negotiation validates");

    const UdpProbePacket generic = buildUdpProbePacket(9000, 0x1u);
    check(generic.kind == UdpProbeKind::Generic, "custom port 9000 selects generic probe");
    check(!generic.payload.empty(), "generic probe payload is non-empty");
}

void testTcpLoopbackConnectedAndRefused() {
    SocketRuntime runtime;
    check(runtime.ready(), "socket runtime initializes");

    ResolvedTarget target;
    target.input = "127.0.0.1";
    target.host = "127.0.0.1";
    target.ip = "127.0.0.1";

    // 1. 监听端口 -> Connected + Established
    SocketHandle listener = kInvalidSocket;
    unsigned short openPort = 0;
    check(bindLoopbackSocket(SOCK_STREAM, IPPROTO_TCP, listener, openPort), "bind loopback TCP listener");
    check(::listen(listener, 4) == 0, "listen on loopback TCP socket");

    std::thread acceptThread([listener]() {
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(listener, &rfds);
        timeval tv;
        tv.tv_sec = 2;
        tv.tv_usec = 0;
        if (select(static_cast<int>(listener) + 1, &rfds, NULL, NULL, &tv) > 0) {
            sockaddr_in peer;
            AddressLength peerLen = sizeof(peer);
            SocketHandle client = ::accept(listener, reinterpret_cast<sockaddr*>(&peer), &peerLen);
            if (client != kInvalidSocket) closeSocket(client);
        }
    });

    const ProbeResult openRes = pingkk::probeTcp(target, openPort, 1000);
    acceptThread.join();
    closeSocket(listener);
    check(openRes.reachable, "TCP open port reports reachable");
    check(openRes.outcome == ProbeOutcome::Connected, "TCP open port outcome is Connected");
    check(openRes.handshakeStage == TcpHandshakeStage::Established, "TCP open port stage is Established");

    // 2. 已关闭端口 -> ConnectionRefused + SynRefused
    SocketHandle closedProbe = kInvalidSocket;
    unsigned short closedPort = 0;
    check(bindLoopbackSocket(SOCK_STREAM, IPPROTO_TCP, closedProbe, closedPort), "reserve loopback closed TCP port");
    closeSocket(closedProbe);

    const ProbeResult closedRes = pingkk::probeTcp(target, closedPort, 1000);
    check(!closedRes.reachable && closedRes.definitive, "TCP closed port reports definitive failure");
    check(closedRes.outcome == ProbeOutcome::ConnectionRefused, "TCP closed port outcome is ConnectionRefused");
    check(closedRes.handshakeStage == TcpHandshakeStage::SynRefused, "TCP closed port stage is SynRefused");
}

void testUdpLoopbackReplyAndSilent() {
    SocketRuntime runtime;
    check(runtime.ready(), "socket runtime initializes for UDP");

    ResolvedTarget target;
    target.input = "127.0.0.1";
    target.host = "127.0.0.1";
    target.ip = "127.0.0.1";

    // 1. 有回包的本地 UDP 服务 -> UdpResponded
    SocketHandle echoSocket = kInvalidSocket;
    unsigned short echoPort = 0;
    check(bindLoopbackSocket(SOCK_DGRAM, IPPROTO_UDP, echoSocket, echoPort), "bind loopback UDP echo socket");

    std::thread echoThread([echoSocket]() {
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(echoSocket, &rfds);
        timeval tv;
        tv.tv_sec = 2;
        tv.tv_usec = 0;
        if (select(static_cast<int>(echoSocket) + 1, &rfds, NULL, NULL, &tv) > 0) {
            char buf[512];
            sockaddr_in peer;
            AddressLength peerLen = sizeof(peer);
            const int n = recvfrom(echoSocket, buf, sizeof(buf), 0,
                                   reinterpret_cast<sockaddr*>(&peer), &peerLen);
            if (n > 0) {
                sendto(echoSocket, buf, n, 0, reinterpret_cast<sockaddr*>(&peer), peerLen);
            }
        }
    });

    const ProbeResult replyRes = pingkk::probeUdp(target, echoPort, 800);
    echoThread.join();
    closeSocket(echoSocket);
    check(replyRes.reachable && replyRes.definitive, "UDP echoing socket reports reachable");
    check(replyRes.outcome == ProbeOutcome::UdpResponded, "UDP echoing socket outcome is UdpResponded");

    // 2. 静默丢弃不回包的本地 UDP 服务 -> UdpOpenOrFiltered 且发送 2 次探测
    SocketHandle silentSocket = kInvalidSocket;
    unsigned short silentPort = 0;
    check(bindLoopbackSocket(SOCK_DGRAM, IPPROTO_UDP, silentSocket, silentPort), "bind loopback UDP silent socket");

    const ProbeResult silentRes = pingkk::probeUdp(target, silentPort, 450);
    closeSocket(silentSocket);
    check(!silentRes.reachable && !silentRes.definitive, "UDP silent port reports non-definitive");
    check(silentRes.outcome == ProbeOutcome::UdpOpenOrFiltered, "UDP silent port outcome is UdpOpenOrFiltered");
    check(silentRes.attempts == 2, "UDP probe retries once when timeout >= 400ms");
}

void testEventEncodingAndTranslations() {
    const std::string encoded = pingkk::cli::encodeEventValue("a=b c%d");
    check(encoded == "a%3Db%20c%25d", "GUI event encoder escapes '=', space, and '%'");

    pingkk::setEnglish(true);
    check(std::string(pingkk::text("开放或被过滤")) == "open|filtered", "English translation for open|filtered");
    check(std::string(pingkk::text("ICMP 端口不可达")) == "ICMP port unreachable", "English translation for ICMP port unreachable");
    check(std::string(pingkk::text("三次握手成功")) == "3-way handshake succeeded", "English translation for handshake success");
    pingkk::setEnglish(false);
}

}  // namespace

int main() {
    testUdpPayloadBuilders();
    testTcpLoopbackConnectedAndRefused();
    testUdpLoopbackReplyAndSilent();
    testEventEncodingAndTranslations();
    std::cout << "All " << g_passed << " core probe tests passed.\n";
    return 0;
}
