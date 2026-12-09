#include "Transmitter.h"
#include "CppUTest/TestHarness.h"
#include "TestHelpers.h"
#include "cJSON.h"

TEST_GROUP(TransmitterInputOptions)
{
    TransmitterTestHarness h;
    void setup() override { h.setUp(); }
    void teardown() override { h.tearDown(); }
    void config(const char* json) {
        cJSON* root = cJSON_Parse(json);
        CHECK(root != nullptr);
        h.tr->ParseJsonConfig(root);
        cJSON_Delete(root);
    }
    void motion(float x, float y, float hx = 0, float hy = 0, int device = 0) {
        GameActivityMotionEvent event = {};
        event.deviceId = device;
        event.source = AINPUT_SOURCE_JOYSTICK;
        event.pointers[0].values[AMOTION_EVENT_AXIS_Z] = x;
        event.pointers[0].values[AMOTION_EVENT_AXIS_RZ] = -y;
        event.pointers[0].values[AMOTION_EVENT_AXIS_HAT_X] = hx;
        event.pointers[0].values[AMOTION_EVENT_AXIS_HAT_Y] = hy;
        h.tr->HandleMotionEvent(&event);
        h.tr->GenerateFrame();
    }
    bool down(int bit) { return !(TransmitterTestAccess::GetFrameData(h.tr)->hidPad & (1u << bit)); }
};

TEST(TransmitterInputOptions, DpadConversionForcesCStickOffAndChangesDirectionWithoutSticking)
{
    config("{\"rightStickMode\":1,\"disableCStick\":false}");
    motion(0.8f, 0.8f);
    CHECK(down(N3DS_BUTTON_RIGHT)); CHECK(down(N3DS_BUTTON_UP));
    CHECK_EQUAL(CPP_STATE_NEUTRAL, TransmitterTestAccess::GetFrameData(h.tr)->cppState);
    motion(-0.8f, 0);
    CHECK(down(N3DS_BUTTON_LEFT)); CHECK_FALSE(down(N3DS_BUTTON_RIGHT)); CHECK_FALSE(down(N3DS_BUTTON_UP));
    motion(0, 0);
    CHECK_EQUAL(HID_PAD_NEUTRAL, TransmitterTestAccess::GetFrameData(h.tr)->hidPad);
}

TEST(TransmitterInputOptions, FaceConversionAndPhysicalPressHaveIndependentLifetimes)
{
    config("{\"rightStickMode\":2}");
    motion(0.8f, 0.8f);
    CHECK(down(N3DS_BUTTON_A)); CHECK(down(N3DS_BUTTON_X));
    h.pressKey(GAMEPAD_BUTTON_A);
    motion(0, 0);
    CHECK(down(N3DS_BUTTON_A)); CHECK_FALSE(down(N3DS_BUTTON_X));
    h.releaseKey(GAMEPAD_BUTTON_A); h.tr->GenerateFrame();
    CHECK_FALSE(down(N3DS_BUTTON_A));
}

TEST(TransmitterInputOptions, SmashDoesNotOverwriteStoredLeftStickAndRestoresIt)
{
    config("{\"rightStickMode\":3}");
    AxisValue* axes = TransmitterTestAccess::GetJoystick(h.tr);
    axes[JOYSTICK_L] = {0.2f, 0.3f}; axes[JOYSTICK_R] = {0.8f, 0};
    h.tr->GenerateFrame();
    CHECK(down(N3DS_BUTTON_A));
    CHECK_EQUAL(3833, TransmitterTestAccess::GetFrameData(h.tr)->circlePadState & 0xfff);
    DOUBLES_EQUAL(0.2f, axes[JOYSTICK_L].x, 0.0001);
    axes[JOYSTICK_R] = {0,0}; h.tr->GenerateFrame();
    CHECK_FALSE(down(N3DS_BUTTON_A));
    CHECK_EQUAL(2345, TransmitterTestAccess::GetFrameData(h.tr)->circlePadState & 0xfff);
}

