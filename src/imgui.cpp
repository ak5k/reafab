#include "state.h"

#include <stdio.h>
#include <string.h>

#include <reaper_imgui_functions.h>
#include <realtime_check.h>

namespace reafab
{

static void ShowTarget(const Selection& selection, int command)
{
    const ControlTarget* found = FindControlTarget(selection.fxName, command);
    if (!found)
    {
        ImGui::Text(state->imguiContext, "");
        return;
    }
    int controlType = found->control; // a call into REAPER can remove the mapping
    bool isReversed = IsReversed(*found);
    char name[NAME_SIZE] = "";
    GetParameterName(selection, *found, name, sizeof(name));
    if (strchr(name, '*')) // a position
    {
        int index = FindParameter(selection, command, name);
        if (index == -1)
        {
            ImGui::Text(state->imguiContext, "");
            return;
        }
        TrackFX_GetParamName(selection.track, selection.fx, index, name, sizeof(name));
    }
    const char* prefix = "";
    switch (controlType)
    {
    case CONTROL_INVERT:
        prefix = "(invert)";
        break;
    case CONTROL_CYCLE:
        prefix = "(cycle)";
        break;
    case CONTROL_TOGGLE:
    case CONTROL_TOGGLE_RANGE:
        prefix = "(toggle)";
        break;
    default:
        break;
    }
    char text[NAME_SIZE + 16] = "";
    snprintf(text, sizeof(text), "%s%s%s", prefix, isReversed ? "-" : "", name);
    ImGui::Text(state->imguiContext, text);
}

static void ShowRow(const Selection& selection, const char* name, int firstCommand)
{
    ImGui::TableNextRow(state->imguiContext);
    ImGui::TableSetColumnIndex(state->imguiContext, 0);
    ImGui::Text(state->imguiContext, name);
    for (int column = 1; column <= COLUMN_COUNT; column++)
    {
        ImGui::TableSetColumnIndex(state->imguiContext, column);
        ShowTarget(selection, firstCommand + column - 1);
    }
}

static bool HasEncoder2(const Selection& selection)
{
    for (int command = FIRST_ENCODER2; command < FIRST_ENCODER2 + ENCODER2_COUNT; command++)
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
    Selection selection = {};
    if (!GetSelection(&selection))
    {
        return;
    }

    char trackName[NAME_SIZE] = "";
    char text[NAME_SIZE + 32] = "";
    GetTrackName(selection.track, trackName, sizeof(trackName));
    int trackNumber = GetMediaTrackInfo_Value(selection.track, "IP_TRACKNUMBER");
    snprintf(text, sizeof(text), "track %d: %s", trackNumber, trackName);
    ImGui::Text(state->imguiContext, text);
    snprintf(text, sizeof(text), "fx: %s", selection.fxName);
    ImGui::Text(state->imguiContext, text);

    if (!ImGui::BeginTable(state->imguiContext, "table1", COLUMN_COUNT + 1))
    {
        return;
    }
    static const char* const rowNames[] = {"enc1-8: ", "encp1-8: ", "b1-8: "};
    for (int row = 0; row < 3; row++)
    {
        ShowRow(selection, rowNames[row], (row * COLUMN_COUNT) + 1);
    }
    ImGui::TableNextRow(state->imguiContext);
    ImGui::TableSetColumnIndex(state->imguiContext, 0);
    ImGui::Text(state->imguiContext, "b9-16: ");
    int fxs[COLUMN_COUNT] = {};
    int count = GetSupportedFxs(selection.track, fxs, COLUMN_COUNT);
    for (int column = 1; column <= COLUMN_COUNT; column++)
    {
        ImGui::TableSetColumnIndex(state->imguiContext, column);
        char name[NAME_SIZE] = "";
        if (column <= count)
        {
            GetFxName(selection.track, fxs[column - 1], name, sizeof(name));
        }
        snprintf(text, sizeof(text), "fx%d%s%s", column, column <= count ? ": " : "", name);
        ImGui::Text(state->imguiContext, text);
    }
    if (HasEncoder2(selection))
    {
        ShowRow(selection, "enc2 1-8: ", FIRST_ENCODER2);
        ShowRow(selection, "enc2 9-16: ", FIRST_ENCODER2 + COLUMN_COUNT);
        ShowRow(selection, "enc2 17-24: ", FIRST_ENCODER2 + (2 * COLUMN_COUNT));
        ShowRow(selection, "enc2 25-32: ", FIRST_ENCODER2 + (3 * COLUMN_COUNT));
    }
    ImGui::EndTable(state->imguiContext);
}

// Returns false when the user has closed the window.
static bool DrawMonitor()
{
    // ReaImGui drops a context that was not used for a while.
    if (state->imguiContext && !ImGui::ValidatePtr(state->imguiContext, "ImGui_Context*"))
    {
        state->imguiContext = nullptr;
    }
    if (!state->imguiContext)
    {
        state->imguiContext = ImGui::CreateContext("ReaFab");
    }

    ImGui::SetNextWindowSize(state->imguiContext, 1024, 232, ImGui::Cond_FirstUseEver);

    bool isOpen = true;
    if (ImGui::Begin(state->imguiContext, "ReaFab Monitor", &isOpen))
    {
        ImGuiFrame();
        ImGui::End(state->imguiContext);
    }
    return isOpen;
}

static void ReportError(const ImGui_Error& error)
{
    ShowConsoleMsg((std::string("ReaFab Monitor is not available. ReaImGui says: ") + error.what() + "\n").c_str());
}

static void ImGuiLoop() REALTIME_CHECKED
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
    state->imguiContext = nullptr;
    state->isMonitorRunning = false;
}

static bool ImGuiCommandHook(KbdSectionInfo*, int command, int, int, int, HWND) REALTIME_CHECKED
{
    if (command != state->monitorActionId)
    {
        return false;
    }
    if (!state->isMonitorRunning)
    {
        plugin_register("timer", (void*)ImGuiLoop);
    }
    state->isMonitorRunning = true;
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
    state->monitorActionId = plugin_register("custom_action", &monitorAction);
    if (state->monitorActionId == 0)
    {
        ShowConsoleMsg("ReaFab Monitor is not available: the action AK5K_REAFAB_MONITOR exists already.\n");
        return;
    }
    plugin_register("hookcommand2", (void*)ImGuiCommandHook);
}

static void OnStartupFinished() REALTIME_CHECKED
{
    plugin_register("-timer", (void*)OnStartupFinished);
    state->isWaitingForReaImGui = false;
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
    state->isWaitingForReaImGui = true;
    plugin_register("timer", (void*)OnStartupFinished);
}

void UnregisterImGui()
{
    if (!state)
    {
        return; // it did not start
    }
    if (state->isWaitingForReaImGui)
    {
        plugin_register("-timer", (void*)OnStartupFinished);
    }
    if (state->monitorActionId == 0)
    {
        return;
    }
    // ReaImGui may be unloaded already, so this leaves the context to it.
    if (state->isMonitorRunning)
    {
        plugin_register("-timer", (void*)ImGuiLoop);
    }
    plugin_register("-hookcommand2", (void*)ImGuiCommandHook);
    plugin_register("-custom_action", &monitorAction);
}

} // namespace reafab
