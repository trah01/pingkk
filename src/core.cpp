#include "pingkk/language.h"
#include "pingkk/core.h"
#include "probe/socket_utils.h"

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

#ifdef _WIN32
#include <iphlpapi.h>
#else
#include <ifaddrs.h>
#endif

#ifdef __APPLE__
#include <SystemConfiguration/SystemConfiguration.h>
#endif

namespace pingkk {
namespace {

using detail::SocketRuntime;
using detail::closeSocket;
using detail::makeNumericAddress;

std::string dnsErrorText(int error) {
    if (error == EAI_AGAIN) {
        return pingkk::text("域名解析暂时失败，请稍后重试");
    }
    if (error == EAI_NONAME) {
        return pingkk::text("未找到该域名，请检查地址是否正确");
    }
#ifdef EAI_NODATA
    if (error == EAI_NODATA) {
        return pingkk::text("该域名没有可用的 IP 地址");
    }
#endif
    if (error == EAI_FAIL) {
        return pingkk::text("域名解析服务器返回错误");
    }
#ifdef EAI_SYSTEM
    if (error == EAI_SYSTEM) {
        return pingkk::text("域名解析失败，请检查网络或 DNS 设置");
    }
#endif
    return pingkk::text("域名解析失败，请检查地址和网络设置");
}

void appendUnique(std::vector<std::string>& values, const std::string& value) {
    if (!value.empty() &&
        std::find(values.begin(), values.end(), value) == values.end()) {
        values.push_back(value);
    }
}

void appendResolvConfServers(std::vector<std::string>& servers) {
    std::ifstream configuration("/etc/resolv.conf");
    std::string line;
    while (std::getline(configuration, line)) {
        std::istringstream stream(line);
        std::string directive;
        std::string address;
        stream >> directive >> address;
        if (directive == "nameserver") appendUnique(servers, address);
    }
}

#ifdef __APPLE__
void appendDnsDictionary(CFDictionaryRef dictionary,
                         std::vector<std::string>& servers) {
    if (dictionary == NULL) return;
    CFArrayRef addresses = static_cast<CFArrayRef>(
        CFDictionaryGetValue(dictionary, kSCPropNetDNSServerAddresses));
    if (addresses == NULL || CFGetTypeID(addresses) != CFArrayGetTypeID()) return;

    const CFIndex count = CFArrayGetCount(addresses);
    for (CFIndex index = 0; index < count; ++index) {
        CFStringRef address = static_cast<CFStringRef>(
            CFArrayGetValueAtIndex(addresses, index));
        if (address == NULL || CFGetTypeID(address) != CFStringGetTypeID()) continue;
        char buffer[256] = {0};
        if (CFStringGetCString(address, buffer, sizeof(buffer), kCFStringEncodingUTF8)) {
            appendUnique(servers, buffer);
        }
    }
}
#endif

}  // namespace

std::string extractHost(const std::string& input) {
    std::string value = input;
    const std::string::size_type first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return std::string();
    }
    value = value.substr(first, value.find_last_not_of(" \t\r\n") - first + 1);

    const std::string::size_type scheme = value.find("://");
    if (scheme != std::string::npos) {
        value = value.substr(scheme + 3);
    }
    const std::string::size_type at = value.find('@');
    if (at != std::string::npos) {
        value = value.substr(at + 1);
    }
    value = value.substr(0, value.find_first_of("/?#"));

    if (!value.empty() && value[0] == '[') {
        const std::string::size_type closing = value.find(']');
        return closing == std::string::npos ? std::string() : value.substr(1, closing - 1);
    }

    const std::string::size_type colon = value.rfind(':');
    if (colon != std::string::npos && value.find(':') == colon) {
        value = value.substr(0, colon);
    }
    return value;
}

