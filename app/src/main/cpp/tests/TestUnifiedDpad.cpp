#include "Transmitter.h"
#include <fstream>
#include <sstream>
#include "TestHelpers.h"
#include "CppUTest/TestHarness.h"
#include "cJSON.h"

TEST_GROUP(UnifiedDpad)
{
    TransmitterTestHarness h;
    void setup() override { h.setUp(); }
    void teardown() override { h.tearDown(); }
    void parse(const char* text) { cJSON* root=cJSON_Parse(text); CHECK(root); h.tr->ParseJsonConfig(root); cJSON_Delete(root); }
    bool down(int offset) { h.tr->GenerateFrame(); return !(TransmitterTestAccess::GetFrameData(h.tr)->hidPad & (1u<<offset)); }
};

TEST(UnifiedDpad, ScanAliasesAndKeyCodesUseTheSameIndicesWithScanPriority)
{
    for(int i=0;i<4;++i) {
        GameActivityKeyEvent event={}; event.keyCode=GAMEPAD_BUTTON_A; event.scanCode=544+i;
        CHECK_EQUAL(INPUT_KEY_INDEX_UP+i,h.tr->GetInputKeyIndex(&event));
        event.scanCode=0; event.keyCode=19+i;
        CHECK_EQUAL(INPUT_KEY_INDEX_UP+i,h.tr->GetInputKeyIndex(&event));
    }
}

TEST(UnifiedDpad, ChangingEventFormatDoesNotChangeTheMapping)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_UP,N3DS_KEY_INDEX_A);
    h.pressScanCode(544); CHECK(down(N3DS_BUTTON_A));
    CHECK_EQUAL(N3DS_KEY_INDEX_A,h.tr->GetKeyMapping(INPUT_KEY_INDEX_UP));
    h.releaseKey(GAMEPAD_BUTTON_UP); CHECK_FALSE(down(N3DS_BUTTON_A));
    h.pressKey(GAMEPAD_BUTTON_UP); CHECK(down(N3DS_BUTTON_A));
    h.releaseKey(0,544); CHECK_FALSE(down(N3DS_BUTTON_A));
}

TEST(UnifiedDpad, CaptureConflictAndNoneAreSharedByBothEventFormats)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A); h.pressScanCode(544);
    CHECK_EQUAL(INPUT_KEY_INDEX_UP,TransmitterTestAccess::GetConflictInput(h.tr));
    h.tr->ResolveKeyConflict(true,h.tr->GetCaptureSessionId());
    CHECK_EQUAL(N3DS_KEY_INDEX_A,h.tr->GetKeyMapping(INPUT_KEY_INDEX_UP));
    h.releaseKey(0,544); h.pressKey(GAMEPAD_BUTTON_UP); CHECK(down(N3DS_BUTTON_A));
    h.tr->SelectKeyMapping(N3DS_KEY_INDEX_A,-1);
    h.releaseKey(GAMEPAD_BUTTON_UP); h.pressScanCode(544); CHECK_FALSE(down(N3DS_BUTTON_A));
}

TEST(UnifiedDpad, LegacyJoyconAliasesWinCollisionOnlyDuringMigration)
{
    parse(R"({"keyMapMode":1,"ctrlType":1,"keyMappings":{"A":19,"B":12,"+↑":-1}})");
    CHECK_EQUAL(N3DS_KEY_INDEX_A,h.tr->GetKeyMapping(INPUT_KEY_INDEX_UP));
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID,h.tr->GetKeyMapping(INPUT_KEY_INDEX_B));
    h.tr->SaveConfig(); h.tr->LoadConfig();
    CHECK_EQUAL(N3DS_KEY_INDEX_A,h.tr->GetKeyMapping(INPUT_KEY_INDEX_UP));
    h.tr->SetKeyMapMode(KEYMAP_MODE_SIMPLE); h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    CHECK_EQUAL(N3DS_KEY_INDEX_A,h.tr->GetKeyMapping(INPUT_KEY_INDEX_UP));
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID,h.tr->GetKeyMapping(INPUT_KEY_INDEX_B));
}

TEST(UnifiedDpad, LegacyGenericAliasesWinCollisionWhenTypeIsAbsent)
{
    parse(R"({"keyMapMode":1,"keyMappings":{"A":19,"B":12,"+↑":-1}})");
    CHECK_EQUAL(N3DS_KEY_INDEX_B,h.tr->GetKeyMapping(INPUT_KEY_INDEX_UP));
}

