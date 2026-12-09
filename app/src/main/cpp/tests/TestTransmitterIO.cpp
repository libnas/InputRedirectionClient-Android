#include "Transmitter.h"
#include "CppUTest/TestHarness.h"
#include "TestHelpers.h"
#include "cJSON.h"
#include <cstring>
#include <cstdio>
#include <sys/stat.h>
#include <unistd.h>

TEST_GROUP(TransmitterIO)
{
    TransmitterTestHarness h;

    void setup() override { h.setUp(false); }
    void teardown() override { h.tearDown(); }

    std::string configPath() const {
        return std::string(h.tempDir) + "/config.json";
    }

    void writeFile(const std::string& path, const std::string& content) {
        FILE* f = fopen(path.c_str(), "w");
        CHECK(f != nullptr);
        fwrite(content.c_str(), 1, content.size(), f);
        fclose(f);
    }
};

// ---- SaveConfig creates JSON file ----
TEST(TransmitterIO, SaveConfig_CreatesJsonFile)
{
    h.tr->SetCfgIP("10.0.0.50");
    CHECK_EQUAL(Transmitter::OK, h.tr->SaveConfig());

    struct stat st;
    CHECK_EQUAL(0, stat(configPath().c_str(), &st));
    CHECK(st.st_size > 0);
}

// ---- SaveConfig round-trip ----
TEST(TransmitterIO, SaveConfig_RoundTrip)
{
    h.tr->SetCfgIP("172.16.0.1");
    h.tr->SetInvertAB(true);
    h.tr->SetStickRangePercent(750);
    CHECK_EQUAL(Transmitter::OK, h.tr->SaveConfig());

    // Destroy and recreate to force LoadConfig
    h.tr->DestroyInstance();
    TransmitterTestAccess::ResetInstance();
    Transmitter::CreateInstance(&h.stubApp);
    h.tr = Transmitter::GetInstance();

    char buf[64] = {};
    h.tr->GetCfgIP(buf, sizeof(buf));
    STRCMP_EQUAL("172.16.0.1", buf);
    CHECK(h.tr->GetInvertAB());
    CHECK_EQUAL(1116, h.tr->GetStickRange());
    CHECK_EQUAL(750, h.tr->GetStickRangePercent());
}

TEST(TransmitterIO, CustomQuickSwapMappingsRoundTripExactly)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.tr->SelectKeyMapping(N3DS_KEY_INDEX_ZL,-1);
    h.tr->SetInvertAB(true);
    h.tr->SetInvertXY(true);
    int before[MAX_INPUT_KEY_INDEX];
    for(int i=0;i<MAX_INPUT_KEY_INDEX;++i) before[i]=h.tr->GetKeyMapping(i);
    CHECK_EQUAL(Transmitter::OK,h.tr->SaveConfig());
    h.tr->LoadConfig();
    CHECK(h.tr->GetInvertAB());
    CHECK(h.tr->GetInvertXY());
    CHECK(TransmitterTestAccess::IsOutputDisabled(h.tr,N3DS_KEY_INDEX_ZL));
    for(int i=0;i<MAX_INPUT_KEY_INDEX;++i) CHECK_EQUAL(before[i],h.tr->GetKeyMapping(i));
}

TEST(TransmitterIO, PhysicalStickRangesFollowSwapAndPersistEditsWhileSwapped)
{
    h.tr->SetStickRangePercent(900);
    h.tr->SetCppRangePercent(650);
    h.tr->SetInvertY(true);
    h.tr->SetSwapJoysticks(true);
    CHECK_EQUAL(650,h.tr->GetStickRangePercent());
    CHECK_EQUAL(900,h.tr->GetCppRangePercent());
    h.tr->SetStickRangePercent(700);
    h.tr->SetCppRangePercent(800);
    CHECK_EQUAL(Transmitter::OK,h.tr->SaveConfig());

    h.tr->LoadConfig();
    CHECK(h.tr->GetSwapJoysticks());
    CHECK_EQUAL(700,h.tr->GetStickRangePercent());
    CHECK_EQUAL(800,h.tr->GetCppRangePercent());
    h.tr->SetSwapJoysticks(true);
    CHECK_EQUAL(700,h.tr->GetStickRangePercent());
    CHECK_EQUAL(800,h.tr->GetCppRangePercent());
    h.tr->SetSwapJoysticks(false);
    CHECK_EQUAL(800,h.tr->GetStickRangePercent());
    CHECK_EQUAL(700,h.tr->GetCppRangePercent());
    CHECK(h.tr->GetInvertY());
    CHECK_FALSE(h.tr->GetInvertCppY());
    CHECK_EQUAL(Transmitter::OK,h.tr->SaveConfig());
    h.tr->LoadConfig();
    CHECK_FALSE(h.tr->GetSwapJoysticks());
    CHECK_EQUAL(800,h.tr->GetStickRangePercent());
    CHECK_EQUAL(700,h.tr->GetCppRangePercent());
}

