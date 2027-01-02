#include "testing/fake_reaper.h"

#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <locale.h>
#include <math.h>
#include <memory>
#include <string>
#include <string.h>

struct PublishedFunction
{
    const char* name;
    const char* returnType;
    const char* parameterTypes;
    const char* parameterNames;
};

// The ReaScript API as released in v0.3.11. Scripts depend on it: add functions, never change these.
static const PublishedFunction PUBLISHED_FUNCTIONS[] = {
    {"Clear", "bool", "const char*", "idStringInOptional"},
    {"Do", "bool", "int,int", "command,val"},
    {"Dump", "void", "", ""},
    {"Get", "bool", "int,int*,int*", "command,fxOut,paramOut"},
    {
     "Map", "bool",
     "const char*,int,const char*,int,int*,double*,double*,double*,double*", "fxId,command,paramId,control,bandsInOptional,stepInOptional,accelInOptional,minvalInOptional,maxvalInOptional",
     },
};

class ApiTest : public testing::Test
{
protected:
    void SetUp() override
    {
        ResetFakeReaper();
        ASSERT_EQ(LoadFakePlugin(), 1);
        Do = (DoFunction)GetRegisteredApi("Do");
        Get = (GetFunction)GetRegisteredApi("Get");
        Clear = (ClearFunction)GetRegisteredApi("Clear");
        Map = (MapFunction)GetRegisteredApi("Map");
        track = AddFakeTrack("Vocals");
    }

    void TearDown() override
    {
        UnloadFakePlugin();
    }

    bool map(int command, const char* parameterId, int control)
    {
        return Map("My FX", command, parameterId, control, nullptr, nullptr, nullptr, nullptr, nullptr);
    }

    // Named as in ReaScript
    // NOLINTBEGIN(readability-identifier-naming)
    DoFunction Do = nullptr;
    GetFunction Get = nullptr;
    ClearFunction Clear = nullptr;
    MapFunction Map = nullptr;
    // NOLINTEND(readability-identifier-naming)
    FakeTrack* track = nullptr;
};

TEST_F(ApiTest, PublishedFunctionsAreUnchanged)
{
    for (const PublishedFunction& published : PUBLISHED_FUNCTIONS)
    {
        SCOPED_TRACE(published.name);
        EXPECT_NE(GetRegisteredApi(published.name), nullptr);
        EXPECT_EQ(CountFakeRegistrations((std::string("APIvararg_Fab_") + published.name).c_str()), 1);
        const char* definition = nullptr;
        for (const FakeRegistration& registration : fakeHost.registrations)
        {
            if (registration.type == std::string("APIdef_Fab_") + published.name)
            {
                definition = (const char*)registration.pointer;
            }
        }
        ASSERT_NE(definition, nullptr);
        EXPECT_STREQ(definition, published.returnType);
        definition += strlen(definition) + 1;
        EXPECT_STREQ(definition, published.parameterTypes);
        definition += strlen(definition) + 1;
        EXPECT_STREQ(definition, published.parameterNames);
        definition += strlen(definition) + 1;
        EXPECT_GT(strlen(definition), 0u);
    }
}

TEST_F(ApiTest, GetFindsTheParameterOfABuiltInMapping)
{
    AddFakeFx(track, "VST: Something else", {});
    AddFakeFx(track, "VST: ReaComp (Cockos)", {{"Ratio"}, {"Threshold"}});
    int fx = -1;
    int parameter = -1;
    EXPECT_TRUE(Get(1, &fx, &parameter));
    EXPECT_EQ(fx, 1);
    EXPECT_EQ(parameter, 1);
}

TEST_F(ApiTest, GetFailsWithoutAMappingOrParameter)
{
    int fx = -1;
    int parameter = -1;
    EXPECT_FALSE(Get(1, &fx, &parameter)); // no FX
    AddFakeFx(track, "VST: ReaComp (Cockos)", {{"Ratio"}});
    EXPECT_FALSE(Get(1, &fx, &parameter));  // the FX has no Threshold
    EXPECT_FALSE(Get(20, &fx, &parameter)); // not mapped
    EXPECT_FALSE(Get(0, &fx, &parameter));
    EXPECT_FALSE(Get(25, &fx, &parameter));
}

TEST_F(ApiTest, EncoderMovesAContinuousParameterByTheMappedStep)
{
    FakeFx* fx = AddFakeFx(
        track,
        "My FX",
        {
            {"Gain", 0.5},
    }
    );
    double step = 0.01;
    double acceleration = 3.;
    ASSERT_TRUE(Map("My FX", 1, "Gain", 1, nullptr, &step, &acceleration, nullptr, nullptr));
    EXPECT_TRUE(Do(1, 1));
    EXPECT_NEAR(fx->parameters[0].value, 0.51, 1e-9);
    EXPECT_TRUE(Do(1, 127));
    EXPECT_NEAR(fx->parameters[0].value, 0.5, 1e-9);
    EXPECT_TRUE(Do(1, 2)); // fast turns are accelerated
    EXPECT_NEAR(fx->parameters[0].value, 0.56, 1e-9);
}

