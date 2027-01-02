#include "fake_reaper.h"

#include <algorithm>
#include <stdio.h>
#include <string.h>

#include <gtest/gtest.h>
#include <reaper_imgui_functions.h>
#include <reaper_plugin_functions.h>

FakeReaper fakeReaper;

// REAPER would crash with a track that doesn't exist.
static FakeTrack* GetTrackOrFail(MediaTrack* handle)
{
    for (const std::unique_ptr<FakeTrack>& track : fakeReaper.tracks)
    {
        if (track.get() == (FakeTrack*)handle)
        {
            return track.get();
        }
    }
    ADD_FAILURE() << "The track doesn't exist.";
    return nullptr;
}

static FakeFx* FindFx(MediaTrack* handle, int index)
{
    FakeTrack* track = GetTrackOrFail(handle);
    if (track && index >= 0 && index < (int)track->fxs.size())
    {
        return track->fxs[index].get();
    }
    ADD_FAILURE() << "There is no FX " << index;
    return nullptr;
}

static FakeParameter* FindParameter(MediaTrack* handle, int fxIndex, int index)
{
    FakeFx* fx = FindFx(handle, fxIndex);
    if (fx && index >= 0 && index < (int)fx->parameters.size())
    {
        return &fx->parameters[index];
    }
    ADD_FAILURE() << "There is no parameter " << index;
    return nullptr;
}

static bool CopyText(const std::string& text, char* textOut, int size)
{
    snprintf(textOut, size, "%s", text.c_str());
    return true;
}

static double FakeGetMediaTrackInfo_Value(MediaTrack* handle, const char* name)
{
    FakeTrack* track = GetTrackOrFail(handle);
    if (strcmp(name, "IP_TRACKNUMBER") != 0)
    {
        ADD_FAILURE() << "The fake doesn't model the track value " << name;
    }
    for (int i = 0; i < (int)fakeReaper.tracks.size(); i++)
    {
        if (fakeReaper.tracks[i].get() == track)
        {
            return i + 1;
        }
    }
    return 0.;
}

static const char* FakeGetResourcePath()
{
    return fakeReaper.resourcePath.c_str();
}

static MediaTrack* FakeGetSelectedTrack2(ReaProject*, int index, bool)
{
    return index == 0 ? (MediaTrack*)fakeReaper.selectedTrack : nullptr;
}

static bool FakeGetTrackName(MediaTrack* handle, char* nameOut, int size)
{
    FakeTrack* track = GetTrackOrFail(handle);
    return track && CopyText(track->name, nameOut, size);
}

static void FakeShowConsoleMsg(const char* message)
{
    if (message[0] == 0) // an empty text clears the console
    {
        fakeReaper.console.clear();
    }
    fakeReaper.console += message;
}

static int FakeTrackFX_GetCount(MediaTrack* handle)
{
    FakeTrack* track = GetTrackOrFail(handle);
    return track ? (int)track->fxs.size() : 0;
}

static GUID* FakeTrackFX_GetFXGUID(MediaTrack* track, int fxIndex)
{
    FakeFx* fx = FindFx(track, fxIndex);
    return fx ? &fx->guid : nullptr;
}

static bool FakeTrackFX_GetFXName(MediaTrack* track, int fxIndex, char* nameOut, int size)
{
    FakeFx* fx = FindFx(track, fxIndex);
    return fx && CopyText(fx->userName.empty() ? fx->name : fx->userName, nameOut, size);
}

static bool FakeTrackFX_GetNamedConfigParm(MediaTrack* track, int fxIndex, const char* name, char* textOut, int size)
{
    FakeFx* fx = FindFx(track, fxIndex);
    if (strcmp(name, "original_name") != 0)
    {
        ADD_FAILURE() << "The fake doesn't model the FX value " << name;
    }
    return fx && CopyText(fx->name, textOut, size);
}

static bool FakeTrackFX_GetFormattedParamValue(MediaTrack* track, int fxIndex, int index, char* textOut, int size)
{
    FakeParameter* parameter = FindParameter(track, fxIndex, index);
    return parameter && CopyText(parameter->shownValue, textOut, size);
}

static int FakeTrackFX_GetNumParams(MediaTrack* track, int fxIndex)
{
    FakeFx* fx = FindFx(track, fxIndex);
    return fx ? (int)fx->parameters.size() : 0;
}

