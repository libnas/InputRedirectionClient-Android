#include "Transmitter.h"
#include "CppUTest/TestHarness.h"
#include "TestHelpers.h"
#include <cstring>
#include <cstdio>
#include <unistd.h>
#include <cmath>

// Define ResetCaptureTracking (declared in TestHelpers.h, globals from mock/JNIAdapt.h)
void TransmitterTestAccess::ResetCaptureTracking() {
    gCaptureResultCallCount = 0;
    gLastCaptureN3dsName = nullptr;
    gLastCapturePhysName = nullptr;
    gLastCaptureConflict = false;
    gLastCaptureConflictN3dsName = nullptr;
}

TEST_GROUP(TransmitterFunctional)
{
    TransmitterTestHarness h;

    void setup() override {
        h.setUp();
        TransmitterTestAccess::ResetCaptureTracking();
    }
    void teardown() override { h.tearDown(); }
};


// ==================== Key Capture via HandleKeyEvent ====================

TEST(TransmitterFunctional, Capture_DirectMappingViaHandleKeyEvent)
{
    // A already maps to A (default). Capture A, press A → no conflict.
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);

    GameActivityKeyEvent ev = {};
    ev.keyCode = GAMEPAD_BUTTON_A;
    ev.action = AKEY_EVENT_ACTION_DOWN;
    ev.source = AINPUT_SOURCE_GAMEPAD;
    h.tr->HandleKeyEvent(&ev);

    // Capture should exit
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID, TransmitterTestAccess::GetCaptureTarget(h.tr));
    // onCaptureResult called with no conflict
    CHECK_EQUAL(1, gCaptureResultCallCount);
    CHECK_FALSE(gLastCaptureConflict);
    // Mapping unchanged: A → A
    CHECK_EQUAL(N3DS_KEY_INDEX_A, h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
}

TEST(TransmitterFunctional, Capture_UnmappedKeyDisplacesOldMapping)
{
    // L3 is unmapped (N3DS_KEY_INDEX_INVALID). Capture X, press L3.
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_X);

    GameActivityKeyEvent ev = {};
    ev.keyCode = GAMEPAD_BUTTON_L3;
    ev.action = AKEY_EVENT_ACTION_DOWN;
    ev.source = AINPUT_SOURCE_GAMEPAD;
    h.tr->HandleKeyEvent(&ev);

    // Capture exited
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID, TransmitterTestAccess::GetCaptureTarget(h.tr));
    // L3 → X
    CHECK_EQUAL(N3DS_KEY_INDEX_X, h.tr->GetKeyMapping(INPUT_KEY_INDEX_L3));
    // Old occupant of X (A) displaced
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID, h.tr->GetKeyMapping(INPUT_KEY_INDEX_X));
    // onCaptureResult: success, no conflict
    CHECK_EQUAL(1, gCaptureResultCallCount);
    CHECK_FALSE(gLastCaptureConflict);
}

TEST(TransmitterFunctional, Capture_ConflictDetected)
{
    // B maps to N3DS_KEY_INDEX_B. Capture A, press B → conflict.
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);

    GameActivityKeyEvent ev = {};
    ev.keyCode = GAMEPAD_BUTTON_B;
    ev.action = AKEY_EVENT_ACTION_DOWN;
    ev.source = AINPUT_SOURCE_GAMEPAD;
    h.tr->HandleKeyEvent(&ev);

    // Capture mode still active (waiting for conflict resolution)
    CHECK_EQUAL(N3DS_KEY_INDEX_A, TransmitterTestAccess::GetCaptureTarget(h.tr));
    // Conflict state recorded
    CHECK_EQUAL(INPUT_KEY_INDEX_B, TransmitterTestAccess::GetConflictInput(h.tr));
    CHECK_EQUAL(N3DS_KEY_INDEX_B, TransmitterTestAccess::GetConflictOldN3ds(h.tr));
    // onCaptureResult: conflict=true
    CHECK_EQUAL(1, gCaptureResultCallCount);
    CHECK(gLastCaptureConflict);
    STRCMP_EQUAL("B", gLastCaptureConflictN3dsName);
    // Mapping unchanged (waiting for resolve)
    CHECK_EQUAL(N3DS_KEY_INDEX_B, h.tr->GetKeyMapping(INPUT_KEY_INDEX_B));
}

TEST(TransmitterFunctional, Capture_RepeatCountIgnored)
{
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);

    GameActivityKeyEvent ev = {};
    ev.keyCode = GAMEPAD_BUTTON_B;
    ev.scanCode = 0;
    ev.action = AKEY_EVENT_ACTION_DOWN;
    ev.source = AINPUT_SOURCE_GAMEPAD;
    ev.repeatCount = 1;  // repeated event
    h.tr->HandleKeyEvent(&ev);

    // Capture still active, no result called
    CHECK_EQUAL(N3DS_KEY_INDEX_A, TransmitterTestAccess::GetCaptureTarget(h.tr));
    CHECK_EQUAL(0, gCaptureResultCallCount);
}

TEST(TransmitterFunctional, Capture_NongamepadSourceIgnored)
{
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);

    GameActivityKeyEvent ev = {};
    ev.keyCode = GAMEPAD_BUTTON_A;
    ev.action = AKEY_EVENT_ACTION_DOWN;
    ev.source = 0;  // not a gamepad
    h.tr->HandleKeyEvent(&ev);

    // Capture still active, no result
    CHECK_EQUAL(N3DS_KEY_INDEX_A, TransmitterTestAccess::GetCaptureTarget(h.tr));
    CHECK_EQUAL(0, gCaptureResultCallCount);
}

// ==================== InvertAB / InvertXY Effect on Frame ====================

TEST(TransmitterFunctional, InvertAB_SwapsABInFrame)
{
    h.tr->SetInvertAB(true);

    // Press A physical → should produce N3DS B (bit 1 cleared, not bit 0)
    h.pressKey(GAMEPAD_BUTTON_A, 0);
    h.tr->GenerateFrame();
    FrameData* fd = TransmitterTestAccess::GetFrameData(h.tr);
    // A bit (0) should remain set, B bit (1) should be cleared
    CHECK((fd->hidPad & (1 << N3DS_BUTTON_A)) != 0);
    CHECK((fd->hidPad & (1 << N3DS_BUTTON_B)) == 0);
}

TEST(TransmitterFunctional, InvertXY_SwapsXYInFrame)
{
    h.tr->SetInvertXY(true);

    // Press X physical → should produce N3DS Y (bit 11 cleared, not bit 10)
    h.pressKey(GAMEPAD_BUTTON_X, 0);
    h.tr->GenerateFrame();
    FrameData* fd = TransmitterTestAccess::GetFrameData(h.tr);
    // X bit (10) should remain set, Y bit (11) should be cleared
    CHECK((fd->hidPad & (1 << N3DS_BUTTON_X)) != 0);
    CHECK((fd->hidPad & (1 << N3DS_BUTTON_Y)) == 0);
}

// ==================== Swap Joysticks Effect on Frame ====================