TEST_F(ApiTest, EncoderUsesTheStepOfASteppedParameter)
{
    FakeFx* fx = AddFakeFx(
        track,
        "My FX",
        {
            {"Style", 0.5, 0., 1., 0.5, 0.25},
    }
    );
    ASSERT_TRUE(map(1, "Style", 1));
    ASSERT_TRUE(map(2, "-Style", 1));
    EXPECT_TRUE(Do(1, 1));
    EXPECT_EQ(fx->parameters[0].value, 0.75);
    EXPECT_TRUE(Do(2, 1));
    EXPECT_EQ(fx->parameters[0].value, 0.5);
    for (int i = 0; i < 5; i++)
    {
        EXPECT_TRUE(Do(1, 1));
    }
    EXPECT_EQ(fx->parameters[0].value, 1.);
}

TEST_F(ApiTest, SlowTurnsReachTheNextValueOfAPluginThatRoundsDown)
{
    FakeParameter attack = {"Attack", 0.5};
    attack.resolution = 0.125;
    FakeFx* fx = AddFakeFx(track, "My FX", {attack});
    double step = 0.0625;
    ASSERT_TRUE(Map("My FX", 1, "Attack", 1, nullptr, &step, nullptr, nullptr, nullptr));
    EXPECT_TRUE(Do(1, 1));
    EXPECT_EQ(fx->parameters[0].value, 0.5);
    EXPECT_TRUE(Do(1, 1));
    EXPECT_EQ(fx->parameters[0].value, 0.625);
    EXPECT_TRUE(Do(1, 1));
    EXPECT_TRUE(Do(1, 127)); // the other direction starts from the value that the plugin shows
    EXPECT_EQ(fx->parameters[0].value, 0.5);

    EXPECT_TRUE(Do(1, 1));
    fx->parameters[0].value = 0.25; // the user moves it in the plugin
    EXPECT_TRUE(Do(1, 1));
    EXPECT_EQ(fx->parameters[0].value, 0.25);
}

TEST_F(ApiTest, DirectControlSwitchesAToggleParameter)
{
    FakeFx* fx = AddFakeFx(
        track,
        "My FX",
        {
            {"Bypass", 0., 0., 1., 0.5, 1., true},
    }
    );
    ASSERT_TRUE(map(9, "Bypass", 1));
    EXPECT_TRUE(Do(9, 127));
    EXPECT_EQ(fx->parameters[0].value, 1.);
    EXPECT_TRUE(Do(9, 127));
    EXPECT_EQ(fx->parameters[0].value, 0.);
}

TEST_F(ApiTest, CycleStartsAgainAfterTheLastValue)
{
    FakeFx* fx = AddFakeFx(
        track,
        "My FX",
        {
            {"Type", 0.5, 0., 1., 0.5, 0.5},
    }
    );
    ASSERT_TRUE(map(17, "Type", 3));
    EXPECT_TRUE(Do(17, 127));
    EXPECT_EQ(fx->parameters[0].value, 1.);
    EXPECT_TRUE(Do(17, 127));
    EXPECT_EQ(fx->parameters[0].value, 0.);
}

TEST_F(ApiTest, InvertMirrorsAtTheMiddle)
{
    FakeFx* fx = AddFakeFx(
        track,
        "My FX",
        {
            {"Gain", 0.75, 0., 1., 0.5},
    }
    );
    ASSERT_TRUE(map(9, "Gain", 4));
    EXPECT_TRUE(Do(9, 127));
    EXPECT_EQ(fx->parameters[0].value, 0.25);
}

TEST_F(ApiTest, InvertMirrorsAtTheMiddleOfTheMappedRange)
{
    FakeFx* fx = AddFakeFx(
        track,
        "My FX",
        {
            {"Knee", 0.125, 0., 2., 1.},
    }
    );
    double minimum = 0.;
    double maximum = 0.5;
    ASSERT_TRUE(Map("My FX", 9, "Knee", 4, nullptr, nullptr, nullptr, &minimum, &maximum));
    EXPECT_TRUE(Do(9, 127));
    EXPECT_EQ(fx->parameters[0].value, 0.375);
    EXPECT_TRUE(Do(9, 127));
    EXPECT_EQ(fx->parameters[0].value, 0.125);
}

TEST_F(ApiTest, ForcedToggleUsesTheMappedRange)
{
    FakeFx* fx = AddFakeFx(
        track,
        "My FX",
        {
            {"State", 0.5},
    }
    );
    double minimum = 0.5;
    double maximum = 1.;
    ASSERT_TRUE(Map("My FX", 9, "State", 7, nullptr, nullptr, nullptr, &minimum, &maximum));
    EXPECT_TRUE(Do(9, 127));
    EXPECT_EQ(fx->parameters[0].value, 1.);
    EXPECT_TRUE(Do(9, 127));
    EXPECT_EQ(fx->parameters[0].value, 0.5);
}