static bool FakeTrackFX_GetOpen(MediaTrack* handle, int fxIndex)
{
    FakeTrack* track = GetTrackOrFail(handle);
    return track && track->shownFx == fxIndex;
}

static double FakeTrackFX_GetParamEx(
    MediaTrack* track,
    int fxIndex,
    int index,
    double* minimumOut,
    double* maximumOut,
    double* middleOut
)
{
    FakeParameter* parameter = FindParameter(track, fxIndex, index);
    if (!parameter)
    {
        return 0.;
    }
    *minimumOut = parameter->minimum;
    *maximumOut = parameter->maximum;
    *middleOut = parameter->middle;
    return parameter->value;
}

static bool FakeTrackFX_GetParamName(MediaTrack* track, int fxIndex, int index, char* nameOut, int size)
{
    FakeParameter* parameter = FindParameter(track, fxIndex, index);
    return parameter && CopyText(parameter->name, nameOut, size);
}

static bool FakeTrackFX_GetParameterStepSizes(
    MediaTrack* track,
    int fxIndex,
    int index,
    double* stepOut,
    double* smallStepOut,
    double* largeStepOut,
    bool* isToggleOut
)
{
    FakeParameter* parameter = FindParameter(track, fxIndex, index);
    if (!parameter || (parameter->step == 0. && !parameter->isToggle))
    {
        return false;
    }
    *stepOut = parameter->step;
    *smallStepOut = parameter->step;
    *largeStepOut = parameter->step;
    *isToggleOut = parameter->isToggle;
    return true;
}

static bool FakeTrackFX_SetParam(MediaTrack* track, int fxIndex, int index, double value)
{
    FakeParameter* parameter = FindParameter(track, fxIndex, index);
    if (!parameter)
    {
        return false;
    }
    EXPECT_GE(value, parameter->minimum);
    EXPECT_LE(value, parameter->maximum);
    parameter->value = value;
    if (fakeReaper.onFxChange)
    {
        fakeReaper.onFxChange();
    }
    return true;
}

static void FakeTrackFX_Show(MediaTrack* handle, int fxIndex, int mode)
{
    FakeTrack* track = GetTrackOrFail(handle);
    if (!FindFx(handle, fxIndex))
    {
        return;
    }
    if (mode == 0)
    {
        track->shownFx = -1;
    }
    else if (mode == 1)
    {
        track->shownFx = fxIndex;
    }
    else if (mode != 2) // hides a floating window, which the fake doesn't have
    {
        ADD_FAILURE() << "The fake can't show an FX with mode " << mode;
    }
    if (fakeReaper.onFxChange)
    {
        fakeReaper.onFxChange();
    }
}

static int Fakeplugin_register(const char* type, void* pointer)
{
    bool isUnregistering = type[0] == '-';
    FakeRegistration registration = {isUnregistering ? type + 1 : type, pointer, "", "", 0};
    if (registration.type == "custom_action")
    {
        custom_action_register_t* action = (custom_action_register_t*)pointer;
        registration = {registration.type, nullptr, action->idStr, action->name, 0};
    }

    std::vector<FakeRegistration>& registrations = fakeReaper.registrations;
    int index = 0;
    while (index < (int)registrations.size()
           && (registrations[index].type != registration.type
               || registrations[index].pointer != registration.pointer
               || registrations[index].idStr != registration.idStr))
    {
        index++;
    }
    bool isRegistered = index < (int)registrations.size();

    if (isUnregistering)
    {
        if (!isRegistered)
        {
            ADD_FAILURE() << "There is nothing registered for " << type << " " << registration.idStr;
            return 0;
        }
        registrations.erase(registrations.begin() + index);
        return 1;
    }

    if (isRegistered)
    {
        if (registration.type != "custom_action") // another copy of the plugin may have the same actions
        {
            ADD_FAILURE() << "There is already one registered for " << type;
        }
        return 0;
    }
    if (registration.type == "custom_action")
    {
        registration.commandId = fakeReaper.nextCommandId++;
    }
    registrations.push_back(registration);
    return registration.commandId ? registration.commandId : 1;
}

static void* Fakeplugin_getapi(const char* name);

