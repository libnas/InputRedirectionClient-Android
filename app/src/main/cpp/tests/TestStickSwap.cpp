#include "TestHelpers.h"
#include "CppUTest/TestHarness.h"
#include "cJSON.h"
#include <arpa/inet.h>
#include <sys/socket.h>

TEST_GROUP(StickSwap)
{
    TransmitterTestHarness h;
    int receiver = -1;

    void setup() override { h.setUp(); }
    void teardown() override {
        if(receiver >= 0) close(receiver);
        h.tearDown();
    }

    // Arguments use controller-space up-positive Y. Android reports down-positive Y.
    void motion(float lx, float ly, float rx, float ry, bool alternateRightAxes = false) {
        GameActivityMotionEvent event = {};
        event.source = AINPUT_SOURCE_JOYSTICK;
        event.pointers[0].values[AMOTION_EVENT_AXIS_X] = lx;
        event.pointers[0].values[AMOTION_EVENT_AXIS_Y] = -ly;
        event.pointers[0].values[alternateRightAxes ? AMOTION_EVENT_AXIS_RX : AMOTION_EVENT_AXIS_Z] = rx;
        event.pointers[0].values[alternateRightAxes ? AMOTION_EVENT_AXIS_RY : AMOTION_EVENT_AXIS_RZ] = -ry;
        h.tr->HandleMotionEvent(&event);
    }

    void monitor(float lx, float ly, float rx, float ry) {
        cJSON* snapshot = cJSON_Parse(h.tr->GetInputMonitor().c_str());
        CHECK(snapshot != nullptr);
        DOUBLES_EQUAL(lx, cJSON_GetObjectItem(snapshot,"leftX")->valuedouble, 0.00001);
        DOUBLES_EQUAL(ly, cJSON_GetObjectItem(snapshot,"leftY")->valuedouble, 0.00001);
        DOUBLES_EQUAL(rx, cJSON_GetObjectItem(snapshot,"rightX")->valuedouble, 0.00001);
        DOUBLES_EQUAL(ry, cJSON_GetObjectItem(snapshot,"rightY")->valuedouble, 0.00001);
        cJSON_Delete(snapshot);
    }

    void encoded(int circleX, int circleY, int cppX, int cppY, const u32* packet = nullptr) {
        u32 words[5] = {};
        if(packet) memcpy(words,packet,sizeof(words));
        else memcpy(words,TransmitterTestAccess::GetFrameBuffer(h.tr),sizeof(words));
        CHECK_EQUAL(circleX, words[2] & 0xfff);
        CHECK_EQUAL(circleY, (words[2] >> 12) & 0xfff);
        CHECK_EQUAL(cppX, (words[3] >> 16) & 0xff);
        CHECK_EQUAL(cppY, (words[3] >> 24) & 0xff);
        CHECK_EQUAL(CPP_MAGIC, words[3] & 0xff);
    }

    bool down(int bit) {
        return !(TransmitterTestAccess::GetFrameData(h.tr)->hidPad & (1u << bit));
    }

    void receiveNextPacket(u32* words) {
        // No pending motion input: settings must affect the next timed UDP frame.
        TransmitterTestAccess::SetSendElapsedMs(h.tr,SEND_FRAME_INTERVAL_MS);
        h.tr->HandleInputEvent();
        CHECK_EQUAL(N3DS_FRAME_SIZE,recv(receiver,words,N3DS_FRAME_SIZE,MSG_DONTWAIT));
    }
};