TEST(TransmitterInputOptions, DisableCIsImmediateAndKeepsShoulderButtons)
{
    motion(0.8f, 0.2f);
    config("{\"disableCStick\":true}");
    h.pressKey(GAMEPAD_BUTTON_LT); h.tr->GenerateFrame();
    FrameData* f = TransmitterTestAccess::GetFrameData(h.tr);
    CHECK_EQUAL(CPP_STATE_NEUTRAL | (1u << (N3DS_BUTTON_ZL + 8)), f->cppState);
}

TEST(TransmitterInputOptions, IndependentYInversionAndSafeOutputScaling)
{
    config("{\"invertY\":true,\"invertCppY\":true,\"stickRangePercentTenths\":750,\"cppRangePercentTenths\":750}");
    AxisValue* axes = TransmitterTestAccess::GetJoystick(h.tr);
    axes[JOYSTICK_L] = {0.5f, 0.25f}; axes[JOYSTICK_R] = {0, 1};
    h.tr->GenerateFrame();
    FrameData* f = TransmitterTestAccess::GetFrameData(h.tr);
    CHECK_EQUAL(2606, f->circlePadState & 0xfff);
    CHECK_EQUAL(1769, (f->circlePadState >> 12) & 0xfff);
    CHECK_EQUAL(60, (f->cppState >> 16) & 0xff);
    CHECK_EQUAL(60, (f->cppState >> 24) & 0xff);
    config("{\"stickRange\":4095,\"cppRange\":255}");
    axes[JOYSTICK_L] = {-1000000,1000000}; axes[JOYSTICK_R] = {-1000000,1000000}; h.tr->GenerateFrame();
    CHECK_EQUAL(560, f->circlePadState & 0xfff);
    CHECK_EQUAL(560, (f->circlePadState >> 12) & 0xfff);
    CHECK_EQUAL(0, (f->cppState >> 16) & 0xff);
}

TEST(TransmitterInputOptions, HatThresholdAndOppositeDirectionTransition)
{
    motion(0,0,0.75f,-0.75f);
    CHECK(down(N3DS_BUTTON_RIGHT)); CHECK(down(N3DS_BUTTON_UP));
    motion(0,0,-0.8f,0);
    CHECK(down(N3DS_BUTTON_LEFT)); CHECK_FALSE(down(N3DS_BUTTON_RIGHT)); CHECK_FALSE(down(N3DS_BUTTON_UP));
}

TEST(TransmitterInputOptions, NeutralHatDoesNotReleasePhysicalDpad)
{
    h.pressKey(GAMEPAD_BUTTON_RIGHT);
    motion(0,0);
    CHECK(down(N3DS_BUTTON_RIGHT));
}

TEST(TransmitterInputOptions, ModeExclusivityAndManualDisablePreference)
{
    h.tr->SetRightStickMode(1); CHECK(h.tr->GetDisableCStick());
    h.tr->SetDisableCStick(false); CHECK(h.tr->GetDisableCStick());
    motion(0.8f,0); CHECK(down(N3DS_BUTTON_RIGHT));
    h.tr->SetRightStickMode(2); h.tr->GenerateFrame();
    CHECK(down(N3DS_BUTTON_A)); CHECK_FALSE(down(N3DS_BUTTON_RIGHT));
    h.tr->SetRightStickMode(0); CHECK_FALSE(h.tr->GetDisableCStick());
    h.tr->SetDisableCStick(true); h.tr->SetRightStickMode(3); h.tr->SetRightStickMode(0);
    CHECK(h.tr->GetDisableCStick());
    h.tr->SetRightStickMode(99); CHECK_EQUAL(0,h.tr->GetRightStickMode());
}

