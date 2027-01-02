#include "testing/fake_reaper.h"

#include <algorithm>
#include <gtest/gtest.h>

class MonitorTest : public testing::Test
{
protected:
    void SetUp() override
    {
        ResetFakeReaper();
        fakeReaper.hasImGui = true;
        ASSERT_EQ(LoadFakePlugin(), 1);
        AddFakeFx(AddFakeTrack("Vocals"), "VST3: Pro-Q 3 (FabFilter)", {{"Band 1 Gain"}});
    }

    void TearDown() override
    {
        UnloadFakePlugin();
    }

    static bool isShown(const char* text)
    {
        const std::vector<std::string>& texts = fakeReaper.monitorTexts;
        return std::find(texts.begin(), texts.end(), text) != texts.end();
    }
};

TEST_F(MonitorTest, ShowsTheMappingsOfTheSelectedFx)
{
    RunFakeAction("AK5K_REAFAB_MONITOR", 0, 0);
    RunFakeFrame();
    EXPECT_TRUE(isShown("track 1: Vocals"));
    EXPECT_TRUE(isShown("fx: VST3: Pro-Q 3 (FabFilter)"));
    EXPECT_TRUE(isShown("Band 1 Gain"));
    EXPECT_TRUE(isShown("(invert)Band 1 Gain"));
    EXPECT_TRUE(isShown("fx1: VST3: Pro-Q 3 (FabFilter)"));
}

TEST_F(MonitorTest, ClosingTheWindowStopsTheTimer)
{
    RunFakeAction("AK5K_REAFAB_MONITOR", 0, 0);
    RunFakeFrame();
    EXPECT_EQ(CountFakeRegistrations("timer"), 1);
    fakeReaper.isMonitorOpen = false;
    RunFakeFrame();
    EXPECT_EQ(CountFakeRegistrations("timer"), 0);
}

TEST_F(MonitorTest, StartingItTwiceBeforeItOpensRegistersOneTimer)
{
    RunFakeAction("AK5K_REAFAB_MONITOR", 0, 0);
    RunFakeAction("AK5K_REAFAB_MONITOR", 0, 0);
    EXPECT_EQ(CountFakeRegistrations("timer"), 1);
}

TEST_F(MonitorTest, UnloadUnregistersEverythingWhileTheMonitorIsOpen)
{
    RunFakeAction("AK5K_REAFAB_MONITOR", 0, 0);
    RunFakeFrame();
    UnloadFakePlugin();
    for (const FakeRegistration& registration : fakeHost.registrations)
    {
        ADD_FAILURE() << registration.type << " " << registration.idStr << " is still registered.";
    }
}

TEST_F(MonitorTest, ShowingAnFxDoesNotChangeItsBand)
{
    RunFakeAction("AK5K_REAFAB_MONITOR", 0, 0);
    RunFakeFrame();
    int fx = -1;
    int parameter = -1;
    EXPECT_TRUE(((bool (*)(int, int*, int*))GetRegisteredApi("Get"))(2, &fx, &parameter));
    EXPECT_EQ(parameter, 0);
}

TEST_F(MonitorTest, AnErrorClosesItAndItCanBeOpenedAgain)
{
    RunFakeAction("AK5K_REAFAB_MONITOR", 0, 0);
    fakeReaper.imGuiError = "something is wrong";
    RunFakeFrame();
    EXPECT_EQ(CountFakeRegistrations("timer"), 0);
    EXPECT_NE(fakeHost.console.find("something is wrong"), std::string::npos) << fakeHost.console;
    RunFakeAction("AK5K_REAFAB_MONITOR", 0, 0);
    RunFakeFrame();
    EXPECT_TRUE(isShown("Band 1 Gain"));
}

TEST_F(MonitorTest, ReplacesAContextThatReaImGuiDropped)
{
    RunFakeAction("AK5K_REAFAB_MONITOR", 0, 0);
    RunFakeFrame();
    fakeReaper.isImGuiContextValid = false;
    RunFakeFrame();
    EXPECT_TRUE(isShown("Band 1 Gain"));
}

TEST_F(MonitorTest, ShowsEachMappingOnce)
{
    typedef bool (*MapFunction)(
        const char*,
        int,
        const char*,
        int,
        const int*,
        const double*,
        const double*,
        const double*,
        const double*
    );
    MapFunction map = (MapFunction)GetRegisteredApi("Map");
    ASSERT_TRUE(map("Pro-Q 3", 24, "Output Level", 1, nullptr, nullptr, nullptr, nullptr, nullptr));
    RunFakeAction("AK5K_REAFAB_MONITOR", 0, 0);
    RunFakeFrame();
    const std::vector<std::string>& texts = fakeReaper.monitorTexts;
    EXPECT_EQ(std::count(texts.begin(), texts.end(), "Output Level"), 1);
}

