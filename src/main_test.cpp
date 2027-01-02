#include "testing/fake_reaper.h"

#include <gtest/gtest.h>

TEST(PluginEntryTest, LoadRegistersTheActionsAndTheApi)
{
    ResetFakeReaper();
    EXPECT_EQ(LoadFakePlugin(), 1);
    EXPECT_EQ(CountFakeRegistrations("custom_action"), 64);
    EXPECT_EQ(CountFakeRegistrations("hookcommand2"), 1);
    std::string lastName;
    for (const FakeRegistration& registration : fakeHost.registrations)
    {
        lastName = registration.idStr == "AK5K_REAFAB64" ? registration.name : lastName;
    }
    EXPECT_EQ(lastName, "ReaFab Grid Encoder 32");
    EXPECT_EQ(CountFakeRegistrations("API_Fab_Map"), 1);
    EXPECT_EQ(fakeHost.console, "");
    UnloadFakePlugin();
}

TEST(PluginEntryTest, UnloadUnregistersEverything)
{
    ResetFakeReaper();
    ASSERT_EQ(LoadFakePlugin(), 1);
    UnloadFakePlugin();
    for (const FakeRegistration& registration : fakeHost.registrations)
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
        fakeHost.missingFunctions.insert(name);
        EXPECT_EQ(LoadFakePlugin(), 1); // idle
        EXPECT_TRUE(fakeHost.registrations.empty());
        if (name == "ShowConsoleMsg") // which reports the others
        {
            continue;
        }
        EXPECT_NE(fakeHost.console.find("\"" + name + "\""), std::string::npos) << fakeHost.console;
    }
}

TEST(PluginEntryTest, SecondCopyOfThePluginStaysIdleAndSaysSo)
{
    ResetFakeReaper();
    fakeHost.registrations.push_back({"custom_action", nullptr, "AK5K_REAFAB7", "ReaFab Encoder 7", 40000});
    EXPECT_EQ(LoadFakePlugin(), 1);
    EXPECT_EQ(fakeHost.registrations.size(), 1u);
    EXPECT_NE(fakeHost.console.find("AK5K_REAFAB7"), std::string::npos) << fakeHost.console;
    UnloadFakePlugin();
    EXPECT_EQ(fakeHost.registrations.size(), 1u);
}