bool resolveTarget(const std::string& input,
                   ResolvedTarget& target,
                   std::string& error,
                   IpVersion version) {
    target.input = input;
    target.host = extractHost(input);
    target.ip.clear();
    if (target.host.empty()) {
        error = pingkk::text("目标地址为空或格式不正确");
        return false;
    }

    SocketRuntime runtime;
    if (!runtime.ready()) {
        error = pingkk::text("网络组件初始化失败");
        return false;
    }

    addrinfo hints;
    std::memset(&hints, 0, sizeof(hints));
    hints.ai_family = version == IpVersion::V6 ? AF_INET6 :
                      version == IpVersion::V4 ? AF_INET : AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* results = NULL;
    const int status = getaddrinfo(target.host.c_str(), NULL, &hints, &results);
    if (status != 0 || results == NULL) {
        error = dnsErrorText(status);
        return false;
    }

    const addrinfo* selected = NULL;
    for (const addrinfo* current = results; current != NULL; current = current->ai_next) {
        if (current->ai_family == AF_INET6 &&
            IN6_IS_ADDR_V4MAPPED(&reinterpret_cast<const sockaddr_in6*>(current->ai_addr)->sin6_addr)) {
            continue;
        }
        if ((version == IpVersion::V4 && current->ai_family != AF_INET) ||
            (version == IpVersion::V6 && current->ai_family != AF_INET6)) continue;
        if (selected == NULL) selected = current;
        if (current->ai_family == AF_INET) {
            selected = current;
            break;
        }
    }
    if (selected == NULL) {
        freeaddrinfo(results);
        error = version == IpVersion::V6 ? text("目标没有可用的 IPv6 地址")
                                        : text("目标没有可用的 IPv4 地址");
        return false;
    }

    char buffer[NI_MAXHOST] = {0};
    if (getnameinfo(selected->ai_addr,
                    static_cast<AddressLength>(selected->ai_addrlen),
                    buffer,
                    sizeof(buffer),
                    NULL,
                    0,
                    NI_NUMERICHOST) == 0) {
        target.ip = buffer;
    }
    freeaddrinfo(results);

    if (target.ip.empty()) {
        error = pingkk::text("解析结果中没有可用的 IP 地址");
        return false;
    }
    return true;
}

std::string localAddressFor(const ResolvedTarget& target) {
    SocketRuntime runtime;
    sockaddr_storage remote;
    AddressLength remoteLength = 0;
    if (!runtime.ready() || !makeNumericAddress(target, 53, SOCK_DGRAM, remote, remoteLength)) {
        return pingkk::text("未知");
    }

    const int family = target.ip.find(':') == std::string::npos ? AF_INET : AF_INET6;
    SocketHandle socket = ::socket(family, SOCK_DGRAM, IPPROTO_UDP);
    if (socket == kInvalidSocket) {
        return pingkk::text("未知");
    }
    if (::connect(socket, reinterpret_cast<sockaddr*>(&remote), remoteLength) != 0) {
        closeSocket(socket);
        return pingkk::text("未知");
    }

    sockaddr_storage local;
    AddressLength localLength = sizeof(local);
    std::memset(&local, 0, sizeof(local));
    if (getsockname(socket, reinterpret_cast<sockaddr*>(&local), &localLength) != 0) {
        closeSocket(socket);
        return pingkk::text("未知");
    }
    closeSocket(socket);

    char buffer[NI_MAXHOST] = {0};
    return getnameinfo(reinterpret_cast<sockaddr*>(&local),
                       localLength,
                       buffer,
                       sizeof(buffer),
                       NULL,
                       0,
                       NI_NUMERICHOST) == 0
               ? buffer
               : pingkk::text("未知");
}

std::string primaryLocalAddress(IpVersion version) {
    ResolvedTarget routeTarget;
    routeTarget.ip = version == IpVersion::V6 ? "2400:3200::1" : "223.5.5.5";
    routeTarget.input = routeTarget.ip;
    routeTarget.host = routeTarget.ip;
    return localAddressFor(routeTarget);
}

std::string subnetMaskFor(const std::string& localAddress) {
    if (localAddress.find(':') != std::string::npos) return pingkk::text("未知");
    return networkPrefixFor(localAddress);
}

