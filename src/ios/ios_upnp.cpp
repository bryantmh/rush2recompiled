// iOS: online play's router port functions (src/online/online_internal.h) without UPnP. Finding the router takes a
// multicast request (SSDP), which iOS blocks for apps without Apple's multicast entitlement, so the iOS build leaves
// out src/online/online_upnp.cpp and miniupnpc (cmake/ios/Rush2iOS.cmake, docs/ios.md "Online play on iOS").
// Players on the same network don't need the port opened; the Online tab tells the host how to forward it by hand.

#include <mutex>
#include <string>

#include "../online/online_internal.h"

namespace {
    std::mutex status_mutex;
    std::string status_text;
    rush2::online::RouterPort port_state = rush2::online::RouterPort::None;
}

void rush2::online::upnp_open(uint16_t port) {
    std::lock_guard lock{ status_mutex };
    port_state = RouterPort::Closed;
    status_text = "iOS doesn't let the app open a port on the router. Players on your network join with the address "
                  "above. For players over the internet, forward UDP port " + std::to_string(port) +
                  " to this device on your router.";
}

void rush2::online::upnp_close() {
    std::lock_guard lock{ status_mutex };
    port_state = RouterPort::None;
    status_text.clear();
}

std::string rush2::online::upnp_status() {
    std::lock_guard lock{ status_mutex };
    return status_text;
}

rush2::online::RouterPort rush2::online::router_port() {
    std::lock_guard lock{ status_mutex };
    return port_state;
}

std::string rush2::online::upnp_public_address() {
    return {};  // The router is never asked.
}
