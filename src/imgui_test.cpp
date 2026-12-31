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

    bool isShown(const char* text)
    {
        const std::vector<std::string>& texts = fakeReaper.monitorTexts;
        return std::find(texts.begin(), texts.end(), text) != texts.end();
    }
};

TEST_F(MonitorTest, ShowsTheMappingsOfTheSelectedFx)
{
    RunFakeAction("AK5K_REAFAB_MONITOR", 0, 0);
    RunFakeTimers();
    EXPECT_TRUE(isShown("track 1: Vocals"));
    EXPECT_TRUE(isShown("fx: VST3: Pro-Q 3 (FabFilter)"));
    EXPECT_TRUE(isShown("Band 1 Gain"));
    EXPECT_TRUE(isShown("(invert)Band 1 Gain"));
    EXPECT_TRUE(isShown("fx1: VST3: Pro-Q 3 (FabFilter)"));
    UnloadFakePlugin();
}

TEST_F(MonitorTest, ClosingTheWindowStopsTheTimer)
{
    RunFakeAction("AK5K_REAFAB_MONITOR", 0, 0);
    RunFakeTimers();
    EXPECT_EQ(CountFakeRegistrations("timer"), 1);
    fakeReaper.isMonitorOpen = false;
    RunFakeTimers();
    EXPECT_EQ(CountFakeRegistrations("timer"), 0);
    EXPECT_EQ(fakeReaper.imGuiContextCount, 0);
    UnloadFakePlugin();
}

TEST_F(MonitorTest, StartingItTwiceBeforeItOpensRegistersOneTimer)
{
    RunFakeAction("AK5K_REAFAB_MONITOR", 0, 0);
    RunFakeAction("AK5K_REAFAB_MONITOR", 0, 0);
    EXPECT_EQ(CountFakeRegistrations("timer"), 1);
    UnloadFakePlugin();
}

TEST_F(MonitorTest, UnloadUnregistersEverythingWhileTheMonitorIsOpen)
{
    RunFakeAction("AK5K_REAFAB_MONITOR", 0, 0);
    RunFakeTimers();
    UnloadFakePlugin();
    for (const FakeRegistration& registration : fakeReaper.registrations)
        ADD_FAILURE() << registration.type << " " << registration.idStr << " is still registered.";
}
