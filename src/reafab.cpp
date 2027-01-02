#include "reafab.h"

#include <algorithm>
#include <math.h>
#include <stdlib.h>
#include <string.h>

namespace reafab
{

// Part of the range. Many plugins keep 32-bit numbers, so a value comes back slightly different.
#define VALUE_TOLERANCE 1e-5

// The index of the parameter in FabFilter Pro-G
#define PRO_G_STYLE 5

struct FxBand
{
    GUID fx;
    int band;
};

// The parameter that a command controlled last, which saves asking for the names of hundreds of others
class FoundParameter
{
public:
    GUID fx{};
    std::string name;
    std::string nameInFx; // another one when the name is a position
    int count{0};         // of the parameters of the FX, since a new one can move the positions
    int index{-1};
    double value{0}; // after the last change, which the plugin may have rounded
    double cutOff{0};
};

std::map<std::string, Mapping> controlMap;

static std::vector<FxBand> fxBands;
static FoundParameter foundParameters[COMMAND_COUNT + 1]; // by command
static MediaTrack* previousTrack = nullptr;               // only compared
static int selectedSlot = 0;                              // among the supported FX
static bool isChainHidden = false;
static bool isBusy = false;

bool IsEncoder(int command)
{
    return (command >= 1 && command <= ENCODER_COUNT)
        || (command >= FIRST_GRID_ENCODER && command < FIRST_GRID_ENCODER + GRID_ENCODER_COUNT);
}

bool IsMappable(int command)
{
    return command >= 1 && command <= COMMAND_COUNT && (command < FIRST_FX_COMMAND || command >= FIRST_GRID_ENCODER);
}

static bool HasGuid(const GUID& guid, MediaTrack* track, int fx)
{
    const GUID* fxGuid = TrackFX_GetFXGUID(track, fx);
    return fxGuid && !memcmp(&guid, fxGuid, sizeof(GUID));
}

const ControlTarget* FindControlTarget(const std::string& fxName, int command)
{
    const ControlTarget* found = nullptr;
    size_t foundLength = 0;
    for (const std::pair<const std::string, Mapping>& mapping : controlMap)
    {
        if (fxName.find(mapping.first) == std::string::npos || (found && mapping.first.size() <= foundLength))
        {
            continue;
        }
        Mapping::const_iterator target = mapping.second.find(command);
        if (target == mapping.second.end())
        {
            continue;
        }
        found = &target->second;
        foundLength = mapping.first.size();
    }
    return found;
}

std::string GetFxName(MediaTrack* track, int fx)
{
    char name[512] = "";
    if (!TrackFX_GetNamedConfigParm(track, fx, "original_name", name, sizeof(name)))
    {
        TrackFX_GetFXName(track, fx, name, sizeof(name)); // an old REAPER
    }
    return name;
}

std::vector<int> GetSupportedFxs(MediaTrack* track)
{
    std::vector<int> fxs;
    int count = TrackFX_GetCount(track);
    for (int i = 0; i < count; i++)
    {
        std::string name = GetFxName(track, i);
        for (const std::pair<const std::string, Mapping>& mapping : controlMap)
        {
            if (name.find(mapping.first) != std::string::npos)
            {
                fxs.push_back(i);
                break;
            }
        }
    }
    return fxs;
}

bool GetSelection(Selection* selection)
{
    selection->track = GetSelectedTrack2(nullptr, 0, true);
    if (!selection->track)
    {
        return false;
    }
    std::vector<int> fxs = GetSupportedFxs(selection->track);
    if (fxs.empty())
    {
        return false;
    }
    selection->fx = fxs[selectedSlot < (int)fxs.size() ? selectedSlot : 0];
    selection->fxName = GetFxName(selection->track, selection->fx);
    return true;
}

static int* FindBand(const Selection& selection)
{
    const GUID* guid = TrackFX_GetFXGUID(selection.track, selection.fx);
    for (FxBand& fxBand : fxBands)
    {
        if (guid && !memcmp(&fxBand.fx, guid, sizeof(GUID)))
        {
            return &fxBand.band;
        }
    }
    return nullptr;
}

static void ChangeBand(const Selection& selection, int bandCount, int change)
{
    int* band = FindBand(selection);
    if (!band)
    {
        const GUID* guid = TrackFX_GetFXGUID(selection.track, selection.fx);
        if (!guid)
        {
            return;
        }
        fxBands.push_back({*guid, 1});
        band = &fxBands.back().band;
    }
    *band = std::min(std::max(*band + change, 1), std::max(1, bandCount));
}

std::string GetParameterName(const Selection& selection, const ControlTarget& target)
{
    std::string name = target.paramId;
    size_t placeholder = name.find("00");
    if (target.bands > 0 && placeholder != std::string::npos)
    {
        const int* band = FindBand(selection);
        name.replace(placeholder, 2, std::to_string(band ? std::min(*band, target.bands) : 1));
    }
    if (name.rfind('-', 0) == 0) // reversed direction
    {
        name.erase(0, 1);
    }

    // FabFilter Pro-G has separate parameters for its upward style.
    if (selection.fxName.find("Pro-G") != std::string::npos && (name == "Threshold" || name == "Ratio"))
    {
        char style[64] = "";
        TrackFX_GetFormattedParamValue(selection.track, selection.fx, PRO_G_STYLE, style, sizeof(style));
        if (!strcmp(style, "Upward"))
        {
            name += " (Upward)";
        }
    }
    return name;
}

static std::string GetNameAt(const Selection& selection, int index)
{
    char text[512] = "";
    TrackFX_GetParamName(selection.track, selection.fx, index, text, sizeof(text));
    return text;
}

// "Freq-*3" is the third parameter whose name starts with "Freq-", unless one has just this name. ReaEQ needs it, since
// its names have the type of the band, which the user can change.
static int SearchParameter(const Selection& selection, int count, const std::string& name)
{
    size_t star = name.rfind('*');
    long position = star != std::string::npos ? strtol(name.c_str() + star + 1, nullptr, 10) : 0;
    int matches = 0;
    int found = -1;
    for (int i = 0; i < count; i++)
    {
        std::string other = GetNameAt(selection, i);
        if (other == name)
        {
            return i;
        }
        if (position > 0 && !other.compare(0, star, name, 0, star) && ++matches == position)
        {
            found = i;
        }
    }
    return found;
}

int FindParameter(const Selection& selection, int command, const std::string& name)
{
    int count = TrackFX_GetNumParams(selection.track, selection.fx);
    FoundParameter& found = foundParameters[command];
    if (found.index >= 0
        && found.count == count
        && found.name == name
        && HasGuid(found.fx, selection.track, selection.fx)
        && GetNameAt(selection, found.index) == found.nameInFx)
    {
        return found.index;
    }

    int index = SearchParameter(selection, count, name);
    const GUID* guid = TrackFX_GetFXGUID(selection.track, selection.fx);
    if (index == -1 || !guid)
    {
        return index;
    }
    if (found.index != index || found.name != name || !HasGuid(found.fx, selection.track, selection.fx))
    {
        found = FoundParameter();
    }
    found.fx = *guid;
    found.name = name;
    found.nameInFx = GetNameAt(selection, index);
    found.count = count;
    found.index = index;
    return index;
}

static void
ControlParameter(const Selection& selection, const ControlTarget& target, int index, int change, FoundParameter* found)
{
    double minimum = 0.;
    double maximum = 0.;
    double middle = 0.;
    double value = TrackFX_GetParamEx(selection.track, selection.fx, index, &minimum, &maximum, &middle);
    if (target.hasMinimum)
    {
        minimum = target.minval;
    }
    if (target.hasMaximum)
    {
        maximum = target.maxval;
    }
    if (target.hasMinimum && target.hasMaximum)
    {
        middle = (minimum + maximum) / 2.;
    }

    double detectedStep = 0.;
    double smallStep = 0.;
    double largeStep = 0.;
    bool isToggle = false;
    TrackFX_GetParameterStepSizes(
        selection.track,
        selection.fx,
        index,
        &detectedStep,
        &smallStep,
        &largeStep,
        &isToggle
    );
    double step = detectedStep != 0. ? detectedStep : target.step;
    double tolerance = VALUE_TOLERANCE * fabs(maximum - minimum);

    switch (target.control)
    {
    case CONTROL_CONTINUOUS:
        isToggle = false;
        step = target.step;
        break;
    case CONTROL_TOGGLE:
    case CONTROL_TOGGLE_RANGE:
        isToggle = true;
        break;
    case CONTROL_CYCLE:
        isToggle = false;
        break;
    default:
        break;
    }

    // Some plugins round down to steps of their own. What that cut off counts in the next change in the same direction,
    // otherwise slow turns would never reach the next step.
    double start = value;
    if (value == found->value && (found->cutOff > 0.) == (change > 0))
    {
        start += found->cutOff;
    }

    double newValue = 0.;
    if (target.control == CONTROL_INVERT)
    {
        newValue = middle - (value - middle);
    }
    else if (isToggle)
    {
        newValue = fabs(value - minimum) <= tolerance ? maximum : minimum;
    }
    else if (target.control == CONTROL_CYCLE && change > 0 && value >= maximum - tolerance)
    {
        newValue = minimum;
    }
    else if (target.control == CONTROL_CYCLE && change < 0 && value <= minimum + tolerance)
    {
        newValue = maximum;
    }
    else if (target.control == CONTROL_CYCLE)
    {
        newValue = start + (step * change);
    }
    else
    {
        newValue = start + (step * change * (abs(change) > 1 ? target.accel : 1.));
    }

    newValue = std::min(std::max(newValue, minimum), maximum);
    TrackFX_SetParam(selection.track, selection.fx, index, newValue);
    found->value = TrackFX_GetParamEx(selection.track, selection.fx, index, &minimum, &maximum, &middle);
    found->cutOff = newValue - found->value;
}

static void ShowFxChain(const Selection& selection)
{
    if (TrackFX_GetOpen(selection.track, selection.fx))
    {
        TrackFX_Show(selection.track, selection.fx, 0);
        TrackFX_Show(selection.track, selection.fx, 2);
        isChainHidden = true;
    }
    else
    {
        TrackFX_Show(selection.track, selection.fx, 1);
        isChainHidden = false;
    }
}

static int GetChange(int val, int relmode)
{
    if (relmode == 1 && val > 64)
    {
        return val - 128;
    }
    if (relmode == 2)
    {
        return val - 64;
    }
    if (relmode == 3 && val > 64)
    {
        return 64 - val;
    }
    return val;
}

static void RunCommand(int command, int change)
{
    Selection selection;
    if (!IsMappable(command))
    {
        int slot = command - FIRST_FX_COMMAND;
        MediaTrack* track = GetSelectedTrack2(nullptr, 0, true);
        if (!track || slot >= (int)GetSupportedFxs(track).size())
        {
            return;
        }
        selectedSlot = slot;
        previousTrack = track;
        if (GetSelection(&selection))
        {
            ShowFxChain(selection);
        }
        return;
    }

    if (!GetSelection(&selection))
    {
        return;
    }
    if (selection.track != previousTrack)
    {
        previousTrack = selection.track;
        if (!isChainHidden)
        {
            TrackFX_Show(selection.track, selection.fx, 1);
        }
    }

    const ControlTarget* found = FindControlTarget(selection.fxName, command);
    if (!found)
    {
        return;
    }
    ControlTarget target = *found;
    if (target.paramId.rfind('-', 0) == 0)
    {
        change = -change;
    }
    if (target.control == CONTROL_BAND)
    {
        ChangeBand(selection, target.bands, change < 0 ? -1 : 1);
        return;
    }
    int index = FindParameter(selection, command, GetParameterName(selection, target));
    if (index != -1)
    {
        ControlParameter(selection, target, index, change, &foundParameters[command]);
    }
}

void ProcessCommand(int command, int val, int relmode)
{
    if (isBusy)
    {
        return;
    }
    isBusy = true;
    RunCommand(command, IsEncoder(command) ? GetChange(val, relmode) : 1);
    isBusy = false;
}

void ResetCommands()
{
    fxBands.clear();
    for (FoundParameter& found : foundParameters)
    {
        found = FoundParameter();
    }
    previousTrack = nullptr;
    selectedSlot = 0;
    isChainHidden = false;
}
} // namespace reafab
