#include "TestHelpers.h"
#include "CppUTest/TestHarness.h"
#include "Config.h"
#include <cstring>
#include <cstdio>
#include <unistd.h>

TEST_GROUP(TransmitterSetters)
{
    TransmitterTestHarness h;

    void setup() override { h.setUp(false); }
    void teardown() override { h.tearDown(); }
};

// ---- SetCfgIP / GetCfgIP ----
TEST(TransmitterSetters, SetAndGetIP)
{
    h.tr->SetCfgIP("10.0.0.1");
    char buf[64] = {};
    CHECK_EQUAL(Transmitter::OK, h.tr->GetCfgIP(buf, sizeof(buf)));
    STRCMP_EQUAL("10.0.0.1", buf);
}

TEST(TransmitterSetters, GetCfgIP_NullBuffer)
{
    CHECK_EQUAL(Transmitter::NOK, h.tr->GetCfgIP(nullptr, 64));
}

TEST(TransmitterSetters, GetCfgIP_ZeroSize)
{
    char buf[64];
    CHECK_EQUAL(Transmitter::NOK, h.tr->GetCfgIP(buf, 0));
}

TEST(TransmitterSetters, GetCfgIP_BufferTooSmall)
{
    h.tr->SetCfgIP("192.168.100.100");
    char buf[4];
    CHECK_EQUAL(Transmitter::NOK, h.tr->GetCfgIP(buf, sizeof(buf)));
}

TEST(TransmitterSetters, SetCfgIP_TruncatesLongString)
{
    char longIP[128];
    memset(longIP, 'x', sizeof(longIP));
    longIP[CONFIG_IP_MAX_LEN - 1] = '\0';
    longIP[CONFIG_IP_MAX_LEN - 2] = 'z';
    h.tr->SetCfgIP(longIP);
    char buf[CONFIG_IP_MAX_LEN];
    CHECK_EQUAL(Transmitter::OK, h.tr->GetCfgIP(buf, sizeof(buf)));
    CHECK_EQUAL('z', buf[CONFIG_IP_MAX_LEN - 2]);
    CHECK_EQUAL('\0', buf[CONFIG_IP_MAX_LEN - 1]);
}

// ---- SetInvertAB / GetInvertAB ----
TEST(TransmitterSetters, InvertAB_Enable)
{
    h.tr->SetInvertAB(true);
    CHECK(h.tr->GetInvertAB());
    CHECK_EQUAL(N3DS_KEY_INDEX_B, h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
    CHECK_EQUAL(N3DS_KEY_INDEX_A, h.tr->GetKeyMapping(INPUT_KEY_INDEX_B));
}

TEST(TransmitterSetters, InvertAB_Disable)
{
    h.tr->SetInvertAB(true);
    h.tr->SetInvertAB(false);
    CHECK_FALSE(h.tr->GetInvertAB());
    CHECK_EQUAL(N3DS_KEY_INDEX_A, h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
    CHECK_EQUAL(N3DS_KEY_INDEX_B, h.tr->GetKeyMapping(INPUT_KEY_INDEX_B));
}

// ---- SetInvertXY / GetInvertXY ----
TEST(TransmitterSetters, InvertXY_Enable)
{
    h.tr->SetInvertXY(true);
    CHECK(h.tr->GetInvertXY());
    CHECK_EQUAL(N3DS_KEY_INDEX_Y, h.tr->GetKeyMapping(INPUT_KEY_INDEX_X));
    CHECK_EQUAL(N3DS_KEY_INDEX_X, h.tr->GetKeyMapping(INPUT_KEY_INDEX_Y));
}

TEST(TransmitterSetters, InvertXY_Disable)
{
    h.tr->SetInvertXY(true);
    h.tr->SetInvertXY(false);
    CHECK_FALSE(h.tr->GetInvertXY());
    CHECK_EQUAL(N3DS_KEY_INDEX_X, h.tr->GetKeyMapping(INPUT_KEY_INDEX_X));
    CHECK_EQUAL(N3DS_KEY_INDEX_Y, h.tr->GetKeyMapping(INPUT_KEY_INDEX_Y));
}

TEST(TransmitterSetters, CustomInvertABReflectsManualMappingInsteadOfCachedFlag)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_A,N3DS_KEY_INDEX_B);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_B,N3DS_KEY_INDEX_A);
    CHECK(h.tr->GetInvertAB());
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_A,N3DS_KEY_INDEX_X);
    CHECK_FALSE(h.tr->GetInvertAB());
}