TEST_F(ApiTest, BandCommandsSelectTheBandOfTheOtherCommands)
{
    AddFakeFx(track, "VST3: Pro-Q 3 (FabFilter)", {{"Band 1 Gain"}, {"Band 2 Gain"}});
    int fx = -1;
    int parameter = -1;
    EXPECT_TRUE(Get(2, &fx, &parameter));
    EXPECT_EQ(parameter, 0);
    EXPECT_TRUE(Do(18, 127));
    EXPECT_TRUE(Get(2, &fx, &parameter));
    EXPECT_EQ(parameter, 1);
    EXPECT_TRUE(Do(17, 127));
    EXPECT_TRUE(Do(17, 127)); // stays at the first band
    EXPECT_TRUE(Get(2, &fx, &parameter));
    EXPECT_EQ(parameter, 0);
}

TEST_F(ApiTest, GetReturnsNoParameterForABandCommand)
{
    AddFakeFx(track, "VST3: Pro-Q 3 (FabFilter)", {{"Band 1 Gain"}});
    int fx = -1;
    int parameter = 5;
    EXPECT_TRUE(Get(18, &fx, &parameter));
    EXPECT_EQ(fx, 0);
    EXPECT_EQ(parameter, -1);
}

TEST_F(ApiTest, GetFindsTheParameterOfAReversedMapping)
{
    AddFakeFx(track, "VST3: Pro-G (FabFilter)", {{"Threshold"}, {"Style"}});
    int fx = -1;
    int parameter = -1;
    EXPECT_TRUE(Get(17, &fx, &parameter));
    EXPECT_EQ(parameter, 1);
}

TEST_F(ApiTest, NothingHappensWithoutASelectedTrack)
{
    AddFakeFx(
        track,
        "VST: ReaComp (Cockos)",
        {
            {"Threshold", 0.5},
    }
    );
    int fx = -1;
    int parameter = -1;
    EXPECT_TRUE(Get(1, &fx, &parameter));
    fakeReaper.selectedTrack = nullptr;
    EXPECT_FALSE(Get(1, &fx, &parameter));
    EXPECT_TRUE(Do(1, 1));
    EXPECT_TRUE(Do(25, 127));
    EXPECT_EQ(track->fxs[0]->parameters[0].value, 0.5);
}

TEST_F(ApiTest, AnFxThatMatchesTwoMappingsIsOneFx)
{
    AddFakeFx(track, "VST: ReaComp (Cockos)", {{"Threshold"}});
    AddFakeFx(track, "VST: ReaGate (Cockos)", {{"Threshold"}});
    ASSERT_TRUE(Map("Cockos", 1, "Threshold", 1, nullptr, nullptr, nullptr, nullptr, nullptr));
    ASSERT_TRUE(Do(26, 127));
    EXPECT_EQ(track->shownFx, 1);
}

// Returns the lines that Fab_Dump() writes. The folder needs a name of its own, since tests run at the same time.
static std::vector<std::string> GetDump(const char* folderName)
{
    std::filesystem::path parent = std::filesystem::u8path("reafab_\xc3\xa4\xe6\x97\xa5"); // as in a user name
    std::filesystem::path folder = std::filesystem::temp_directory_path() / parent / folderName;
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder / "Scripts");
    fakeReaper.resourcePath = folder.u8string();
    ((void (*)())GetRegisteredApi("Dump"))();

    std::vector<std::string> lines;
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(folder / "Scripts"))
    {
        std::ifstream file(entry.path());
        EXPECT_TRUE(file.is_open());
        std::string line;
        while (std::getline(file, line))
        {
            lines.push_back(line);
        }
    }
    std::filesystem::remove_all(folder);
    return lines;
}

TEST_F(ApiTest, DumpWritesOneMappingPerLine)
{
    ASSERT_TRUE(Clear(""));
    double step = 0.25;
    AddFakeFx(track, "My FX", {{"Gain"}});
    ASSERT_TRUE(map(1, "Gain", 1));
    int fx = -1;
    int parameter = -1;
    EXPECT_FALSE(Get(3, &fx, &parameter)); // must not add a mapping
    EXPECT_TRUE(Do(3, 1));
    double zero = 0.;
    ASSERT_TRUE(Map("My FX", 2, "Say \"Hi\" \\", 1, nullptr, &step, nullptr, &zero, nullptr));

    std::vector<std::string> lines = GetDump("reafab_api_test_dump");
    ASSERT_EQ(lines.size(), 2u);
    EXPECT_EQ(lines[0], "reaper.Fab_Map(\"My FX\", 1, \"Gain\", 1, nil, nil, nil, nil, nil)");
    EXPECT_EQ(lines[1], "reaper.Fab_Map(\"My FX\", 2, \"Say \\\"Hi\\\" \\\\\", 1, nil, 0.25, nil, 0, nil)");
}

