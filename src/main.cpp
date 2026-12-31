#include <stdio.h>

#include <WDL/wdltypes.h>

#define REAPERAPI_IMPLEMENT
#include <reaper_plugin_functions.h>
#define REAIMGUIAPI_IMPLEMENT
#include <reaper_imgui_functions.h>

// Has to come after the headers above, which define the API functions only in this file.
#include "reafab.h"

#define REQUIRED_API(name) {(void**)&name, #name}

struct ApiImport
{
    void** pointer;
    const char* name;
};

static void ReportMissingFunction(const char* name)
{
    char message[256] = "";
    snprintf(
        message,
        sizeof(message),
        "ReaFab is not loaded: this version of REAPER doesn't have the API function \"%s\".\n",
        name
    );
    if (ShowConsoleMsg)
        ShowConsoleMsg(message);
    else
        fputs(message, stderr);
}

static bool LoadApi(void* (*getFunction)(const char*))
{
    if (!getFunction)
        return false;

    // reaperapi-funcs.sh reports functions that are missing here.
    const ApiImport imports[] = {
        REQUIRED_API(ShowConsoleMsg), // first, so that it can report the others
        REQUIRED_API(GetMediaTrackInfo_Value),
        REQUIRED_API(GetResourcePath),
        REQUIRED_API(GetSelectedTrack2),
        REQUIRED_API(GetTrackName),
        REQUIRED_API(TrackFX_GetCount),
        REQUIRED_API(TrackFX_GetFXGUID),
        REQUIRED_API(TrackFX_GetFXName),
        REQUIRED_API(TrackFX_GetFormattedParamValue),
        REQUIRED_API(TrackFX_GetNamedConfigParm),
        REQUIRED_API(TrackFX_GetNumParams),
        REQUIRED_API(TrackFX_GetOpen),
        REQUIRED_API(TrackFX_GetParamEx),
        REQUIRED_API(TrackFX_GetParamName),
        REQUIRED_API(TrackFX_GetParameterStepSizes),
        REQUIRED_API(TrackFX_SetParam),
        REQUIRED_API(TrackFX_Show),
        REQUIRED_API(plugin_getapi), // reaper_imgui_functions.h uses it
        REQUIRED_API(plugin_register),
    };

    for (const ApiImport& import : imports)
    {
        *import.pointer = getFunction(import.name);
        if (!*import.pointer)
        {
            ReportMissingFunction(import.name);
            return false;
        }
    }
    return true;
}

extern "C"
{
    REAPER_PLUGIN_DLL_EXPORT int REAPER_PLUGIN_ENTRYPOINT(REAPER_PLUGIN_HINSTANCE, reaper_plugin_info_t* rec)
    {
        if (!rec)
        {
            reafab::UnregisterImGui();
            reafab::Unregister();
            return 0;
        }

        if (rec->caller_version != REAPER_PLUGIN_VERSION || !LoadApi(rec->GetFunc))
            return 0;

        // Stays loaded but idle when it can't start: REAPER 7.86 can crash on quit after an entry point returned 0.
        if (reafab::Register())
            reafab::RegisterImGui();
        return 1;
    }
}
