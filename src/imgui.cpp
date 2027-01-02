#include "reafab.h"

#include <reaper_imgui_functions.h>

namespace reafab
{

static ImGui_Context* ctx = nullptr;
static int imguiActionId = 0;
static bool isMonitorRunning = false;
static bool isWaitingForReaImGui = false;

static std::string GetTargetText(const Selection& selection, int command)
{
    const ControlTarget* found = FindControlTarget(selection.fxName, command);
    if (!found)
    {
        return "";
    }
    ControlTarget target = *found;
    std::string text = GetParameterName(selection, target);
    int index = text.find('*') != std::string::npos ? FindParameter(selection, command, text) : -1;
    if (index != -1)
    {
        char name[512] = "";
        TrackFX_GetParamName(selection.track, selection.fx, index, name, sizeof(name));
        text = name;
    }
    if (target.paramId.rfind('-', 0) == 0)
    {
        text = "-" + text;
    }
    switch (target.control)
    {
    case CONTROL_INVERT:
        return "(invert)" + text;
    case CONTROL_CYCLE:
        return "(cycle)" + text;
    case CONTROL_TOGGLE:
    case CONTROL_TOGGLE_RANGE:
        return "(toggle)" + text;
    default:
        return text;
    }
}

static void ImGuiFrame()
{
    Selection selection;
    if (!GetSelection(&selection))
    {
        return;
    }

    char trackName[512] = "";
    GetTrackName(selection.track, trackName, sizeof(trackName));
    int trackNumber = GetMediaTrackInfo_Value(selection.track, "IP_TRACKNUMBER");
    ImGui_Text(ctx, ("track " + std::to_string(trackNumber) + ": " + trackName).c_str());
    ImGui_Text(ctx, ("fx: " + selection.fxName).c_str());

    if (!ImGui_BeginTable(ctx, "table1", COLUMN_COUNT + 1))
    {
        return;
    }
    static const char* const rowNames[] = {"enc1-8: ", "encp1-8: ", "b1-8: "};
    for (int row = 0; row < 3; row++)
    {
        ImGui_TableNextRow(ctx);
        ImGui_TableSetColumnIndex(ctx, 0);
        ImGui_Text(ctx, rowNames[row]);
        for (int column = 1; column <= COLUMN_COUNT; column++)
        {
            ImGui_TableSetColumnIndex(ctx, column);
            ImGui_Text(ctx, GetTargetText(selection, (row * COLUMN_COUNT) + column).c_str());
        }
    }
    ImGui_TableNextRow(ctx);
    ImGui_TableSetColumnIndex(ctx, 0);
    ImGui_Text(ctx, "b9-16: ");
    std::vector<int> fxs = GetSupportedFxs(selection.track);
    for (int column = 1; column <= COLUMN_COUNT; column++)
    {
        ImGui_TableSetColumnIndex(ctx, column);
        std::string text = "fx" + std::to_string(column);
        if (column <= (int)fxs.size())
        {
            text += ": " + GetFxName(selection.track, fxs[column - 1]);
        }
        ImGui_Text(ctx, text.c_str());
    }
    ImGui_EndTable(ctx);
}

static void ImGuiLoop()
{
    // ReaImGui drops a context that was not used for a while.
    if (ctx && !ImGui_ValidatePtr(ctx, "ImGui_Context*"))
    {
        ctx = nullptr;
    }
    if (!ctx)
    {
        ctx = ImGui_CreateContext("ReaFab");
    }

    int cond = ImGui_Cond_FirstUseEver;
    ImGui_SetNextWindowSize(ctx, 1024, 144, &cond);

    bool open = true;
    if (ImGui_Begin(ctx, "ReaFab Monitor", &open))
    {
        ImGuiFrame();
        ImGui_End(ctx);
    }
    if (open)
    {
        return;
    }

    plugin_register("-timer", (void*)ImGuiLoop);
    if (ImGui_DestroyContext) // not since ReaImGui 0.9, which does it by itself
    {
        ImGui_DestroyContext(ctx);
    }
    ctx = nullptr;
    isMonitorRunning = false;
}

static bool ImGuiCommandHook(KbdSectionInfo*, int command, int, int, int, HWND)
{
    if (command != imguiActionId)
    {
        return false;
    }
    if (!isMonitorRunning)
    {
        plugin_register("timer", (void*)ImGuiLoop);
    }
    isMonitorRunning = true;
    return true;
}

static custom_action_register_t monitorAction = {0, "AK5K_REAFAB_MONITOR", "ReaFab Monitor", nullptr};

static void RegisterMonitorAction()
{
    imguiActionId = plugin_register("custom_action", &monitorAction);
    if (imguiActionId == 0)
    {
        ShowConsoleMsg("ReaFab Monitor is not available: the action AK5K_REAFAB_MONITOR exists already.\n");
        return;
    }
    plugin_register("hookcommand2", (void*)ImGuiCommandHook);
}

static void OnStartupFinished()
{
    plugin_register("-timer", (void*)OnStartupFinished);
    isWaitingForReaImGui = false;
    if (ImGui_GetVersion) // otherwise ReaImGui is not installed
    {
        RegisterMonitorAction();
    }
}

void RegisterImGui()
{
    if (ImGui_GetVersion)
    {
        RegisterMonitorAction();
        return;
    }
    // REAPER may load ReaImGui after ReaFab. Timers run when all extensions are loaded.
    isWaitingForReaImGui = true;
    plugin_register("timer", (void*)OnStartupFinished);
}

void UnregisterImGui()
{
    if (isWaitingForReaImGui)
    {
        plugin_register("-timer", (void*)OnStartupFinished);
        isWaitingForReaImGui = false;
    }
    if (imguiActionId == 0)
    {
        return;
    }
    // ReaImGui may be unloaded already, so this leaves the context to it.
    if (isMonitorRunning)
    {
        plugin_register("-timer", (void*)ImGuiLoop);
    }
    plugin_register("-hookcommand2", (void*)ImGuiCommandHook);
    plugin_register("-custom_action", &monitorAction);
    ctx = nullptr;
    isMonitorRunning = false;
    imguiActionId = 0;
}

} // namespace reafab