TEST_F(ApiTest, DumpWritesADotInNumbersWhereTheSystemHasAComma)
{
    ASSERT_TRUE(Clear(""));
    double step = 0.25;
    ASSERT_TRUE(Map("My FX", 1, "Gain", 1, nullptr, &step, nullptr, nullptr, nullptr));
    // NOLINTBEGIN(concurrency-mt-unsafe): nothing else runs here
    if (!setlocale(LC_NUMERIC, "fi-FI") && !setlocale(LC_NUMERIC, "fi_FI.UTF-8"))
    {
        GTEST_SKIP() << "This system has no Finnish locale.";
    }
    std::vector<std::string> lines = GetDump("reafab_api_test_comma");
    setlocale(LC_NUMERIC, "C");
    // NOLINTEND(concurrency-mt-unsafe)
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_EQ(lines[0], "reaper.Fab_Map(\"My FX\", 1, \"Gain\", 1, nil, 0.25, nil, nil, nil)");
}

TEST_F(ApiTest, FxCommandsSelectTheFxOfTheOtherCommands)
{
    AddFakeFx(track, "VST: ReaComp (Cockos)", {{"Threshold"}});
    AddFakeFx(track, "VST: ReaGate (Cockos)", {{"Threshold"}});
    EXPECT_TRUE(Do(26, 127));
    EXPECT_EQ(track->shownFx, 1);
    int fx = -1;
    int parameter = -1;
    EXPECT_TRUE(Get(1, &fx, &parameter));
    EXPECT_EQ(fx, 1);
    EXPECT_TRUE(Do(26, 127));
    EXPECT_EQ(track->shownFx, -1);
    EXPECT_TRUE(Do(25, 127));
    EXPECT_EQ(track->shownFx, 0);
}

TEST_F(ApiTest, FxButtonIsTheFirstPressAfterATrackChange)
{
    AddFakeFx(track, "VST: ReaComp (Cockos)", {{"Threshold"}});
    EXPECT_TRUE(Do(25, 127));
    EXPECT_EQ(track->shownFx, 0);
    track->shownFx = -1; // the user closes the window
    EXPECT_TRUE(Do(1, 1));
    EXPECT_EQ(track->shownFx, -1);
}

TEST_F(ApiTest, ClearRemovesOneOrAllMappings)
{
    AddFakeFx(track, "VST: ReaComp (Cockos)", {{"Threshold"}});
    AddFakeFx(track, "VST: ReaGate (Cockos)", {{"Threshold"}});
    int fx = -1;
    int parameter = -1;
    EXPECT_FALSE(Clear("Unknown FX"));
    EXPECT_TRUE(Clear("ReaComp"));
    EXPECT_TRUE(Get(1, &fx, &parameter));
    EXPECT_EQ(fx, 1);
    EXPECT_TRUE(Clear(nullptr)); // a script leaves the optional text out
    EXPECT_FALSE(Get(1, &fx, &parameter));
}

TEST_F(ApiTest, AClearedFxHasOnlyItsNewMappings)
{
    AddFakeFx(track, "My FX", {{"Gain"}, {"Mix"}});
    ASSERT_TRUE(map(1, "Gain", 1));
    ASSERT_TRUE(map(2, "Mix", 1));
    ASSERT_TRUE(Clear("My FX"));
    ASSERT_TRUE(map(1, "Mix", 1));
    int fx = -1;
    int parameter = -1;
    EXPECT_TRUE(Get(1, &fx, &parameter));
    EXPECT_EQ(parameter, 1);
    EXPECT_FALSE(Get(2, &fx, &parameter));
}

// More than the plugin reserves memory for
TEST_F(ApiTest, ScriptsCanMapAnyNumberOfFx)
{
    const int count = 200;
    for (int i = 0; i < count; i++)
    {
        ALLOW_BLOCKING_HERE(); // the list has to grow
        ASSERT_TRUE(
            Map(("FX " + std::to_string(i) + ".").c_str(), 1, "Gain", 1, nullptr, nullptr, nullptr, nullptr, nullptr)
        );
    }
    FakeFx* fx = AddFakeFx(track, "", {{"Gain"}});
    for (int i = 0; i < count; i++)
    {
        fx->name = "FX " + std::to_string(i) + ".";
        int index = -1;
        int parameter = -1;
        EXPECT_TRUE(Get(1, &index, &parameter)) << fx->name;
    }
}

TEST_F(ApiTest, BadArgumentsAreRejected)
{
    int bands = 4;
    EXPECT_FALSE(Do(0, 1));
    EXPECT_FALSE(Do(65, 1));
    EXPECT_FALSE(Do(1, 0));
    EXPECT_FALSE(Do(1, 128));
    EXPECT_FALSE(map(0, "Gain", 1));
    EXPECT_FALSE(map(25, "Gain", 1));
    EXPECT_FALSE(map(1, nullptr, 1));
    EXPECT_FALSE(map(1, "Gain", 0));
    EXPECT_FALSE(map(1, "Gain", 9));
    EXPECT_FALSE(Map(nullptr, 1, "Gain", 1, nullptr, nullptr, nullptr, nullptr, nullptr));
    EXPECT_FALSE(Map("My FX", 1, "Gain", 1, &bands, nullptr, nullptr, nullptr, nullptr)); // no 00
    bands = 0;
    EXPECT_FALSE(Map("My FX", 1, "00 Gain", 1, &bands, nullptr, nullptr, nullptr, nullptr));
    EXPECT_FALSE(Map("My FX", 18, "band", 2, &bands, nullptr, nullptr, nullptr, nullptr));
}