TEST(TransmitterIO, LoadingSwappedLogicalRangeValuesDoesNotSwapThemAgain)
{
    writeFile(configPath(),R"({"swapJoysticks":true,
        "stickRangePercentTenths":753,"cppRangePercentTenths":647})");
    h.tr->LoadConfig();
    CHECK(h.tr->GetSwapJoysticks());
    CHECK_EQUAL(753,h.tr->GetStickRangePercent());
    CHECK_EQUAL(647,h.tr->GetCppRangePercent());
    h.tr->SetSwapJoysticks(false);
    CHECK_EQUAL(647,h.tr->GetStickRangePercent());
    CHECK_EQUAL(753,h.tr->GetCppRangePercent());
}

TEST(TransmitterIO, CustomSavedMappingOverridesStaleQuickSwapFlags)
{
    writeFile(configPath(),R"({"version":2,"keyMapMode":1,"invertAB":true,"invertXY":true,
        "keyMappings":{"A":0,"B":1,"X":2,"Y":3}})");
    h.tr->LoadConfig();
    CHECK_FALSE(h.tr->GetInvertAB());
    CHECK_FALSE(h.tr->GetInvertXY());
    CHECK_EQUAL(Transmitter::OK,h.tr->SaveConfig());
    char content[8192]={};
    FILE* file=fopen(configPath().c_str(),"r");
    CHECK(file != nullptr);
    fread(content,1,sizeof(content)-1,file);
    fclose(file);
    cJSON* root=cJSON_Parse(content);
    CHECK(root != nullptr);
    const bool ab=cJSON_IsTrue(cJSON_GetObjectItem(root,"invertAB"));
    const bool xy=cJSON_IsTrue(cJSON_GetObjectItem(root,"invertXY"));
    cJSON_Delete(root);
    CHECK_FALSE(ab);
    CHECK_FALSE(xy);
}

TEST(TransmitterIO, CustomManuallySwappedMappingSavesDerivedFlags)
{
    h.tr->SetKeyMapMode(KEYMAP_MODE_CUSTOM);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_A,N3DS_KEY_INDEX_B);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_B,N3DS_KEY_INDEX_A);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_X,N3DS_KEY_INDEX_Y);
    h.tr->SetKeyMapping(INPUT_KEY_INDEX_Y,N3DS_KEY_INDEX_X);
    CHECK_EQUAL(Transmitter::OK,h.tr->SaveConfig());
    char content[8192]={};
    FILE* file=fopen(configPath().c_str(),"r");
    CHECK(file != nullptr);
    fread(content,1,sizeof(content)-1,file);
    fclose(file);
    cJSON* root=cJSON_Parse(content);
    CHECK(root != nullptr);
    const bool ab=cJSON_IsTrue(cJSON_GetObjectItem(root,"invertAB"));
    const bool xy=cJSON_IsTrue(cJSON_GetObjectItem(root,"invertXY"));
    cJSON_Delete(root);
    CHECK(ab);
    CHECK(xy);
    h.tr->LoadConfig();
    CHECK(h.tr->GetInvertAB());
    CHECK(h.tr->GetInvertXY());
}

// ---- LoadConfig: missing file uses defaults ----
TEST(TransmitterIO, LoadConfig_MissingFile_UsesDefaults)
{
    // No config file exists (fresh temp dir). Constructor already called LoadConfig.
    char buf[64] = {};
    h.tr->GetCfgIP(buf, sizeof(buf));
    STRCMP_EQUAL("192.168.100.100", buf); // default IP
}

// ---- LoadConfig: invalid JSON falls back to defaults ----
TEST(TransmitterIO, LoadConfig_InvalidJson_FallsBack)
{
    writeFile(configPath(), "not valid json {{{");

    h.tr->DestroyInstance();
    TransmitterTestAccess::ResetInstance();
    Transmitter::CreateInstance(&h.stubApp);
    h.tr = Transmitter::GetInstance();

    char buf[64] = {};
    h.tr->GetCfgIP(buf, sizeof(buf));
    STRCMP_EQUAL("192.168.100.100", buf); // defaults used
}

