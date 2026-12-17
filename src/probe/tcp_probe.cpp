#include "pingkk/core.h"
#include "pingkk/language.h"
#include "socket_utils.h"

#include <chrono>

namespace pingkk {
namespace {

using detail::SocketRuntime;
using detail::closeSocket;
using detail::elapsedMillisecondsSince;
using detail::isConnectInProgress;
using detail::isConnectionRefusedError;
using detail::isHostUnreachableError;
using detail::isNetworkUnreachableError;
using detail::isTimedOutError;
using detail::lastSocketError;
using detail::makeNumericAddress;
using detail::readableSocketError;
using detail::setNonBlocking;

void applyTcpFailure(ProbeResult& result, int error, bool afterSynSent) {
    result.reachable = false;
    result.definitive = true;
    result.systemError = error;
    if (isConnectionRefusedError(error)) {
        result.outcome = ProbeOutcome::ConnectionRefused;
        result.handshakeStage = TcpHandshakeStage::SynRefused;
        result.message = pingkk::text("端口拒绝连接");
    } else if (isTimedOutError(error)) {
        result.outcome = ProbeOutcome::TimedOut;
        result.handshakeStage = TcpHandshakeStage::SynTimedOut;
        result.message = pingkk::text("连接超时");
    } else if (isHostUnreachableError(error)) {
        result.outcome = ProbeOutcome::HostUnreachable;
        result.handshakeStage = TcpHandshakeStage::SynFailed;
        result.message = pingkk::text("目标主机不可达");
    } else if (isNetworkUnreachableError(error)) {
        result.outcome = ProbeOutcome::NetworkUnreachable;
        result.handshakeStage = TcpHandshakeStage::SynFailed;
        result.message = pingkk::text("目标网络不可达");
    } else {
        result.outcome = ProbeOutcome::Error;
        result.handshakeStage = afterSynSent ? TcpHandshakeStage::SynFailed
                                             : TcpHandshakeStage::None;
        result.message = readableSocketError(error);
    }
}

}  // namespace

ProbeResult probeTcp(const ResolvedTarget& target,
                     unsigned short port,
                     int timeoutMilliseconds) {
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    SocketRuntime runtime;
    ProbeResult result;
    result.protocol = Protocol::Tcp;
    result.definitive = true;

    sockaddr_storage address;
    AddressLength addressLength = 0;
    if (!runtime.ready() || !makeNumericAddress(target, port, SOCK_STREAM, address, addressLength)) {
        result.message = pingkk::text("无法创建目标地址");
        return result;
    }

    const int family = target.ip.find(':') == std::string::npos ? AF_INET : AF_INET6;
    SocketHandle socket = ::socket(family, SOCK_STREAM, IPPROTO_TCP);
    if (socket == kInvalidSocket || !setNonBlocking(socket, true)) {
        result.message = pingkk::text("无法创建 TCP 连接");
        if (socket != kInvalidSocket) closeSocket(socket);
        return result;
    }

    int status = ::connect(socket, reinterpret_cast<sockaddr*>(&address), addressLength);
    if (status == 0) {
        result.reachable = true;
        result.outcome = ProbeOutcome::Connected;
        result.handshakeStage = TcpHandshakeStage::Established;
        result.message = pingkk::text("三次握手成功");
        closeSocket(socket);
        result.elapsedMilliseconds = elapsedMillisecondsSince(start);
        return result;
    }

    const int initialError = lastSocketError();
    if (!isConnectInProgress(initialError)) {
        applyTcpFailure(result, initialError, false);
        closeSocket(socket);
        result.elapsedMilliseconds = elapsedMillisecondsSince(start);
        return result;
    }

    fd_set writeSet;
    fd_set exceptSet;
    FD_ZERO(&writeSet);
    FD_ZERO(&exceptSet);
    FD_SET(socket, &writeSet);
    FD_SET(socket, &exceptSet);
    timeval timeout;
    timeout.tv_sec = timeoutMilliseconds / 1000;
    timeout.tv_usec = (timeoutMilliseconds % 1000) * 1000;

    status = select(static_cast<int>(socket) + 1, NULL, &writeSet, &exceptSet, &timeout);
    if (status > 0) {
        int pendingError = 0;
        AddressLength length = sizeof(pendingError);
        const int optionStatus = getsockopt(
            socket,
            SOL_SOCKET,
            SO_ERROR,
#ifdef _WIN32
            reinterpret_cast<char*>(&pendingError),
#else
            &pendingError,
#endif
            &length);
        if (optionStatus != 0) {
            applyTcpFailure(result, lastSocketError(), true);
        } else if (pendingError == 0 && FD_ISSET(socket, &writeSet)) {
            result.reachable = true;
            result.outcome = ProbeOutcome::Connected;
            result.handshakeStage = TcpHandshakeStage::Established;
            result.message = pingkk::text("三次握手成功");
        } else {
            applyTcpFailure(result, pendingError != 0 ? pendingError : lastSocketError(), true);
        }
    } else if (status == 0) {
        result.outcome = ProbeOutcome::TimedOut;
        result.handshakeStage = TcpHandshakeStage::SynTimedOut;
        result.message = pingkk::text("连接超时");
    } else {
        applyTcpFailure(result, lastSocketError(), true);
    }

    closeSocket(socket);
    result.elapsedMilliseconds = elapsedMillisecondsSince(start);
    return result;
}

}  // namespace pingkk