TEST(TransmitterInputOptions, ParameterBoundsAndConfigRoundTrip)
{
    h.tr->SetRightStickMode(2); h.tr->SetDisableCStick(false);
    h.tr->SetInvertY(true); h.tr->SetInvertCppY(true);
    h.tr->SetStickRange(2040); h.tr->SetCppRange(200);
    h.tr->SetStickRange(-1); h.tr->SetCppRange(256);
    CHECK_EQUAL(1488,h.tr->GetStickRange()); CHECK_EQUAL(127,h.tr->GetCppRange());
    CHECK_EQUAL(Transmitter::OK,h.tr->SaveConfig());
    h.tr->LoadConfig();
    CHECK_EQUAL(2,h.tr->GetRightStickMode()); CHECK(h.tr->GetDisableCStick());
    CHECK(h.tr->GetInvertY()); CHECK(h.tr->GetInvertCppY());
    CHECK_EQUAL(1488,h.tr->GetStickRange()); CHECK_EQUAL(127,h.tr->GetCppRange());
    h.tr->SetRightStickMode(0); CHECK_FALSE(h.tr->GetDisableCStick());
}

TEST(TransmitterInputOptions, NoneSurvivesReloadAndModeSwitch)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.tr->SelectKeyMapping(N3DS_KEY_INDEX_RIGHT,-1);
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID,h.tr->GetKeyMapping(INPUT_KEY_INDEX_RIGHT));
    h.tr->LoadConfig();
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID,h.tr->GetKeyMapping(INPUT_KEY_INDEX_RIGHT));
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID,h.tr->GetKeyMapping(INPUT_KEY_INDEX_RIGHT));
    h.tr->SetKeyMapMode(KEYMAP_MODE_SIMPLE);
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID,h.tr->GetKeyMapping(INPUT_KEY_INDEX_RIGHT));
}

TEST(TransmitterInputOptions, OfflineSelectionUsesConflictAndProtectsSpecialKeys)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.tr->SelectKeyMapping(N3DS_KEY_INDEX_X,INPUT_KEY_INDEX_A);
    CHECK_EQUAL(INPUT_KEY_INDEX_A,TransmitterTestAccess::GetConflictInput(h.tr));
    h.tr->ResolveKeyConflict(true,h.tr->GetCaptureSessionId());
    CHECK_EQUAL(N3DS_KEY_INDEX_X,h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
    CHECK_EQUAL(N3DS_KEY_INDEX_A,h.tr->GetKeyMapping(INPUT_KEY_INDEX_X));
    h.tr->SelectKeyMapping(N3DS_KEY_INDEX_A,INPUT_KEY_INDEX_SHARE);
    h.tr->ResolveKeyConflict(true,h.tr->GetCaptureSessionId());
    CHECK_EQUAL(N3DS_KEY_INDEX_POWER,h.tr->GetKeyMapping(INPUT_KEY_INDEX_SHARE));
}

TEST(TransmitterInputOptions, SimpleModeOptionSaveKeepsCustomMappingProfile)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.tr->SelectKeyMapping(N3DS_KEY_INDEX_X,INPUT_KEY_INDEX_L3);
    h.tr->SelectKeyMapping(N3DS_KEY_INDEX_RIGHT,-1);
    h.tr->SetKeyMapMode(KEYMAP_MODE_SIMPLE);
    h.tr->SetStickRange(1000); h.tr->SaveConfig();
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    CHECK_EQUAL(N3DS_KEY_INDEX_X,h.tr->GetKeyMapping(INPUT_KEY_INDEX_L3));
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID,h.tr->GetKeyMapping(INPUT_KEY_INDEX_RIGHT));
}

TEST(TransmitterInputOptions, NoneStopsCurrentlyHeldMappedInput)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.pressKey(GAMEPAD_BUTTON_A); h.tr->GenerateFrame();
    CHECK(down(N3DS_BUTTON_A));
    h.tr->SelectKeyMapping(N3DS_KEY_INDEX_A,-1); h.tr->GenerateFrame();
    CHECK_FALSE(down(N3DS_BUTTON_A));
    h.releaseKey(GAMEPAD_BUTTON_A); h.tr->GenerateFrame();
    CHECK_FALSE(down(N3DS_BUTTON_A));
}