std::string networkPrefixFor(const std::string& localAddress) {
    const bool ipv6 = localAddress.find(':') != std::string::npos;
    const int family = ipv6 ? AF_INET6 : AF_INET;
    unsigned char local[16] = {0};
    const std::string numeric = localAddress.substr(0, localAddress.find('%'));
    if (inet_pton(family, numeric.c_str(), local) != 1) return pingkk::text("未知");
#ifdef _WIN32
    SocketRuntime runtime;
    if (!runtime.ready()) return pingkk::text("未知");
    ULONG size = 16384;
    std::vector<unsigned char> buffer(size);
    const ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
                        GAA_FLAG_SKIP_DNS_SERVER;
    ULONG status = GetAdaptersAddresses(family, flags, NULL,
        reinterpret_cast<IP_ADAPTER_ADDRESSES*>(&buffer[0]), &size);
    if (status == ERROR_BUFFER_OVERFLOW) {
        buffer.resize(size);
        status = GetAdaptersAddresses(family, flags, NULL,
            reinterpret_cast<IP_ADAPTER_ADDRESSES*>(&buffer[0]), &size);
    }
    if (status != NO_ERROR) return pingkk::text("未知");
    for (IP_ADAPTER_ADDRESSES* adapter =
             reinterpret_cast<IP_ADAPTER_ADDRESSES*>(&buffer[0]);
         adapter != NULL; adapter = adapter->Next) {
        for (IP_ADAPTER_UNICAST_ADDRESS* entry = adapter->FirstUnicastAddress;
             entry != NULL; entry = entry->Next) {
            const sockaddr* address = entry->Address.lpSockaddr;
            if (address == NULL || address->sa_family != family) continue;
            const void* bytes = ipv6
                ? static_cast<const void*>(&reinterpret_cast<const sockaddr_in6*>(address)->sin6_addr)
                : static_cast<const void*>(&reinterpret_cast<const sockaddr_in*>(address)->sin_addr);
            if (std::memcmp(bytes, local, ipv6 ? 16 : 4) != 0) continue;
            const unsigned int prefix = entry->OnLinkPrefixLength;
            if (prefix > (ipv6 ? 128u : 32u)) continue;
            if (ipv6) return "/" + std::to_string(prefix);
            in_addr mask;
            mask.s_addr = htonl(prefix == 0 ? 0 : 0xffffffffu << (32 - prefix));
            char text[INET_ADDRSTRLEN] = {0};
            if (inet_ntop(AF_INET, &mask, text, sizeof(text)) != NULL) return text;
        }
    }
#else
    ifaddrs* interfaces = NULL;
    if (getifaddrs(&interfaces) != 0) return pingkk::text("未知");
    std::string mask = pingkk::text("未知");
    for (const ifaddrs* entry = interfaces; entry != NULL; entry = entry->ifa_next) {
        if (entry->ifa_addr == NULL || entry->ifa_netmask == NULL ||
            entry->ifa_addr->sa_family != family) continue;
        const void* bytes = ipv6
            ? static_cast<const void*>(&reinterpret_cast<const sockaddr_in6*>(entry->ifa_addr)->sin6_addr)
            : static_cast<const void*>(&reinterpret_cast<const sockaddr_in*>(entry->ifa_addr)->sin_addr);
        if (std::memcmp(bytes, local, ipv6 ? 16 : 4) != 0) continue;
        if (ipv6) {
            const unsigned char* netmask = reinterpret_cast<const sockaddr_in6*>(entry->ifa_netmask)->sin6_addr.s6_addr;
            unsigned int prefix = 0;
            for (int index = 0; index < 16; ++index) {
                for (unsigned char bit = 0x80; bit != 0; bit >>= 1) {
                    if (netmask[index] & bit) ++prefix;
                }
            }
            mask = "/" + std::to_string(prefix);
        } else {
            const sockaddr_in* netmask = reinterpret_cast<const sockaddr_in*>(entry->ifa_netmask);
            char text[INET_ADDRSTRLEN] = {0};
            if (inet_ntop(AF_INET, &netmask->sin_addr, text, sizeof(text)) != NULL) mask = text;
        }
        break;
    }
    freeifaddrs(interfaces);
    return mask;
#endif
    return pingkk::text("未知");
}

