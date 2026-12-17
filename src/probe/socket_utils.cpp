#include "socket_utils.h"
#include "pingkk/language.h"

#include <cerrno>
#include <cstring>
#include <sstream>

namespace pingkk {

std::string protocolName(Protocol protocol) {
    return protocol == Protocol::Tcp ? "TCP" : "UDP";
}

std::string probeOutcomeCode(ProbeOutcome outcome) {
    switch (outcome) {
        case ProbeOutcome::Connected: return "connected";
        case ProbeOutcome::ConnectionRefused: return "refused";
        case ProbeOutcome::TimedOut: return "timeout";
        case ProbeOutcome::HostUnreachable: return "host_unreachable";
        case ProbeOutcome::NetworkUnreachable: return "net_unreachable";
        case ProbeOutcome::UdpResponded: return "udp_responded";
        case ProbeOutcome::UdpPortUnreachable: return "udp_port_unreachable";
        case ProbeOutcome::UdpOpenOrFiltered: return "udp_open_filtered";
        default: return "error";
    }
}

std::string tcpHandshakeStageCode(TcpHandshakeStage stage) {
    switch (stage) {
        case TcpHandshakeStage::SynFailed: return "syn_failed";
        case TcpHandshakeStage::SynTimedOut: return "syn_timeout";
        case TcpHandshakeStage::SynRefused: return "syn_refused";
        case TcpHandshakeStage::Established: return "established";
        default: return "none";
    }
}

std::string udpProbeKindCode(UdpProbeKind kind) {
    switch (kind) {
        case UdpProbeKind::Dns: return "dns";
        case UdpProbeKind::Ntp: return "ntp";
        case UdpProbeKind::Stun: return "stun";
        case UdpProbeKind::Quic: return "quic";
        default: return "generic";
    }
}

std::string udpProbeKindLabel(UdpProbeKind kind) {
    switch (kind) {
        case UdpProbeKind::Dns: return "DNS";
        case UdpProbeKind::Ntp: return "NTP";
        case UdpProbeKind::Stun: return "STUN";
        case UdpProbeKind::Quic: return "QUIC";
        default: return text("通用");
    }
}

namespace detail {

SocketRuntime::SocketRuntime() : ready_(true) {
#ifdef _WIN32
    WSADATA data;
    ready_ = WSAStartup(MAKEWORD(2, 2), &data) == 0;
#endif
}

SocketRuntime::~SocketRuntime() {
#ifdef _WIN32
    if (ready_) WSACleanup();
#endif
}

void closeSocket(SocketHandle socket) {
#ifdef _WIN32
    closesocket(socket);
#else
    close(socket);
#endif
}

bool setNonBlocking(SocketHandle socket, bool enabled) {
#ifdef _WIN32
    u_long mode = enabled ? 1 : 0;
    return ioctlsocket(socket, FIONBIO, &mode) == 0;
#else
    const int flags = fcntl(socket, F_GETFL, 0);
    return flags >= 0 &&
           fcntl(socket, F_SETFL,
                 enabled ? (flags | O_NONBLOCK) : (flags & ~O_NONBLOCK)) == 0;
#endif
}

int lastSocketError() {
#ifdef _WIN32
    return WSAGetLastError();
#else
    return errno;
#endif
}

bool isConnectInProgress(int error) {
#ifdef _WIN32
    return error == WSAEWOULDBLOCK || error == WSAEINPROGRESS;
#else
    return error == EINPROGRESS || error == EWOULDBLOCK;
#endif
}

bool isConnectionRefusedError(int error) {
#ifdef _WIN32
    return error == WSAECONNREFUSED;
#else
    return error == ECONNREFUSED;
#endif
}

bool isUdpPortUnreachableError(int error) {
#ifdef _WIN32
    return error == WSAECONNRESET || error == WSAECONNREFUSED;
#else
    return error == ECONNREFUSED;
#endif
}

bool isHostUnreachableError(int error) {
#ifdef _WIN32
    return error == WSAEHOSTUNREACH || error == WSAEHOSTDOWN;
#else
    return error == EHOSTUNREACH
#ifdef EHOSTDOWN
           || error == EHOSTDOWN
#endif
        ;
#endif
}

bool isNetworkUnreachableError(int error) {
#ifdef _WIN32
    return error == WSAENETUNREACH || error == WSAENETDOWN;
#else
    return error == ENETUNREACH
#ifdef ENETDOWN
           || error == ENETDOWN
#endif
        ;
#endif
}

bool isTimedOutError(int error) {
#ifdef _WIN32
    return error == WSAETIMEDOUT;
#else
    return error == ETIMEDOUT;
#endif
}

std::string readableSocketError(int error) {
    if (isConnectionRefusedError(error)) return pingkk::text("端口拒绝连接");
    if (isTimedOutError(error)) return pingkk::text("连接超时");
    if (isHostUnreachableError(error)) return pingkk::text("目标主机不可达");
    if (isNetworkUnreachableError(error)) return pingkk::text("目标网络不可达");
#ifdef _WIN32
    if (error == WSAECONNRESET) return pingkk::text("连接被对端重置");
    if (error == WSAEACCES) return pingkk::text("系统或防火墙拒绝访问");
    if (error == WSAEMSGSIZE) return pingkk::text("数据包超过路径 MTU");
    std::ostringstream stream;
    stream << pingkk::text("系统错误 ") << error;
    return stream.str();
#else
    if (error == ECONNRESET) return pingkk::text("连接被对端重置");
    if (error == EACCES || error == EPERM) return pingkk::text("系统或防火墙拒绝访问");
    if (error == EMSGSIZE) return pingkk::text("数据包超过路径 MTU");
    return std::strerror(error);
#endif
}

bool makeNumericAddress(const ResolvedTarget& target,
                        unsigned short port,
                        int socketType,
                        sockaddr_storage& storage,
                        AddressLength& length) {
    std::memset(&storage, 0, sizeof(storage));
    std::ostringstream service;
    service << port;
    addrinfo hints;
    std::memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = socketType;
    hints.ai_flags = AI_NUMERICHOST | AI_NUMERICSERV;
    addrinfo* result = NULL;
    if (getaddrinfo(target.ip.c_str(), service.str().c_str(), &hints, &result) != 0 ||
        result == NULL || result->ai_addrlen > sizeof(storage)) {
        if (result != NULL) freeaddrinfo(result);
        return false;
    }
    std::memcpy(&storage, result->ai_addr, result->ai_addrlen);
    length = static_cast<AddressLength>(result->ai_addrlen);
    freeaddrinfo(result);
    return true;
}

long elapsedMillisecondsSince(const std::chrono::steady_clock::time_point& start) {
    return static_cast<long>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                 std::chrono::steady_clock::now() - start)
                                 .count());
}

}  // namespace detail
}  // namespace pingkk