TEST(TransmitterSetters, CustomInvertXYReflectsManualMappingInsteadOfCachedFlag)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_X,N3DS_KEY_INDEX_Y);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_Y,N3DS_KEY_INDEX_X);
    CHECK(h.tr->GetInvertXY());
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_Y,N3DS_KEY_INDEX_L);
    CHECK_FALSE(h.tr->GetInvertXY());
}

TEST(TransmitterSetters, CustomInvertABSetsExactPairAndClearsOnlyConflictingHolders)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_A,N3DS_KEY_INDEX_L);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_B,N3DS_KEY_INDEX_R);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_LB,N3DS_KEY_INDEX_A);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_RB,N3DS_KEY_INDEX_B);
    h.tr->SelectKeyMapping(N3DS_KEY_INDEX_X,-1);
    h.tr->SetInvertAB(true);
    CHECK(h.tr->GetInvertAB());
    CHECK_EQUAL(N3DS_KEY_INDEX_B,h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
    CHECK_EQUAL(N3DS_KEY_INDEX_A,h.tr->GetKeyMapping(INPUT_KEY_INDEX_B));
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID,h.tr->GetKeyMapping(INPUT_KEY_INDEX_LB));
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID,h.tr->GetKeyMapping(INPUT_KEY_INDEX_RB));
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID,h.tr->GetKeyMapping(INPUT_KEY_INDEX_X));
    CHECK(TransmitterTestAccess::IsOutputDisabled(h.tr,N3DS_KEY_INDEX_X));
    CHECK_EQUAL(N3DS_KEY_INDEX_Y,h.tr->GetKeyMapping(INPUT_KEY_INDEX_Y));
    CHECK_EQUAL(N3DS_KEY_INDEX_HOME,h.tr->GetKeyMapping(INPUT_KEY_INDEX_HOME));
    CHECK_EQUAL(N3DS_KEY_INDEX_POWER,h.tr->GetKeyMapping(INPUT_KEY_INDEX_SHARE));
    CHECK_EQUAL(N3DS_KEY_INDEX_POWER,h.tr->GetKeyMapping(INPUT_KEY_INDEX_SCRSHOT));
}

TEST(TransmitterSetters, CustomInvertXYSetsExactPairAndClearsOnlyConflictingHolders)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_X,N3DS_KEY_INDEX_ZL);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_Y,N3DS_KEY_INDEX_ZR);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_LT,N3DS_KEY_INDEX_X);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_RT,N3DS_KEY_INDEX_Y);
    h.tr->SetInvertXY(true);
    CHECK(h.tr->GetInvertXY());
    CHECK_EQUAL(N3DS_KEY_INDEX_Y,h.tr->GetKeyMapping(INPUT_KEY_INDEX_X));
    CHECK_EQUAL(N3DS_KEY_INDEX_X,h.tr->GetKeyMapping(INPUT_KEY_INDEX_Y));
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID,h.tr->GetKeyMapping(INPUT_KEY_INDEX_LT));
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID,h.tr->GetKeyMapping(INPUT_KEY_INDEX_RT));
    CHECK_EQUAL(N3DS_KEY_INDEX_A,h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
    CHECK_EQUAL(N3DS_KEY_INDEX_B,h.tr->GetKeyMapping(INPUT_KEY_INDEX_B));
    CHECK_EQUAL(N3DS_KEY_INDEX_HOME,h.tr->GetKeyMapping(INPUT_KEY_INDEX_HOME));
}

