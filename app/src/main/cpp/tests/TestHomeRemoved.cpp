#include "CppUTest/TestHarness.h"
#include "TestHelpers.h"
#include "cJSON.h"
#include <fstream>
#include <iterator>

TEST_GROUP(HomeRemoved)
{
    TransmitterTestHarness h;
    void setup() override { h.setUp(); TransmitterTestAccess::ResetCaptureTracking(); }
    void teardown() override { h.tearDown(); }
    void parse(const char* json) {
        cJSON* root = cJSON_Parse(json);
        CHECK(root != nullptr);
        h.tr->ParseJsonConfig(root);
        cJSON_Delete(root);
    }
};

TEST(HomeRemoved, KeyTablesAreCompactAndHaveNoHomeOrEmptyEntries)
{
    CHECK_EQUAL(18, MAX_INPUT_KEY_INDEX);
    CHECK_EQUAL(16, MAX_N3DS_KEY_INDEX);
    CHECK_EQUAL(16, INPUT_KEY_INDEX_SHARE);
    CHECK_EQUAL(17, INPUT_KEY_INDEX_SCRSHOT);
    CHECK_EQUAL(10, N3DS_KEY_INDEX_POWER);
    CHECK_EQUAL(11, N3DS_KEY_INDEX_UP);
    CHECK_EQUAL(15, N3DS_KEY_INDEX_SHUTDOWN);
    CHECK_EQUAL(N3DS_KEY_INDEX_UP,h.tr->GetKeyMapping(INPUT_KEY_INDEX_UP));
    CHECK_EQUAL(N3DS_KEY_INDEX_DOWN,h.tr->GetKeyMapping(INPUT_KEY_INDEX_DOWN));
    CHECK_EQUAL(N3DS_KEY_INDEX_LEFT,h.tr->GetKeyMapping(INPUT_KEY_INDEX_LEFT));
    CHECK_EQUAL(N3DS_KEY_INDEX_RIGHT,h.tr->GetKeyMapping(INPUT_KEY_INDEX_RIGHT));
    for(int i=0;i<MAX_INPUT_KEY_INDEX;++i) {
        CHECK(gInputKeyTab[i].name[0] != '\0');
        CHECK(strcmp(gInputKeyTab[i].name, "HOME") != 0);
    }
    for(int i=0;i<MAX_N3DS_KEY_INDEX;++i) {
        CHECK(gN3DsKeyTab[i].name[0] != '\0');
        CHECK(strcmp(gN3DsKeyTab[i].name, "HOME") != 0);
    }
}

TEST(HomeRemoved, HistoricalHomeKeycodeIsUnknownAndCannotCapture)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);
    GameActivityKeyEvent event = {};
    event.keyCode = historicalHomeKeyCode;
    event.action = AKEY_EVENT_ACTION_DOWN;
    event.source = AINPUT_SOURCE_GAMEPAD;
    CHECK_EQUAL(INPUT_KEY_INDEX_INVALID, h.tr->GetInputKeyIndex(&event));
    h.tr->HandleKeyEvent(&event);
    CHECK_EQUAL(N3DS_KEY_INDEX_A, TransmitterTestAccess::GetCaptureTarget(h.tr));
    CHECK_EQUAL(0, gCaptureResultCallCount);
    for(int i=0;i<MAX_INPUT_KEY_INDEX;++i)
        CHECK_EQUAL(KEY_STATE_UP, TransmitterTestAccess::GetKeysState(h.tr)[i]);
    h.pressKey(GAMEPAD_BUTTON_L3);
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID, TransmitterTestAccess::GetCaptureTarget(h.tr));
    CHECK_EQUAL(1, gCaptureResultCallCount);
    CHECK_EQUAL(N3DS_KEY_INDEX_A, h.tr->GetKeyMapping(INPUT_KEY_INDEX_L3));
}

TEST(HomeRemoved, DefaultsResetAndQuickSwapsPreserveRemainingSpecialInputs)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.tr->SetInvertAB(true);
    h.tr->SetInvertXY(true);
    h.tr->ResetKeyMapping();
    CHECK_EQUAL(N3DS_KEY_INDEX_POWER, h.tr->GetKeyMapping(INPUT_KEY_INDEX_SHARE));
    CHECK_EQUAL(N3DS_KEY_INDEX_POWER, h.tr->GetKeyMapping(INPUT_KEY_INDEX_SCRSHOT));
    h.tr->SetKeyMapMode(KEYMAP_MODE_SIMPLE);
    CHECK_EQUAL(N3DS_KEY_INDEX_POWER, h.tr->GetKeyMapping(INPUT_KEY_INDEX_SHARE));
}