TEST(UnifiedDpad, OldComboAliasesNormalizeBeforeValidationAndCollapsedComboIsDisabled)
{
    parse(R"({"comboKey1":19,"comboKey2":22,"mapShut":true})");
    CHECK_EQUAL(INPUT_KEY_INDEX_UP, TransmitterTestAccess::GetConfig(h.tr)->gamepadCfg.shutKeys[0]);
    CHECK_EQUAL(INPUT_KEY_INDEX_RIGHT, TransmitterTestAccess::GetConfig(h.tr)->gamepadCfg.shutKeys[1]);
    parse(R"({"comboKey1":19,"comboKey2":12})");
    h.pressScanCode(544); h.tr->GenerateFrame();
    CHECK_EQUAL(0, TransmitterTestAccess::GetFrameData(h.tr)->interfaceButtons & (1u<<N3DS_BUTTON_SHUTDOWN));
}

TEST(UnifiedDpad, SimpleModeSaveCanonicalizesPreservedLegacyCustomProfile)
{
    std::ofstream file(std::string(h.tempDir)+"/config.json");
    file << R"({"keyMapMode":0,"ctrlType":1,"keyMappings":{"A":19,"B":12,"+↑":-1}})"; file.close();
    h.tr->LoadConfig(); h.tr->SaveConfig();
    std::ifstream saved(std::string(h.tempDir)+"/config.json"); std::stringstream text; text<<saved.rdbuf();
    cJSON* root=cJSON_Parse(text.str().c_str()); CHECK(root);
    cJSON* mappings=cJSON_GetObjectItem(root,"keyMappings");
    CHECK_EQUAL(12,cJSON_GetObjectItem(mappings,"A")->valueint);
    CHECK_EQUAL(-1,cJSON_GetObjectItem(mappings,"B")->valueint);
    CHECK(cJSON_GetObjectItem(root,"ctrlType")==nullptr); cJSON_Delete(root);
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    CHECK_EQUAL(N3DS_KEY_INDEX_A,h.tr->GetKeyMapping(INPUT_KEY_INDEX_UP));
}

TEST(UnifiedDpad, NewSchemaInvalidInputIsNotReinterpretedAsOldUpAlias)
{
    parse(R"({"version":2,"ctrlType":1,"keyMapMode":1,"comboKey1":12,"comboKey2":19,"mapShut":true,"keyMappings":{"A":19,"+↑":-1}})");
    CHECK_EQUAL(19,MAX_INPUT_KEY_INDEX);
    CHECK_EQUAL(INPUT_KEY_INDEX_INVALID,TransmitterTestAccess::GetConfig(h.tr)->gamepadCfg.shutKeys[1]);
    h.pressScanCode(544); h.tr->GenerateFrame();
    CHECK_EQUAL(0,TransmitterTestAccess::GetFrameData(h.tr)->interfaceButtons & (1u<<N3DS_BUTTON_SHUTDOWN));
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID,h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
}

TEST(UnifiedDpad, LegacyInvalidSentinelAndComboSurviveRepeatedSaveLoad)
{
    parse(R"({"comboKey1":19,"comboKey2":23,"mapShut":true})");
    for(int i=0;i<2;++i) {
        CHECK_EQUAL(INPUT_KEY_INDEX_UP,TransmitterTestAccess::GetConfig(h.tr)->gamepadCfg.shutKeys[0]);
        CHECK_EQUAL(INPUT_KEY_INDEX_INVALID,TransmitterTestAccess::GetConfig(h.tr)->gamepadCfg.shutKeys[1]);
        h.tr->SaveConfig(); h.tr->LoadConfig();
    }
}

TEST(UnifiedDpad, DirectionReleaseUsesOneLogicalStateWithoutSourceReferenceCounting)
{
    GameActivityMotionEvent event={}; event.source=AINPUT_SOURCE_JOYSTICK;
    event.deviceId=11; event.pointers[0].values[AMOTION_EVENT_AXIS_HAT_X]=1;
    h.tr->HandleMotionEvent(&event); CHECK(down(N3DS_BUTTON_RIGHT));
    h.releaseKey(GAMEPAD_BUTTON_RIGHT); CHECK_FALSE(down(N3DS_BUTTON_RIGHT));
    event.deviceId=22; event.pointers[0].values[AMOTION_EVENT_AXIS_HAT_X]=-1;
    h.tr->HandleMotionEvent(&event);
    CHECK(down(N3DS_BUTTON_LEFT)); CHECK_FALSE(down(N3DS_BUTTON_RIGHT));
    event.pointers[0].values[AMOTION_EVENT_AXIS_HAT_X]=0;
    h.tr->HandleMotionEvent(&event); CHECK_FALSE(down(N3DS_BUTTON_LEFT));
}