// ReaImGui

static ImGui_Context* const IM_GUI_CONTEXT = (ImGui_Context*)&fakeReaper;

static void ExpectContext(ImGui_Context* context)
{
    EXPECT_EQ(context, IM_GUI_CONTEXT);
    EXPECT_EQ(fakeReaper.imGuiContextCount, 1);
    EXPECT_TRUE(fakeReaper.isImGuiContextValid);
}

static void FakeImGui_GetVersion(char*, int, char*, int)
{
}

static int FakeImGui_Cond_FirstUseEver()
{
    return 4;
}

static ImGui_Context* FakeImGui_CreateContext(const char*, int*)
{
    fakeReaper.imGuiContextCount = 1;
    fakeReaper.isImGuiContextValid = true;
    return IM_GUI_CONTEXT;
}

static void FakeImGui_DestroyContext(ImGui_Context* context)
{
    ExpectContext(context);
    fakeReaper.imGuiContextCount--;
}

static bool FakeImGui_ValidatePtr(void* pointer, const char*)
{
    return pointer == IM_GUI_CONTEXT && fakeReaper.imGuiContextCount > 0 && fakeReaper.isImGuiContextValid;
}

static void FakeImGui_SetNextWindowSize(ImGui_Context* context, double, double, int*)
{
    ExpectContext(context);
}

static bool FakeImGui_Begin(ImGui_Context* context, const char*, bool* isOpenInOut, int*)
{
    ExpectContext(context);
    fakeReaper.monitorTexts.clear();
    *isOpenInOut = fakeReaper.isMonitorOpen;
    fakeReaper.openWindowCount++;
    return true;
}

static void FakeImGui_End(ImGui_Context* context)
{
    ExpectContext(context);
    fakeReaper.openWindowCount--;
}

static void FakeImGui_Text(ImGui_Context* context, const char* text)
{
    ExpectContext(context);
    fakeReaper.monitorTexts.push_back(text);
}

static bool FakeImGui_BeginTable(ImGui_Context* context, const char*, int, int*, double*, double*, double*)
{
    ExpectContext(context);
    fakeReaper.openWindowCount++;
    return true;
}

static void FakeImGui_EndTable(ImGui_Context* context)
{
    FakeImGui_End(context);
}

static void FakeImGui_TableNextRow(ImGui_Context* context, int*, double*)
{
    ExpectContext(context);
}

static bool FakeImGui_TableSetColumnIndex(ImGui_Context* context, int)
{
    ExpectContext(context);
    return true;
}

struct FakeFunction
{
    const char* name;
    void* pointer;
};

// The conversion checks the signature against the SDK.
#define FAKE(name) {#name, (void*)static_cast<decltype(name)>(Fake##name)}

static const FakeFunction FUNCTIONS[] = {
    FAKE(GetMediaTrackInfo_Value),
    FAKE(GetResourcePath),
    FAKE(GetSelectedTrack2),
    FAKE(GetTrackName),
    FAKE(ShowConsoleMsg),
    FAKE(TrackFX_GetCount),
    FAKE(TrackFX_GetFXGUID),
    FAKE(TrackFX_GetFXName),
    FAKE(TrackFX_GetFormattedParamValue),
    FAKE(TrackFX_GetNamedConfigParm),
    FAKE(TrackFX_GetNumParams),
    FAKE(TrackFX_GetOpen),
    FAKE(TrackFX_GetParamEx),
    FAKE(TrackFX_GetParamName),
    FAKE(TrackFX_GetParameterStepSizes),
    FAKE(TrackFX_SetParam),
    FAKE(TrackFX_Show),
    FAKE(plugin_getapi),
    FAKE(plugin_register),
};

#define FAKE_IMGUI(name) {#name, (void*)Fake##name}

static const FakeFunction IM_GUI_FUNCTIONS[] = {
    FAKE_IMGUI(ImGui_Begin),
    FAKE_IMGUI(ImGui_BeginTable),
    FAKE_IMGUI(ImGui_Cond_FirstUseEver),
    FAKE_IMGUI(ImGui_CreateContext),
    FAKE_IMGUI(ImGui_DestroyContext),
    FAKE_IMGUI(ImGui_End),
    FAKE_IMGUI(ImGui_EndTable),
    FAKE_IMGUI(ImGui_GetVersion),
    FAKE_IMGUI(ImGui_SetNextWindowSize),
    FAKE_IMGUI(ImGui_TableNextRow),
    FAKE_IMGUI(ImGui_TableSetColumnIndex),
    FAKE_IMGUI(ImGui_Text),
    FAKE_IMGUI(ImGui_ValidatePtr),
};