TEST(TransmitterInputOptions, MonitorIncludesRawTriggerAndActualOutput)
{
    GameActivityMotionEvent ev = {};
    ev.deviceId=42; ev.source=AINPUT_SOURCE_JOYSTICK;
    ev.pointers[0].values[AMOTION_EVENT_AXIS_BRAKE]=0.7f;
    h.tr->HandleMotionEvent(&ev); h.tr->GenerateFrame();
    std::string json=h.tr->GetInputMonitor(); cJSON* root=cJSON_Parse(json.c_str());
    CHECK(root != nullptr);
    STRCMP_CONTAINS("42",cJSON_GetObjectItem(root,"lastAxis")->valuestring);
    STRCMP_CONTAINS("ZL",cJSON_GetObjectItem(root,"held")->valuestring);
    STRCMP_CONTAINS("ZL",cJSON_GetObjectItem(root,"sent")->valuestring);
    cJSON_Delete(root);
}

TEST(TransmitterInputOptions, HatMappingStaysHeldAcrossRepeatedMotionAndReleases)
{
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_RIGHT,N3DS_KEY_INDEX_A);
    motion(0,0,0.8f,0,7);
    CHECK(down(N3DS_BUTTON_A));
    motion(0.1f,0,0.8f,0,7);
    CHECK(down(N3DS_BUTTON_A));
    motion(0,0,0,0,7);
    CHECK_FALSE(down(N3DS_BUTTON_A));
    motion(0,0,0.8f,0,7);
    CHECK(down(N3DS_BUTTON_A));
}

TEST(TransmitterInputOptions, MappedDpadKeyReleaseDoesNotReappearAfterOtherMotion)
{
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_RIGHT,N3DS_KEY_INDEX_A);
    h.pressKey(GAMEPAD_BUTTON_RIGHT);
    h.tr->GenerateFrame();
    CHECK(down(N3DS_BUTTON_A));
    h.releaseKey(GAMEPAD_BUTTON_RIGHT);
    motion(0,0);
    CHECK_FALSE(down(N3DS_BUTTON_A));
}

TEST(TransmitterInputOptions, AnalogTriggerStaysHeldAcrossRepeatedMotionAndReleases)
{
    GameActivityMotionEvent e={}; e.source=AINPUT_SOURCE_JOYSTICK;
    e.pointers[0].values[AMOTION_EVENT_AXIS_BRAKE]=0.6f;
    h.tr->HandleMotionEvent(&e); h.tr->GenerateFrame();
    CHECK_EQUAL(1u << N3DS_BUTTON_ZL, TransmitterTestAccess::GetFrameData(h.tr)->irButtonsState);
    h.tr->HandleMotionEvent(&e); h.tr->GenerateFrame();
    CHECK_EQUAL(1u << N3DS_BUTTON_ZL, TransmitterTestAccess::GetFrameData(h.tr)->irButtonsState);
    e.pointers[0].values[AMOTION_EVENT_AXIS_BRAKE]=0;
    h.tr->HandleMotionEvent(&e); h.tr->GenerateFrame();
    CHECK_EQUAL(0, TransmitterTestAccess::GetFrameData(h.tr)->irButtonsState);
}

TEST(TransmitterInputOptions, OfflineMappingDoesNotRegainDefaultSourceOnReload)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.tr->SelectKeyMapping(N3DS_KEY_INDEX_X,INPUT_KEY_INDEX_L3);
    for(int attempt=0;attempt<2;++attempt) {
        h.tr->SaveConfig(); h.tr->LoadConfig();
        CHECK_EQUAL(N3DS_KEY_INDEX_X,h.tr->GetKeyMapping(INPUT_KEY_INDEX_L3));
        CHECK_EQUAL(N3DS_KEY_INDEX_INVALID,h.tr->GetKeyMapping(INPUT_KEY_INDEX_X));
    }
    h.tr->SetKeyMapMode(KEYMAP_MODE_SIMPLE); h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    CHECK_EQUAL(N3DS_KEY_INDEX_X,h.tr->GetKeyMapping(INPUT_KEY_INDEX_L3));
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID,h.tr->GetKeyMapping(INPUT_KEY_INDEX_X));
}
