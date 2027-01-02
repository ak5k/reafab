#include "testing/fake_reaper.h"

#include <gtest/gtest.h>

class ActionTest : public testing::Test
{
protected:
    void SetUp() override
    {
        ResetFakeReaper();
        ASSERT_EQ(LoadFakePlugin(), 1);
        fx = AddFakeFx(
            AddFakeTrack("Drums"),
            "VST: ReaXcomp (Cockos)",
            {
                {"1-Ratio", 0.5, 0., 1., 0.5, 0.0625},
        }
        );
    }

    void TearDown() override
    {
        UnloadFakePlugin();
    }

    FakeFx* fx = nullptr;
};

// REAPER's relative modes 1 to 3 send one step down as 127, 63 and 65.
TEST_F(ActionTest, EncoderUnderstandsEveryRelativeMode)
{
    RunFakeAction("AK5K_REAFAB2", 1, 1);
    EXPECT_EQ(fx->parameters[0].value, 0.5625);
    RunFakeAction("AK5K_REAFAB2", 127, 1);
    EXPECT_EQ(fx->parameters[0].value, 0.5);
    RunFakeAction("AK5K_REAFAB2", 65, 2);
    EXPECT_EQ(fx->parameters[0].value, 0.5625);
    RunFakeAction("AK5K_REAFAB2", 63, 2);
    EXPECT_EQ(fx->parameters[0].value, 0.5);
    RunFakeAction("AK5K_REAFAB2", 1, 3);
    EXPECT_EQ(fx->parameters[0].value, 0.5625);
    RunFakeAction("AK5K_REAFAB2", 65, 3);
    EXPECT_EQ(fx->parameters[0].value, 0.5);
}

TEST_F(ActionTest, EncoderRefusesAbsoluteValues)
{
    RunFakeAction("AK5K_REAFAB2", 100, 0);
    EXPECT_EQ(fx->parameters[0].value, 0.5);
    EXPECT_EQ(fakeReaper.console, "Not MIDI Relative\n");
}

TEST_F(ActionTest, ProGSetsTheUpwardParametersInUpwardStyle)
{
    FakeParameter style = {"Style"};
    style.shownValue = "Upward";
    FakeFx* gate = AddFakeFx(
        AddFakeTrack("Bass"),
        "VST3: Pro-G (FabFilter)",
        {
            {"Threshold"},
            {"Threshold (Upward)", 0., 0., 1., 0.5, 0.25},
            {"A"},
            {"B"},
            {"C"},
            style,
    }
    );
    RunFakeAction("AK5K_REAFAB1", 1, 1);
    EXPECT_EQ(gate->parameters[0].value, 0.);
    EXPECT_EQ(gate->parameters[1].value, 0.25);
}

// A key or a script sends 63, a MIDI button its value, and 0 when it is released.
TEST_F(ActionTest, ReleasingAButtonIsNoSecondPress)
{
    fx->parameters.push_back({"2-Ratio"});
    fx->parameters.push_back({"3-Ratio", 0.5, 0., 1., 0.5, 0.25});
    RunFakeAction("AK5K_REAFAB18", 127, 0);
    RunFakeAction("AK5K_REAFAB18", 0, 0);
    RunFakeAction("AK5K_REAFAB18", 63, 0);
    RunFakeAction("AK5K_REAFAB2", 1, 1);
    EXPECT_EQ(fx->parameters[2].value, 0.75);
}