TEST(TransmitterFunctional, SwapJoysticks_SwapsStickOutput)
{
    h.tr->SetSwapJoysticks(true);

    // Left stick (X,Y) = (0.5, 0.3), right stick (Z,RZ,RX,RY) = (0,0,0,0)
    GameActivityMotionEvent ev = {};
    ev.source = AINPUT_SOURCE_JOYSTICK;
    ev.pointers[0].values[AMOTION_EVENT_AXIS_X] = 0.5f;
    ev.pointers[0].values[AMOTION_EVENT_AXIS_Y] = -0.3f;
    ev.pointers[0].values[AMOTION_EVENT_AXIS_Z] = 0.0f;
    ev.pointers[0].values[AMOTION_EVENT_AXIS_RZ] = 0.0f;
    ev.pointers[0].values[AMOTION_EVENT_AXIS_RX] = 0.0f;
    ev.pointers[0].values[AMOTION_EVENT_AXIS_RY] = 0.0f;
    h.tr->HandleMotionEvent(&ev);
    h.tr->GenerateFrame();

    FrameData* fd = TransmitterTestAccess::GetFrameData(h.tr);
    // With swap: left stick input → JOYSTICK_R → cppState (non-neutral)
    // and JOYSTICK_L is (0,0) → circlePadState neutral
    CHECK_EQUAL(CIRCLE_PAD_NEUTRAL, fd->circlePadState);
    CHECK(fd->cppState != CPP_STATE_NEUTRAL);
}

// ==================== Shutdown Chord ====================

TEST(TransmitterFunctional, ShutdownChord_Disabled)
{
    h.tr->SetPowerOffMap(false);
    // L3 and R3 are unmapped by default (N3DS_KEY_INDEX_INVALID)
    // Only the chord path can produce SHUTDOWN when both are pressed

    TransmitterTestAccess::SetKeyState(h.tr, INPUT_KEY_INDEX_L3, KEY_STATE_DOWN);
    TransmitterTestAccess::SetKeyState(h.tr, INPUT_KEY_INDEX_R3, KEY_STATE_DOWN);
    h.tr->GenerateFrame();

    FrameData* fd = TransmitterTestAccess::GetFrameData(h.tr);
    // mapShut=false → chord guard blocks SHUTDOWN output
    CHECK_EQUAL(0, fd->interfaceButtons & (1 << N3DS_BUTTON_SHUTDOWN));
}

// ==================== Combined Multi-Section Keys ====================

TEST(TransmitterFunctional, CombinedKeys_ThreeFrameSections)
{
    // A (FIRST), ZL (FOURTH), HOME (FIFTH) simultaneously
    h.tr->SetHomeMap(true);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_HOME, N3DS_KEY_INDEX_HOME);

    h.pressKey(GAMEPAD_BUTTON_A, 0);
    h.pressKey(GAMEPAD_BUTTON_LT, 0);   // LT → ZL (FOURTH)
    h.pressKey(GAMEPAD_BUTTON_HOME, 0);  // HOME (FIFTH)
    h.tr->GenerateFrame();

    FrameData* fd = TransmitterTestAccess::GetFrameData(h.tr);
    // hidPad: A bit cleared
    CHECK((fd->hidPad & (1 << N3DS_BUTTON_A)) == 0);
    // irButtonsState: ZL bit set
    CHECK((fd->irButtonsState & (1 << N3DS_BUTTON_ZL)) != 0);
    // interfaceButtons: HOME bit set
    CHECK((fd->interfaceButtons & (1 << N3DS_BUTTON_HOME)) != 0);
}

// ==================== C-Stick 45-Degree Rotation ====================

TEST(TransmitterFunctional, CStick_RotationFormula)
{
    // rx=1.0, ry=0 → rotated: x=M_SQRT1_2*1.0*CPP_BOUND+CPP_CENTER, y=-M_SQRT1_2*1.0*CPP_BOUND+CPP_CENTER
    GameActivityMotionEvent ev = {};
    ev.source = AINPUT_SOURCE_JOYSTICK;
    ev.pointers[0].values[AMOTION_EVENT_AXIS_RX] = 1.0f;
    ev.pointers[0].values[AMOTION_EVENT_AXIS_RY] = 0.0f;
    ev.pointers[0].values[AMOTION_EVENT_AXIS_Z] = 0.0f;
    ev.pointers[0].values[AMOTION_EVENT_AXIS_RZ] = 0.0f;
    h.tr->HandleMotionEvent(&ev);
    h.tr->GenerateFrame();

    FrameData* fd = TransmitterTestAccess::GetFrameData(h.tr);

    float rx = 1.0f, ry = 0.0f;
    u32 expectedX = (u32)(M_SQRT1_2 * (rx + ry) * 0x7f + 0x80);
    u32 expectedY = (u32)(M_SQRT1_2 * (ry - rx) * 0x7f + 0x80);
    u32 expectedCpp = (expectedY << 24) | (expectedX << 16) | CPP_MAGIC;

    CHECK_EQUAL(expectedCpp, fd->cppState);
}


// ==================== Full Config Round-Trip ====================

TEST(TransmitterFunctional, SaveLoad_FullConfigRoundTrip)
{
    h.tr->SetCfgIP("10.20.30.40");
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.tr->SetInvertAB(true);
    h.tr->SetInvertXY(true);
    h.tr->SetSwapJoysticks(true);
    h.tr->SetHomeMap(true);
    h.tr->SetPowerMap(true);
    h.tr->SetPowerOffMap(true);
    h.tr->SetStickRangePercent(900);
    h.tr->SetCppRangePercent(850);
    h.tr->SetRightStickMode(2);
    h.tr->SetInvertY(true);
    h.tr->SetInvertCppY(true);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_A, N3DS_KEY_INDEX_B);

    CHECK_EQUAL(Transmitter::OK, h.tr->SaveConfig());

    // Recreate instance (LoadConfig called in constructor)
    h.tr->DestroyInstance();
    TransmitterTestAccess::ResetInstance();
    Transmitter::CreateInstance(&h.stubApp);
    h.tr = Transmitter::GetInstance();

    // Verify all settings restored
    char buf[64] = {};
    h.tr->GetCfgIP(buf, sizeof(buf));
    STRCMP_EQUAL("10.20.30.40", buf);
    CHECK(h.tr->GetInvertAB());
    CHECK(h.tr->GetInvertXY());
    CHECK(h.tr->GetSwapJoysticks());
    CHECK(h.tr->GetHomeMap());
    CHECK(h.tr->GetPowerMap());
    CHECK(h.tr->GetPowerOffMap());
    CHECK_EQUAL(1339, h.tr->GetStickRange());
    CHECK_EQUAL(900, h.tr->GetStickRangePercent());
    CHECK_EQUAL(107, h.tr->GetCppRange());
    CHECK_EQUAL(850, h.tr->GetCppRangePercent());
    CHECK_EQUAL(KEYMAP_MODE_CUSTOM, h.tr->GetKeyMapMode());
    CHECK_EQUAL(2, h.tr->GetRightStickMode());
    CHECK(h.tr->GetDisableCStick());
    CHECK(h.tr->GetInvertY());
    CHECK(h.tr->GetInvertCppY());
    CHECK_EQUAL(N3DS_KEY_INDEX_B, h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
}

