#include "pingkk/core.h"
#include "pingkk/language.h"
#include "socket_utils.h"
#include "udp_payloads.h"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdint>

namespace pingkk {
namespace {

using detail::SocketRuntime;
using detail::UdpProbePacket;
using detail::buildUdpProbePacket;
using detail::closeSocket;
using detail::elapsedMillisecondsSince;
using detail::isHostUnreachableError;
using detail::isNetworkUnreachableError;
using detail::isUdpPortUnreachableError;
using detail::lastSocketError;
using detail::makeNumericAddress;
using detail::matchesUdpProbeResponse;
using detail::readableSocketError;
using detail::setNonBlocking;
using detail::udpResponseMessage;

void applyUdpError(ProbeResult& result, int error) {
    result.reachable = false;
    result.definitive = true;
    result.systemError = error;
    if (isUdpPortUnreachableError(error)) {
        result.outcome = ProbeOutcome::UdpPortUnreachable;
        result.message = pingkk::text("ICMP 端口不可达");
    } else if (isHostUnreachableError(error)) {
        result.outcome = ProbeOutcome::HostUnreachable;
        result.message = pingkk::text("目标主机不可达");
    } else if (isNetworkUnreachableError(error)) {
        result.outcome = ProbeOutcome::NetworkUnreachable;
        result.message = pingkk::text("目标网络不可达");
    } else {
        result.outcome = ProbeOutcome::Error;
        result.message = readableSocketError(error);
    }
}

bool readPendingSocketError(SocketHandle socket, int& error) {
    error = 0;
    AddressLength length = sizeof(error);
    const int status = getsockopt(
        socket,
        SOL_SOCKET,
        SO_ERROR,
#ifdef _WIN32
        reinterpret_cast<char*>(&error),
#else
        &error,
#endif
        &length);
    return status == 0 && error != 0;
}

}  // namespace

ProbeResult probeUdp(const ResolvedTarget& target,
                     unsigned short port,
                     int timeoutMilliseconds) {
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    SocketRuntime runtime;
    ProbeResult result;
    result.protocol = Protocol::Udp;
    result.definitive = false;
    result.outcome = ProbeOutcome::UdpOpenOrFiltered;

    const std::uint32_t seed = static_cast<std::uint32_t>(
        start.time_since_epoch().count() & 0xffffffffu);
    const UdpProbePacket request = buildUdpProbePacket(port, seed);
    result.udpProbeKind = request.kind;

    sockaddr_storage address;
    AddressLength addressLength = 0;
    if (!runtime.ready() || !makeNumericAddress(target, port, SOCK_DGRAM, address, addressLength)) {
        result.definitive = true;
        result.outcome = ProbeOutcome::Error;
        result.message = pingkk::text("无法创建目标地址");
        return result;
    }

    const int family = target.ip.find(':') == std::string::npos ? AF_INET : AF_INET6;
    SocketHandle socket = ::socket(family, SOCK_DGRAM, IPPROTO_UDP);
    if (socket == kInvalidSocket || !setNonBlocking(socket, true)) {
        result.definitive = true;
        result.outcome = ProbeOutcome::Error;
        result.message = pingkk::text("无法创建 UDP 探测");
        if (socket != kInvalidSocket) closeSocket(socket);
        return result;
    }

    if (::connect(socket, reinterpret_cast<sockaddr*>(&address), addressLength) != 0) {
        applyUdpError(result, lastSocketError());
        closeSocket(socket);
        result.elapsedMilliseconds = elapsedMillisecondsSince(start);
        return result;
    }

    const int maxAttempts = timeoutMilliseconds >= 400 ? 2 : 1;
    const std::chrono::steady_clock::time_point deadline =
        start + std::chrono::milliseconds(timeoutMilliseconds);

    result.attempts = 0;
    bool finished = false;
    for (int attempt = 0; attempt < maxAttempts && !finished; ++attempt) {
        ++result.attempts;
        const int sent = send(
            socket,
#ifdef _WIN32
            reinterpret_cast<const char*>(&request.payload[0]),
#else
            &request.payload[0],
#endif
            static_cast<int>(request.payload.size()),
            0);
        if (sent < 0) {
            applyUdpError(result, lastSocketError());
            finished = true;
            break;
        }

        const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
        long remainingMs = static_cast<long>(
            std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count());
        if (remainingMs <= 0) break;
        const long sliceMs = (attempt + 1 < maxAttempts)
            ? std::max(1L, remainingMs / (maxAttempts - attempt))
            : remainingMs;

        fd_set readSet;
        fd_set exceptSet;
        FD_ZERO(&readSet);
        FD_ZERO(&exceptSet);
        FD_SET(socket, &readSet);
        FD_SET(socket, &exceptSet);
        timeval timeout;
        timeout.tv_sec = static_cast<long>(sliceMs / 1000);
        timeout.tv_usec = static_cast<long>((sliceMs % 1000) * 1000);

        const int status = select(static_cast<int>(socket) + 1, &readSet, NULL, &exceptSet, &timeout);
        if (status > 0) {
            unsigned char buffer[1500];
            const int received = recv(
                socket,
#ifdef _WIN32
                reinterpret_cast<char*>(buffer),
#else
                buffer,
#endif
                static_cast<int>(sizeof(buffer)),
                0);
            if (received >= 0) {
                const bool matched = matchesUdpProbeResponse(
                    request, buffer, static_cast<std::size_t>(received));
                result.reachable = true;
                result.definitive = true;
                result.outcome = ProbeOutcome::UdpResponded;
                result.message = udpResponseMessage(request.kind, matched);
                finished = true;
            } else {
                const int recvError = lastSocketError();
                int pendingError = 0;
                if (readPendingSocketError(socket, pendingError)) {
                    applyUdpError(result, pendingError);
                    finished = true;
                } else if (!detail::isConnectInProgress(recvError)
#ifndef _WIN32
                           && recvError != EAGAIN
#endif
                ) {
                    applyUdpError(result, recvError);
                    finished = true;
                }
            }
        } else if (status < 0) {
            applyUdpError(result, lastSocketError());
            finished = true;
        } else {
            int pendingError = 0;
            if (readPendingSocketError(socket, pendingError)) {
                applyUdpError(result, pendingError);
                finished = true;
            }
        }
    }

    if (!finished) {
        result.reachable = false;
        result.definitive = false;
        result.outcome = ProbeOutcome::UdpOpenOrFiltered;
        result.message = pingkk::text("未收到响应");
    }

    closeSocket(socket);
    result.elapsedMilliseconds = elapsedMillisecondsSince(start);
    return result;
}

}  // namespace pingkk