namespace {
std::vector<std::string> allDnsServers() {
    std::vector<std::string> servers;
#ifdef _WIN32
    SocketRuntime runtime;
    if (!runtime.ready()) return servers;
    ULONG size = 16384;
    std::vector<unsigned char> buffer(size);
    const ULONG flags = GAA_FLAG_SKIP_UNICAST | GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST;
    ULONG status = GetAdaptersAddresses(AF_UNSPEC, flags, NULL,
        reinterpret_cast<IP_ADAPTER_ADDRESSES*>(&buffer[0]), &size);
    if (status == ERROR_BUFFER_OVERFLOW) {
        buffer.resize(size);
        status = GetAdaptersAddresses(AF_UNSPEC, flags, NULL,
            reinterpret_cast<IP_ADAPTER_ADDRESSES*>(&buffer[0]), &size);
    }
    if (status != NO_ERROR) return servers;
    for (IP_ADAPTER_ADDRESSES* adapter = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(&buffer[0]);
         adapter != NULL; adapter = adapter->Next) {
        if (adapter->OperStatus != IfOperStatusUp) continue;
        for (IP_ADAPTER_DNS_SERVER_ADDRESS* entry = adapter->FirstDnsServerAddress;
             entry != NULL; entry = entry->Next) {
            if (entry->Address.lpSockaddr == NULL) continue;
            char text[NI_MAXHOST] = {0};
            if (getnameinfo(entry->Address.lpSockaddr, entry->Address.iSockaddrLength,
                            text, sizeof(text), NULL, 0, NI_NUMERICHOST) == 0) {
                appendUnique(servers, text);
            }
        }
    }
#elif defined(__APPLE__)
    SCDynamicStoreRef store = SCDynamicStoreCreate(
        NULL, CFSTR("pingkk"), NULL, NULL);
    if (store == NULL) {
        appendResolvConfServers(servers);
        return servers;
    }
    CFArrayRef keys = SCDynamicStoreCopyKeyList(
        store, CFSTR("State:/Network/(Global|Service/.+)/DNS"));
    if (keys != NULL) {
        const CFIndex count = CFArrayGetCount(keys);
        for (CFIndex index = 0; index < count; ++index) {
            CFStringRef key = static_cast<CFStringRef>(
                CFArrayGetValueAtIndex(keys, index));
            CFPropertyListRef value = SCDynamicStoreCopyValue(store, key);
            if (value != NULL && CFGetTypeID(value) == CFDictionaryGetTypeID()) {
                appendDnsDictionary(static_cast<CFDictionaryRef>(value), servers);
            }
            if (value != NULL) CFRelease(value);
        }
        CFRelease(keys);
    }
    CFRelease(store);
    if (servers.empty()) appendResolvConfServers(servers);
#elif defined(__ANDROID__)
    const char* dns = std::getenv("PINGKK_DNS");
    std::istringstream addresses(dns ? dns : "");
    std::string address;
    while (addresses >> address) appendUnique(servers, address);
#else
    appendResolvConfServers(servers);
#endif
    return servers;
}
}  // namespace

std::vector<std::string> currentDnsServers(IpVersion version) {
    // IPv4 mode must not show IPv6 servers, including link-local fe80:: addresses.
    std::vector<std::string> servers;
    const std::vector<std::string> all = allDnsServers();
    for (std::size_t index = 0; index < all.size(); ++index) {
        const bool ipv6 = all[index].find(':') != std::string::npos;
        if (ipv6 == (version == IpVersion::V6)) servers.push_back(all[index]);
    }
    return servers;
}

}  // namespace pingkk
