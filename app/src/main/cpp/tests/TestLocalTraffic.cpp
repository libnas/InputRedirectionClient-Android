#include "CppUTest/TestHarness.h"
#include "TestHelpers.h"
#include <arpa/inet.h>
#include <cerrno>
#include <net/if.h>
#include <sys/socket.h>

namespace {
std::vector<LocalInterfaceAddress> fakeAddresses;
int routeLookups = 0;
std::vector<LocalInterfaceAddress> readAddresses() { ++routeLookups; return fakeAddresses; }
}

TEST_GROUP(LocalTraffic)
{
    TransmitterTestHarness h;
    int receiver = -1;
    void setup() override { h.setUp(); routeLookups = 0; }
    void teardown() override {
        if (receiver >= 0) close(receiver);
        h.tearDown();
        std::vector<LocalInterfaceAddress>().swap(fakeAddresses);
    }

    void listen() {
        receiver = socket(AF_INET, SOCK_DGRAM, 0);
        CHECK(receiver >= 0);
        sockaddr_in address = {};
        address.sin_family = AF_INET;
        address.sin_port = htons(N3DS_UDP_PORT);
        CHECK_EQUAL(1, inet_pton(AF_INET, "127.0.0.1", &address.sin_addr));
        CHECK_EQUAL(0, bind(receiver, reinterpret_cast<sockaddr*>(&address), sizeof(address)));
    }

    void noPacket() {
        char buffer[64];
        CHECK_EQUAL(-1, recv(receiver, buffer, sizeof(buffer), MSG_DONTWAIT));
        CHECK(errno == EAGAIN || errno == EWOULDBLOCK);
    }
};

TEST(LocalTraffic, InvalidDestinationDoesNotOpenSocket)
{
    h.tr->SetCfgIP("not-an-ip");
    h.tr->SendFrame();
    CHECK_EQUAL(-1, TransmitterTestAccess::GetSock(h.tr));
}

TEST(LocalTraffic, UnspecifiedAndNonUnicastDestinationsNeverOpenSockets)
{
    for (const char* destination : {"", "0.0.0.0", "255.255.255.255", "224.0.0.1", "240.1.2.3"}) {
        h.tr->SetCfgIP(destination);
        h.tr->SendFrame();
        CHECK_EQUAL(-1, TransmitterTestAccess::GetSock(h.tr));
    }
}

TEST(LocalTraffic, NoAndroidLanPermissionMeansNoSocketEvenOnAMatchingBroadcastInterface)
{
    LocalInterfaceAddress carrier;
    carrier.name = "eth0";
    carrier.index = 3;
    carrier.flags = IFF_UP | IFF_RUNNING | IFF_BROADCAST;
    CHECK_EQUAL(1, inet_pton(AF_INET, "192.168.100.2", &carrier.address));
    CHECK_EQUAL(1, inet_pton(AF_INET, "255.255.255.0", &carrier.netmask));
    fakeAddresses = {carrier};
    TransmitterTestAccess::SetRouteProvider(h.tr, readAddresses);
    h.tr->SetCfgIP("192.168.100.100");
    h.tr->SendFrame();
    CHECK_EQUAL(-1, TransmitterTestAccess::GetSock(h.tr));
}

TEST(LocalTraffic, FailedAttemptAdvancesSendCadence)
{
    h.tr->SetCfgIP("not-an-ip");
    TransmitterTestAccess::SetSendElapsedMs(h.tr, 1000);
    const auto before = TransmitterTestAccess::GetLastSendTime(h.tr);
    h.tr->HandleInputEvent();
    CHECK(TransmitterTestAccess::GetLastSendTime(h.tr) > before);
    CHECK_EQUAL(-1, TransmitterTestAccess::GetSock(h.tr));
}

TEST(LocalTraffic, ValidLoopbackPacketUsesBoundSourceAndInvalidTargetClosesSocket)
{
    listen();
    h.tr->SetCfgIP("127.0.0.1");
    h.tr->SendFrame();
    CHECK(TransmitterTestAccess::GetSock(h.tr) >= 0);
    char frame[64];
    sockaddr_in source = {};
    socklen_t sourceLength = sizeof(source);
    CHECK_EQUAL(N3DS_FRAME_SIZE, recvfrom(receiver, frame, sizeof(frame), MSG_DONTWAIT,
                                         reinterpret_cast<sockaddr*>(&source), &sourceLength));
    CHECK_EQUAL(htonl(INADDR_LOOPBACK), source.sin_addr.s_addr);
    MEMCMP_EQUAL(TransmitterTestAccess::GetFrameBuffer(h.tr), frame, N3DS_FRAME_SIZE);
    h.tr->SetCfgIP("not-an-ip");
    h.tr->SendFrame();
    CHECK_EQUAL(-1, TransmitterTestAccess::GetSock(h.tr));
    noPacket();
}

TEST(LocalTraffic, DisappearedInterfaceNeverFallsBackToUnconstrainedLoopbackSend)
{
    listen();
    LocalInterfaceAddress vanished;
    vanished.name = "lo";
    vanished.index = 2147483647;
    vanished.flags = IFF_UP | IFF_RUNNING | IFF_LOOPBACK;
    CHECK_EQUAL(1, inet_pton(AF_INET, "127.0.0.1", &vanished.address));
    CHECK_EQUAL(1, inet_pton(AF_INET, "255.0.0.0", &vanished.netmask));
    fakeAddresses = {vanished};
    TransmitterTestAccess::SetRouteProvider(h.tr, readAddresses);
    h.tr->SetCfgIP("127.0.0.1");
    h.tr->SendFrame();
    CHECK_EQUAL(-1, TransmitterTestAccess::GetSock(h.tr));
    noPacket();
    h.tr->SendFrame();
    CHECK_EQUAL(1, routeLookups);
    CHECK_EQUAL(-1, TransmitterTestAccess::GetSock(h.tr));
    noPacket();
}
