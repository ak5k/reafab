#include <load_reaper_api.h>
//
#define REAIMGUIAPI_IMPLEMENT
#include <reaper_imgui_functions.h>

// Has to come after the headers above, which define the API functions only in this file.
#include "reafab.h"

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

    // Stays loaded but idle when it can't start: REAPER 7.86 crashes on quit after an entry point returned 0.
    if (rec->caller_version == REAPER_PLUGIN_VERSION && LoadReaperApi("ReaFab", rec->GetFunc) && reafab::Register())
    {
        reafab::RegisterImGui();
    }
    return 1;
}
}