static void* Fakeplugin_getapi(const char* name)
{
    for (const FakeFunction& function : IM_GUI_FUNCTIONS)
    {
        if (fakeReaper.hasImGui && !strcmp(function.name, name))
        {
            return !fakeReaper.hasImGuiDestroyContext && !strcmp(name, "ImGui_DestroyContext") ? nullptr
                                                                                               : function.pointer;
        }
    }
    return GetFakeFunction(name);
}

void* GetFakeFunction(const char* name)
{
    if (fakeReaper.missingFunctions.count(name) > 0)
    {
        return nullptr;
    }
    for (const FakeFunction& function : FUNCTIONS)
    {
        if (!strcmp(function.name, name))
        {
            return function.pointer;
        }
    }
    return nullptr;
}

std::vector<std::string> GetFakeFunctionNames()
{
    std::vector<std::string> names;
    for (const FakeFunction& function : FUNCTIONS)
    {
        names.push_back(function.name);
    }
    return names;
}

void ResetFakeReaper()
{
    fakeReaper = FakeReaper();
}

int LoadFakePlugin()
{
    reaper_plugin_info_t info = {REAPER_PLUGIN_VERSION, nullptr, Fakeplugin_register, GetFakeFunction};
    return REAPER_PLUGIN_ENTRYPOINT(nullptr, &info);
}

void UnloadFakePlugin()
{
    REAPER_PLUGIN_ENTRYPOINT(nullptr, nullptr);
}

void* GetRegisteredApi(const char* name)
{
    for (const FakeRegistration& registration : fakeReaper.registrations)
    {
        if (registration.type == std::string("API_Fab_") + name)
        {
            return registration.pointer;
        }
    }
    return nullptr;
}

int CountFakeRegistrations(const char* type)
{
    int count = 0;
    for (const FakeRegistration& registration : fakeReaper.registrations)
    {
        if (registration.type == type)
        {
            count++;
        }
    }
    return count;
}

FakeTrack* AddFakeTrack(const char* name)
{
    fakeReaper.tracks.emplace_back(new FakeTrack());
    fakeReaper.selectedTrack = fakeReaper.tracks.back().get();
    fakeReaper.selectedTrack->name = name;
    return fakeReaper.selectedTrack;
}

FakeFx* AddFakeFx(FakeTrack* track, const char* name, const std::vector<FakeParameter>& parameters)
{
    track->fxs.emplace_back(new FakeFx());
    FakeFx* fx = track->fxs.back().get();
    fx->guid.Data1 = fakeReaper.nextGuid++;
    fx->name = name;
    fx->parameters = parameters;
    return fx;
}

void RunFakeAction(const char* idStr, int value, int relativeMode)
{
    typedef bool (*Hook)(KbdSectionInfo*, int, int, int, int, HWND);
    int command = 0;
    for (const FakeRegistration& registration : fakeReaper.registrations)
    {
        if (registration.type == "custom_action" && registration.idStr == idStr)
        {
            command = registration.commandId;
        }
    }
    ASSERT_NE(command, 0) << "There is no action " << idStr;

    std::vector<FakeRegistration> registrations = fakeReaper.registrations; // a hook may change them
    for (const FakeRegistration& registration : registrations)
    {
        if (registration.type == "hookcommand2"
            && ((Hook)registration.pointer)(nullptr, command, value, -1, relativeMode, nullptr))
        {
            return;
        }
    }
    ADD_FAILURE() << "No hook handles " << idStr;
}

void RunFakeTimers()
{
    std::vector<FakeRegistration> registrations = fakeReaper.registrations; // a timer may remove itself
    for (const FakeRegistration& registration : registrations)
    {
        if (registration.type == "timer")
        {
            ((void (*)())registration.pointer)();
        }
    }
    EXPECT_EQ(fakeReaper.openWindowCount, 0);
}
