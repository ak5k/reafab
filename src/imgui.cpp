#include "reafab.h"

#include <reaper_imgui_functions.h>

namespace reafab
{

static ImGui_Context* ctx = nullptr;
static int imguiActionId = 0;
static bool isMonitorRunning = false;

static std::string GetTargetText(const Selection& selection, int command)
{
    const ControlTarget* target = FindControlTarget(selection.fxName, command);
    if (!target)
    {
        return "";
    }
    std::string text = GetParameterName(selection, *target);
    if (target->paramId.rfind('-', 0) == 0)
    {
        text = "-" + text;
    }
    switch (target->control)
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

    if (!ImGui_BeginTable(ctx, "table1", 9))
    {
        return;
    }
    static const char* const rowNames[] = {"enc1-8: ", "encp1-8: ", "b1-8: "};
    for (int row = 0; row < 3; row++)
    {
        ImGui_TableNextRow(ctx);
        ImGui_TableSetColumnIndex(ctx, 0);
        ImGui_Text(ctx, rowNames[row]);
        for (int column = 1; column < 9; column++)
        {
            ImGui_TableSetColumnIndex(ctx, column);
            ImGui_Text(ctx, GetTargetText(selection, (row * 8) + column).c_str());
        }
    }
    ImGui_TableNextRow(ctx);
    ImGui_TableSetColumnIndex(ctx, 0);
    ImGui_Text(ctx, "b9-16: ");
    std::vector<int> fxs = GetSupportedFxs(selection.track);
    for (int column = 1; column < 9; column++)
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

void RegisterImGui()
{
    if (!ImGui_GetVersion) // ReaImGui is not installed
    {
        return;
    }
    imguiActionId = plugin_register("custom_action", &monitorAction);
    plugin_register("hookcommand2", (void*)ImGuiCommandHook);
}

void UnregisterImGui()
{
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
