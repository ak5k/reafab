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
    // Clang wants a default where a test leaves it out.
    std::string shownValue = ""; // NOLINT(readability-redundant-string-init)
};

struct FakeFx
{
    GUID guid = {};
    std::string name;
    // When the user renamed it
    std::string userName = ""; // NOLINT(readability-redundant-string-init): as for shownValue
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
// REAPER 7.86 was measured to do this:
// - TrackFX_SetParam() keeps a value outside of the range of the parameter, so the fake refuses it.
// - TrackFX_GetFXName() returns the user's name for a renamed FX, and the value "original_name" its own one.
// - A mapped MIDI CC runs an action with its value, also with 0 when a button is released. A key and a script run it
//   with 63.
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
    bool hasImGuiDestroyContext = true; // only before ReaImGui 0.9
    bool isImGuiContextValid = true;    // false after ReaImGui dropped an unused context
    int imGuiContextCount = 0;
    bool isMonitorOpen = true; // false after the user closes the window
    int openWindowCount = 0;   // windows and tables that still need their End call
    std::vector<std::string> monitorTexts;

    // Called while an FX window opens or a parameter changes, as REAPER lets timers and other extensions run then
    void (*onFxChange)() = nullptr;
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