TEST_F(ApiTest, BandSelectorNeedsNoPlaceholder)
{
    AddFakeFx(track, "My FX", {{"1 Gain"}, {"2 Gain"}});
    int bands = 2;
    ASSERT_TRUE(Map("My FX", 2, "00 Gain", 1, &bands, nullptr, nullptr, nullptr, nullptr));
    ASSERT_TRUE(Map("My FX", 18, "band", 2, &bands, nullptr, nullptr, nullptr, nullptr));
    EXPECT_TRUE(Do(18, 127));
    int fx = -1;
    int parameter = -1;
    EXPECT_TRUE(Get(2, &fx, &parameter));
    EXPECT_EQ(parameter, 1);
}

TEST_F(ApiTest, TheMostSpecificMappingWithTheCommandWins)
{
    FakeFx* fx = AddFakeFx(track, "VST: ReaComp (Cockos)", {{"Threshold"}, {"Ratio"}, {"Wet"}});
    double step = 0.25;
    ASSERT_TRUE(Map("ReaComp (Cockos)", 1, "Ratio", 1, nullptr, &step, nullptr, nullptr, nullptr));
    ASSERT_TRUE(Map("Rea", 23, "Wet", 1, nullptr, &step, nullptr, nullptr, nullptr));
    ASSERT_TRUE(Map("Rea", 2, "Wet", 1, nullptr, &step, nullptr, nullptr, nullptr));
    EXPECT_TRUE(Do(1, 1));
    EXPECT_EQ(fx->parameters[1].value, 0.25);
    EXPECT_TRUE(Do(23, 127)); // only the broad mapping has it
    EXPECT_EQ(fx->parameters[2].value, 0.25);
    int index = -1;
    int parameter = -1;
    EXPECT_TRUE(Get(2, &index, &parameter)); // the built-in one is more specific
    EXPECT_EQ(parameter, 1);
}

TEST_F(ApiTest, RenamedFxIsStillFound)
{
    AddFakeFx(track, "VST: ReaComp (Cockos)", {{"Threshold"}})->userName = "Vox";
    int fx = -1;
    int parameter = -1;
    EXPECT_TRUE(Get(1, &fx, &parameter));
}

TEST_F(ApiTest, ReloadedPluginStartsAgainWithTheFirstFxAndBand)
{
    AddFakeFx(track, "VST: ReaXcomp (Cockos)", {{"1-Ratio"}, {"2-Ratio"}});
    AddFakeFx(track, "VST: ReaComp (Cockos)", {{"Ratio"}});
    EXPECT_TRUE(Do(18, 127));
    EXPECT_TRUE(Do(26, 127));
    UnloadFakePlugin();
    ASSERT_EQ(LoadFakePlugin(), 1);
    int fx = -1;
    int parameter = -1;
    EXPECT_TRUE(Get(2, &fx, &parameter));
    EXPECT_EQ(fx, 0);
    EXPECT_EQ(parameter, 0);
}

TEST_F(ApiTest, OldReaperFindsTheFxByTheNameThatItShows)
{
    fakeReaper.hasOriginalName = false;
    AddFakeFx(track, "VST: ReaComp (Cockos)", {{"Threshold"}});
    int fx = -1;
    int parameter = -1;
    EXPECT_TRUE(Get(1, &fx, &parameter));
}

TEST_F(ApiTest, FxButtonWithoutAnFxChangesNothing)
{
    AddFakeFx(track, "VST: ReaComp (Cockos)", {{"Threshold"}});
    EXPECT_TRUE(Do(29, 127));
    int fx = -1;
    int parameter = -1;
    EXPECT_TRUE(Get(1, &fx, &parameter));
    EXPECT_EQ(fx, 0);
}

TEST_F(ApiTest, TrackWithFewerFxUsesItsFirst)
{
    AddFakeFx(track, "VST: ReaComp (Cockos)", {{"Threshold"}});
    AddFakeFx(track, "VST: ReaGate (Cockos)", {{"Threshold"}});
    EXPECT_TRUE(Do(26, 127));
    AddFakeFx(AddFakeTrack("Bass"), "VST: ReaComp (Cockos)", {{"Threshold"}});
    int fx = -1;
    int parameter = -1;
    EXPECT_TRUE(Get(1, &fx, &parameter));
    EXPECT_EQ(fx, 0);
    fakeReaper.selectedTrack = track;
    EXPECT_TRUE(Get(1, &fx, &parameter));
    EXPECT_EQ(fx, 1);
}

TEST_F(ApiTest, BandFollowsTheFxAndNotItsMemory)
{
    AddFakeFx(track, "VST: ReaXcomp (Cockos)", {{"1-Ratio"}, {"2-Ratio"}});
    EXPECT_TRUE(Do(18, 127));
    std::unique_ptr<FakeFx> moved(new FakeFx(*track->fxs[0])); // REAPER may give the same FX another address
    track->fxs[0]->guid.Data1 = 1234;                          // and its old address to another FX
    int fx = -1;
    int parameter = -1;
    EXPECT_TRUE(Get(2, &fx, &parameter));
    EXPECT_EQ(parameter, 0);
    track->fxs[0].swap(moved);
    EXPECT_TRUE(Get(2, &fx, &parameter));
    EXPECT_EQ(parameter, 1);
}

