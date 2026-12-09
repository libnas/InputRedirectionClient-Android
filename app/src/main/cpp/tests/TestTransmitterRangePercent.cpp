#include "Transmitter.h"
#include <fstream>
#include <sstream>
#include "CppUTest/TestHarness.h"
#include "TestHelpers.h"
#include "cJSON.h"

TEST_GROUP(TransmitterRangePercent)
{
    TransmitterTestHarness h;
    void setup() override { h.setUp(); }
    void teardown() override { h.tearDown(); }
    void parse(const char* json) {
        cJSON* root=cJSON_Parse(json);
        CHECK(root != nullptr);
        h.tr->ParseJsonConfig(root);
        cJSON_Delete(root);
    }
};

TEST(TransmitterRangePercent, HalfAndThreeQuarterUseExactIntegerFloor)
{
    parse("{\"stickRangePercentTenths\":500,\"cppRangePercentTenths\":500}");
    CHECK_EQUAL(744,h.tr->GetStickRange()); CHECK_EQUAL(63,h.tr->GetCppRange());
    parse("{\"stickRangePercentTenths\":750,\"cppRangePercentTenths\":750}");
    CHECK_EQUAL(1116,h.tr->GetStickRange()); CHECK_EQUAL(95,h.tr->GetCppRange());
    parse("{\"stickRangePercentTenths\":1000,\"cppRangePercentTenths\":1000}");
    CHECK_EQUAL(1488,h.tr->GetStickRange()); CHECK_EQUAL(127,h.tr->GetCppRange());
}

TEST(TransmitterRangePercent, NinetyNinePointNineHasIndependentPersistedPrecision)
{
    parse("{\"stickRangePercentTenths\":999,\"cppRangePercentTenths\":999}");
    CHECK_EQUAL(1486,h.tr->GetStickRange()); CHECK_EQUAL(126,h.tr->GetCppRange());
    CHECK_EQUAL(Transmitter::OK,h.tr->SaveConfig());
    std::ifstream file(std::string(h.tempDir)+"/config.json");
    std::stringstream buffer; buffer << file.rdbuf();
    cJSON* saved=cJSON_Parse(buffer.str().c_str());
    CHECK(saved != nullptr);
    cJSON* value=cJSON_GetObjectItem(saved,"cppRangePercentTenths");
    CHECK(cJSON_IsNumber(value));
    CHECK_EQUAL(999,value->valueint);
    cJSON_Delete(saved);
    h.tr->LoadConfig();
    CHECK_EQUAL(126,h.tr->GetCppRange());
}

TEST(TransmitterRangePercent, NewPercentFieldsTakePriorityOverLegacyRaw)
{
    parse("{\"stickRange\":1000,\"cppRange\":100,\"stickRangePercentTenths\":750,\"cppRangePercentTenths\":999}");
    CHECK_EQUAL(1116,h.tr->GetStickRange()); CHECK_EQUAL(126,h.tr->GetCppRange());
}

TEST(TransmitterRangePercent, LegacyValuesAreMigratedAndClampedToPercentBounds)
{
    parse("{\"stickRange\":0,\"cppRange\":1}");
    CHECK_EQUAL(744,h.tr->GetStickRange()); CHECK_EQUAL(63,h.tr->GetCppRange());
    parse("{\"stickRange\":2147483647,\"cppRange\":2147483647}");
    CHECK_EQUAL(1488,h.tr->GetStickRange()); CHECK_EQUAL(127,h.tr->GetCppRange());
}

TEST(TransmitterRangePercent, DefaultPercentagesAreFullScale)
{
    CHECK_EQUAL(1000,h.tr->GetStickRangePercent());
    CHECK_EQUAL(1000,h.tr->GetCppRangePercent());
    CHECK_EQUAL(1488,h.tr->GetStickRange());
    CHECK_EQUAL(127,h.tr->GetCppRange());
}

TEST(TransmitterRangePercent, SharedIntegerCppValuesKeepDistinctPercentageSettingsAfterRestarts)
{
    const int percentages[]={998,999};
    for(int percentage : percentages) {
        h.tr->SetStickRangePercent(750);
        h.tr->SetCppRangePercent(percentage);
        CHECK_EQUAL(126,h.tr->GetCppRange());
        for(int restart=0;restart<3;++restart) {
            CHECK_EQUAL(Transmitter::OK,h.tr->SaveConfig());
            h.tr->LoadConfig();
            CHECK_EQUAL(percentage,h.tr->GetCppRangePercent());
            CHECK_EQUAL(750,h.tr->GetStickRangePercent());
            CHECK_EQUAL(1116,h.tr->GetStickRange());
            CHECK_EQUAL(126,h.tr->GetCppRange());
        }
    }
}