// ==================== Key State Tracking ====================

TEST(TransmitterFunctional, KeyDownThenUp_TracksState)
{
    h.pressKey(GAMEPAD_BUTTON_A, 0);
    KEY_STATE* keys = TransmitterTestAccess::GetKeysState(h.tr);
    CHECK_EQUAL(KEY_STATE_DOWN, keys[INPUT_KEY_INDEX_A]);

    h.releaseKey(GAMEPAD_BUTTON_A, 0);
    CHECK_EQUAL(KEY_STATE_UP, keys[INPUT_KEY_INDEX_A]);
}

// ==================== Frame Buffer Content ====================

TEST(TransmitterFunctional, FrameBuffer_AllFieldsEncoded)
{
    h.tr->SetHomeMap(true);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_HOME, N3DS_KEY_INDEX_HOME);

    h.pressKey(GAMEPAD_BUTTON_A, 0);
    h.pressKey(GAMEPAD_BUTTON_HOME, 0);

    GameActivityMotionEvent ev = {};
    ev.source = AINPUT_SOURCE_JOYSTICK;
    ev.pointers[0].values[AMOTION_EVENT_AXIS_X] = 0.5f;
    ev.pointers[0].values[AMOTION_EVENT_AXIS_Y] = -0.3f;
    h.tr->HandleMotionEvent(&ev);

    h.tr->GenerateFrame();

    char* buf = TransmitterTestAccess::GetFrameBuffer(h.tr);
    u32 bufHidPad, bufTouch, bufCirclePad, bufCpp, bufIfButtons;
    memcpy(&bufHidPad, buf, 4);
    memcpy(&bufTouch, buf + 4, 4);
    memcpy(&bufCirclePad, buf + 8, 4);
    memcpy(&bufCpp, buf + 12, 4);
    memcpy(&bufIfButtons, buf + 16, 4);

    FrameData* fd = TransmitterTestAccess::GetFrameData(h.tr);
    CHECK_EQUAL(fd->hidPad, bufHidPad);
    CHECK_EQUAL(fd->touchScreenState, bufTouch);
    CHECK_EQUAL(fd->circlePadState, bufCirclePad);
    CHECK_EQUAL(fd->cppState, bufCpp);
    CHECK_EQUAL(fd->interfaceButtons, bufIfButtons);
}

// ==================== Default Neutral Frame After Construction ====================

TEST(TransmitterFunctional, InitialNeutralFrame)
{
    // Constructor calls GenerateFrame() with default config
    FrameData* fd = TransmitterTestAccess::GetFrameData(h.tr);
    CHECK_EQUAL(HID_PAD_NEUTRAL, fd->hidPad);
    CHECK_EQUAL(TOUCH_SCREEN_NEUTRAL, fd->touchScreenState);
    CHECK_EQUAL(CIRCLE_PAD_NEUTRAL, fd->circlePadState);
    CHECK_EQUAL(CPP_STATE_NEUTRAL, fd->cppState);
    CHECK_EQUAL(0, fd->interfaceButtons);
}

// ==================== Edge: HOME/POWER Guard ====================

TEST(TransmitterFunctional, HomeKey_NotOutputWhenMapDisabled)
{
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_HOME, N3DS_KEY_INDEX_HOME);
    h.tr->SetHomeMap(false);

    h.pressKey(GAMEPAD_BUTTON_HOME, 0);
    h.tr->GenerateFrame();

    FrameData* fd = TransmitterTestAccess::GetFrameData(h.tr);
    CHECK_EQUAL(0, fd->interfaceButtons & (1 << N3DS_BUTTON_HOME));
}

TEST(TransmitterFunctional, PowerKey_NotOutputWhenMapDisabled)
{
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_SHARE, N3DS_KEY_INDEX_POWER);
    h.tr->SetPowerMap(false);

    h.pressKey(GAMEPAD_BUTTON_SHARE, 0);
    h.tr->GenerateFrame();

    FrameData* fd = TransmitterTestAccess::GetFrameData(h.tr);
    CHECK_EQUAL(0, fd->interfaceButtons & (1 << N3DS_BUTTON_POWER));
}

// ==================== L3 capture regression tests ====================

TEST(TransmitterFunctional, CaptureL3_PreservesOtherMappings)
{
    // Set up: A→B, B→A (non-default mappings to verify preservation)
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_A, N3DS_KEY_INDEX_B);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_B, N3DS_KEY_INDEX_A);

    // Capture X with L3
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_X);

    GameActivityKeyEvent ev = {};
    ev.keyCode = GAMEPAD_BUTTON_L3;
    ev.action = AKEY_EVENT_ACTION_DOWN;
    ev.source = AINPUT_SOURCE_GAMEPAD;
    h.tr->HandleKeyEvent(&ev);

    // L3 → X
    CHECK_EQUAL(N3DS_KEY_INDEX_X, h.tr->GetKeyMapping(INPUT_KEY_INDEX_L3));
    // Old occupant of X displaced
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID, h.tr->GetKeyMapping(INPUT_KEY_INDEX_X));
    // Other mappings preserved
    CHECK_EQUAL(N3DS_KEY_INDEX_B, h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
    CHECK_EQUAL(N3DS_KEY_INDEX_A, h.tr->GetKeyMapping(INPUT_KEY_INDEX_B));
    // onCaptureResult called
    CHECK_EQUAL(1, gCaptureResultCallCount);
    CHECK_FALSE(gLastCaptureConflict);
}

TEST(TransmitterFunctional, CaptureL3_UnmappedKeyGetsMapping)
{
    // L3 is unmapped by default. Capture A with L3.
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID, h.tr->GetKeyMapping(INPUT_KEY_INDEX_L3));

    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);

    GameActivityKeyEvent ev = {};
    ev.keyCode = GAMEPAD_BUTTON_L3;
    ev.action = AKEY_EVENT_ACTION_DOWN;
    ev.source = AINPUT_SOURCE_GAMEPAD;
    h.tr->HandleKeyEvent(&ev);

    // L3 → A
    CHECK_EQUAL(N3DS_KEY_INDEX_A, h.tr->GetKeyMapping(INPUT_KEY_INDEX_L3));
    // Old A occupant displaced
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID, h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
}

TEST(TransmitterFunctional, CaptureL3_DoesNotResetDirectionalMappings)
{
    // Reproduce: ABXY mapped to JCL D-pad, then capture L3 for L
    // Setup Joy-Con mappings
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_UP, N3DS_KEY_INDEX_A);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_DOWN, N3DS_KEY_INDEX_B);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_LEFT, N3DS_KEY_INDEX_X);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_RIGHT, N3DS_KEY_INDEX_Y);

    // Capture L with L3
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_L);

    GameActivityKeyEvent ev = {};
    ev.keyCode = GAMEPAD_BUTTON_L3;
    ev.action = AKEY_EVENT_ACTION_DOWN;
    ev.source = AINPUT_SOURCE_GAMEPAD;
    h.tr->HandleKeyEvent(&ev);

    // L3 → L
    CHECK_EQUAL(N3DS_KEY_INDEX_L, h.tr->GetKeyMapping(INPUT_KEY_INDEX_L3));
    // Joy-Con D-pad mappings preserved (critical!)
    CHECK_EQUAL(N3DS_KEY_INDEX_A, h.tr->GetKeyMapping(INPUT_KEY_INDEX_UP));
    CHECK_EQUAL(N3DS_KEY_INDEX_B, h.tr->GetKeyMapping(INPUT_KEY_INDEX_DOWN));
    CHECK_EQUAL(N3DS_KEY_INDEX_X, h.tr->GetKeyMapping(INPUT_KEY_INDEX_LEFT));
    CHECK_EQUAL(N3DS_KEY_INDEX_Y, h.tr->GetKeyMapping(INPUT_KEY_INDEX_RIGHT));
}

