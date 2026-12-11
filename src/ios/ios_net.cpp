// iOS: the network helpers of include/ios_platform.h (docs/ios.md, "Online play on iOS").

#include "ios_platform.h"

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <netinet/in.h>

std::vector<uint32_t> rush2::ios::lan_unicast_hosts(const std::string& own_address) {
    std::vector<uint32_t> hosts;
    in_addr own{};
    if (inet_pton(AF_INET, own_address.c_str(), &own) != 1) {
        return hosts;
    }
    // The subnet of the interface holding own_address; a /24 if none is found.
    uint32_t mask = 0xFFFFFF00u;
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) == 0) {
        for (ifaddrs* i = list; i != nullptr; i = i->ifa_next) {
            if (i->ifa_addr != nullptr && i->ifa_netmask != nullptr && i->ifa_addr->sa_family == AF_INET &&
                reinterpret_cast<sockaddr_in*>(i->ifa_addr)->sin_addr.s_addr == own.s_addr) {
                mask = ntohl(reinterpret_cast<sockaddr_in*>(i->ifa_netmask)->sin_addr.s_addr);
                break;
            }
        }
        freeifaddrs(list);
    }
    mask |= 0xFFFFFF00u;  // At most a /24, so a large network doesn't get thousands of packets a second.
    uint32_t self = ntohl(own.s_addr);
    uint32_t net = self & mask;
    uint32_t broadcast = net | ~mask;
    for (uint32_t host = net + 1; host < broadcast; host++) {
        if (host != self) {
            hosts.push_back(htonl(host));
        }
    }
    return hosts;
}
