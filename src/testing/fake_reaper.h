#pragma once

#include <WDL/wdltypes.h>
//
#include <reaper_plugin.h>

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

struct FakeParameter
{
    std::string name;
    double value = 0.;
    double minimum = 0.;
    double maximum = 1.;
    double middle = 0.5;
    double step = 0.; // 0 for a continuous parameter
    bool isToggle = false;
    std::string shownValue = "";
};

struct FakeFx
{
    GUID guid = {};
    std::string name;
    std::vector<FakeParameter> parameters;
};

struct FakeTrack
{
    std::string name;
    std::vector<std::unique_ptr<FakeFx>> fxs;
    int shownFx = -1; // in the FX chain window, or -1 while that is closed
};

struct FakeRegistration
{
    std::string type;
    void* pointer;
    std::string idStr; // of an action
    std::string name;  // of an action
    int commandId;     // of an action, otherwise 0
};

// Models what the comments of the REAPER SDK say. These are assumptions:
// - plugin_register() copies the texts of an action, and finds an action to unregister by its idStr.
// - TrackFX_GetParameterStepSizes() returns false and sets nothing for a continuous parameter.
// - TrackFX_SetParam() keeps the value in the range of the parameter.
// A call that breaks a rule of the SDK, or that the fake doesn't model, fails the test.
struct FakeReaper
{
    std::vector<std::unique_ptr<FakeTrack>> tracks;
    FakeTrack* selectedTrack = nullptr;
    std::string console;
    std::string resourcePath;

    std::set<std::string> missingFunctions; // that this version of REAPER doesn't have
    std::vector<FakeRegistration> registrations;
    int nextCommandId = 50000;
    int nextGuid = 1;

    // ReaImGui. The plugin keeps the addresses of its functions, so a test without ReaImGui needs its own process, as
    // CTest gives it.
    bool hasImGui = false;
    int imGuiContextCount = 0;
    bool isMonitorOpen = true; // false after the user closes the window
    int openWindowCount = 0;   // windows and tables that still need their End call
    std::vector<std::string> monitorTexts;
};

extern FakeReaper fakeReaper;

void ResetFakeReaper();

extern "C" REAPER_PLUGIN_DLL_EXPORT int REAPER_PLUGIN_ENTRYPOINT(REAPER_PLUGIN_HINSTANCE, reaper_plugin_info_t* rec);

// Call the entry point as REAPER does.
int LoadFakePlugin();
void UnloadFakePlugin();
void* GetFakeFunction(const char* name);
std::vector<std::string> GetFakeFunctionNames();

// The function that the plugin registered for ReaScript, or null
void* GetRegisteredApi(const char* name);
int CountFakeRegistrations(const char* type);

// What the user does
FakeTrack* AddFakeTrack(const char* name); // and select it
FakeFx* AddFakeFx(FakeTrack* track, const char* name, const std::vector<FakeParameter>& parameters);
void RunFakeAction(const char* idStr, int value, int relativeMode);
void RunFakeTimers();