// ==================== Joy-Con Capture Functional Tests ====================

TEST_GROUP(TransmitterAliasCapture)
{
    TransmitterTestHarness h;

    void setup() override {
        h.setUp();
        TransmitterTestAccess::ResetCaptureTracking();
    }
    void teardown() override { h.tearDown(); }
};

// ---- IsCapturableKey: all Joy-Con keys pass whitelist ----
TEST(TransmitterAliasCapture, JoyConJclUp_IsCapturable)
{
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);
    h.pressScanCode(GAMEPAD_DPAD_SCAN_UP);
    CHECK_EQUAL(1, gCaptureResultCallCount); // captured, not ignored
}

TEST(TransmitterAliasCapture, JoyConL_IsCapturable)
{
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);
    h.pressKeyCode(GAMEPAD_BUTTON_LB);
    CHECK_EQUAL(1, gCaptureResultCallCount);
}

TEST(TransmitterAliasCapture, JoyConZL_IsCapturable)
{
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);
    h.pressKeyCode(GAMEPAD_BUTTON_LT);
    CHECK_EQUAL(1, gCaptureResultCallCount);
}

TEST(TransmitterAliasCapture, JoyConL3_IsCapturable)
{
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);
    h.pressKeyCode(GAMEPAD_BUTTON_L3);
    CHECK_EQUAL(1, gCaptureResultCallCount);
}

TEST(TransmitterAliasCapture, JoyConScrShot_IsCapturable)
{
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);
    h.pressScanCode(GAMEPAD_BUTTON_SCRSHOT);
    CHECK_EQUAL(1, gCaptureResultCallCount);
}

// ---- Capture correctness for each Joy-Con key type ----
TEST(TransmitterAliasCapture, CaptureJclUp_MappingCorrect)
{
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);
    h.pressScanCode(GAMEPAD_DPAD_SCAN_UP);

    CHECK_EQUAL(1, gCaptureResultCallCount);
    CHECK(gLastCaptureConflict);
    STRCMP_EQUAL("+↑", gLastCaptureConflictN3dsName);

    // Accept conflict → swap
    h.tr->ResolveKeyConflict(true, 0);
    CHECK_EQUAL(N3DS_KEY_INDEX_A, h.tr->GetKeyMapping(INPUT_KEY_INDEX_UP));
    CHECK_EQUAL(N3DS_KEY_INDEX_UP, h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
}

TEST(TransmitterAliasCapture, CaptureL_MappingCorrect)
{
    // LB → N3DS L (new mapping for L bumper to 3DS L)
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_L);
    h.pressKeyCode(GAMEPAD_BUTTON_LB);

    CHECK_EQUAL(N3DS_KEY_INDEX_L, h.tr->GetKeyMapping(INPUT_KEY_INDEX_LB));
    CHECK_EQUAL(1, gCaptureResultCallCount);
    CHECK_FALSE(gLastCaptureConflict);
}

TEST(TransmitterAliasCapture, CaptureZL_MappingCorrect)
{
    // LT → N3DS ZL (default is already LT→ZL, this is no-op capture)
    // Actually oldTarget == ZL and capture target == ZL → hits "no conflict" branch
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_ZL);
    h.pressKeyCode(GAMEPAD_BUTTON_LT);

    // No conflict: mapping unchanged, capture exited
    CHECK_EQUAL(N3DS_KEY_INDEX_ZL, h.tr->GetKeyMapping(INPUT_KEY_INDEX_LT));
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID, TransmitterTestAccess::GetCaptureTarget(h.tr));
    CHECK_EQUAL(1, gCaptureResultCallCount);
    CHECK_FALSE(gLastCaptureConflict);
}

TEST(TransmitterAliasCapture, CaptureL3_MappingCorrect)
{
    // L3 → N3DS L (L3 was unmapped, gets new mapping)
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_L);
    h.pressKeyCode(GAMEPAD_BUTTON_L3);

    CHECK_EQUAL(N3DS_KEY_INDEX_L, h.tr->GetKeyMapping(INPUT_KEY_INDEX_L3));
    // Old occupant (LB → L) displaced
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID, h.tr->GetKeyMapping(INPUT_KEY_INDEX_LB));
    CHECK_EQUAL(1, gCaptureResultCallCount);
    CHECK_FALSE(gLastCaptureConflict);
}

// ---- Full remap scenario: all Joy-Con keys mapped to non-default targets ----
TEST(TransmitterAliasCapture, FullJoyconRemap_AllPreserved)
{
    Config* cfg = TransmitterTestAccess::GetConfig(h.tr);

    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);
    h.pressScanCode(GAMEPAD_DPAD_SCAN_UP);
    CHECK(gLastCaptureConflict);
    h.tr->ResolveKeyConflict(true, 0);
    CHECK_EQUAL(N3DS_KEY_INDEX_A, h.tr->GetKeyMapping(INPUT_KEY_INDEX_UP));
    TransmitterTestAccess::ResetCaptureTracking();

    cfg->gamepadCfg.targetKeyIndex[INPUT_KEY_INDEX_DOWN] = N3DS_KEY_INDEX_INVALID;
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_B);
    h.pressScanCode(GAMEPAD_DPAD_SCAN_DOWN);
    CHECK_EQUAL(N3DS_KEY_INDEX_B, h.tr->GetKeyMapping(INPUT_KEY_INDEX_DOWN));
    TransmitterTestAccess::ResetCaptureTracking();

    // Step 3: Clear LB→L default, then LB → X (avoid false conflict)
    cfg->gamepadCfg.targetKeyIndex[INPUT_KEY_INDEX_LB] = N3DS_KEY_INDEX_INVALID;
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_X);
    h.pressKeyCode(GAMEPAD_BUTTON_LB);
    CHECK_EQUAL(N3DS_KEY_INDEX_X, h.tr->GetKeyMapping(INPUT_KEY_INDEX_LB));
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID, h.tr->GetKeyMapping(INPUT_KEY_INDEX_X));
    TransmitterTestAccess::ResetCaptureTracking();

    // Step 4: Clear LT→ZL default, then LT → Y
    cfg->gamepadCfg.targetKeyIndex[INPUT_KEY_INDEX_LT] = N3DS_KEY_INDEX_INVALID;
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_Y);
    h.pressKeyCode(GAMEPAD_BUTTON_LT);
    CHECK_EQUAL(N3DS_KEY_INDEX_Y, h.tr->GetKeyMapping(INPUT_KEY_INDEX_LT));
    TransmitterTestAccess::ResetCaptureTracking();

    // Step 5: L3 → L (L3 was unmapped by default, no conflict)
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_L);
    h.pressKeyCode(GAMEPAD_BUTTON_L3);
    CHECK_EQUAL(N3DS_KEY_INDEX_L, h.tr->GetKeyMapping(INPUT_KEY_INDEX_L3));
    TransmitterTestAccess::ResetCaptureTracking();

    // Verify ALL mappings preserved
    CHECK_EQUAL(N3DS_KEY_INDEX_A, h.tr->GetKeyMapping(INPUT_KEY_INDEX_UP));
    CHECK_EQUAL(N3DS_KEY_INDEX_UP, h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
    CHECK_EQUAL(N3DS_KEY_INDEX_B, h.tr->GetKeyMapping(INPUT_KEY_INDEX_DOWN));
    CHECK_EQUAL(N3DS_KEY_INDEX_X, h.tr->GetKeyMapping(INPUT_KEY_INDEX_LB));
    CHECK_EQUAL(N3DS_KEY_INDEX_Y, h.tr->GetKeyMapping(INPUT_KEY_INDEX_LT));
    CHECK_EQUAL(N3DS_KEY_INDEX_L, h.tr->GetKeyMapping(INPUT_KEY_INDEX_L3));
}

