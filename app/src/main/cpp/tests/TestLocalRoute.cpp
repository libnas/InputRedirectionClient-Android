#include "LocalRoute.h"
#include "CppUTest/TestHarness.h"
#include <net/if.h>

namespace {
constexpr unsigned LAN_FLAGS = IFF_UP | IFF_RUNNING | IFF_BROADCAST;
std::vector<LocalInterfaceAddress> fakeInterfaces;
int lookups = 0;

in_addr ip(const char* text) {
    in_addr address = {};
    CHECK_EQUAL(1, inet_pton(AF_INET, text, &address));
    return address;
}

LocalInterfaceAddress device(const char* name = "wlan0", const char* address = "192.168.10.2",
                             const char* mask = "255.255.255.0", unsigned index = 7,
                             unsigned flags = LAN_FLAGS) {
    return {name, ip(address), ip(mask), index, flags};
}

std::vector<LocalInterfaceAddress> interfaces() { ++lookups; return fakeInterfaces; }
const auto START = LocalRouteResolver::Clock::time_point(std::chrono::seconds(100));
}

TEST_GROUP(LocalRoutePolicy)
{
    LocalRoute route;
    void setup() override { route = {}; fakeInterfaces.clear(); lookups = 0; }
    void teardown() override { std::vector<LocalInterfaceAddress>().swap(fakeInterfaces); }

    bool select(const char* target, std::vector<LocalInterfaceAddress> entries,
                 std::vector<std::string> allowed = {"wlan0"}) {
        return SelectLocalRoute(ip(target), entries, allowed, route);
    }
};

TEST(LocalRoutePolicy, WifiNeedsNoInternetValidationOrDefaultNetwork)
{
    CHECK(select("192.168.10.42", {device()}));
    CHECK_EQUAL(7, route.interfaceIndex);
    CHECK_EQUAL(ip("192.168.10.2").s_addr, route.source.s_addr);
    CHECK_EQUAL(ip("192.168.10.42").s_addr, route.destination.s_addr);
}

TEST(LocalRoutePolicy, AllowsExplicitlyApprovedHotspotAndEthernetInterfaces)
{
    CHECK(select("192.168.43.2", {device("ap0", "192.168.43.1")}, {"ap0"}));
    CHECK(select("10.20.30.5", {device("eth0", "10.20.30.2")}, {"eth0"}));
}

TEST(LocalRoutePolicy, MobileOnlyCannotSendEvenWhenCarrierIsBroadcastCapableAndOnLink)
{
    CHECK_FALSE(select("10.20.30.5", {device("rmnet0", "10.20.30.2")}, {}));
    CHECK_FALSE(select("10.20.30.5", {device("eth0", "10.20.30.2")}, {}));
}

TEST(LocalRoutePolicy, UnknownInterfacesAndOffLinkTargetsFailClosed)
{
    CHECK_FALSE(select("192.168.10.42", {device()}, {}));
    CHECK_FALSE(select("192.168.11.42", {device()}));
    CHECK_FALSE(select("203.0.113.7", {device()}));
    CHECK_FALSE(select("192.168.10.42", {}));
}

TEST(LocalRoutePolicy, UnusableInterfaceFlagsAndZeroIndexAreRejected)
{
    for (unsigned flags : {unsigned(IFF_RUNNING | IFF_BROADCAST), unsigned(IFF_UP | IFF_BROADCAST),
                           unsigned(IFF_UP | IFF_RUNNING), LAN_FLAGS | IFF_POINTOPOINT})
        CHECK_FALSE(select("192.168.10.42", {device("wlan0", "192.168.10.2", "255.255.255.0", 7, flags)}));
    CHECK_FALSE(select("192.168.10.42", {device("wlan0", "192.168.10.2", "255.255.255.0", 0)}));
}

TEST(LocalRoutePolicy, UnicastDestinationMustBePeerNotThisDeviceNetworkOrBroadcast)
{
    for (const char* target : {"0.0.0.0", "0.1.2.3", "255.255.255.255", "224.0.0.1",
                               "239.1.2.3", "240.1.2.3", "192.168.10.0", "192.168.10.255",
                               "192.168.10.2"})
        CHECK_FALSE(select(target, {device()}));
}

TEST(LocalRoutePolicy, InvalidMasksCannotTurnAnInterfaceIntoAnAnyDestinationRoute)
{
    CHECK_FALSE(select("192.168.10.42", {device("wlan0", "192.168.10.2", "0.0.0.0")}));
    CHECK_FALSE(select("192.168.10.42", {device("wlan0", "192.168.10.2", "255.0.255.0")}));
}

