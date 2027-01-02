#pragma once

#include <testing/fake_plugin_host.h>

#include <memory>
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
    double resolution = 0.;      // the plugin rounds down to multiples of it, unless it is 0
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

// Models what the comments of the REAPER SDK say. These are assumptions:
// - plugin_register() copies the texts of an action, and finds an action to unregister by its idStr.
// - TrackFX_GetParameterStepSizes() returns false and sets nothing for a continuous parameter.
// REAPER 7.86 was measured to do this:
// - TrackFX_SetParam() keeps a value outside of the range of the parameter, so the fake refuses it.
// - ReaXcomp rounds its times down to whole milliseconds, and TrackFX_GetParamEx() returns the rounded value.
// - TrackFX_GetFXName() returns the user's name for a renamed FX, and the value "original_name" its own one.
// - A mapped MIDI CC runs an action with its value, also with 0 when a button is released. A key and a script run it
//   with 63.
// A call that breaks a rule of the SDK, or that the fake doesn't model, fails the test.
struct FakeReaper
{
    std::vector<std::unique_ptr<FakeTrack>> tracks;
    FakeTrack* selectedTrack = nullptr;
    std::string resourcePath;

    int nextGuid = 1;

    // ReaImGui. The plugin keeps the addresses of its functions, so a test without ReaImGui needs its own process, as
    // CTest gives it.
    bool hasImGui = false;
    bool isImGuiOld = false;         // before 0.9, when it got the function that gives the others
    std::string imGuiError;          // what its next call reports, once
    bool isImGuiContextValid = true; // false after ReaImGui dropped an unused context
    int imGuiContextCount = 0;
    bool isMonitorOpen = true; // false after the user closes the window
    int openWindowCount = 0;   // windows and tables that still need their End call
    std::vector<std::string> monitorTexts;

    bool hasOriginalName = true; // not before REAPER 6.79

    // Called while an FX opens its window, changes a parameter or writes a value as text, as REAPER lets timers and
    // other extensions run then
    void (*onFxChange)() = nullptr;
};

extern FakeReaper fakeReaper;

void ResetFakeReaper();

// The functions that the plugin registers for ReaScript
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

// One of them by its name without "Fab_", or null
void* GetRegisteredApi(const char* name);

// What the user does
FakeTrack* AddFakeTrack(const char* name); // and select it
FakeFx* AddFakeFx(FakeTrack* track, const char* name, const std::vector<FakeParameter>& parameters);
void RunFakeAction(const char* idStr, int value, int relativeMode);
void RunFakeFrame(); // runs the timers, which draw the monitor