TEST_F(ApiTest, ReversedCycleStartsAgainBeforeTheFirstValue)
{
    FakeFx* fx = AddFakeFx(
        track,
        "My FX",
        {
            {"Type", 0.5, 0., 1., 0.5, 0.5},
    }
    );
    ASSERT_TRUE(map(17, "-Type", 3));
    EXPECT_TRUE(Do(17, 127));
    EXPECT_EQ(fx->parameters[0].value, 0.);
    EXPECT_TRUE(Do(17, 127));
    EXPECT_EQ(fx->parameters[0].value, 1.);
}

// Many plugins keep their parameters as 32-bit numbers, which are not exactly what was set.
TEST_F(ApiTest, CycleReachesTheLastValueOfA32BitParameter)
{
    FakeFx* fx = AddFakeFx(
        track,
        "My FX",
        {
            {"Type", (float)(2. / 3.), 0., 1., 0.5, 1. / 3.},
    }
    );
    ASSERT_TRUE(map(17, "Type", 3));
    EXPECT_TRUE(Do(17, 127));
    EXPECT_EQ(fx->parameters[0].value, 1.);
    EXPECT_TRUE(Do(17, 127));
    EXPECT_EQ(fx->parameters[0].value, 0.);
}

TEST_F(ApiTest, ForcedToggleRecognizesA32BitValue)
{
    FakeFx* fx = AddFakeFx(
        track,
        "My FX",
        {
            {"Mix", (float)0.3},
    }
    );
    double minimum = 0.3;
    double maximum = 0.7;
    ASSERT_TRUE(Map("My FX", 9, "Mix", 7, nullptr, nullptr, nullptr, &minimum, &maximum));
    EXPECT_TRUE(Do(9, 127));
    EXPECT_EQ(fx->parameters[0].value, 0.7);
}

TEST_F(ApiTest, LimitsOverrideTheDetectedRangeAndCanBeLeftOut)
{
    FakeFx* fx = AddFakeFx(
        track,
        "My FX",
        {
            {"Gain", 0.5},
    }
    );
    double step = 0.25;
    double minimum = 0.4;
    double maximum = 0.6;
    ASSERT_TRUE(Map("My FX", 1, "Gain", 1, nullptr, &step, nullptr, &minimum, &maximum));
    ASSERT_TRUE(Map("My FX", 2, "Gain", 6, nullptr, &step, nullptr, nullptr, nullptr));
    ASSERT_TRUE(Map("My FX", 3, "Gain", 6, nullptr, &step, nullptr, &minimum, nullptr));
    EXPECT_TRUE(Do(1, 1));
    EXPECT_EQ(fx->parameters[0].value, 0.6);
    EXPECT_TRUE(Do(1, 127));
    EXPECT_EQ(fx->parameters[0].value, 0.4);
    EXPECT_TRUE(Do(2, 1));
    EXPECT_EQ(fx->parameters[0].value, 0.65);
    EXPECT_TRUE(Do(3, 1));
    EXPECT_EQ(fx->parameters[0].value, 0.9);
}

TEST_F(ApiTest, ForcedContinuousControlMovesAToggleParameter)
{
    FakeFx* fx = AddFakeFx(
        track,
        "My FX",
        {
            {"Blend", 0.5, 0., 1., 0.5, 1., true},
    }
    );
    double step = 0.125;
    ASSERT_TRUE(Map("My FX", 1, "Blend", 8, nullptr, &step, nullptr, nullptr, nullptr));
    EXPECT_TRUE(Do(1, 1));
    EXPECT_EQ(fx->parameters[0].value, 0.625);
}

TEST_F(ApiTest, MapRefusesNumbersThatAreNotFiniteAndReversedLimits)
{
    double number = 0.5;
    double smaller = 0.25;
    for (double bad : {(double)NAN, (double)INFINITY, -(double)INFINITY, 1e300})
    {
        EXPECT_FALSE(Map("My FX", 1, "Gain", 1, nullptr, &bad, nullptr, nullptr, nullptr));
        EXPECT_FALSE(Map("My FX", 1, "Gain", 1, nullptr, nullptr, &bad, nullptr, nullptr));
        EXPECT_FALSE(Map("My FX", 1, "Gain", 1, nullptr, nullptr, nullptr, &bad, &number));
        EXPECT_FALSE(Map("My FX", 1, "Gain", 1, nullptr, nullptr, nullptr, &number, &bad));
    }
    EXPECT_FALSE(Map("My FX", 1, "Gain", 6, nullptr, nullptr, nullptr, &number, &smaller));
}

TEST_F(ApiTest, DumpReportsThatItCannotWrite)
{
    fakeReaper.resourcePath = (std::filesystem::temp_directory_path() / "reafab_api_test_missing").u8string();
    ((void (*)())GetRegisteredApi("Dump"))();
    EXPECT_EQ(fakeHost.console, "ReaFab could not write the dump to REAPER's Scripts folder.\n");
}

