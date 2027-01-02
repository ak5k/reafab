#pragma once

#include <map>
#include <string>
#include <vector>

#include <WDL/wdltypes.h>
#include <reaper_plugin_functions.h>

// Everything here runs on REAPER's main thread. A call into REAPER can call ReaFab again, for example when a plugin
// shows a message box, so no function keeps a reference to a mapping over such a call.
namespace reafab
{

// Commands 1 to 8 are encoders, 9 to 24 buttons, 25 to 32 select the FX, and 33 to 64 are a grid of encoders in rows
// of 8. Bindings and scripts use the numbers.
#define COLUMN_COUNT       8
#define ENCODER_COUNT      8
#define FIRST_FX_COMMAND   25
#define FIRST_GRID_ENCODER 33
#define GRID_ENCODER_COUNT 32
#define COMMAND_COUNT      64

// Of a parameter for which the plugin reports none
#define DEFAULT_STEP 0.0013123359531164

// How a command changes its parameter. Scripts and dumps use the numbers.
enum ControlType
{
    CONTROL_DIRECT = 1,
    CONTROL_BAND,
    CONTROL_CYCLE,
    CONTROL_INVERT,
    CONTROL_TOGGLE,
    CONTROL_RANGE,
    CONTROL_TOGGLE_RANGE,
    CONTROL_CONTINUOUS,
};

class ControlTarget
{
public:
    // Starts with "-" when the direction is reversed, has "00" in place of the band, and "*" before a position among
    // the parameters whose names start with the same text
    std::string paramId;
    int control{0};
    int bands{0};
    double step{DEFAULT_STEP};
    double accel{1.};
    double minval{0}; // only when hasMinimum, otherwise the parameter's own
    double maxval{0};
    bool hasMinimum{false};
    bool hasMaximum{false};
};

typedef std::map<int, ControlTarget> Mapping; // by command

// By a part of the FX name. The longest one that has the command wins.
extern std::map<std::string, Mapping> controlMap;

// Both kinds of encoders; the others are buttons
bool IsTurned(int command);

// All but the buttons that select the FX
bool IsMappable(int command);

void MapPlugins();

// Null when there is none. Valid until controlMap changes.
const ControlTarget* FindControlTarget(const std::string& fxName, int command);

// The name that the FX has without the user's own one
std::string GetFxName(MediaTrack* track, int fx);

// The FX of the track that have a mapping
std::vector<int> GetSupportedFxs(MediaTrack* track);

// What the commands control
class Selection
{
public:
    MediaTrack* track{nullptr};
    int fx{0};
    std::string fxName;
};

// Returns false when no track is selected, or when it has no supported FX.
bool GetSelection(Selection* selection);

// The name of the parameter that the target controls now, or its position, as "Freq-*3"
std::string GetParameterName(const Selection& selection, const ControlTarget& target);

// Returns -1 when the FX has no such parameter.
int FindParameter(const Selection& selection, int command, const std::string& name);

void ProcessCommand(int command, int val, int relmode = 1);

// Forgets the selected FX, the bands and everything else that the commands remember.
void ResetCommands();

// Returns false when another copy of the plugin has the actions. This one then stays idle.
bool Register();
void Unregister();
void RegisterImGui();
void UnregisterImGui();
} // namespace reafab
