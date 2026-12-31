#include "testing/fake_reaper.h"

#include <filesystem>
#include <gtest/gtest.h>
#include <locale.h>
#include <stdio.h>
#include <string.h>

typedef bool (*DoFunction)(int command, int value);
typedef bool (*GetFunction)(int command, int* fxOut, int* parameterOut);
typedef bool (*ClearFunction)(const char* id);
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

struct PublishedFunction
{
    const char* name;
    const char* returnType;
    const char* parameterTypes;
    const char* parameterNames;
};

// The ReaScript API as released in v0.3.11. Scripts depend on it: add functions, never change these.
static const PublishedFunction publishedFunctions[] = {
    {"Clear","bool",                                                          "const char*","idStringInOptional"                                                                                             },
    {   "Do", "bool",                                                              "int,int",                       "command,val"},
    { "Dump", "void",                                                                     "",                                  ""},
    {  "Get", "bool",                                                        "int,int*,int*",            "command,fxOut,paramOut"},
    {  "Map",
     "bool", "const char*,int,const char*,int,int*,double*,double*,double*,double*",
     "fxId,command,paramId,control,bandsInOptional,stepInOptional,accelInOptional,minvalInOptional,maxvalInOptional"             },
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

    DoFunction Do = nullptr;
    GetFunction Get = nullptr;
    ClearFunction Clear = nullptr;
    MapFunction Map = nullptr;
    FakeTrack* track = nullptr;
};

TEST_F(ApiTest, PublishedFunctionsAreUnchanged)
{
    for (const PublishedFunction& published : publishedFunctions)
    {
        SCOPED_TRACE(published.name);
        EXPECT_NE(GetRegisteredApi(published.name), nullptr);
        EXPECT_EQ(CountFakeRegistrations((std::string("APIvararg_Fab_") + published.name).c_str()), 1);
        const char* definition = nullptr;
        for (const FakeRegistration& registration : fakeReaper.registrations)
            if (registration.type == std::string("APIdef_Fab_") + published.name)
                definition = (const char*)registration.pointer;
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
            {"Gain", 0.5}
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
            {"Style", 0.5, 0., 1., 0.5, 0.25}
    }
    );
    ASSERT_TRUE(map(1, "Style", 1));
    ASSERT_TRUE(map(2, "-Style", 1));
    EXPECT_TRUE(Do(1, 1));
    EXPECT_EQ(fx->parameters[0].value, 0.75);
    EXPECT_TRUE(Do(2, 1));
    EXPECT_EQ(fx->parameters[0].value, 0.5);
    for (int i = 0; i < 5; i++)
        EXPECT_TRUE(Do(1, 1));
    EXPECT_EQ(fx->parameters[0].value, 1.);
}

TEST_F(ApiTest, DirectControlSwitchesAToggleParameter)
{
    FakeFx* fx = AddFakeFx(
        track,
        "My FX",
        {
            {"Bypass", 0., 0., 1., 0.5, 1., true}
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
            {"Type", 0.5, 0., 1., 0.5, 0.5}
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
            {"Gain", 0.75, 0., 1., 0.5}
    }
    );
    ASSERT_TRUE(map(9, "Gain", 4));
    EXPECT_TRUE(Do(9, 127));
    EXPECT_EQ(fx->parameters[0].value, 0.25);
}

TEST_F(ApiTest, ForcedToggleUsesTheMappedRange)
{
    FakeFx* fx = AddFakeFx(
        track,
        "My FX",
        {
            {"State", 0.5}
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
            {"Threshold", 0.5}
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

// Runs the lines of the dump as REAPER does with the Lua file, as far as Fab_Map() needs it.
TEST_F(ApiTest, DumpWritesOneMappingPerLine)
{
    std::filesystem::path folder = std::filesystem::temp_directory_path() / "reafab_api_test_dump";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder / "Scripts");
    fakeReaper.resourcePath = folder.string();
    ASSERT_TRUE(Clear(""));
    double step = 0.25;
    AddFakeFx(track, "My FX", {{"Gain"}});
    ASSERT_TRUE(map(1, "Gain", 1));
    int fx = -1;
    int parameter = -1;
    EXPECT_FALSE(Get(3, &fx, &parameter)); // must not add a mapping
    EXPECT_TRUE(Do(3, 1));
    ASSERT_TRUE(Map("My FX", 2, "Say \"Hi\" \\", 1, nullptr, &step, nullptr, nullptr, nullptr));

    bool hasCommaLocale = setlocale(LC_NUMERIC, "fi-FI") || setlocale(LC_NUMERIC, "fi_FI.UTF-8");
    ((void (*)())GetRegisteredApi("Dump"))();
    if (hasCommaLocale)
        setlocale(LC_NUMERIC, "C");

    std::vector<std::string> lines;
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(folder / "Scripts"))
    {
        FILE* file = fopen(entry.path().string().c_str(), "r");
        ASSERT_NE(file, nullptr);
        char line[256] = "";
        while (fgets(line, sizeof(line), file))
            lines.push_back(line);
        fclose(file);
    }
    std::filesystem::remove_all(folder);
    ASSERT_EQ(lines.size(), 2u);
    EXPECT_EQ(lines[0], "reaper.Fab_Map(\"My FX\", 1, \"Gain\", 1, nil, nil, nil, nil, nil)\n");
    EXPECT_EQ(lines[1], "reaper.Fab_Map(\"My FX\", 2, \"Say \\\"Hi\\\" \\\\\", 1, nil, 0.25, nil, nil, nil)\n");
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

TEST_F(ApiTest, BadArgumentsAreRejected)
{
    int bands = 4;
    EXPECT_FALSE(Do(0, 1));
    EXPECT_FALSE(Do(33, 1));
    EXPECT_FALSE(Do(1, 0));
    EXPECT_FALSE(Do(1, 128));
    EXPECT_FALSE(map(0, "Gain", 1));
    EXPECT_FALSE(map(25, "Gain", 1));
    EXPECT_FALSE(map(1, nullptr, 1));
    EXPECT_FALSE(map(1, "Gain", 0));
    EXPECT_FALSE(map(1, "Gain", 9));
    EXPECT_FALSE(Map(nullptr, 1, "Gain", 1, nullptr, nullptr, nullptr, nullptr, nullptr));
    EXPECT_FALSE(Map("My FX", 1, "Gain", 1, &bands, nullptr, nullptr, nullptr, nullptr)); // no 00
}
