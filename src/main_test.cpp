#include "testing/fake_reaper.h"

#include <gtest/gtest.h>

TEST(PluginEntryTest, LoadRegistersTheActionsAndTheApi)
{
    ResetFakeReaper();
    EXPECT_EQ(LoadFakePlugin(), 1);
    EXPECT_EQ(CountFakeRegistrations("custom_action"), 32);
    EXPECT_EQ(CountFakeRegistrations("hookcommand2"), 1);
    EXPECT_EQ(CountFakeRegistrations("API_Fab_Map"), 1);
    EXPECT_EQ(fakeReaper.console, "");
    UnloadFakePlugin();
}

TEST(PluginEntryTest, UnloadUnregistersEverything)
{
    ResetFakeReaper();
    ASSERT_EQ(LoadFakePlugin(), 1);
    UnloadFakePlugin();
    for (const FakeRegistration& registration : fakeReaper.registrations)
    {
        ADD_FAILURE() << registration.type << " " << registration.idStr << " is still registered.";
    }
}

TEST(PluginEntryTest, LoadNamesTheFunctionThatReaperLacks)
{
    for (const std::string& name : GetFakeFunctionNames())
    {
        SCOPED_TRACE(name);
        ResetFakeReaper();
        fakeReaper.missingFunctions.insert(name);
        EXPECT_EQ(LoadFakePlugin(), 1); // idle
        EXPECT_TRUE(fakeReaper.registrations.empty());
        if (name == "ShowConsoleMsg") // which reports the others
        {
            continue;
        }
        EXPECT_NE(fakeReaper.console.find("\"" + name + "\""), std::string::npos) << fakeReaper.console;
    }
}

TEST(PluginEntryTest, SecondCopyOfThePluginStaysIdleAndSaysSo)
{
    ResetFakeReaper();
    fakeReaper.registrations.push_back({"custom_action", nullptr, "AK5K_REAFAB7", "ReaFab Encoder 7", 40000});
    EXPECT_EQ(LoadFakePlugin(), 1);
    EXPECT_EQ(fakeReaper.registrations.size(), 1u);
    EXPECT_NE(fakeReaper.console.find("AK5K_REAFAB7"), std::string::npos) << fakeReaper.console;
    UnloadFakePlugin();
    EXPECT_EQ(fakeReaper.registrations.size(), 1u);
}
