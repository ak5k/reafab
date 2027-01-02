#pragma once

#include <string>
#include <vector>

#include <WDL/wdltypes.h>
#include <reaper_plugin_functions.h>

// Everything here runs on REAPER's main thread. A call into REAPER can call ReaFab again, for example when a plugin
// shows a message box, so no function keeps a reference to a mapping over such a call.
namespace reafab
{

// Commands 1 to 8 are encoders, 9 to 24 buttons, 25 to 32 select the FX, and 33 to 64 are Encoder2 1 to 32, in rows
// of 8. Bindings and scripts use the numbers.
#define COLUMN_COUNT     8
#define ENCODER_COUNT    8
#define FIRST_FX_COMMAND 25
#define FIRST_ENCODER2   33
#define ENCODER2_COUNT   32
#define COMMAND_COUNT    64

// Of the buffers that REAPER writes the names of tracks, FX and parameters to
#define NAME_SIZE 512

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
    int control{0}; // 0 when the command has no target
    int bands{0};
    double step{DEFAULT_STEP};
    double accel{1.};
    double minval{0}; // only when hasMinimum, otherwise the parameter's own
    double maxval{0};
    bool hasMinimum{false};
    bool hasMaximum{false};
};

// Whether the target changes its parameter in the opposite direction
bool IsReversed(const ControlTarget& target);

class FxMapping
{
public:
    std::string fxName;                       // a part of it
    ControlTarget targets[COMMAND_COUNT + 1]; // by command
};

// The first fxMappingCount ones are in use, sorted by name. The others keep their memory, so that scripts can map and
// clear without the heap. The longest name that has the command wins.
extern std::vector<FxMapping> fxMappings;
extern int fxMappingCount;

// Finds the target or adds it. Valid until the mappings change.
ControlTarget* AddControlTarget(const char* fxName, int command);

// Returns false when there are no mappings for this name.
bool RemoveMapping(const char* fxName);
void ClearMappings();

// Encoder or Encoder2
bool IsEncoder(int command);

// All but the buttons that select the FX
bool IsMappable(int command);

void MapPlugins();

// Null when there is none. Valid until the mappings change.
const ControlTarget* FindControlTarget(const char* fxName, int command);

// The name that the FX has without the user's own one
void GetFxName(MediaTrack* track, int fx, char* nameOut, int size);

// The first FX of the track that have a mapping. Returns how many it found. COLUMN_COUNT of them are enough, since
// there are no more commands to select one.
int GetSupportedFxs(MediaTrack* track, int* fxsOut, int maxCount);

// What the commands control
struct Selection
{
    MediaTrack* track;
    int fx;
    char fxName[NAME_SIZE];
};

// Returns false when no track is selected, or when it has no supported FX.
bool GetSelection(Selection* selection);

// The name of the parameter that the target controls now, or its position, as "Freq-*3". The target can be one in
// fxMappings: this reads it before it calls REAPER.
void GetParameterName(const Selection& selection, const ControlTarget& target, char* nameOut, int size);

// Returns -1 when the FX has no such parameter.
int FindParameter(const Selection& selection, int command, const char* name);

void ProcessCommand(int command, int val, int relmode = 1);

// Forgets the selected FX, the bands and everything else that the commands remember.
void ResetCommands();

// Returns false when another copy of the plugin has the actions. This one then stays idle.
bool Register();
void Unregister();
void RegisterImGui();
void UnregisterImGui();
} // namespace reafab
