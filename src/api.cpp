#include "reafab.h"

#include <filesystem>
#include <stdio.h>

namespace reafab
{

static bool Do(int command, int val)
{
    if (command < 1 || command > 32 || val < 1 || val > 127)
        return false;
    ProcessCommand(command, val);
    return true;
}

// Lua needs a dot in numbers, whatever the decimal separator of the system is.
static std::string GetLuaNumber(double value)
{
    char text[32] = "";
    snprintf(text, sizeof(text), "%.15g", value);
    for (int i = 0; text[i]; i++)
        if (text[i] == ',')
            text[i] = '.';
    return text;
}

static std::string GetLuaText(const std::string& text)
{
    std::string quoted = "\"";
    for (int i = 0; i < (int)text.size(); i++)
    {
        if (text[i] == '"' || text[i] == '\\')
            quoted += '\\';
        quoted += text[i];
    }
    return quoted + "\"";
}

static std::string GetLuaOption(double value, double defaultValue)
{
    return value == defaultValue ? "nil" : GetLuaNumber(value);
}

void Dump()
{
    std::scoped_lock<std::mutex> lock{m};
    std::time_t now = std::time(nullptr);
    char name[80] = "";
    std::strftime(name, sizeof(name), "reafab_dump-%Y%m%d-%H%M%S.lua", std::localtime(&now));

    // REAPER's paths are UTF-8.
    std::ofstream file(std::filesystem::u8path(GetResourcePath()) / "Scripts" / name);
    ControlTarget defaults;
    for (const std::pair<const std::string, std::map<int, ControlTarget>>& mapping : controlMap)
    {
        for (const std::pair<const int, ControlTarget>& command : mapping.second)
        {
            const ControlTarget& target = command.second;
            std::string line = "reaper.Fab_Map(" + GetLuaText(mapping.first);
            line += ", " + std::to_string(command.first);
            line += ", " + GetLuaText(target.paramId);
            line += ", " + std::to_string(target.control);
            line += ", " + GetLuaOption(target.bands, defaults.bands);
            line += ", " + GetLuaOption(target.step, defaults.step);
            line += ", " + GetLuaOption(target.accel, defaults.accel);
            line += ", " + GetLuaOption(target.minval, defaults.minval);
            line += ", " + GetLuaOption(target.maxval, defaults.maxval);
            file << line << ")\n";
        }
    }
    file.close();
    if (!file)
        ShowConsoleMsg("ReaFab could not write the dump to REAPER's Scripts folder.\n");
}

const char* defstring_Dump =
    "void\0\0\0"
    "Dumps current control mapping into .lua file under "
    "ResourcePath/Scripts/reafab_dump-timestamp.lua";

const char* defstring_Do =
    "bool\0int,int\0command,val\0"
    "Runs ReaFab actions/commands. First "
    "parameter (command) is ReaFab command number, e.g. 3 for 3rd encoder "
    "rotation. Second parameter (val) is MIDI CC Relative value. Value 1 is "
    "increment of 1, 127 is decrement of 1. 2 is inc 2, 126 is dec 2 and so "
    "on. For button press (commands 9-32) a value of 127 is recommended.";

static bool Get(int command, int* fxOut, int* paramOut)
{
    std::scoped_lock<std::mutex> lock{m};
    Initialize();
    if (!isValid() || command < 1 || command > 24)
        return false;
    const ControlTarget* target = FindControlTarget(command);
    if (!target)
        return false;
    int param = target->control == 2 ? -1 : FindParameter(*target);
    if (param == -1 && target->control != 2)
        return false;
    *fxOut = fxIndices[currentFXindex];
    *paramOut = param;
    return true;
}

const char* defstring_Get =
    "bool\0int,int*,int*\0command,fxOut,paramOut\0"
    "Returns target FX and parameter index for given ReaFab command in context "
    "of selected track and ReaFab FX index. Valid command range 1 ... 24. "
    "Returns false if no such command mapping is found. Returns param index -1 "
    "for ReaFab internal band change command.";

static bool Clear(const char* idStringInOptional)
{
    std::scoped_lock<std::mutex> lock{m};
    std::string s = idStringInOptional ? idStringInOptional : "";
    if (s.empty())
    {
        controlMap.clear();
        return true;
    }

    for (auto& i : controlMap)
    {
        if (s.compare(i.first) == 0)
        {
            controlMap.erase(i.first);
            return true;
        }
    }
    return false;
}

const char* defstring_Clear =
    "bool\0const char*\0idStringInOptional\0"
    "Clears ReaFab control map, optionally based on matching idString. Returns "
    "true on success.";

bool Map(
    const char* fxId,
    int command,
    const char* paramId,
    int control,
    const int* bandsInOptional,
    // const double* rateInOptional,
    const double* stepInOptional,
    const double* accelInOptional,
    const double* minvalInOptional,
    const double* maxvalInOptional
)
{
    if (command < 1 || command > 24 || !fxId || !paramId || control < 1 || control > NUMCONTROLTYPES)
        return false;
    std::scoped_lock<std::mutex> lk{m};
    std::string fxIdString{fxId};
    ControlTarget currentControlTarget;
    currentControlTarget.paramId = std::string(paramId);
    currentControlTarget.control = control;
    if (bandsInOptional)
    {
        if (!(currentControlTarget.paramId.find("00") != std::string::npos))
            return false;
        currentControlTarget.bands = *bandsInOptional;
    }
    // if (rateInOptional) {
    //     currentControlTarget.step = *rateInOptional;
    // }
    if (accelInOptional)
        currentControlTarget.accel = *accelInOptional;
    if (minvalInOptional)
        currentControlTarget.minval = *minvalInOptional;
    if (maxvalInOptional)
        currentControlTarget.maxval = *maxvalInOptional;
    if (stepInOptional)
        currentControlTarget.step = *stepInOptional;

    controlMap[fxIdString][command] = currentControlTarget;
    return true;
}

const char* defstring_Map =
    "bool\0"
    "const char*,int,const "
    "char*,int,int*,double*,double*,double*,double*\0"
    "fxId,command,paramId,control,bandsInOptional,stepInOptional,"
    "accelInOptional,"
    "minvalInOptional,maxvalInOptional\0"
    "Creates control mapping for ReaFab command.\n"
    "fxId e.g. \"ReaComp\".\n"
    "command 1-8 for encoders, 9-24 for buttons.\n"
    "paramId e.g. \"Ratio\".\n"
    "control 1 = direct, 2 = band selector, 3 = cycle, 4 = invert, 5 = force "
    "toggle, 6 = force range, 7 = 5 and 6, 8 = force continuous.\n"
    "bands define, if target fx has multiple identical target bands. In this "
    "case, paramId must include 00 placeholder, e.g. \"Band 00 Gain\".\n"
    "step overrides built-in default step of ~0.001 for continuous "
    "parameters.\n"
    "accel overrides built-in default control acceleration step of 1.0.\n"
    "minval & maxval override default detected target param value range.\n"
    "Prefixing paramId with \"-\" reverses direction; useful for creating "
    "separate next/previous mappings for bands or list type value navigation.";

void Register(bool load)
{
    auto count = 8;
    std::string regAction{"custom_action"};
    std::string regHook{"hookcommand2"};

    if (!load)
    {
        regAction = std::string{"-"} + regAction;
        regHook = std::string{"-"} + regHook;
    }

    for (int i = 0; i < count; i++)
    {
        std::string commandStr{"AK5K_REAFAB"};
        std::string actionStr{"ReaFab Encoder "};
        commandStr = commandStr + std::to_string(i + 1);
        actionStr = actionStr + std::to_string(i + 1);
        custom_action_register_t action = {0, commandStr.c_str(), actionStr.c_str(), NULL};
        auto commandId = plugin_register(regAction.c_str(), &action);
        actions[commandId] = i + 1;
    }

    for (int i = 0; i < count; i++)
    {
        std::string commandStr{"AK5K_REAFAB"};
        std::string actionStr{"ReaFab Encoder Push "};
        commandStr = commandStr + std::to_string(i + count + 1);
        actionStr = actionStr + std::to_string(i + 1);
        custom_action_register_t action = {0, commandStr.c_str(), actionStr.c_str(), NULL};
        auto commandId = plugin_register(regAction.c_str(), &action);
        actions[commandId] = i + count + 1;
    }

    count = 8;
    for (int i = 0; i < count; i++)
    {
        std::string commandStr{"AK5K_REAFAB"};
        std::string actionStr{"ReaFab Button "};
        commandStr = commandStr + std::to_string(i + 2 * count + 1);
        actionStr = actionStr + std::to_string(i + 1);
        custom_action_register_t action = {0, commandStr.c_str(), actionStr.c_str(), NULL};
        auto commandId = plugin_register(regAction.c_str(), &action);
        actions[commandId] = i + 2 * count + 1;
    }

    count = 8;
    for (int i = 0; i < count; i++)
    {
        std::string commandStr{"AK5K_REAFAB"};
        std::string actionStr{"ReaFab FX "};
        commandStr = commandStr + std::to_string(i + 3 * count + 1);
        actionStr = actionStr + std::to_string(i + 1);
        custom_action_register_t action = {0, commandStr.c_str(), actionStr.c_str(), NULL};
        auto commandId = plugin_register(regAction.c_str(), &action);
        actions[commandId] = i + 3 * count + 1;
    }

    plugin_register(regHook.c_str(), (void*)OnAction);

    if (load)
    {
        plugin_register("API_Fab_Get", (void*)Get);
        plugin_register("APIdef_Fab_Get", (void*)defstring_Get);
        plugin_register("APIvararg_Fab_Get", reinterpret_cast<void*>(&InvokeReaScriptAPI<&Get>));

        plugin_register("API_Fab_Do", (void*)Do);
        plugin_register("APIdef_Fab_Do", (void*)defstring_Do);
        plugin_register("APIvararg_Fab_Do", reinterpret_cast<void*>(&InvokeReaScriptAPI<&Do>));

        plugin_register("API_Fab_Map", (void*)Map);
        plugin_register("APIdef_Fab_Map", (void*)defstring_Map);
        plugin_register("APIvararg_Fab_Map", reinterpret_cast<void*>(&InvokeReaScriptAPI<&Map>));

        plugin_register("API_Fab_Clear", (void*)Clear);
        plugin_register("APIdef_Fab_Clear", (void*)defstring_Clear);
        plugin_register("APIvararg_Fab_Clear", reinterpret_cast<void*>(&InvokeReaScriptAPI<&Clear>));

        plugin_register("API_Fab_Dump", (void*)Dump);
        plugin_register("APIdef_Fab_Dump", (void*)defstring_Dump);
        plugin_register("APIvararg_Fab_Dump", reinterpret_cast<void*>(&InvokeReaScriptAPI<&Dump>));
    }
    else
    {
        plugin_register("-API_Fab_Dump", (void*)Dump);
        plugin_register("-APIdef_Fab_Dump", (void*)defstring_Dump);
        plugin_register("-APIvararg_Fab_Dump", reinterpret_cast<void*>(&InvokeReaScriptAPI<&Dump>));

        plugin_register("-API_Fab_Get", (void*)Get);
        plugin_register("-APIdef_Fab_Get", (void*)defstring_Get);
        plugin_register("-APIvararg_Fab_Get", reinterpret_cast<void*>(&InvokeReaScriptAPI<&Get>));

        plugin_register("-API_Fab_Do", (void*)Do);
        plugin_register("-APIdef_Fab_Do", (void*)defstring_Do);
        plugin_register("-APIvararg_Fab_Do", reinterpret_cast<void*>(&InvokeReaScriptAPI<&Do>));

        plugin_register("-API_Fab_Map", (void*)Map);
        plugin_register("-APIdef_Fab_Map", (void*)defstring_Map);
        plugin_register("-APIvararg_Fab_Map", reinterpret_cast<void*>(&InvokeReaScriptAPI<&Map>));

        plugin_register("-API_Fab_Clear", (void*)Clear);
        plugin_register("-APIdef_Fab_Clear", (void*)defstring_Clear);
        plugin_register("-APIvararg_Fab_Clear", reinterpret_cast<void*>(&InvokeReaScriptAPI<&Clear>));
    }

    MapPlugins();

    return;
}

} // namespace reafab