static DoFunction nestedDo = nullptr;
static GetFunction nestedGet = nullptr;
static ClearFunction nestedClear = nullptr;

static void CallThePluginAgain()
{
    fakeReaper.onFxChange = nullptr;
    int fx = -1;
    int parameter = -1;
    nestedGet(1, &fx, &parameter);
    nestedDo(1, 1);
    fakeReaper.selectedTrack = nullptr;
}

static void ClearTheMappings()
{
    nestedClear(nullptr);
}

TEST_F(ApiTest, NestedCallsFromReaperAreSafe)
{
    FakeFx* fx = AddFakeFx(
        track,
        "My FX",
        {
            {"Gain", 0.5},
    }
    );
    double step = 0.25;
    ASSERT_TRUE(Map("My FX", 1, "Gain", 1, nullptr, &step, nullptr, nullptr, nullptr));
    nestedDo = Do;
    nestedGet = Get;
    fakeReaper.onFxChange = CallThePluginAgain;
    EXPECT_TRUE(Do(1, 1)); // opens the FX window, too
    EXPECT_EQ(fx->parameters[0].value, 0.75);
}

TEST_F(ApiTest, MappingsClearedByANestedCallAreSafe)
{
    FakeParameter value = {"Value"};
    AddFakeFx(track, "VST3: Pro-G (FabFilter)", {{"Threshold"}, value, value, value, value, value});
    nestedClear = Clear;
    fakeReaper.onFxChange = ClearTheMappings;
    int fx = -1;
    int parameter = -1;
    EXPECT_TRUE(Get(1, &fx, &parameter)); // asks the FX for its style
    EXPECT_EQ(parameter, 0);
    EXPECT_FALSE(Get(1, &fx, &parameter));
}

// A string stores a short name in itself, so only long ones show whether the heap is used.
TEST_F(ApiTest, CommandsControlFxAndParametersWithLongNames)
{
    FakeParameter toggle = {"Automatic Makeup Gain"};
    toggle.isToggle = true;
    AddFakeFx(
        track,
        "My FX with a long name",
        {{"Compressor Threshold"}, toggle, {"Filter Frequency-Low Shelf"}, {"Filter Frequency-Band 2"}}
    );
    int bands = 4;
    ASSERT_TRUE(map(1, "Compressor Threshold", 1));
    ASSERT_TRUE(map(9, "-Automatic Makeup Gain", 1));
    ASSERT_TRUE(Map("My FX", 2, "Filter Frequency-*00", 1, &bands, nullptr, nullptr, nullptr, nullptr));
    ASSERT_TRUE(map(10, "Band of the filter", 2));
    ASSERT_TRUE(map(3, "A parameter that the FX doesn't have", 1));
    for (int command : {1, 2, 3, 9, 10, 25})
    {
        SCOPED_TRACE(command);
        EXPECT_TRUE(Do(command, 1));
    }
}

TEST_F(ApiTest, GetFindsParametersWithLongNames)
{
    AddFakeFx(track, "My FX with a long name", {{"Compressor Threshold"}, {"Filter Frequency-Low Shelf"}});
    ASSERT_TRUE(map(1, "Compressor Threshold", 1));
    ASSERT_TRUE(map(2, "Filter Frequency-*1", 1));
    for (int command : {1, 2})
    {
        int fx = -1;
        int parameter = -1;
        EXPECT_TRUE(Get(command, &fx, &parameter));
        EXPECT_EQ(parameter, command - 1);
    }
}

// As in ReaEQ, where the name has the type of the band
TEST_F(ApiTest, ParameterIsFoundByItsPositionAmongSimilarNames)
{
    AddFakeFx(
        track,
        "My FX",
        {{"Freq-Low Shelf"}, {"Gain-Low Shelf"}, {"Freq-Band 2"}, {"Gain-Band 2"}, {"Freq-High Pass 3"}}
    );
    int bands = 4;
    ASSERT_TRUE(map(33, "Freq-*3", 1));
    ASSERT_TRUE(Map("My FX", 1, "Freq-*00", 1, &bands, nullptr, nullptr, nullptr, nullptr));
    ASSERT_TRUE(Map("My FX", 18, "band", 2, &bands, nullptr, nullptr, nullptr, nullptr));
    int fx = -1;
    int parameter = -1;
    EXPECT_TRUE(Get(33, &fx, &parameter));
    EXPECT_EQ(parameter, 4);
    EXPECT_TRUE(Get(1, &fx, &parameter));
    EXPECT_EQ(parameter, 0);
    ASSERT_TRUE(Do(18, 127));
    EXPECT_TRUE(Get(1, &fx, &parameter));
    EXPECT_EQ(parameter, 2);
    track->fxs[0]->parameters[2].name = "Freq-High Shelf 2"; // the user changes the type
    EXPECT_TRUE(Get(1, &fx, &parameter));
    EXPECT_EQ(parameter, 2);
    ASSERT_TRUE(map(33, "Freq-*4", 1));
    EXPECT_FALSE(Get(33, &fx, &parameter));
}