TEST(HomeRemoved, LegacyHomeBindingsAndFlagAreIgnoredAndOmittedWhenSaved)
{
    parse(R"({"version":2,"keyMapMode":1,"mapHome":true,"mapPower":true,
        "stickRangePercentTenths":753,"keyMappings":{"HOME":0,"A":16,"B":2}})");
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID, h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
    CHECK_EQUAL(N3DS_KEY_INDEX_B, h.tr->GetKeyMapping(INPUT_KEY_INDEX_X));
    CHECK_EQUAL(753, h.tr->GetStickRangePercent());
    CHECK(h.tr->GetPowerMap());
    CHECK_EQUAL(Transmitter::OK, h.tr->SaveConfig());
    std::ifstream file(std::string(h.tempDir) + "/config.json");
    std::string contents((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    cJSON* saved = cJSON_Parse(contents.c_str());
    CHECK(saved != nullptr);
    CHECK_EQUAL(3, cJSON_GetObjectItem(saved,"version")->valueint);
    CHECK(cJSON_GetObjectItem(saved, "mapHome") == nullptr);
    CHECK(cJSON_GetObjectItem(cJSON_GetObjectItem(saved, "keyMappings"), "HOME") == nullptr);
    CHECK(cJSON_GetObjectItem(cJSON_GetObjectItem(saved, "disabledOutputs"), "HOME") == nullptr);
    cJSON_Delete(saved);
    h.tr->LoadConfig();
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID, h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
}

TEST(HomeRemoved, LegacyRemovedComboInputStaysDisabledAfterSaveAndReload)
{
    parse(R"({"version":2,"mapHome":true,"mapShut":true,"comboKey1":16,"comboKey2":11})");
    CHECK_EQUAL(INPUT_KEY_INDEX_INVALID,
        TransmitterTestAccess::GetConfig(h.tr)->gamepadCfg.shutKeys[0]);
    CHECK_EQUAL(Transmitter::OK,h.tr->SaveConfig());
    h.tr->LoadConfig();
    CHECK_EQUAL(INPUT_KEY_INDEX_INVALID,
        TransmitterTestAccess::GetConfig(h.tr)->gamepadCfg.shutKeys[0]);
    h.pressKey(historicalHomeKeyCode);
    h.pressKey(GAMEPAD_BUTTON_L3);
    h.pressKey(GAMEPAD_BUTTON_R3);
    h.tr->GenerateFrame();
    CHECK_EQUAL(0, TransmitterTestAccess::GetFrameData(h.tr)->interfaceButtons);
}

TEST(HomeRemoved, LegacyShareAndCaptureComboIndicesMigrateAndPersist)
{
    parse(R"({"version":2,"mapShut":true,"comboKey1":17,"comboKey2":18})");
    auto* config=TransmitterTestAccess::GetConfig(h.tr);
    CHECK_EQUAL(INPUT_KEY_INDEX_SHARE,config->gamepadCfg.shutKeys[0]);
    CHECK_EQUAL(INPUT_KEY_INDEX_SCRSHOT,config->gamepadCfg.shutKeys[1]);
    CHECK_EQUAL(Transmitter::OK,h.tr->SaveConfig());
    h.tr->LoadConfig();
    CHECK_EQUAL(INPUT_KEY_INDEX_SHARE,config->gamepadCfg.shutKeys[0]);
    CHECK_EQUAL(INPUT_KEY_INDEX_SCRSHOT,config->gamepadCfg.shutKeys[1]);
    h.pressKey(GAMEPAD_BUTTON_SHARE);
    h.pressScanCode(GAMEPAD_BUTTON_SCRSHOT);
    h.tr->GenerateFrame();
    CHECK(TransmitterTestAccess::GetFrameData(h.tr)->interfaceButtons & (1u << N3DS_BUTTON_SHUTDOWN));
}

TEST(HomeRemoved, VersionThreeUsesCurrentCompactIndicesWithoutLegacyRemoval)
{
    parse(R"({"version":3,"mapShut":true,"comboKey1":16,"comboKey2":17})");
    auto* config=TransmitterTestAccess::GetConfig(h.tr);
    CHECK_EQUAL(INPUT_KEY_INDEX_SHARE,config->gamepadCfg.shutKeys[0]);
    CHECK_EQUAL(INPUT_KEY_INDEX_SCRSHOT,config->gamepadCfg.shutKeys[1]);
    h.pressKey(GAMEPAD_BUTTON_SHARE);
    h.pressScanCode(GAMEPAD_BUTTON_SCRSHOT);
    h.tr->GenerateFrame();
    CHECK(TransmitterTestAccess::GetFrameData(h.tr)->interfaceButtons & (1u << N3DS_BUTTON_SHUTDOWN));
}

TEST(HomeRemoved, VersionOneDpadScanIndicesStillMigrate)
{
    parse(R"({"version":1,"keyMapMode":1,"ctrlType":1,"keyMappings":{"A":19,"B":20,"X":21,"Y":22}})");
    CHECK_EQUAL(N3DS_KEY_INDEX_A,h.tr->GetKeyMapping(INPUT_KEY_INDEX_UP));
    CHECK_EQUAL(N3DS_KEY_INDEX_B,h.tr->GetKeyMapping(INPUT_KEY_INDEX_DOWN));
    CHECK_EQUAL(N3DS_KEY_INDEX_X,h.tr->GetKeyMapping(INPUT_KEY_INDEX_LEFT));
    CHECK_EQUAL(N3DS_KEY_INDEX_Y,h.tr->GetKeyMapping(INPUT_KEY_INDEX_RIGHT));
}

TEST(HomeRemoved, CompactOutputIndicesDoNotChangeAnyWireOffsetsOrEmitTheRemovedBit)
{
    h.tr->SetPowerMap(true);
    h.tr->SetPowerOffMap(true);
    h.tr->GenerateFrame();
    for(int i=0;i<MAX_N3DS_KEY_INDEX;++i)
        h.tr->OutputKeyIndexToFrameData(static_cast<N3DS_KEY_INDEX>(i));
    const auto* frame=TransmitterTestAccess::GetFrameData(h.tr);
    CHECK_EQUAL(0,frame->interfaceButtons & (1u << historicalHomeWireBit));
    CHECK(frame->interfaceButtons & (1u << 1));
    CHECK(frame->interfaceButtons & (1u << 2));
    CHECK_EQUAL(1,N3DS_BUTTON_POWER);
    CHECK_EQUAL(2,N3DS_BUTTON_SHUTDOWN);
    CHECK_EQUAL(20,N3DS_FRAME_SIZE);
}
