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
    EXPECT_EQ(fakeHost.console, "Not MIDI Relative\n");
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

class GridEncoderTest : public testing::Test
{
protected:
    void SetUp() override
    {
        ResetFakeReaper();
        ASSERT_EQ(LoadFakePlugin(), 1);
        fx = AddFakeFx(
            AddFakeTrack("Drums"),
            "My FX",
            {
                {"Band 1 Gain", 0.5, 0., 1., 0.5, 0.0625},
                {"Band 2 Gain", 0.5, 0., 1., 0.5, 0.0625},
        }
        );
        map = (MapFunction)GetRegisteredApi("Map");
        get = (GetFunction)GetRegisteredApi("Get");
        ASSERT_TRUE(map("My FX", 34, "Band 2 Gain", 1, nullptr, nullptr, nullptr, nullptr, nullptr));
    }

    void TearDown() override
    {
        UnloadFakePlugin();
    }

    typedef bool (*GetFunction)(int command, int* fxOut, int* parameterOut);
    typedef bool (*MapFunction)(
        const char* fxId,
        int command,
        const char* parameterId,
        int control,
        const int* bands,
        const double* step,
        const double* acceleration,
        const double* minimum,
        const double* maximum
    );

    FakeFx* fx = nullptr;
    MapFunction map = nullptr;
    GetFunction get = nullptr;
};

TEST_F(GridEncoderTest, UnderstandsEveryRelativeMode)
{
    RunFakeAction("AK5K_REAFAB34", 1, 1);
    EXPECT_EQ(fx->parameters[1].value, 0.5625);
    RunFakeAction("AK5K_REAFAB34", 127, 1);
    EXPECT_EQ(fx->parameters[1].value, 0.5);
    RunFakeAction("AK5K_REAFAB34", 65, 2);
    EXPECT_EQ(fx->parameters[1].value, 0.5625);
    RunFakeAction("AK5K_REAFAB34", 65, 3);
    EXPECT_EQ(fx->parameters[1].value, 0.5);
}

TEST_F(GridEncoderTest, RefusesAbsoluteValues)
{
    RunFakeAction("AK5K_REAFAB34", 100, 0);
    EXPECT_EQ(fx->parameters[1].value, 0.5);
    EXPECT_EQ(fakeHost.console, "Not MIDI Relative\n");
}

TEST_F(GridEncoderTest, DoesNotSelectItsBand)
{
    int bands = 2;
    ASSERT_TRUE(map("My FX", 1, "Band 00 Gain", 1, &bands, nullptr, nullptr, nullptr, nullptr));
    RunFakeAction("AK5K_REAFAB34", 1, 1);
    RunFakeAction("AK5K_REAFAB1", 1, 1);
    EXPECT_EQ(fx->parameters[0].value, 0.5625);
    EXPECT_EQ(fx->parameters[1].value, 0.5625);
}

TEST_F(GridEncoderTest, CommandsOfTheGridAndNotOfFxButtonsCanBeMapped)
{
    for (int command : {33, 64})
    {
        EXPECT_TRUE(map("My FX", command, "Band 1 Gain", 1, nullptr, nullptr, nullptr, nullptr, nullptr));
        int fxIndex = -1;
        int parameter = -1;
        EXPECT_TRUE(get(command, &fxIndex, &parameter));
        EXPECT_EQ(parameter, 0);
    }
    for (int command : {25, 32, 65})
    {
        EXPECT_FALSE(map("My FX", command, "Band 1 Gain", 1, nullptr, nullptr, nullptr, nullptr, nullptr));
    }
}

TEST_F(GridEncoderTest, DoTurnsAGridEncoder)
{
    typedef bool (*DoFunction)(int command, int value);
    DoFunction turn = (DoFunction)GetRegisteredApi("Do");
    EXPECT_TRUE(turn(34, 127));
    EXPECT_EQ(fx->parameters[1].value, 0.4375);
    EXPECT_FALSE(turn(65, 1));
}
