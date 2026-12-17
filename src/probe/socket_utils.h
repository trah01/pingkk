#ifndef PINGKK_PROBE_SOCKET_UTILS_H
#define PINGKK_PROBE_SOCKET_UTILS_H

#include "pingkk/core.h"

#include <chrono>
#include <string>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET SocketHandle;
typedef int AddressLength;
static const SocketHandle kInvalidSocket = INVALID_SOCKET;
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int SocketHandle;
typedef socklen_t AddressLength;
static const SocketHandle kInvalidSocket = -1;
#endif

namespace pingkk {
namespace detail {

class SocketRuntime {
public:
    SocketRuntime();
    ~SocketRuntime();
    bool ready() const { return ready_; }

private:
    bool ready_;
};

void closeSocket(SocketHandle socket);
bool setNonBlocking(SocketHandle socket, bool enabled);
int lastSocketError();
bool isConnectInProgress(int error);
bool isConnectionRefusedError(int error);
bool isUdpPortUnreachableError(int error);
bool isHostUnreachableError(int error);
bool isNetworkUnreachableError(int error);
bool isTimedOutError(int error);

std::string readableSocketError(int error);

bool makeNumericAddress(const ResolvedTarget& target,
                        unsigned short port,
                        int socketType,
                        sockaddr_storage& storage,
                        AddressLength& length);

long elapsedMillisecondsSince(const std::chrono::steady_clock::time_point& start);

}  // namespace detail
}  // namespace pingkk

#endif