TEST(TransmitterSetters, TurningOffManuallySwappedPairsRestoresIdentityMappings)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_A,N3DS_KEY_INDEX_B);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_B,N3DS_KEY_INDEX_A);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_X,N3DS_KEY_INDEX_Y);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_Y,N3DS_KEY_INDEX_X);
    h.tr->SetInvertAB(false);
    h.tr->SetInvertXY(false);
    CHECK_FALSE(h.tr->GetInvertAB());
    CHECK_FALSE(h.tr->GetInvertXY());
    CHECK_EQUAL(N3DS_KEY_INDEX_A,h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
    CHECK_EQUAL(N3DS_KEY_INDEX_B,h.tr->GetKeyMapping(INPUT_KEY_INDEX_B));
    CHECK_EQUAL(N3DS_KEY_INDEX_X,h.tr->GetKeyMapping(INPUT_KEY_INDEX_X));
    CHECK_EQUAL(N3DS_KEY_INDEX_Y,h.tr->GetKeyMapping(INPUT_KEY_INDEX_Y));
}

TEST(TransmitterSetters, QuickSwapRestoresDisabledPairOutputsAndReportsEffectiveMapping)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.tr->SetInvertAB(true);
    h.tr->SelectKeyMapping(N3DS_KEY_INDEX_A,-1);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_B,N3DS_KEY_INDEX_A);
    CHECK_FALSE(h.tr->GetInvertAB());
    h.tr->SetInvertAB(true);
    CHECK(h.tr->GetInvertAB());
    CHECK_FALSE(TransmitterTestAccess::IsOutputDisabled(h.tr,N3DS_KEY_INDEX_A));
    CHECK_FALSE(TransmitterTestAccess::IsOutputDisabled(h.tr,N3DS_KEY_INDEX_B));
}

TEST(TransmitterSetters, QuickSwapRepairsPairAfterManualChangeEvenIfOldFlagWasTrue)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.tr->SetInvertAB(true);
    h.tr->SetInvertXY(true);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_A,N3DS_KEY_INDEX_L);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_X,N3DS_KEY_INDEX_R);
    CHECK_FALSE(h.tr->GetInvertAB());
    CHECK_FALSE(h.tr->GetInvertXY());
    h.tr->SetInvertAB(true);
    h.tr->SetInvertXY(true);
    CHECK(h.tr->GetInvertAB());
    CHECK(h.tr->GetInvertXY());
    CHECK_EQUAL(N3DS_KEY_INDEX_B,h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
    CHECK_EQUAL(N3DS_KEY_INDEX_Y,h.tr->GetKeyMapping(INPUT_KEY_INDEX_X));
}

TEST(TransmitterSetters, ResetCustomMappingsRestoresIdentityPairsAndTurnsSwitchesOff)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.tr->SetInvertAB(true);
    h.tr->SetInvertXY(true);
    h.tr->ResetKeyMapping();
    CHECK_FALSE(h.tr->GetInvertAB());
    CHECK_FALSE(h.tr->GetInvertXY());
    CHECK_EQUAL(KEYMAP_MODE_CUSTOM,h.tr->GetKeyMapMode());
    CHECK_EQUAL(N3DS_KEY_INDEX_A,h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
    CHECK_EQUAL(N3DS_KEY_INDEX_B,h.tr->GetKeyMapping(INPUT_KEY_INDEX_B));
    CHECK_EQUAL(N3DS_KEY_INDEX_X,h.tr->GetKeyMapping(INPUT_KEY_INDEX_X));
    CHECK_EQUAL(N3DS_KEY_INDEX_Y,h.tr->GetKeyMapping(INPUT_KEY_INDEX_Y));
}

// ---- SetSwapJoysticks / GetSwapJoysticks ----
TEST(TransmitterSetters, SwapJoysticks_Enable)
{
    h.tr->SetSwapJoysticks(true);
    CHECK(h.tr->GetSwapJoysticks());
}