TEST(TransmitterRangePercent, InvalidPercentSettersDoNotChangeEitherStick)
{
    h.tr->SetStickRangePercent(625); h.tr->SetCppRangePercent(875);
    const int invalid[]={-2147483647,-1,0,499,1001,2147483647};
    for(int value : invalid) {
        h.tr->SetStickRangePercent(value); h.tr->SetCppRangePercent(value);
        CHECK_EQUAL(625,h.tr->GetStickRangePercent());
        CHECK_EQUAL(875,h.tr->GetCppRangePercent());
    }
}

TEST(TransmitterRangePercent, InvalidNewJsonFieldPreservesCurrentSettingWithoutUsingLegacyValue)
{
    h.tr->SetStickRangePercent(625); h.tr->SetCppRangePercent(875);
    parse("{\"stickRangePercentTenths\":750.5,\"cppRangePercentTenths\":\"750\",\"stickRange\":1488,\"cppRange\":127}");
    CHECK_EQUAL(625,h.tr->GetStickRangePercent()); CHECK_EQUAL(875,h.tr->GetCppRangePercent());
    parse("{\"stickRangePercentTenths\":499,\"cppRangePercentTenths\":1001}");
    CHECK_EQUAL(625,h.tr->GetStickRangePercent()); CHECK_EQUAL(875,h.tr->GetCppRangePercent());
    parse("{\"stickRangePercentTenths\":null,\"cppRangePercentTenths\":false}");
    CHECK_EQUAL(625,h.tr->GetStickRangePercent()); CHECK_EQUAL(875,h.tr->GetCppRangePercent());
}

TEST(TransmitterRangePercent, LegacyRawSettersRoundOnceClampAndPreserveSavedPercentages)
{
    h.tr->SetStickRange(1000); h.tr->SetCppRange(100);
    CHECK_EQUAL(672,h.tr->GetStickRangePercent()); CHECK_EQUAL(788,h.tr->GetCppRangePercent());
    CHECK_EQUAL(999,h.tr->GetStickRange()); CHECK_EQUAL(100,h.tr->GetCppRange());
    h.tr->SetStickRange(-1); h.tr->SetCppRange(-1);
    CHECK_EQUAL(672,h.tr->GetStickRangePercent()); CHECK_EQUAL(788,h.tr->GetCppRangePercent());
    CHECK_EQUAL(Transmitter::OK,h.tr->SaveConfig()); h.tr->LoadConfig();
    CHECK_EQUAL(672,h.tr->GetStickRangePercent()); CHECK_EQUAL(788,h.tr->GetCppRangePercent());
    h.tr->SetStickRange(0); h.tr->SetCppRange(0);
    CHECK_EQUAL(500,h.tr->GetStickRangePercent()); CHECK_EQUAL(500,h.tr->GetCppRangePercent());
    h.tr->SetStickRange(2147483647); h.tr->SetCppRange(2147483647);
    CHECK_EQUAL(1000,h.tr->GetStickRangePercent()); CHECK_EQUAL(1000,h.tr->GetCppRangePercent());
}

TEST(TransmitterRangePercent, MissingPercentKeysMigrateEachLegacyStickIndependently)
{
    parse("{\"stickRangePercentTenths\":900,\"cppRange\":100}");
    CHECK_EQUAL(900,h.tr->GetStickRangePercent()); CHECK_EQUAL(788,h.tr->GetCppRangePercent());
    parse("{\"stickRange\":1000,\"cppRangePercentTenths\":750}");
    CHECK_EQUAL(672,h.tr->GetStickRangePercent()); CHECK_EQUAL(750,h.tr->GetCppRangePercent());
}

TEST(TransmitterRangePercent, LegacyCppMigrationPreservesRepresentableHardwareRanges)
{
    parse("{\"cppRange\":95}");
    CHECK_EQUAL(749,h.tr->GetCppRangePercent()); CHECK_EQUAL(95,h.tr->GetCppRange());
    parse("{\"cppRange\":126}");
    CHECK_EQUAL(993,h.tr->GetCppRangePercent()); CHECK_EQUAL(126,h.tr->GetCppRange());
    CHECK_EQUAL(Transmitter::OK,h.tr->SaveConfig()); h.tr->LoadConfig();
    CHECK_EQUAL(993,h.tr->GetCppRangePercent()); CHECK_EQUAL(126,h.tr->GetCppRange());
}
