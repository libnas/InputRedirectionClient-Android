#ifndef IRCA_LOCAL_ROUTE_H
#define IRCA_LOCAL_ROUTE_H

#include <arpa/inet.h>
#include <chrono>
#include <string>
#include <vector>

struct LocalInterfaceAddress {
    std::string name;
    in_addr address = {};
    in_addr netmask = {};
    unsigned index = 0;
    unsigned flags = 0;
};

struct LocalRoute {
    in_addr source = {};
    in_addr destination = {};
    unsigned interfaceIndex = 0;
};

// The Android transport policy supplies an explicit LAN interface allowlist.
// Interface flags alone cannot distinguish Ethernet-mode cellular adapters.
bool SelectLocalRoute(in_addr destination,
                      const std::vector<LocalInterfaceAddress>& interfaces,
                      const std::vector<std::string>& allowedInterfaces,
                      LocalRoute& route);

class LocalRouteResolver {
public:
    using Clock = std::chrono::steady_clock;
    using InterfaceProvider = std::vector<LocalInterfaceAddress> (*)();
    explicit LocalRouteResolver(InterfaceProvider provider = ReadInterfaces);

    void SetAllowedInterfaces(std::vector<std::string> names);
    bool Resolve(const char* destination, LocalRoute& route,
                 Clock::time_point now = Clock::now());
    // Keep the enumeration deadline so repeated send errors cannot cause
    // a getifaddrs/netlink scan on every 4 ms input frame.
    void Invalidate();

private:
    static std::vector<LocalInterfaceAddress> ReadInterfaces();
    InterfaceProvider mProvider;
    std::vector<std::string> mAllowedInterfaces;
    LocalRoute mCachedRoute;
    in_addr mCachedDestination = {};
    Clock::time_point mLastLookup = {};
    bool mHasSnapshot = false;
};

#endif
