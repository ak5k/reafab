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
    if (text.find('*') != std::string::npos) // a position
    {
        int index = FindParameter(selection, command, text);
        if (index == -1)
        {
            return "";
        }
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

static void ShowRow(const Selection& selection, const char* name, int firstCommand)
{
    ImGui::TableNextRow(ctx);
    ImGui::TableSetColumnIndex(ctx, 0);
    ImGui::Text(ctx, name);
    for (int column = 1; column <= COLUMN_COUNT; column++)
    {
        ImGui::TableSetColumnIndex(ctx, column);
        ImGui::Text(ctx, GetTargetText(selection, firstCommand + column - 1).c_str());
    }
}

static bool HasGrid(const Selection& selection)
{
    for (int command = FIRST_GRID_ENCODER; command < FIRST_GRID_ENCODER + GRID_ENCODER_COUNT; command++)
    {
        if (FindControlTarget(selection.fxName, command))
        {
            return true;
        }
    }
    return false;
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
    ImGui::Text(ctx, ("track " + std::to_string(trackNumber) + ": " + trackName).c_str());
    ImGui::Text(ctx, ("fx: " + selection.fxName).c_str());

    if (!ImGui::BeginTable(ctx, "table1", COLUMN_COUNT + 1))
    {
        return;
    }
    static const char* const rowNames[] = {"enc1-8: ", "encp1-8: ", "b1-8: "};
    for (int row = 0; row < 3; row++)
    {
        ShowRow(selection, rowNames[row], (row * COLUMN_COUNT) + 1);
    }
    ImGui::TableNextRow(ctx);
    ImGui::TableSetColumnIndex(ctx, 0);
    ImGui::Text(ctx, "b9-16: ");
    std::vector<int> fxs = GetSupportedFxs(selection.track);
    for (int column = 1; column <= COLUMN_COUNT; column++)
    {
        ImGui::TableSetColumnIndex(ctx, column);
        std::string text = "fx" + std::to_string(column);
        if (column <= (int)fxs.size())
        {
            text += ": " + GetFxName(selection.track, fxs[column - 1]);
        }
        ImGui::Text(ctx, text.c_str());
    }
    if (HasGrid(selection))
    {
        ShowRow(selection, "grid1-8: ", FIRST_GRID_ENCODER);
        ShowRow(selection, "grid9-16: ", FIRST_GRID_ENCODER + COLUMN_COUNT);
        ShowRow(selection, "grid17-24: ", FIRST_GRID_ENCODER + (2 * COLUMN_COUNT));
        ShowRow(selection, "grid25-32: ", FIRST_GRID_ENCODER + (3 * COLUMN_COUNT));
    }
    ImGui::EndTable(ctx);
}

// Returns false when the user has closed the window.
static bool DrawMonitor()
{
    // ReaImGui drops a context that was not used for a while.
    if (ctx && !ImGui::ValidatePtr(ctx, "ImGui_Context*"))
    {
        ctx = nullptr;
    }
    if (!ctx)
    {
        ctx = ImGui::CreateContext("ReaFab");
    }

    ImGui::SetNextWindowSize(ctx, 1024, 232, ImGui::Cond_FirstUseEver);

    bool isOpen = true;
    if (ImGui::Begin(ctx, "ReaFab Monitor", &isOpen))
    {
        ImGuiFrame();
        ImGui::End(ctx);
    }
    return isOpen;
}

static void ReportError(const ImGui_Error& error)
{
    ShowConsoleMsg((std::string("ReaFab Monitor is not available. ReaImGui says: ") + error.what() + "\n").c_str());
}

static void ImGuiLoop()
{
    bool isOpen = false;
    try // REAPER can't catch the exceptions of ReaImGui's header
    {
        isOpen = DrawMonitor();
    }
    catch (const ImGui_Error& error)
    {
        ReportError(error);
    }
    if (isOpen)
    {
        return;
    }
    plugin_register("-timer", (void*)ImGuiLoop);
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

static bool HasReaImGui()
{
    return plugin_getapi("ImGui_GetVersion") != nullptr; // which every version has
}

static void RegisterMonitorAction()
{
    try
    {
        ImGui::init(plugin_getapi);
    }
    catch (const ImGui_Error& error)
    {
        ReportError(error);
        return;
    }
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
    if (HasReaImGui())
    {
        RegisterMonitorAction();
    }
}

void RegisterImGui()
{
    if (HasReaImGui())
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
