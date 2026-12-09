#include "LocalRoute.h"
#include <algorithm>
#include <ifaddrs.h>
#include <limits>
#include <net/if.h>

namespace {
bool IsUnicast(in_addr address)
{
    const uint32_t host = ntohl(address.s_addr);
    return host >= 0x01000000u && host < 0xe0000000u;
}

bool IsLoopback(in_addr address) { return (ntohl(address.s_addr) >> 24) == 127; }
}

bool SelectLocalRoute(in_addr destination, const std::vector<LocalInterfaceAddress>& interfaces,
                      const std::vector<std::string>& allowedInterfaces, LocalRoute& route)
{
    route = {};
    if (!IsUnicast(destination)) return false;
    const bool loopback = IsLoopback(destination);
    if (!loopback) {
        for (const auto& entry : interfaces)
            if (entry.address.s_addr == destination.s_addr) return false;
    }

    unsigned bestPrefix = 0;
    for (const auto& entry : interfaces) {
        if (!entry.index || entry.index > static_cast<unsigned>(std::numeric_limits<int>::max()) ||
            !(entry.flags & IFF_UP) || !(entry.flags & IFF_RUNNING) ||
            (entry.flags & IFF_POINTOPOINT) || !IsUnicast(entry.address)) continue;
        if (loopback) {
            if (!(entry.flags & IFF_LOOPBACK) || !IsLoopback(entry.address)) continue;
        } else {
            if ((entry.flags & IFF_LOOPBACK) || !(entry.flags & IFF_BROADCAST) ||
                std::find(allowedInterfaces.begin(), allowedInterfaces.end(), entry.name) ==
                    allowedInterfaces.end()) continue;
        }

        const uint32_t mask = ntohl(entry.netmask.s_addr);
        const uint32_t inverse = ~mask;
        if (!mask || (inverse & (inverse + 1u))) continue;
        const auto network = entry.address.s_addr & entry.netmask.s_addr;
        if ((destination.s_addr & entry.netmask.s_addr) != network ||
            destination.s_addr == network || destination.s_addr == (network | ~entry.netmask.s_addr))
            continue;
        unsigned prefix = 0;
        for (uint32_t bits = mask; bits; bits <<= 1) ++prefix;
        if (prefix > bestPrefix) {
            bestPrefix = prefix;
            route = {entry.address, destination, entry.index};
        }
    }
    return route.interfaceIndex != 0;
}

LocalRouteResolver::LocalRouteResolver(InterfaceProvider provider) : mProvider(provider) {}
void LocalRouteResolver::SetAllowedInterfaces(std::vector<std::string> names)
{
    names.erase(std::remove(names.begin(), names.end(), std::string()), names.end());
    std::sort(names.begin(), names.end());
    names.erase(std::unique(names.begin(), names.end()), names.end());
    if (names == mAllowedInterfaces) return;
    mAllowedInterfaces = std::move(names);
    mHasSnapshot = false;
    mCachedRoute = {};
}

bool LocalRouteResolver::Resolve(const char* destination, LocalRoute& route, Clock::time_point now)
{
    route = {};
    in_addr target = {};
    if (!destination || inet_pton(AF_INET, destination, &target) != 1 || !IsUnicast(target)) return false;
    if (!mHasSnapshot || target.s_addr != mCachedDestination.s_addr ||
        now - mLastLookup >= std::chrono::seconds(1)) {
        mLastLookup = now;
        mCachedDestination = target;
        mHasSnapshot = true;
        const auto entries = mProvider ? mProvider() : std::vector<LocalInterfaceAddress>();
        SelectLocalRoute(target, entries, mAllowedInterfaces, mCachedRoute);
    }
    route = mCachedRoute;
    return route.interfaceIndex != 0;
}

void LocalRouteResolver::Invalidate() { mCachedRoute = {}; }

std::vector<LocalInterfaceAddress> LocalRouteResolver::ReadInterfaces()
{
    std::vector<LocalInterfaceAddress> result;
    ifaddrs* addresses = nullptr;
    if (getifaddrs(&addresses) != 0) return result;
    for (const ifaddrs* entry = addresses; entry; entry = entry->ifa_next) {
        if (!entry->ifa_name || !entry->ifa_addr || !entry->ifa_netmask ||
            entry->ifa_addr->sa_family != AF_INET || entry->ifa_netmask->sa_family != AF_INET) continue;
        result.push_back({entry->ifa_name,
            reinterpret_cast<const sockaddr_in*>(entry->ifa_addr)->sin_addr,
            reinterpret_cast<const sockaddr_in*>(entry->ifa_netmask)->sin_addr,
            if_nametoindex(entry->ifa_name), entry->ifa_flags});
    }
    freeifaddrs(addresses);
    return result;
}