// ---- SaveConfig: verify JSON content structure ----
TEST(TransmitterIO, SaveConfig_JsonContent)
{
    h.tr->SetCfgIP("192.168.1.1");
    h.tr->SetInvertAB(true);
    h.tr->SetInvertXY(false);
    h.tr->SetSwapJoysticks(true);
    h.tr->SetHomeMap(true);
    h.tr->SetPowerMap(false);
    h.tr->SetPowerOffMap(true);
    h.tr->SetCppRangePercent(750);
    CHECK_EQUAL(Transmitter::OK, h.tr->SaveConfig());

    // Read back and parse
    FILE* f = fopen(configPath().c_str(), "r");
    CHECK(f != nullptr);
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    char* content = (char*)malloc(sz + 1);
    fread(content, 1, sz, f);
    fclose(f);
    content[sz] = '\0';

    cJSON* root = cJSON_Parse(content);
    CHECK(root != nullptr);

    cJSON* ip = cJSON_GetObjectItem(root, "ip");
    CHECK(cJSON_IsString(ip));
    STRCMP_EQUAL("192.168.1.1", ip->valuestring);

    cJSON* iab = cJSON_GetObjectItem(root, "invertAB");
    CHECK(cJSON_IsTrue(iab));

    cJSON* swj = cJSON_GetObjectItem(root, "swapJoysticks");
    CHECK(cJSON_IsTrue(swj));

    cJSON* range = cJSON_GetObjectItem(root, "cppRange");
    CHECK(cJSON_IsNumber(range));
    CHECK_EQUAL(95, range->valueint);
    CHECK_EQUAL(750, cJSON_GetObjectItem(root,"cppRangePercentTenths")->valueint);

    cJSON_Delete(root);
    free(content);
}

TEST(TransmitterIO, LegacyTurboConfigIsIgnoredAndRemovedOnSave)
{
    writeFile(configPath(), R"({
        "ip": "10.30.40.50",
        "stickRange": 1600,
        "turboIntervalMs": 1,
        "turboKeys": {
            "A": {"enable": true, "fullAuto": true},
            "B": {"enable": true, "fullAuto": false}
        }
    })");
    h.tr->LoadConfig();
    char ip[64] = {};
    CHECK_EQUAL(Transmitter::OK, h.tr->GetCfgIP(ip, sizeof(ip)));
    STRCMP_EQUAL("10.30.40.50", ip);
    CHECK_EQUAL(1488, h.tr->GetStickRange());

    h.tr->GenerateFrame();
    FrameData* frame = TransmitterTestAccess::GetFrameData(h.tr);
    CHECK_EQUAL(HID_PAD_NEUTRAL, frame->hidPad);
    h.pressKey(GAMEPAD_BUTTON_A); h.tr->GenerateFrame();
    CHECK_EQUAL(0, frame->hidPad & (1u << N3DS_BUTTON_A));
    h.releaseKey(GAMEPAD_BUTTON_A); h.tr->GenerateFrame();
    CHECK_EQUAL(HID_PAD_NEUTRAL, frame->hidPad);

    h.pressKey(GAMEPAD_BUTTON_B); h.tr->GenerateFrame();
    CHECK_EQUAL(0, frame->hidPad & (1u << N3DS_BUTTON_B));
    usleep(60000); // Longer than the removed 50 ms pulse: a held key stays down.
    h.tr->GenerateFrame();
    CHECK_EQUAL(0, frame->hidPad & (1u << N3DS_BUTTON_B));
    h.releaseKey(GAMEPAD_BUTTON_B); h.tr->GenerateFrame();
    CHECK_EQUAL(HID_PAD_NEUTRAL, frame->hidPad);

    CHECK_EQUAL(Transmitter::OK, h.tr->SaveConfig());
    FILE* file = fopen(configPath().c_str(), "r");
    CHECK(file != nullptr);
    std::string content;
    char buffer[1024];
    while (size_t count = fread(buffer, 1, sizeof(buffer), file))
        content.append(buffer, count);
    fclose(file);
    cJSON* saved = cJSON_Parse(content.c_str());
    CHECK(saved != nullptr);
    CHECK(cJSON_GetObjectItem(saved, "turboIntervalMs") == nullptr);
    CHECK(cJSON_GetObjectItem(saved, "turboKeys") == nullptr);
    cJSON_Delete(saved);
}