TEST_F(MonitorTest, ShowsTheNameOfAParameterFoundByPosition)
{
    AddFakeFx(AddFakeTrack("Bass"), "VST: ReaEQ (Cockos)", {{"Freq-Low Shelf"}, {"Freq-Band 2"}});
    RunFakeAction("AK5K_REAFAB_MONITOR", 0, 0);
    RunFakeFrame();
    EXPECT_TRUE(isShown("Freq-Low Shelf"));
}

TEST_F(MonitorTest, ShowsTheGridOfAnFxThatHasOne)
{
    RunFakeAction("AK5K_REAFAB_MONITOR", 0, 0);
    RunFakeFrame();
    EXPECT_TRUE(isShown("grid1-8: "));
    EXPECT_TRUE(isShown("grid25-32: "));
    EXPECT_TRUE(isShown("Band 8 Dynamic Range"));
}

TEST_F(MonitorTest, ShowsNoGridOfAnFxWithoutOne)
{
    typedef bool (*MapFunction)(
        const char*,
        int,
        const char*,
        int,
        const int*,
        const double*,
        const double*,
        const double*,
        const double*
    );
    MapFunction map = (MapFunction)GetRegisteredApi("Map");
    ASSERT_TRUE(map("My FX", 1, "Gain", 1, nullptr, nullptr, nullptr, nullptr, nullptr));
    AddFakeFx(AddFakeTrack("Bass"), "My FX", {{"Gain"}});
    RunFakeAction("AK5K_REAFAB_MONITOR", 0, 0);
    RunFakeFrame();
    EXPECT_TRUE(isShown("Gain"));
    EXPECT_FALSE(isShown("grid1-8: "));
}

static void ClearTheMappings()
{
    ((bool (*)(const char*))GetRegisteredApi("Clear"))(nullptr);
}

TEST_F(MonitorTest, MappingsClearedWhileItDrawsAreSafe)
{
    FakeParameter value = {"Value"};
    AddFakeFx(AddFakeTrack("Drums"), "VST3: Pro-G (FabFilter)", {value, value, value, value, value, value});
    fakeReaper.onFxChange = ClearTheMappings;
    RunFakeAction("AK5K_REAFAB_MONITOR", 0, 0);
    RunFakeFrame();
    EXPECT_TRUE(isShown("Threshold"));
    EXPECT_FALSE(isShown("Ratio"));
}

// REAPER loads the extensions in the order of the folder, which isn't sorted on Linux.
TEST(MonitorActionTest, AppearsWhenReaImGuiIsLoadedAfterReaFab)
{
    ResetFakeReaper();
    ASSERT_EQ(LoadFakePlugin(), 1);
    EXPECT_EQ(FindFakeAction("AK5K_REAFAB_MONITOR"), 0);
    fakeReaper.hasImGui = true;
    RunFakeFrame();
    EXPECT_NE(FindFakeAction("AK5K_REAFAB_MONITOR"), 0);
    EXPECT_EQ(CountFakeRegistrations("timer"), 0);
    UnloadFakePlugin();
    EXPECT_TRUE(fakeHost.registrations.empty());
}

TEST(MonitorActionTest, IsMissingWithoutReaImGui)
{
    ResetFakeReaper();
    ASSERT_EQ(LoadFakePlugin(), 1);
    RunFakeFrame();
    EXPECT_EQ(FindFakeAction("AK5K_REAFAB_MONITOR"), 0);
    EXPECT_EQ(CountFakeRegistrations("timer"), 0);
    UnloadFakePlugin();
}

TEST(MonitorActionTest, SaysSoWhenTheActionExistsAlready)
{
    ResetFakeReaper();
    fakeReaper.hasImGui = true;
    fakeHost.registrations.push_back({"custom_action", nullptr, "AK5K_REAFAB_MONITOR", "ReaFab Monitor", 40000});
    EXPECT_EQ(LoadFakePlugin(), 1);
    EXPECT_NE(fakeHost.console.find("AK5K_REAFAB_MONITOR"), std::string::npos) << fakeHost.console;
    UnloadFakePlugin();
    EXPECT_EQ(fakeHost.registrations.size(), 1u);
}

static void ExpectOnlyTheMonitorIsMissing()
{
    EXPECT_EQ(LoadFakePlugin(), 1);
    RunFakeFrame();
    EXPECT_EQ(CountFakeRegistrations("timer"), 0);
    EXPECT_EQ(CountFakeRegistrations("hookcommand2"), 1); // that of the encoders and buttons
    EXPECT_NE(fakeHost.console.find("ReaImGui"), std::string::npos) << fakeHost.console;
    UnloadFakePlugin();
}

TEST(MonitorActionTest, SaysSoWhenReaImGuiLacksTheNewFunctions)
{
    ResetFakeReaper();
    fakeReaper.hasImGui = true;
    fakeReaper.isImGuiOld = true;
    ExpectOnlyTheMonitorIsMissing();
}

TEST(MonitorActionTest, SaysSoWhenReaImGuiRefusesTheVersion)
{
    ResetFakeReaper();
    fakeReaper.hasImGui = true;
    fakeReaper.imGuiError = "version 0.10 is not supported";
    ExpectOnlyTheMonitorIsMissing();
}