TEST(StickSwap, BothPhysicalSticksRouteAllCardinalDirectionsIntoTheirOwnEncodings)
{
    struct DirectionCase {
        float lx,ly,rx,ry;
        int normalCircleX,normalCircleY,normalCppX,normalCppY;
        int swappedCircleX,swappedCircleY,swappedCppX,swappedCppY;
    };
    // Fixed protocol coordinates at full travel; C-Stick uses its rotated encoding.
    const DirectionCase directions[] = {
        { 1, 0, 0, 1, 3536,2048,217,217, 2048,3536,217,38 },
        { 0, 1,-1, 0, 2048,3536,38,217, 560,2048,217,217 },
        {-1, 0, 0,-1, 560,2048,38,38, 2048,560,38,217 },
        { 0,-1, 1, 0, 2048,560,217,38, 3536,2048,38,38 }
    };
    for(const auto& d : directions) {
        motion(d.lx,d.ly,d.rx,d.ry);
        h.tr->SetSwapJoysticks(false); h.tr->GenerateFrame();
        monitor(d.lx,d.ly,d.rx,d.ry);
        encoded(d.normalCircleX,d.normalCircleY,d.normalCppX,d.normalCppY);
        h.tr->SetSwapJoysticks(true); h.tr->GenerateFrame();
        monitor(d.rx,d.ry,d.lx,d.ly);
        encoded(d.swappedCircleX,d.swappedCircleY,d.swappedCppX,d.swappedCppY);
        const AxisValue* raw = TransmitterTestAccess::GetJoystick(h.tr);
        DOUBLES_EQUAL(d.lx,raw[JOYSTICK_L].x,0.00001);
        DOUBLES_EQUAL(d.ly,raw[JOYSTICK_L].y,0.00001);
        DOUBLES_EQUAL(d.rx,raw[JOYSTICK_R].x,0.00001);
        DOUBLES_EQUAL(d.ry,raw[JOYSTICK_R].y,0.00001);
    }
}

TEST(StickSwap, TogglingSwapRegeneratesNextUdpPacketWithoutAnotherMotionEvent)
{
    receiver = socket(AF_INET,SOCK_DGRAM,0);
    CHECK(receiver >= 0);
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_port = htons(N3DS_UDP_PORT);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    CHECK_EQUAL(0,bind(receiver,reinterpret_cast<sockaddr*>(&address),sizeof(address)));
    h.tr->SetCfgIP("127.0.0.1");
    motion(1,0,0,1);
    u32 packet[5] = {};
    receiveNextPacket(packet);
    encoded(3536,2048,217,217,packet);
    h.tr->SetSwapJoysticks(true);
    receiveNextPacket(packet);
    monitor(0,1,1,0);
    encoded(2048,3536,217,38,packet);
    h.tr->SetSwapJoysticks(false);
    receiveNextPacket(packet);
    monitor(1,0,0,1);
    encoded(3536,2048,217,217,packet);
}

TEST(StickSwap, RightStickConversionsUseLogicalRightAfterSwap)
{
    h.tr->SetSwapJoysticks(true);
    for(int mode=1;mode<=3;++mode) {
        h.tr->SetRightStickMode(mode);
        motion(0.8f,0,0,0.4f); h.tr->GenerateFrame();
        CHECK(down(mode == 1 ? N3DS_BUTTON_RIGHT : N3DS_BUTTON_A));
        CHECK_FALSE(down(N3DS_BUTTON_UP));
        CHECK_EQUAL(CPP_STATE_NEUTRAL,TransmitterTestAccess::GetFrameData(h.tr)->cppState);
        CHECK_EQUAL(mode == 3 ? 3833 : 2048,
                    TransmitterTestAccess::GetFrameData(h.tr)->circlePadState & 0xfff);
        motion(0,0,1,0); h.tr->GenerateFrame();
        CHECK_EQUAL(HID_PAD_NEUTRAL,TransmitterTestAccess::GetFrameData(h.tr)->hidPad);
        CHECK_EQUAL(3536,TransmitterTestAccess::GetFrameData(h.tr)->circlePadState & 0xfff);
        monitor(1,0,0,0);
    }
}