// ---- Conflict detection with Joy-Con keys ----
TEST(TransmitterAliasCapture, Conflict_JclKeyAlreadyMapped)
{
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_UP, N3DS_KEY_INDEX_B);

    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);
    h.pressScanCode(GAMEPAD_DPAD_SCAN_UP);

    // Conflict detected (JCL_UP → B, target is A)
    CHECK_EQUAL(1, gCaptureResultCallCount);
    CHECK(gLastCaptureConflict);
    STRCMP_EQUAL("B", gLastCaptureConflictN3dsName);
    // Mapping unchanged (waiting for resolution)
    CHECK_EQUAL(N3DS_KEY_INDEX_B, h.tr->GetKeyMapping(INPUT_KEY_INDEX_UP));
}

TEST(TransmitterAliasCapture, ConflictResolve_AcceptSwapsJclMapping)
{
    // JCL_UP → B, capture target = A
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_UP, N3DS_KEY_INDEX_B);

    TransmitterTestAccess::SetCaptureTarget(h.tr, N3DS_KEY_INDEX_A);
    TransmitterTestAccess::SetConflictState(h.tr, INPUT_KEY_INDEX_UP, N3DS_KEY_INDEX_B);

    h.tr->ResolveKeyConflict(true, 0);

    // JCL_UP → A (new mapping accepted)
    CHECK_EQUAL(N3DS_KEY_INDEX_A, h.tr->GetKeyMapping(INPUT_KEY_INDEX_UP));
    // Old occupant of A displaced to B
    CHECK_EQUAL(N3DS_KEY_INDEX_B, h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
    // Capture exited
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID, TransmitterTestAccess::GetCaptureTarget(h.tr));
}

// ---- D-pad capture via HandleMotionEvent (HAT axes) ----
TEST(TransmitterAliasCapture, DpadCapture_HatRightDetected)
{
    Config* cfg = TransmitterTestAccess::GetConfig(h.tr);

    // Clear RIGHT→RIGHT default to avoid false conflict
    cfg->gamepadCfg.targetKeyIndex[INPUT_KEY_INDEX_RIGHT] = N3DS_KEY_INDEX_INVALID;

    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);

    GameActivityMotionEvent ev = {};
    ev.source = AINPUT_SOURCE_JOYSTICK;
    ev.pointers[0].values[AMOTION_EVENT_AXIS_HAT_X] = 1.0f;  // right
    ev.pointers[0].values[AMOTION_EVENT_AXIS_HAT_Y] = 0.0f;
    h.tr->HandleMotionEvent(&ev);

    // HAT D-pad captured → RIGHT → A
    CHECK_EQUAL(N3DS_KEY_INDEX_A, h.tr->GetKeyMapping(INPUT_KEY_INDEX_RIGHT));
    CHECK_EQUAL(1, gCaptureResultCallCount);
    CHECK_FALSE(gLastCaptureConflict);
}

TEST(TransmitterAliasCapture, DpadCapture_ConflictKeepsOtherDirectionalMappings)
{
    Config* cfg = TransmitterTestAccess::GetConfig(h.tr);
    cfg->gamepadCfg.targetKeyIndex[INPUT_KEY_INDEX_UP] = N3DS_KEY_INDEX_A;
    cfg->gamepadCfg.targetKeyIndex[INPUT_KEY_INDEX_A] = N3DS_KEY_INDEX_INVALID;

    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_B);

    GameActivityMotionEvent ev = {};
    ev.source = AINPUT_SOURCE_JOYSTICK;
    ev.pointers[0].values[AMOTION_EVENT_AXIS_HAT_X] = 1.0f;
    ev.pointers[0].values[AMOTION_EVENT_AXIS_HAT_Y] = 0.0f;
    h.tr->HandleMotionEvent(&ev);

    CHECK(gLastCaptureConflict);
    h.tr->ResolveKeyConflict(true,h.tr->GetCaptureSessionId());
    CHECK_EQUAL(N3DS_KEY_INDEX_B,h.tr->GetKeyMapping(INPUT_KEY_INDEX_RIGHT));
    CHECK_EQUAL(N3DS_KEY_INDEX_A,h.tr->GetKeyMapping(INPUT_KEY_INDEX_UP));
    CHECK_EQUAL(N3DS_KEY_INDEX_DOWN,h.tr->GetKeyMapping(INPUT_KEY_INDEX_DOWN));
}

// ---- Edge: non-gamepad source ignored during capture ----
TEST(TransmitterAliasCapture, NonGamepadSource_IgnoredDuringCapture)
{
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);

    GameActivityKeyEvent ev = {};
    ev.keyCode = GAMEPAD_DPAD_SCAN_UP;
    ev.scanCode = 0;
    ev.action = AKEY_EVENT_ACTION_DOWN;
    ev.source = 0; // NOT a gamepad source
    h.tr->HandleKeyEvent(&ev);

    // Capture still active, no result
    CHECK_EQUAL(N3DS_KEY_INDEX_A, TransmitterTestAccess::GetCaptureTarget(h.tr));
    CHECK_EQUAL(0, gCaptureResultCallCount);
}

// ---- Analog trigger capture via HandleMotionEvent ----

TEST(TransmitterAliasCapture, TriggerLT_Captured)
{
    // Clear LT→ZL default to avoid conflict
    Config* cfg = TransmitterTestAccess::GetConfig(h.tr);
    cfg->gamepadCfg.targetKeyIndex[INPUT_KEY_INDEX_LT] = N3DS_KEY_INDEX_INVALID;

    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);

    GameActivityMotionEvent ev = {};
    ev.source = AINPUT_SOURCE_JOYSTICK;
    ev.pointers[0].values[AMOTION_EVENT_AXIS_BRAKE] = 1.0f;
    h.tr->HandleMotionEvent(&ev);

    // LT captured → A
    CHECK_EQUAL(N3DS_KEY_INDEX_A, h.tr->GetKeyMapping(INPUT_KEY_INDEX_LT));
    // Old A displaced
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID, h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
    CHECK_EQUAL(1, gCaptureResultCallCount);
    CHECK_FALSE(gLastCaptureConflict);
}