TEST_F(ApiTest, ExactNameWinsOverAPosition)
{
    AddFakeFx(track, "My FX", {{"Gain"}, {"Gain 2"}, {"Gain*2"}});
    ASSERT_TRUE(map(1, "Gain*2", 1));
    int fx = -1;
    int parameter = -1;
    EXPECT_TRUE(Get(1, &fx, &parameter));
    EXPECT_EQ(parameter, 2);
}

TEST_F(ApiTest, SlowTurnsReachTheNextValueOfAParameterFoundByPosition)
{
    FakeParameter time = {"Time-A", 0., 0., 1., 0.5};
    time.resolution = 0.25;
    AddFakeFx(track, "My FX", {time});
    double step = 0.125;
    ASSERT_TRUE(Map("My FX", 1, "Time-*1", 8, nullptr, &step, nullptr, nullptr, nullptr));
    Do(1, 1);
    EXPECT_EQ(track->fxs[0]->parameters[0].value, 0.);
    Do(1, 1);
    EXPECT_EQ(track->fxs[0]->parameters[0].value, 0.25);
}

static std::vector<FakeParameter> GetBands(const char* prefix, const char* suffix, int count)
{
    std::vector<FakeParameter> parameters;
    for (int i = 1; i <= count; i++)
    {
        parameters.push_back({prefix + std::to_string(i) + suffix});
    }
    return parameters;
}

TEST_F(ApiTest, Encoder2ControlsTheFirstEightBandsOfAnEq)
{
    AddFakeFx(track, "VST3: Pro-Q 4 (FabFilter)", GetBands("Band ", " Gain", 24));
    int fx = -1;
    int parameter = -1;
    EXPECT_TRUE(Get(41, &fx, &parameter));
    EXPECT_EQ(parameter, 0);
    EXPECT_TRUE(Get(48, &fx, &parameter));
    EXPECT_EQ(parameter, 7);
    EXPECT_TRUE(Do(18, 127)); // the next band
    EXPECT_TRUE(Get(41, &fx, &parameter));
    EXPECT_EQ(parameter, 0);
}

TEST_F(ApiTest, Encoder2StopsAtTheLastBand)
{
    AddFakeFx(track, "JS: ReEQ - Parametric Graphic Equalizer", GetBands("Filter", " Gain", 8));
    int fx = -1;
    int parameter = -1;
    EXPECT_TRUE(Get(45, &fx, &parameter));
    EXPECT_EQ(parameter, 4);
    EXPECT_FALSE(Get(46, &fx, &parameter));
}

TEST_F(ApiTest, FirstRowOfEncoder2RepeatsTheEncodersOfAnFxWithoutBands)
{
    AddFakeFx(track, "VST: ReaComp (Cockos)", {{"Ratio"}, {"Threshold"}});
    int fx = -1;
    int parameter = -1;
    EXPECT_TRUE(Get(33, &fx, &parameter));
    EXPECT_EQ(parameter, 1);
    EXPECT_TRUE(Get(34, &fx, &parameter));
    EXPECT_EQ(parameter, 0);
}

TEST_F(ApiTest, ReEq2HasSixteenBandsAndReEqFive)
{
    AddFakeFx(track, "JS: ReEQ2 - Parametric Graphic Equalizer", GetBands("Filter", " Gain", 16));
    AddFakeFx(track, "JS: ReEQ - Parametric Graphic Equalizer", GetBands("Filter", " Gain", 16));
    int fx = -1;
    int parameter = -1;
    for (int i = 0; i < 20; i++)
    {
        EXPECT_TRUE(Do(18, 127));
    }
    EXPECT_TRUE(Get(2, &fx, &parameter));
    EXPECT_EQ(parameter, 15);
    EXPECT_TRUE(Do(26, 127)); // the second FX
    for (int i = 0; i < 20; i++)
    {
        EXPECT_TRUE(Do(18, 127));
    }
    EXPECT_TRUE(Get(2, &fx, &parameter));
    EXPECT_EQ(parameter, 4);
}

// Its slope is continuous, other than the one of Pro-Q 3.
TEST_F(ApiTest, ButtonMovesTheSlopeOfProQ4ToTheNextUsualValue)
{
    AddFakeFx(
        track,
        "VST3: Pro-Q 4 (FabFilter)",
        {
            {"Band 1 Slope", 0.2}
    }
    );
    EXPECT_TRUE(Do(22, 127));
    EXPECT_NEAR(track->fxs[0]->parameters[0].value, 0.3, 1e-9); // 18 dB/oct
}

TEST_F(ApiTest, FirstPressTurnsOnAnUnusedBandOfReEq2)
{
    AddFakeFx(
        track,
        "JS: ReEQ2 - Parametric Graphic Equalizer",
        {
            {"Filter1 Mode", 0., 0., 2., 1., 1.}
    }
    );
    EXPECT_TRUE(Do(9, 127));
    EXPECT_EQ(track->fxs[0]->parameters[0].value, 2.);
}