TEST(LocalRoutePolicy, ChoosesLongestDirectSubnetAndNeverASeparateInterfacesOwnAddress)
{
    auto broad = device("eth0", "192.168.0.2", "255.255.0.0", 3);
    CHECK(select("192.168.10.42", {broad, device()}, {"eth0", "wlan0"}));
    CHECK_EQUAL(7, route.interfaceIndex);
    CHECK_FALSE(select("192.168.10.2", {broad, device()}, {"eth0", "wlan0"}));
}

TEST(LocalRoutePolicy, LoopbackWorksWithoutALanAllowlistAndNeverUsesOtherInterfaces)
{
    auto loopback = device("lo", "127.0.0.1", "255.0.0.0", 1, IFF_UP | IFF_RUNNING | IFF_LOOPBACK);
    CHECK(select("127.0.0.1", {device(), loopback}, {}));
    CHECK_EQUAL(1, route.interfaceIndex);
    CHECK_FALSE(select("127.0.0.1", {device()}, {"wlan0"}));
}

TEST(LocalRoutePolicy, CachesPositiveAndNegativeLookupsForOneSecond)
{
    LocalRouteResolver resolver(interfaces);
    resolver.SetAllowedInterfaces({"wlan0"});
    fakeInterfaces = {device()};
    CHECK(resolver.Resolve("192.168.10.42", route, START));
    CHECK(resolver.Resolve("192.168.10.42", route, START + std::chrono::milliseconds(4)));
    CHECK_EQUAL(1, lookups);
    fakeInterfaces.clear();
    CHECK(resolver.Resolve("192.168.10.42", route, START + std::chrono::milliseconds(999)));
    CHECK_FALSE(resolver.Resolve("192.168.10.42", route, START + std::chrono::seconds(1)));
    CHECK_FALSE(resolver.Resolve("192.168.10.42", route, START + std::chrono::milliseconds(1004)));
    CHECK_EQUAL(2, lookups);
}

TEST(LocalRoutePolicy, SendFailureInvalidatesRouteWithoutBusyPollingInterfaceTable)
{
    LocalRouteResolver resolver(interfaces);
    resolver.SetAllowedInterfaces({"wlan0"});
    fakeInterfaces = {device()};
    CHECK(resolver.Resolve("192.168.10.42", route, START));
    resolver.Invalidate();
    CHECK_FALSE(resolver.Resolve("192.168.10.42", route, START + std::chrono::milliseconds(4)));
    CHECK_EQUAL(1, lookups);
    CHECK(resolver.Resolve("192.168.10.42", route, START + std::chrono::seconds(1)));
    CHECK_EQUAL(2, lookups);
}

TEST(LocalRoutePolicy, TargetAndPermissionChangesRefreshImmediately)
{
    LocalRouteResolver resolver(interfaces);
    fakeInterfaces = {device()};
    CHECK_FALSE(resolver.Resolve("192.168.10.42", route, START));
    resolver.SetAllowedInterfaces({"wlan0"});
    CHECK(resolver.Resolve("192.168.10.42", route, START));
    CHECK(resolver.Resolve("192.168.10.43", route, START + std::chrono::milliseconds(4)));
    CHECK_EQUAL(3, lookups);
    resolver.SetAllowedInterfaces({});
    CHECK_FALSE(resolver.Resolve("192.168.10.43", route, START + std::chrono::milliseconds(8)));
    CHECK_EQUAL(4, lookups);
}

TEST(LocalRoutePolicy, SameAllowlistAndInvalidAddressesDoNotTriggerExtraEnumeration)
{
    LocalRouteResolver resolver(interfaces);
    fakeInterfaces = {device()};
    resolver.SetAllowedInterfaces({"wlan0", "eth0"});
    CHECK(resolver.Resolve("192.168.10.42", route, START));
    resolver.SetAllowedInterfaces({"eth0", "wlan0", "wlan0"});
    CHECK(resolver.Resolve("192.168.10.42", route, START + std::chrono::milliseconds(4)));
    CHECK_EQUAL(1, lookups);
    for (const char* target : {"invalid", "", "0.0.0.0", "255.255.255.255", "224.0.0.1"})
        CHECK_FALSE(resolver.Resolve(target, route, START));
    CHECK_EQUAL(1, lookups);
}