TEST(TransmitterAliasCapture, TriggerRT_Captured)
{
    // Clear RT→ZR default to avoid conflict
    Config* cfg = TransmitterTestAccess::GetConfig(h.tr);
    cfg->gamepadCfg.targetKeyIndex[INPUT_KEY_INDEX_RT] = N3DS_KEY_INDEX_INVALID;

    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_B);

    GameActivityMotionEvent ev = {};
    ev.source = AINPUT_SOURCE_JOYSTICK;
    ev.pointers[0].values[AMOTION_EVENT_AXIS_GAS] = 1.0f;
    h.tr->HandleMotionEvent(&ev);

    // RT captured → B
    CHECK_EQUAL(N3DS_KEY_INDEX_B, h.tr->GetKeyMapping(INPUT_KEY_INDEX_RT));
    CHECK_EQUAL(1, gCaptureResultCallCount);
    CHECK_FALSE(gLastCaptureConflict);
}

TEST(TransmitterAliasCapture, TriggerLT_NotCapturedWhenReleased)
{
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);

    // Trigger at 0 (released) → no rising edge
    GameActivityMotionEvent ev = {};
    ev.source = AINPUT_SOURCE_JOYSTICK;
    ev.pointers[0].values[AMOTION_EVENT_AXIS_BRAKE] = 0.0f;
    h.tr->HandleMotionEvent(&ev);

    // No capture occurred
    CHECK_EQUAL(N3DS_KEY_INDEX_A, TransmitterTestAccess::GetCaptureTarget(h.tr));
    CHECK_EQUAL(0, gCaptureResultCallCount);
}

TEST(TransmitterAliasCapture, TriggerLT_ConflictDetected)
{
    // LT already mapped to ZL by default
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);

    GameActivityMotionEvent ev = {};
    ev.source = AINPUT_SOURCE_JOYSTICK;
    ev.pointers[0].values[AMOTION_EVENT_AXIS_BRAKE] = 1.0f;
    h.tr->HandleMotionEvent(&ev);

    // Conflict: LT → ZL, target is A
    CHECK_EQUAL(1, gCaptureResultCallCount);
    CHECK(gLastCaptureConflict);
    STRCMP_EQUAL("ZL", gLastCaptureConflictN3dsName);
}

TEST(TransmitterAliasCapture, TriggerLT_SuppressedWhenConsumed)
{
    // Clear LT→ZL default to avoid conflict
    Config* cfg = TransmitterTestAccess::GetConfig(h.tr);
    cfg->gamepadCfg.targetKeyIndex[INPUT_KEY_INDEX_LT] = N3DS_KEY_INDEX_INVALID;

    // First motion event: trigger rising edge → captured
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);
    GameActivityMotionEvent ev = {};
    ev.source = AINPUT_SOURCE_JOYSTICK;
    ev.pointers[0].values[AMOTION_EVENT_AXIS_BRAKE] = 1.0f;
    h.tr->HandleMotionEvent(&ev);
    CHECK_EQUAL(1, gCaptureResultCallCount);

    // Trigger state should be UP (event consumed by capture, lt set to 0)
    KEY_STATE* keys = TransmitterTestAccess::GetKeysState(h.tr);
    CHECK_EQUAL(KEY_STATE_UP, keys[INPUT_KEY_INDEX_LT]);
}

// ---- Mode switch persistence: CUSTOM → SIMPLE → CUSTOM ----

TEST(TransmitterAliasCapture, ModeSwitch_CustomToSimpleToCustom_PreservesMappings)
{
    Config* cfg = TransmitterTestAccess::GetConfig(h.tr);

    // Step 1: Switch to CUSTOM mode and set up mappings (simulate capture: clear defaults)
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    cfg->gamepadCfg.targetKeyIndex[INPUT_KEY_INDEX_A] = N3DS_KEY_INDEX_B;
    cfg->gamepadCfg.targetKeyIndex[INPUT_KEY_INDEX_B] = N3DS_KEY_INDEX_A;
    cfg->gamepadCfg.targetKeyIndex[INPUT_KEY_INDEX_X] = N3DS_KEY_INDEX_Y;
    // Clear displaced old occupants (as capture would)
    cfg->gamepadCfg.targetKeyIndex[INPUT_KEY_INDEX_Y] = N3DS_KEY_INDEX_INVALID;
    cfg->gamepadCfg.targetKeyIndex[INPUT_KEY_INDEX_UP] = N3DS_KEY_INDEX_UP;
    cfg->gamepadCfg.targetKeyIndex[INPUT_KEY_INDEX_DOWN] = N3DS_KEY_INDEX_DOWN;

    // Step 2: Switch to SIMPLE mode (triggers SaveConfig before reset)
    h.tr->SetKeyMapMode(KEYMAP_MODE_SIMPLE);

    // Verify defaults are active in SIMPLE mode
    CHECK_EQUAL(N3DS_KEY_INDEX_A, h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
    CHECK_EQUAL(N3DS_KEY_INDEX_B, h.tr->GetKeyMapping(INPUT_KEY_INDEX_B));

    // Step 3: Switch back to CUSTOM mode (reloads from JSON)
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);

    // Verify custom mappings are restored
    CHECK_EQUAL(N3DS_KEY_INDEX_B, h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
    CHECK_EQUAL(N3DS_KEY_INDEX_A, h.tr->GetKeyMapping(INPUT_KEY_INDEX_B));
    CHECK_EQUAL(N3DS_KEY_INDEX_Y, h.tr->GetKeyMapping(INPUT_KEY_INDEX_X));
    CHECK_EQUAL(N3DS_KEY_INDEX_UP, h.tr->GetKeyMapping(INPUT_KEY_INDEX_UP));
    CHECK_EQUAL(N3DS_KEY_INDEX_DOWN, h.tr->GetKeyMapping(INPUT_KEY_INDEX_DOWN));
}

TEST(TransmitterAliasCapture, ModeSwitch_EmptyCustom_PreservesDefaults)
{
    // Switch to CUSTOM with no modifications, then back to SIMPLE
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.tr->SetKeyMapMode(KEYMAP_MODE_SIMPLE);

    // Defaults should be intact
    CHECK_EQUAL(N3DS_KEY_INDEX_A, h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
    CHECK_EQUAL(N3DS_KEY_INDEX_B, h.tr->GetKeyMapping(INPUT_KEY_INDEX_B));
    CHECK_EQUAL(N3DS_KEY_INDEX_UP, h.tr->GetKeyMapping(INPUT_KEY_INDEX_UP));
    CHECK_EQUAL(N3DS_KEY_INDEX_DOWN, h.tr->GetKeyMapping(INPUT_KEY_INDEX_DOWN));
}




// ---- Sequential Joy-Con capture: L3→L, LB→ZL, LT→L conflict ----

TEST(TransmitterAliasCapture, SequentialCapture_L3L_LBZL_LTL_Conflict)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);

    // Step 1: Capture L3 for N3DS L (L3→L, displaces LB→L)
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_L);
    h.pressKeyCode(GAMEPAD_BUTTON_L3);
    CHECK_EQUAL(N3DS_KEY_INDEX_L, h.tr->GetKeyMapping(INPUT_KEY_INDEX_L3));
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID, h.tr->GetKeyMapping(INPUT_KEY_INDEX_LB));
    CHECK_FALSE(gLastCaptureConflict);
    TransmitterTestAccess::ResetCaptureTracking();

    // Step 2: Capture LB for N3DS ZL (LB→ZL, displaces LT→ZL)
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_ZL);
    h.pressKeyCode(GAMEPAD_BUTTON_LB);
    CHECK_EQUAL(N3DS_KEY_INDEX_ZL, h.tr->GetKeyMapping(INPUT_KEY_INDEX_LB));
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID, h.tr->GetKeyMapping(INPUT_KEY_INDEX_LT));
    CHECK_FALSE(gLastCaptureConflict);
    TransmitterTestAccess::ResetCaptureTracking();

    // Step 3: Capture LT for N3DS L — LT was displaced to INVALID in step 2
    // Should succeed without conflict, NOT show "ZL already mapped"
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_L);
    h.pressKeyCode(GAMEPAD_BUTTON_LT);
    CHECK_EQUAL(N3DS_KEY_INDEX_L, h.tr->GetKeyMapping(INPUT_KEY_INDEX_LT));
    // Old occupant (L3→L) displaced to INVALID
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID, h.tr->GetKeyMapping(INPUT_KEY_INDEX_L3));
    CHECK_EQUAL(1, gCaptureResultCallCount);
    CHECK_FALSE(gLastCaptureConflict);
}

