#include "reafab.h"

#include <math.h>
#include <stdio.h>
#include <time.h>

#include <WDL/win32_utf8.h>

#include <reascript_vararg.h>

#define MAX_NUMBER 1e10 // either sign, for the numbers that scripts pass; larger than any value of a parameter

namespace reafab
{

static bool Do(int command, int val)
{
    if (command < 1 || command > COMMAND_COUNT || val < 1 || val > 127)
    {
        return false;
    }
    ProcessCommand(command, val);
    return true;
}

// Lua needs a dot in numbers, whatever the decimal separator of the system is.
static std::string GetLuaNumber(double value)
{
    char text[32] = "";
    snprintf(text, sizeof(text), "%.15g", value);
    for (int i = 0; text[i]; i++)
    {
        if (text[i] == ',')
        {
            text[i] = '.';
        }
    }
    return text;
}

static std::string GetLuaText(const std::string& text)
{
    std::string quoted = "\"";
    for (int i = 0; i < (int)text.size(); i++)
    {
        if (text[i] == '"' || text[i] == '\\')
        {
            quoted += '\\';
        }
        quoted += text[i];
    }
    return quoted + "\"";
}

static std::string GetLuaOption(double value, bool isGiven)
{
    return isGiven ? GetLuaNumber(value) : "nil";
}

static void Dump()
{
    time_t now = time(nullptr);
    char name[80] = "";
    // NOLINTNEXTLINE(concurrency-mt-unsafe): REAPER runs this on the main thread
    strftime(name, sizeof(name), "reafab_dump-%Y%m%d-%H%M%S.lua", localtime(&now));

    // REAPER's paths are UTF-8.
    std::string path = std::string(GetResourcePath()) + "/Scripts/" + name;
    std::string text;
    ControlTarget defaults;
    for (const std::pair<const std::string, Mapping>& mapping : controlMap)
    {
        for (const std::pair<const int, ControlTarget>& command : mapping.second)
        {
            const ControlTarget& target = command.second;
            text += "reaper.Fab_Map(" + GetLuaText(mapping.first);
            text += ", " + std::to_string(command.first);
            text += ", " + GetLuaText(target.paramId);
            text += ", " + std::to_string(target.control);
            text += ", " + GetLuaOption(target.bands, target.bands != defaults.bands);
            text += ", " + GetLuaOption(target.step, target.step != defaults.step);
            text += ", " + GetLuaOption(target.accel, target.accel != defaults.accel);
            text += ", " + GetLuaOption(target.minval, target.hasMinimum);
            text += ", " + GetLuaOption(target.maxval, target.hasMaximum);
            text += ")\n";
        }
    }
    FILE* file = fopenUTF8(path.c_str(), "w");
    bool isWritten = file && fputs(text.c_str(), file) >= 0;
    if (file && fclose(file) != 0) // writes what is still in the buffer
    {
        isWritten = false;
    }
    if (!isWritten)
    {
        ShowConsoleMsg("ReaFab could not write the dump to REAPER's Scripts folder.\n");
    }
}

static const char* defstring_Dump =
    "void\0\0\0"
    "Dumps current control mapping into .lua file under "
    "ResourcePath/Scripts/reafab_dump-timestamp.lua";

static const char* defstring_Do =
    "bool\0int,int\0command,val\0"
    "Runs ReaFab actions/commands. First "
    "parameter (command) is ReaFab command number, e.g. 3 for 3rd encoder "
    "rotation. Second parameter (val) is MIDI CC Relative value. Value 1 is "
    "increment of 1, 127 is decrement of 1. 2 is inc 2, 126 is dec 2 and so "
    "on. For button press (commands 9-32) a value of 127 is recommended. "
    "Commands 33-64 are the encoders of the grid. "
    "Returns false if command or val is out of range, otherwise true, also when "
    "there is nothing to control.";

static bool Get(int command, int* fxOut, int* paramOut)
{
    Selection selection;
    if (!IsMappable(command) || !GetSelection(&selection))
    {
        return false;
    }
    const ControlTarget* found = FindControlTarget(selection.fxName, command);
    if (!found)
    {
        return false;
    }
    ControlTarget target = *found;
    int index = -1;
    if (target.control != CONTROL_BAND)
    {
        index = FindParameter(selection, command, GetParameterName(selection, target));
        if (index == -1)
        {
            return false;
        }
    }
    *fxOut = selection.fx;
    *paramOut = index;
    return true;
}

static const char* defstring_Get =
    "bool\0int,int*,int*\0command,fxOut,paramOut\0"
    "Returns target FX and parameter index for given ReaFab command in context "
    "of selected track and ReaFab FX index. Valid command ranges 1 ... 24 and 33 ... 64. "
    "Returns false if no such command mapping is found. Returns param index -1 "
    "for ReaFab internal band change command.";

static bool Clear(const char* idStringInOptional)
{
    if (idStringInOptional && idStringInOptional[0])
    {
        return controlMap.erase(idStringInOptional) > 0;
    }
    controlMap.clear();
    return true;
}

static const char* defstring_Clear =
    "bool\0const char*\0idStringInOptional\0"
    "Clears ReaFab control map, optionally based on matching idString. Returns "
    "true on success.";

static bool IsMissingOrInRange(const double* number)
{
    return !number || fabs(*number) <= MAX_NUMBER;
}

static bool
Map(const char* fxId,
    int command,
    const char* paramId,
    int control,
    const int* bandsInOptional,
    const double* stepInOptional,
    const double* accelInOptional,
    const double* minvalInOptional,
    const double* maxvalInOptional)
{
    if (!IsMappable(command) || !fxId || !paramId || control < CONTROL_DIRECT || control > CONTROL_CONTINUOUS)
    {
        return false;
    }
    if (!IsMissingOrInRange(stepInOptional)
        || !IsMissingOrInRange(accelInOptional)
        || !IsMissingOrInRange(minvalInOptional)
        || !IsMissingOrInRange(maxvalInOptional))
    {
        return false;
    }
    if (minvalInOptional && maxvalInOptional && *minvalInOptional > *maxvalInOptional)
    {
        return false;
    }

    if (bandsInOptional && *bandsInOptional < 1)
    {
        return false;
    }

    ControlTarget target;
    target.paramId = paramId;
    target.control = control;
    // The name of a band selector is only a label.
    if (bandsInOptional && control != CONTROL_BAND && target.paramId.find("00") == std::string::npos)
    {
        return false;
    }
    if (bandsInOptional)
    {
        target.bands = *bandsInOptional;
    }
    if (stepInOptional)
    {
        target.step = *stepInOptional;
    }
    if (accelInOptional)
    {
        target.accel = *accelInOptional;
    }
    target.hasMinimum = minvalInOptional != nullptr;
    if (minvalInOptional)
    {
        target.minval = *minvalInOptional;
    }
    target.hasMaximum = maxvalInOptional != nullptr;
    if (maxvalInOptional)
    {
        target.maxval = *maxvalInOptional;
    }
    controlMap[fxId][command] = target;
    return true;
}

static const char* defstring_Map =
    "bool\0"
    "const char*,int,const "
    "char*,int,int*,double*,double*,double*,double*\0"
    "fxId,command,paramId,control,bandsInOptional,stepInOptional,"
    "accelInOptional,"
    "minvalInOptional,maxvalInOptional\0"
    "Creates control mapping for ReaFab command.\n"
    "fxId e.g. \"ReaComp\".\n"
    "command 1-8 for encoders, 9-24 for buttons, 33-64 for the grid of 32 encoders.\n"
    "paramId e.g. \"Ratio\".\n"
    "control 1 = direct, 2 = band selector, 3 = cycle, 4 = invert, 5 = force "
    "toggle, 6 = force range, 7 = 5 and 6, 8 = force continuous.\n"
    "bands define, if target fx has multiple identical target bands. In this "
    "case, paramId must include 00 placeholder, e.g. \"Band 00 Gain\". The paramId "
    "of a band selector is only a label.\n"
    "A * and a number in paramId find a parameter by its position among those whose names start with the same text, "
    "e.g. \"Freq-*3\", or \"Freq-*00\" with bands.\n"
    "step overrides built-in default step of ~0.001 for continuous "
    "parameters.\n"
    "accel overrides built-in default control acceleration step of 1.0.\n"
    "minval & maxval override default detected target param value range.\n"
    "Prefixing paramId with \"-\" reverses direction; useful for creating "
    "separate next/previous mappings for bands or list type value navigation.\n"
    "Returns false if an argument is not valid.";

struct ApiFunction
{
    // Each name starts with "-", which unregisters; one character further it registers.
    const char* functionName;
    const char* definitionName;
    const char* varargName;
    void* function;
    void* definition;
    void* vararg;
};

#define API_FUNCTION(name)    \
    {"-API_Fab_" #name,       \
     "-APIdef_Fab_" #name,    \
     "-APIvararg_Fab_" #name, \
     (void*)(name),           \
     (void*)defstring_##name, \
     (void*)REASCRIPT_CALL(name)}

static const ApiFunction API_FUNCTIONS[] = {
    API_FUNCTION(Get),
    API_FUNCTION(Do),
    API_FUNCTION(Map),
    API_FUNCTION(Clear),
    API_FUNCTION(Dump),
};

static int commandIds[COMMAND_COUNT] = {};
static bool isRegistered = false;

static bool OnAction(KbdSectionInfo*, int commandId, int val, int, int relmode, HWND)
{
    int command = 1;
    while (command <= COMMAND_COUNT && commandIds[command - 1] != commandId)
    {
        command++;
    }
    if (command > COMMAND_COUNT)
    {
        return false;
    }

    bool isEncoder = IsEncoder(command);
    if (isEncoder && relmode == 0)
    {
        ShowConsoleMsg("Not MIDI Relative\n");
    }
    else if (isEncoder || val != 0) // a button sends 0 when it is released
    {
        ProcessCommand(command, val, relmode);
    }
    return true;
}

// Returns false when the action can't be registered.
static bool RegisterAction(int command, bool isUnregistering)
{
    static const char* const groupNames[] = {"Encoder", "Encoder Push", "Button", "FX"};
    char id[32] = "";
    char name[64] = "";
    int index = command - 1;
    snprintf(id, sizeof(id), "AK5K_REAFAB%d", command);
    if (command >= FIRST_GRID_ENCODER)
    {
        snprintf(name, sizeof(name), "ReaFab Grid Encoder %d", command - FIRST_GRID_ENCODER + 1);
    }
    else
    {
        snprintf(name, sizeof(name), "ReaFab %s %d", groupNames[index / COLUMN_COUNT], (index % COLUMN_COUNT) + 1);
    }
    custom_action_register_t action = {0, id, name, nullptr};
    if (isUnregistering)
    {
        plugin_register("-custom_action", &action);
        commandIds[index] = 0;
        return true;
    }
    commandIds[index] = plugin_register("custom_action", &action);
    if (commandIds[index] != 0)
    {
        return true;
    }
    char message[256] = "";
    snprintf(
        message,
        sizeof(message),
        "ReaFab did not start: the action %s exists already. Is there a second copy of ReaFab in UserPlugins?\n",
        id
    );
    ShowConsoleMsg(message);
    return false;
}

bool Register()
{
    for (int command = 1; command <= COMMAND_COUNT; command++)
    {
        if (RegisterAction(command, false))
        {
            continue;
        }
        while (--command >= 1)
        {
            RegisterAction(command, true);
        }
        return false;
    }
    plugin_register("hookcommand2", (void*)OnAction);
    for (const ApiFunction& api : API_FUNCTIONS)
    {
        plugin_register(api.functionName + 1, api.function);
        plugin_register(api.definitionName + 1, api.definition);
        plugin_register(api.varargName + 1, api.vararg);
    }
    MapPlugins();
    ResetCommands();
    isRegistered = true;
    return true;
}

void Unregister()
{
    if (!isRegistered)
    {
        return;
    }
    for (const ApiFunction& api : API_FUNCTIONS)
    {
        plugin_register(api.varargName, api.vararg);
        plugin_register(api.definitionName, api.definition);
        plugin_register(api.functionName, api.function);
    }
    plugin_register("-hookcommand2", (void*)OnAction);
    for (int command = 1; command <= COMMAND_COUNT; command++)
    {
        RegisterAction(command, true);
    }
    isRegistered = false;
}

} // namespace reafab
