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
        ADD_FAILURE() << registration.type << " " << registration.idStr << " is still registered.";
}

TEST(PluginEntryTest, LoadNamesTheFunctionThatReaperLacks)
{
    for (const std::string& name : GetFakeFunctionNames())
    {
        SCOPED_TRACE(name);
        ResetFakeReaper();
        fakeReaper.missingFunctions.insert(name);
        EXPECT_EQ(LoadFakePlugin(), 0);
        EXPECT_TRUE(fakeReaper.registrations.empty());
        // ShowConsoleMsg reports the others, so nothing can report it.
        std::string reportedName = name == "ShowConsoleMsg" ? "" : "\"" + name + "\"";
        EXPECT_NE(fakeReaper.console.find(reportedName), std::string::npos) << fakeReaper.console;
    }
}