TEST(StickSwap, PhysicalRangesFollowSwapTransitionsAndKeepEditedValues)
{
    h.tr->SetStickRangePercent(731);
    h.tr->SetCppRangePercent(655);
    h.tr->SetSwapJoysticks(true);
    CHECK_EQUAL(655,h.tr->GetStickRangePercent());
    CHECK_EQUAL(731,h.tr->GetCppRangePercent());
    h.tr->SetSwapJoysticks(true);
    CHECK_EQUAL(655,h.tr->GetStickRangePercent());
    CHECK_EQUAL(731,h.tr->GetCppRangePercent());
    // Edit BOTH current sliders while swapped; switching off exchanges these
    // current values, rather than restoring either value from before the edits.
    h.tr->SetStickRangePercent(812);
    h.tr->SetCppRangePercent(684);
    CHECK_EQUAL(812,h.tr->GetStickRangePercent());
    CHECK_EQUAL(684,h.tr->GetCppRangePercent());
    h.tr->SetSwapJoysticks(false);
    CHECK_EQUAL(684,h.tr->GetStickRangePercent());
    CHECK_EQUAL(812,h.tr->GetCppRangePercent());
    CHECK_EQUAL(1017,h.tr->GetStickRange());
    CHECK_EQUAL(103,h.tr->GetCppRange());
    h.tr->SetSwapJoysticks(false);
    CHECK_EQUAL(684,h.tr->GetStickRangePercent());
    CHECK_EQUAL(812,h.tr->GetCppRangePercent());
    h.tr->SetSwapJoysticks(true);
    CHECK_EQUAL(812,h.tr->GetStickRangePercent());
    CHECK_EQUAL(684,h.tr->GetCppRangePercent());
}

TEST(StickSwap, EncodedOutputUsesTheRangeOfItsPhysicalSourceAcrossToggles)
{
    h.tr->SetStickRangePercent(731);
    h.tr->SetCppRangePercent(655);
    motion(1,0,0,1); h.tr->GenerateFrame();
    encoded(3135,2048,186,186);
    h.tr->SetSwapJoysticks(true); h.tr->GenerateFrame();
    monitor(0,1,1,0);
    encoded(2048,3022,193,62);
    h.tr->SetStickRangePercent(812); h.tr->GenerateFrame();
    encoded(2048,3256,193,62);
    h.tr->SetSwapJoysticks(false); h.tr->GenerateFrame();
    monitor(1,0,0,1);
    encoded(3135,2048,200,200);
}

TEST(StickSwap, YInversionStaysLogicalWhilePhysicalRangesFollowTheSwappedSources)
{
    h.tr->SetStickRangePercent(500);
    h.tr->SetCppRangePercent(750);
    h.tr->SetInvertY(true);
    h.tr->SetSwapJoysticks(true);
    CHECK(h.tr->GetInvertY());
    CHECK_FALSE(h.tr->GetInvertCppY());
    motion(0.5f,0.25f,-0.25f,-0.5f); h.tr->GenerateFrame();
    monitor(-0.25f,0.5f,0.5f,0.25f);
    encoded(1769,2606,161,116);
    h.tr->SetInvertCppY(true); h.tr->GenerateFrame();
    monitor(-0.25f,0.5f,0.5f,-0.25f);
    encoded(1769,2606,139,94);
    h.tr->SetInvertY(false); h.tr->GenerateFrame();
    monitor(-0.25f,-0.5f,0.5f,-0.25f);
    encoded(1769,1490,139,94);
    h.tr->SetSwapJoysticks(false);
    CHECK_FALSE(h.tr->GetInvertY());
    CHECK(h.tr->GetInvertCppY());
}

TEST(StickSwap, AlternateRightAxesKeepTheSameSwappedDirections)
{
    h.tr->SetSwapJoysticks(true);
    motion(1,0,0,-1,true); h.tr->GenerateFrame();
    monitor(0,-1,1,0);
    encoded(2048,560,217,38);
}

TEST(StickSwap, SwapAndOutputSettingsSurviveNativeRestart)
{
    h.tr->SetSwapJoysticks(true);
    h.tr->SetInvertY(true);
    h.tr->SetCppRangePercent(750);
    CHECK_EQUAL(Transmitter::OK,h.tr->SaveConfig());
    h.tr->DestroyInstance();
    h.tr = Transmitter::CreateInstance(&h.stubApp);
    CHECK(h.tr->GetSwapJoysticks());
    CHECK(h.tr->GetInvertY());
    CHECK_EQUAL(750,h.tr->GetCppRangePercent());
    motion(1,0,0,1); h.tr->GenerateFrame();
    monitor(0,-1,1,0);
    encoded(2048,560,195,60);
}
