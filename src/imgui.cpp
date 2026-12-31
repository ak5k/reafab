#include "reafab.h"

namespace reafab
{

static ImGui_Context* ctx = nullptr;
static int imguiActionId = 0;
static bool isMonitorRunning = false;

static void ImGuiFrame()
{
    std::scoped_lock<std::mutex> lock{m};
    Initialize();
    if (!isValid())
        return;
    int& fx = fxIndices[currentFXindex];
    TrackFX_GetFXName(track, fx, bufOut, BUFSIZ);
    std::string fx_name(bufOut);

    std::string text = "track ";
    text += std::to_string((int)GetMediaTrackInfo_Value(track, "IP_TRACKNUMBER"));
    text += std::string(": ");
    GetTrackName(track, bufOut, BUFSIZ);
    text += std::string(bufOut);
    ImGui_Text(ctx, text.c_str());

    text = std::string("fx: ");
    text += fx_name;
    ImGui_Text(ctx, text.c_str());

    std::map<int, ControlTarget> currentControlMap;
    for (auto& [key, value] : controlMap)
    {
        if (fx_name.find(key) != std::string::npos)
        {
            currentControlMap = value;
            break;
        }
    }
    for (auto& [key, value] : currentControlMap)
    {
        (void)key;
        if (value.bands > 0)
        {
            GUID* fx_guid = TrackFX_GetFXGUID(track, fx);
            int band = 1;
            if (previousBand[fx_guid])
                band = previousBand[fx_guid];
            if (value.paramId.find("00") != std::string::npos)
                value.paramId.replace(value.paramId.find("00"), 2, std::to_string(band));
        }
    }
    if (ImGui_BeginTable(ctx, "table1", 9))
    {
        for (int row = 0; row < 4; row++)
        {
            ImGui_TableNextRow(ctx);
            for (int column = 0; column < 9; column++)
            {
                ImGui_TableSetColumnIndex(ctx, column);
                std::string textTable = currentControlMap[row * 8 + column].paramId;
                if (currentControlMap[row * 8 + column].paramId.empty())
                    textTable = std::string("");
                if (currentControlMap[row * 8 + column].control == 4)
                    textTable = std::string("(invert)") + textTable;
                if (currentControlMap[row * 8 + column].control == 3)
                    textTable = std::string("(cycle)") + textTable;
                if (currentControlMap[row * 8 + column].control == 5
                    || currentControlMap[row * 8 + column].control == 7)
                {
                    textTable = std::string("(toggle)") + textTable;
                }
                if (column == 0)
                {
                    if (row == 0)
                        textTable = std::string("enc1-8: ");
                    if (row == 1)
                        textTable = std::string("encp1-8: ");
                    if (row == 2)
                        textTable = std::string("b1-8: ");
                }
                ImGui_Text(ctx, textTable.c_str());
            }
        }
        ImGui_TableSetColumnIndex(ctx, 0);
        text = "b9-16: ";
        ImGui_Text(ctx, text.c_str());
        for (int column = 1; column < 9; column++)
        {
            ImGui_TableSetColumnIndex(ctx, column);
            text = std::string("fx") + std::to_string(column);
            if ((int)fxIndices.size() > column - 1)
            {
                TrackFX_GetFXName(track, fxIndices[column - 1], bufOut, BUFSIZ);
                text = text + std::string(": ");
                text = text + std::string(bufOut);
            }
            ImGui_Text(ctx, text.c_str());
        }
        ImGui_EndTable(ctx);
    }
    return;
}

static void ImGuiLoop()
{
    if (!ctx)
        ctx = ImGui_CreateContext("ReaFab");

    int cond{ImGui_Cond_FirstUseEver};
    ImGui_SetNextWindowSize(ctx, 1024, 144, &cond);

    bool open{true};
    if (ImGui_Begin(ctx, "ReaFab Monitor", &open))
    {
        ImGuiFrame();
        ImGui_End(ctx);
    }

    if (!open || !ImGui_ValidatePtr(ctx, "ImGui_Context*"))
    {
        plugin_register("-timer", reinterpret_cast<void*>(&ImGuiLoop));
        ImGui_DestroyContext(ctx);
        ctx = nullptr;
        isMonitorRunning = false;
    }
}

static bool ImGuiCommandHook(KbdSectionInfo*, int command, int, int, int, HWND)
{
    if (command != imguiActionId)
        return false;
    if (!isMonitorRunning)
        plugin_register("timer", (void*)ImGuiLoop);
    isMonitorRunning = true;
    return true;
}

static custom_action_register_t monitorAction = {0, "AK5K_REAFAB_MONITOR", "ReaFab Monitor", nullptr};

void RegisterImGui()
{
    if (!ImGui_GetVersion) // ReaImGui is not installed
        return;
    imguiActionId = plugin_register("custom_action", &monitorAction);
    plugin_register("hookcommand2", (void*)ImGuiCommandHook);
}

void UnregisterImGui()
{
    if (imguiActionId == 0)
        return;
    // ReaImGui may be unloaded already, so this leaves the context to it.
    if (isMonitorRunning)
        plugin_register("-timer", (void*)ImGuiLoop);
    plugin_register("-hookcommand2", (void*)ImGuiCommandHook);
    plugin_register("-custom_action", &monitorAction);
    ctx = nullptr;
    isMonitorRunning = false;
    imguiActionId = 0;
}

} // namespace reafab