TEST(UnifiedDpad, CapturedDiagonalDoesNotLeakUntilAReleasedDirectionIsPressedAgain)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.tr->SelectKeyMapping(N3DS_KEY_INDEX_RIGHT,-1);
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);
    GameActivityMotionEvent event={}; event.source=AINPUT_SOURCE_JOYSTICK;
    event.pointers[0].values[AMOTION_EVENT_AXIS_HAT_X]=1;
    event.pointers[0].values[AMOTION_EVENT_AXIS_HAT_Y]=-1;
    h.tr->HandleMotionEvent(&event);
    CHECK_EQUAL(N3DS_KEY_INDEX_A,h.tr->GetKeyMapping(INPUT_KEY_INDEX_RIGHT));
    CHECK_FALSE(down(N3DS_BUTTON_A)); CHECK_FALSE(down(N3DS_BUTTON_UP));
    h.tr->HandleMotionEvent(&event); CHECK_FALSE(down(N3DS_BUTTON_A));
    event.pointers[0].values[AMOTION_EVENT_AXIS_HAT_X]=0; event.pointers[0].values[AMOTION_EVENT_AXIS_HAT_Y]=0;
    h.tr->HandleMotionEvent(&event);
    event.pointers[0].values[AMOTION_EVENT_AXIS_HAT_X]=1; event.pointers[0].values[AMOTION_EVENT_AXIS_HAT_Y]=-1;
    h.tr->HandleMotionEvent(&event);
    CHECK(down(N3DS_BUTTON_A)); CHECK(down(N3DS_BUTTON_UP));
}

TEST(UnifiedDpad, NonJoyconLegacyTypesUseTheSameGenericAliasPriority)
{
    for(int type : {0,2,-1,999}) {
        std::string json=std::string("{\"keyMapMode\":1,\"ctrlType\":")+std::to_string(type)+",\"keyMappings\":{\"A\":19,\"B\":12,\"+↑\":-1}}";
        parse(json.c_str());
        CHECK_EQUAL(N3DS_KEY_INDEX_B,h.tr->GetKeyMapping(INPUT_KEY_INDEX_UP));
        CHECK_EQUAL(N3DS_KEY_INDEX_INVALID,h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
    }
}

TEST(UnifiedDpad, MigrationProtectsSpecialDefaultsAndKeepsExplicitNone)
{
    parse(R"({"keyMapMode":1,"ctrlType":1,"keyMappings":{"A":16,"X":17,"Y":18,"B":19,"+↑":-1},"disabledOutputs":{"B":true}})");
    CHECK_EQUAL(N3DS_KEY_INDEX_HOME,h.tr->GetKeyMapping(INPUT_KEY_INDEX_HOME));
    CHECK_EQUAL(N3DS_KEY_INDEX_POWER,h.tr->GetKeyMapping(INPUT_KEY_INDEX_SHARE));
    CHECK_EQUAL(N3DS_KEY_INDEX_POWER,h.tr->GetKeyMapping(INPUT_KEY_INDEX_SCRSHOT));
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID,h.tr->GetKeyMapping(INPUT_KEY_INDEX_UP));
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID,h.tr->GetKeyMapping(INPUT_KEY_INDEX_B));
    h.tr->SaveConfig(); h.tr->LoadConfig();
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID,h.tr->GetKeyMapping(INPUT_KEY_INDEX_UP));
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID,h.tr->GetKeyMapping(INPUT_KEY_INDEX_B));
}

TEST(UnifiedDpad, PendingHatCaptureConflictDoesNotTransmitDirections)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);
    GameActivityMotionEvent event={}; event.source=AINPUT_SOURCE_JOYSTICK;
    event.pointers[0].values[AMOTION_EVENT_AXIS_HAT_X]=1;
    event.pointers[0].values[AMOTION_EVENT_AXIS_HAT_Y]=-1;
    h.tr->HandleMotionEvent(&event);
    CHECK(gLastCaptureConflict);
    h.tr->GenerateFrame();
    CHECK_EQUAL(HID_PAD_NEUTRAL,TransmitterTestAccess::GetFrameData(h.tr)->hidPad);
    h.tr->ResolveKeyConflict(true,h.tr->GetCaptureSessionId());
    h.tr->HandleMotionEvent(&event);
    CHECK_FALSE(down(N3DS_BUTTON_A)); CHECK_FALSE(down(N3DS_BUTTON_UP));
}