TEST(TransmitterAliasCapture, SequentialCapture_R3R_RBZR_RTR_Conflict)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);

    // Step 1: Capture R3 for N3DS R (R3→R, displaces RB→R)
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_R);
    h.pressKeyCode(GAMEPAD_BUTTON_R3);
    CHECK_EQUAL(N3DS_KEY_INDEX_R, h.tr->GetKeyMapping(INPUT_KEY_INDEX_R3));
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID, h.tr->GetKeyMapping(INPUT_KEY_INDEX_RB));
    TransmitterTestAccess::ResetCaptureTracking();

    // Step 2: Capture RB for N3DS ZR (RB→ZR, displaces RT→ZR)
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_ZR);
    h.pressKeyCode(GAMEPAD_BUTTON_RB);
    CHECK_EQUAL(N3DS_KEY_INDEX_ZR, h.tr->GetKeyMapping(INPUT_KEY_INDEX_RB));
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID, h.tr->GetKeyMapping(INPUT_KEY_INDEX_RT));
    TransmitterTestAccess::ResetCaptureTracking();

    // Step 3: Capture RT for N3DS R — RT was displaced to INVALID in step 2
    // Should succeed without conflict, NOT show "ZR already mapped"
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_R);
    h.pressKeyCode(GAMEPAD_BUTTON_RT);
    CHECK_EQUAL(N3DS_KEY_INDEX_R, h.tr->GetKeyMapping(INPUT_KEY_INDEX_RT));
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID, h.tr->GetKeyMapping(INPUT_KEY_INDEX_R3));
    CHECK_FALSE(gLastCaptureConflict);
}

// ---- Conflict dialog shows D-pad names as +↑ not UP ----

TEST(TransmitterAliasCapture, ConflictDialog_UsesArrowNamesForDpad)
{

    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);
    GameActivityKeyEvent ev = {};
    ev.keyCode = 0;
    ev.scanCode = GAMEPAD_DPAD_SCAN_UP;
    ev.action = AKEY_EVENT_ACTION_DOWN;
    ev.source = AINPUT_SOURCE_GAMEPAD;
    h.tr->HandleKeyEvent(&ev);

    CHECK(gLastCaptureConflict);
    // Bug: was "UP", should be "+↑"
    STRCMP_EQUAL("+↑", gLastCaptureConflictN3dsName);
}

TEST(TransmitterAliasCapture, ConflictDialog_UsesArrowNamesForXboxDpad)
{

    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);
    GameActivityKeyEvent ev = {};
    ev.keyCode = GAMEPAD_BUTTON_DOWN;
    ev.scanCode = 0;
    ev.action = AKEY_EVENT_ACTION_DOWN;
    ev.source = AINPUT_SOURCE_GAMEPAD;
    h.tr->HandleKeyEvent(&ev);

    CHECK(gLastCaptureConflict);
    // Bug: was "DOWN", should be "+↓"
    STRCMP_EQUAL("+↓", gLastCaptureConflictN3dsName);
}

// ---- Special button capture: HOME → physical HOME key ----

TEST(TransmitterAliasCapture, CaptureHome_ShowsCorrectPhysKeyName)
{
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_HOME);
    GameActivityKeyEvent ev = {};
    ev.keyCode = GAMEPAD_BUTTON_HOME;
    ev.scanCode = 0;
    ev.action = AKEY_EVENT_ACTION_DOWN;
    ev.source = AINPUT_SOURCE_GAMEPAD;
    h.tr->HandleKeyEvent(&ev);

    // No conflict: HOME→HOME is default
    CHECK_FALSE(gLastCaptureConflict);
    // The phys key name should be "HOME" (gInputKeyTab[INPUT_KEY_INDEX_HOME])
    STRCMP_EQUAL("HOME", gInputKeyTab[INPUT_KEY_INDEX_HOME].name);
    // getKeyMapping(INPUT_KEY_INDEX_HOME) should return N3DS_KEY_INDEX_HOME
    CHECK_EQUAL(N3DS_KEY_INDEX_HOME, h.tr->GetKeyMapping(INPUT_KEY_INDEX_HOME));
}

TEST(TransmitterAliasCapture, CapturePower_ShowsCorrectPhysKeyName)
{
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_POWER);
    GameActivityKeyEvent ev = {};
    ev.keyCode = GAMEPAD_BUTTON_SHARE;
    ev.scanCode = 0;
    ev.action = AKEY_EVENT_ACTION_DOWN;
    ev.source = AINPUT_SOURCE_GAMEPAD;
    h.tr->HandleKeyEvent(&ev);

    CHECK_FALSE(gLastCaptureConflict);
    STRCMP_EQUAL("SHARE", gInputKeyTab[INPUT_KEY_INDEX_SHARE].name);
    CHECK_EQUAL(N3DS_KEY_INDEX_POWER, h.tr->GetKeyMapping(INPUT_KEY_INDEX_SHARE));
}

// ---- Joy-Con D-pad no response on default config (fresh install) ----

TEST(TransmitterAliasCapture, ScanDpadDown_TriggersOutput)
{
    GameActivityKeyEvent ev = {};
    ev.keyCode = 0;
    ev.scanCode = GAMEPAD_DPAD_SCAN_DOWN;
    ev.action = AKEY_EVENT_ACTION_DOWN;
    ev.source = AINPUT_SOURCE_GAMEPAD;
    h.tr->HandleKeyEvent(&ev);

    h.tr->GenerateFrame();
    FrameData* fd = TransmitterTestAccess::GetFrameData(h.tr);
    CHECK((fd->hidPad & (1 << N3DS_BUTTON_DOWN)) == 0);
}

