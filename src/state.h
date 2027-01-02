#pragma once

#include "reafab.h"

#include <memory>

class ImGui_Context;

namespace reafab
{

struct FxBand
{
    GUID fx;
    int band;
};

// The parameter that a command controlled last, which saves asking for the names of hundreds of others
class FoundParameter
{
public:
    FoundParameter();

    GUID fx{};
    std::string name;
    std::string nameInFx; // another one when the name is a position
    int count{0};         // of the parameters of the FX, since a new one can move the positions
    int index{-1};
    double value{0}; // after the last change, which the plugin may have rounded
    double cutOff{0};
};

class FxMapping
{
public:
    FxMapping();

    std::string fxName;                       // a part of it
    ControlTarget targets[COMMAND_COUNT + 1]; // by command
};

// All that ReaFab keeps between the calls from REAPER. Those must not use the heap, so the constructors here reserve
// the memory. What is not enough grows.
class State
{
public:
    State();

    int commandIds[COMMAND_COUNT]{};

    // The first fxMappingCount ones are in use, sorted by name. The others keep their memory, so that scripts can map
    // and clear without the heap. The longest name that has the command wins.
    std::vector<FxMapping> fxMappings;
    int fxMappingCount{0};
    std::string dumpText;

    std::vector<FxBand> fxBands;
    FoundParameter foundParameters[COMMAND_COUNT + 1]; // by command
    ControlTarget currentTarget;                       // of the running command
    MediaTrack* previousTrack{nullptr};                // only compared
    int selectedSlot{0};                               // among the supported FX
    bool isChainHidden{false};
    bool isBusy{false};

    // Of the monitor, which needs ReaImGui
    ImGui_Context* imguiContext{nullptr};
    int monitorActionId{0}; // 0 when there is no such action
    bool isMonitorRunning{false};
    bool isWaitingForReaImGui{false}; // until all extensions are loaded
};

// Register() makes it, and Unregister() deletes it.
extern std::unique_ptr<State> state;
} // namespace reafab