TEST(TransmitterSetters, SwapJoysticks_Disable)
{
    h.tr->SetSwapJoysticks(true);
    h.tr->SetSwapJoysticks(false);
    CHECK_FALSE(h.tr->GetSwapJoysticks());
}

// ---- SetKeyMapMode / GetKeyMapMode ----
TEST(TransmitterSetters, KeyMapMode_SetSimple)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_SIMPLE);
    CHECK_EQUAL(KEYMAP_MODE_SIMPLE, h.tr->GetKeyMapMode());
}

TEST(TransmitterSetters, KeyMapMode_InvalidIgnored)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_SIMPLE);
    h.tr->SetKeyMapMode(99);
    CHECK_EQUAL(KEYMAP_MODE_SIMPLE, h.tr->GetKeyMapMode());
}

// ---- SetKeyMapping / GetKeyMapping ----
TEST(TransmitterSetters, KeyMapping_ValidRoundTrip)
{
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_A, N3DS_KEY_INDEX_X);
    CHECK_EQUAL(N3DS_KEY_INDEX_X, h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
}

TEST(TransmitterSetters, KeyMapping_InvalidInputIgnored)
{
    int before = h.tr->GetKeyMapping(INPUT_KEY_INDEX_A);
    h.tr->SetKeyMapping(MAX_INPUT_KEY_INDEX + 5, N3DS_KEY_INDEX_A);
    CHECK_EQUAL(before, h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
}

TEST(TransmitterSetters, KeyMapping_NegativeInputIgnored)
{
    int before = h.tr->GetKeyMapping(INPUT_KEY_INDEX_A);
    h.tr->SetKeyMapping(-1, N3DS_KEY_INDEX_A);
    CHECK_EQUAL(before, h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
}

TEST(TransmitterSetters, KeyMapping_InvalidTargetIgnored)
{
    int before = h.tr->GetKeyMapping(INPUT_KEY_INDEX_A);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_A, MAX_N3DS_KEY_INDEX + 5);
    CHECK_EQUAL(before, h.tr->GetKeyMapping(INPUT_KEY_INDEX_A));
}

TEST(TransmitterSetters, GetKeyMapping_InvalidInputReturnsInvalid)
{
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID, h.tr->GetKeyMapping(MAX_INPUT_KEY_INDEX + 5));
    CHECK_EQUAL(N3DS_KEY_INDEX_INVALID, h.tr->GetKeyMapping(-1));
}

// ---- SetHomeMap / GetHomeMap ----
TEST(TransmitterSetters, HomeMap_Enable)
{
    h.tr->SetHomeMap(true);
    CHECK(h.tr->GetHomeMap());
}

TEST(TransmitterSetters, HomeMap_Disable)
{
    h.tr->SetHomeMap(true);
    h.tr->SetHomeMap(false);
    CHECK_FALSE(h.tr->GetHomeMap());
}

// ---- SetPowerMap / GetPowerMap ----
TEST(TransmitterSetters, PowerMap_Enable)
{
    h.tr->SetPowerMap(true);
    CHECK(h.tr->GetPowerMap());
}

TEST(TransmitterSetters, PowerMap_Disable)
{
    h.tr->SetPowerMap(true);
    h.tr->SetPowerMap(false);
    CHECK_FALSE(h.tr->GetPowerMap());
}

// ---- SetPowerOffMap / GetPowerOffMap ----
TEST(TransmitterSetters, PowerOffMap_Enable)
{
    h.tr->SetPowerOffMap(true);
    CHECK(h.tr->GetPowerOffMap());
}

TEST(TransmitterSetters, PowerOffMap_Disable)
{
    h.tr->SetPowerOffMap(true);
    h.tr->SetPowerOffMap(false);
    CHECK_FALSE(h.tr->GetPowerOffMap());
}