// ---- SCRSHOT (Joy-Con Capture/Share) should conflict with POWER (special) ----

TEST(TransmitterAliasCapture, ScrShotCapture_NoConflictInJoyconMode)
{

    CHECK_EQUAL(N3DS_KEY_INDEX_POWER, h.tr->GetKeyMapping(INPUT_KEY_INDEX_SCRSHOT));

    // Capture A with SCRSHOT → should conflict with POWER (special key)
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);
    GameActivityKeyEvent ev = {};
    ev.keyCode = 0;
    ev.scanCode = GAMEPAD_BUTTON_SCRSHOT;
    ev.action = AKEY_EVENT_ACTION_DOWN;
    ev.source = AINPUT_SOURCE_GAMEPAD;
    h.tr->HandleKeyEvent(&ev);

    // Conflict detected: SCRSHOT already mapped to POWER (special)
    CHECK_EQUAL(1, gCaptureResultCallCount);
    CHECK(gLastCaptureConflict);
    STRCMP_EQUAL("POWER", gLastCaptureConflictN3dsName);
    // Mapping unchanged (waiting for conflict resolution)
    CHECK_EQUAL(N3DS_KEY_INDEX_POWER, h.tr->GetKeyMapping(INPUT_KEY_INDEX_SCRSHOT));
}

TEST(TransmitterAliasCapture, ScrShotCapture_ConflictBlockedForSpecialKey)
{

    // Set up conflict state (simulating middleware between capture and resolve)
    TransmitterTestAccess::SetCaptureTarget(h.tr, N3DS_KEY_INDEX_A);
    TransmitterTestAccess::SetConflictState(h.tr, INPUT_KEY_INDEX_SCRSHOT, N3DS_KEY_INDEX_POWER);

    // Special mappings must remain protected even when the native API is called directly.
    h.tr->ResolveKeyConflict(true, 0);

    CHECK_EQUAL(N3DS_KEY_INDEX_POWER, h.tr->GetKeyMapping(INPUT_KEY_INDEX_SCRSHOT));
    CHECK_EQUAL(N3DS_KEY_INDEX_A, h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
}

TEST(TransmitterAliasCapture, ScrShotCapture_ConflictInXboxMode)
{

    CHECK_EQUAL(N3DS_KEY_INDEX_POWER, h.tr->GetKeyMapping(INPUT_KEY_INDEX_SCRSHOT));
    CHECK_EQUAL(N3DS_KEY_INDEX_POWER, h.tr->GetKeyMapping(INPUT_KEY_INDEX_SHARE));

    // Capture A with SCRSHOT → conflict with POWER (special key)
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);
    GameActivityKeyEvent ev = {};
    ev.keyCode = 0;
    ev.scanCode = GAMEPAD_BUTTON_SCRSHOT;
    ev.action = AKEY_EVENT_ACTION_DOWN;
    ev.source = AINPUT_SOURCE_GAMEPAD;
    h.tr->HandleKeyEvent(&ev);

    CHECK_EQUAL(1, gCaptureResultCallCount);
    CHECK(gLastCaptureConflict);
    STRCMP_EQUAL("POWER", gLastCaptureConflictN3dsName);
    // Mapping unchanged (waiting for conflict resolution)
    CHECK_EQUAL(N3DS_KEY_INDEX_POWER, h.tr->GetKeyMapping(INPUT_KEY_INDEX_SCRSHOT));
}

TEST(TransmitterAliasCapture, ScrShotCapture_DefaultConfigPowerMapping)
{
    h.tr->SetDefaultConfigValue();

    // Simulate Joy-Con D-pad auto-detect

    CHECK_EQUAL(N3DS_KEY_INDEX_POWER, h.tr->GetKeyMapping(INPUT_KEY_INDEX_SCRSHOT));

    // Capture with SCRSHOT → conflict with POWER
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_B);
    h.pressScanCode(GAMEPAD_BUTTON_SCRSHOT);

    CHECK(gLastCaptureConflict);
    STRCMP_EQUAL("POWER", gLastCaptureConflictN3dsName);
}

// ---- Bug 1: Clear data → Custom mode → SCRSHOT still mappable ----

TEST(TransmitterAliasCapture, ScrShotCapture_AfterClearDataThenCustomMode)
{
    h.tr->SetDefaultConfigValue();

    // SetDefaultKeyMapValue sets SCRSHOT→POWER
    CHECK_EQUAL(N3DS_KEY_INDEX_POWER, h.tr->GetKeyMapping(INPUT_KEY_INDEX_SCRSHOT));

    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);

    // After SetKeyMapMode(CUSTOM): SCRSHOT→POWER should be preserved
    CHECK_EQUAL(N3DS_KEY_INDEX_POWER, h.tr->GetKeyMapping(INPUT_KEY_INDEX_SCRSHOT));

    // Capture A with SCRSHOT → should conflict with POWER (special key)
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);
    h.pressScanCode(GAMEPAD_BUTTON_SCRSHOT);

    CHECK_EQUAL(1, gCaptureResultCallCount);
    CHECK(gLastCaptureConflict);
    STRCMP_EQUAL("POWER", gLastCaptureConflictN3dsName);
}

// ---- Bug 2: After first capture maps SCRSHOT→A, second capture shows
//             conflict with A (non-special) instead of POWER (special) ----

TEST(TransmitterAliasCapture, ScrShotCapture_SecondCaptureKeepsSpecialConflict)
{
    // After Bug 1 allowed first capture, SCRSHOT was mapped to A
    // Second capture should still conflict with POWER (not A)

    // Verify SCRSHOT→POWER (special key)
    CHECK_EQUAL(N3DS_KEY_INDEX_POWER, h.tr->GetKeyMapping(INPUT_KEY_INDEX_SCRSHOT));

    // Capture A with SCRSHOT → conflict with POWER
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_A);
    h.pressScanCode(GAMEPAD_BUTTON_SCRSHOT);
    CHECK(gLastCaptureConflict);
    STRCMP_EQUAL("POWER", gLastCaptureConflictN3dsName);

    // The native guard also rejects moving a protected POWER source.
    h.tr->ResolveKeyConflict(true, 0);
    CHECK_EQUAL(N3DS_KEY_INDEX_POWER, h.tr->GetKeyMapping(INPUT_KEY_INDEX_SCRSHOT));

    TransmitterTestAccess::ResetCaptureTracking();

    // Second capture: B with SCRSHOT → conflict with A (not special!)
    // BUG: should still conflict with POWER, but POWER is now at INPUT_KEY_INDEX_A
    h.tr->EnterKeyCapture(N3DS_KEY_INDEX_B);
    h.pressScanCode(GAMEPAD_BUTTON_SCRSHOT);
    CHECK(gLastCaptureConflict);
    STRCMP_EQUAL("POWER", gLastCaptureConflictN3dsName);
}
