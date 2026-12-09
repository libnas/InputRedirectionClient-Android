#include "TestHelpers.h"
#include "CppUTest/TestHarness.h"
#include <arpa/inet.h>
#include <cerrno>
#include <sys/socket.h>

TEST_GROUP(TransmitterSendTiming)
{
    TransmitterTestHarness h;
    int receiver = -1;

    void setup() override {
        h.setUp();
        h.tr->SetCfgIP("127.0.0.1");
        receiver = socket(AF_INET, SOCK_DGRAM, 0);
        CHECK(receiver >= 0);
        sockaddr_in address = {};
        address.sin_family = AF_INET;
        address.sin_port = htons(N3DS_UDP_PORT);
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        CHECK_EQUAL(0, bind(receiver, reinterpret_cast<sockaddr*>(&address), sizeof(address)));
    }

    void teardown() override {
        if (receiver >= 0) close(receiver);
        h.tearDown();
    }

    bool receive(u32* words = nullptr) {
        char packet[N3DS_FRAME_SIZE + 1] = {};
        ssize_t count = recv(receiver, packet, sizeof(packet), MSG_DONTWAIT);
        if (count < 0) {
            CHECK(errno == EAGAIN || errno == EWOULDBLOCK);
            return false;
        }
        CHECK_EQUAL(N3DS_FRAME_SIZE, count);
        if (words) memcpy(words, packet, N3DS_FRAME_SIZE);
        return true;
    }

    void key(int code, int action = AKEY_EVENT_ACTION_DOWN) {
        GameActivityKeyEvent event = {};
        event.deviceId = 7;
        event.source = AINPUT_SOURCE_GAMEPAD;
        event.keyCode = code;
        event.action = action;
        android_input_buffer buffer = {};
        buffer.keyEvents = &event;
        buffer.keyEventsCount = 1;
        h.stubApp.pendingInput = &buffer;
        h.tr->HandleInputEvent();
    }
};

TEST(TransmitterSendTiming, IdlePacketsWaitFourMilliseconds)
{
    TransmitterTestAccess::SetSendElapsedMs(h.tr, 0);
    h.tr->HandleInputEvent();
    CHECK_FALSE(receive());
    TransmitterTestAccess::SetSendElapsedMs(h.tr, 3);
    h.tr->HandleInputEvent();
    CHECK_FALSE(receive());
    TransmitterTestAccess::SetSendElapsedMs(h.tr, 4);
    h.tr->HandleInputEvent();
    CHECK(receive());
    h.tr->HandleInputEvent();
    CHECK_FALSE(receive());
    TransmitterTestAccess::SetSendElapsedMs(h.tr, 4);
    h.tr->HandleInputEvent();
    CHECK(receive());
}

TEST(TransmitterSendTiming, DenseEventsWaitForOnePacketWithLatestCombinedState)
{
    TransmitterTestAccess::SetSendElapsedMs(h.tr, 0);
    key(GAMEPAD_BUTTON_A);
    CHECK_FALSE(receive());
    TransmitterTestAccess::SetSendElapsedMs(h.tr, 0);
    key(GAMEPAD_BUTTON_B);
    CHECK_FALSE(receive());
    TransmitterTestAccess::SetSendElapsedMs(h.tr, 0);
    key(GAMEPAD_BUTTON_A, AKEY_EVENT_ACTION_UP);
    CHECK_FALSE(receive());

    TransmitterTestAccess::SetSendElapsedMs(h.tr, 4);
    h.tr->HandleInputEvent();
    u32 words[5] = {};
    CHECK(receive(words));
    CHECK(words[0] & (1u << N3DS_BUTTON_A));
    CHECK_EQUAL(0, words[0] & (1u << N3DS_BUTTON_B));
    CHECK_FALSE(receive());
}

TEST(TransmitterSendTiming, ConfigChangesRegenerateTheNextIdlePacket)
{
    TransmitterTestAccess::GetJoystick(h.tr)[JOYSTICK_R] = {0.8f, 0.2f};
    h.tr->GenerateFrame();
    CHECK(TransmitterTestAccess::GetFrameData(h.tr)->cppState != CPP_STATE_NEUTRAL);
    h.tr->SetDisableCStick(true);
    TransmitterTestAccess::SetSendElapsedMs(h.tr, 4);
    h.tr->HandleInputEvent();
    u32 words[5] = {};
    CHECK(receive(words));
    CHECK_EQUAL(CPP_STATE_NEUTRAL, words[3]);
}
