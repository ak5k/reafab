#include "state.h"

#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace reafab
{

// Part of the range. Many plugins keep 32-bit numbers, so a value comes back slightly different.
#define VALUE_TOLERANCE 1e-5

// The index of the parameter in FabFilter Pro-G
#define PRO_G_STYLE 5

bool IsEncoder(int command)
{
    return (command >= 1 && command <= ENCODER_COUNT)
        || (command >= FIRST_ENCODER2 && command < FIRST_ENCODER2 + ENCODER2_COUNT);
}

bool IsMappable(int command)
{
    return command >= 1 && command <= COMMAND_COUNT && (command < FIRST_FX_COMMAND || command >= FIRST_ENCODER2);
}

bool IsReversed(const ControlTarget& target)
{
    return target.paramId[0] == '-';
}

static bool HasGuid(const GUID& guid, MediaTrack* track, int fx)
{
    const GUID* fxGuid = TrackFX_GetFXGUID(track, fx);
    return fxGuid && !memcmp(&guid, fxGuid, sizeof(GUID));
}

const ControlTarget* FindControlTarget(const char* fxName, int command)
{
    const ControlTarget* found = nullptr;
    size_t foundLength = 0;
    if (command < 1 || command > COMMAND_COUNT)
    {
        return nullptr;
    }
    for (int i = 0; i < state->fxMappingCount; i++)
    {
        const FxMapping& mapping = state->fxMappings[i];
        if (mapping.targets[command].control == 0
            || (found && mapping.fxName.size() <= foundLength)
            || !strstr(fxName, mapping.fxName.c_str()))
        {
            continue;
        }
        found = &mapping.targets[command];
        foundLength = mapping.fxName.size();
    }
    return found;
}

void GetFxName(MediaTrack* track, int fx, char* nameOut, int size)
{
    nameOut[0] = 0;
    if (!TrackFX_GetNamedConfigParm(track, fx, "original_name", nameOut, size))
    {
        TrackFX_GetFXName(track, fx, nameOut, size); // an old REAPER
    }
}

int GetSupportedFxs(MediaTrack* track, int* fxsOut, int maxCount)
{
    int found = 0;
    int count = TrackFX_GetCount(track);
    for (int i = 0; i < count && found < maxCount; i++)
    {
        char name[NAME_SIZE] = "";
        GetFxName(track, i, name, sizeof(name));
        for (int j = 0; j < state->fxMappingCount; j++)
        {
            if (strstr(name, state->fxMappings[j].fxName.c_str()))
            {
                fxsOut[found++] = i;
                break;
            }
        }
    }
    return found;
}

bool GetSelection(Selection* selection)
{
    selection->track = GetSelectedTrack2(nullptr, 0, true);
    if (!selection->track)
    {
        return false;
    }
    int fxs[COLUMN_COUNT] = {};
    int count = GetSupportedFxs(selection->track, fxs, COLUMN_COUNT);
    if (count == 0)
    {
        return false;
    }
    selection->fx = fxs[state->selectedSlot < count ? state->selectedSlot : 0];
    GetFxName(selection->track, selection->fx, selection->fxName, sizeof(selection->fxName));
    return true;
}

static int* FindBand(const Selection& selection)
{
    const GUID* guid = TrackFX_GetFXGUID(selection.track, selection.fx);
    for (FxBand& fxBand : state->fxBands)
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
        state->fxBands.push_back({*guid, 1});
        band = &state->fxBands.back().band;
    }
    *band = std::min(std::max(*band + change, 1), std::max(1, bandCount));
}

void GetParameterName(const Selection& selection, const ControlTarget& target, char* nameOut, int size)
{
    int bandCount = target.bands;
    snprintf(nameOut, size, "%s", target.paramId.c_str() + (IsReversed(target) ? 1 : 0));
    char* placeholder = strstr(nameOut, "00");
    if (bandCount > 0 && placeholder)
    {
        char rest[NAME_SIZE] = "";
        snprintf(rest, sizeof(rest), "%s", placeholder + 2);
        const int* band = FindBand(selection);
        int number = band ? std::min(*band, bandCount) : 1;
        snprintf(placeholder, size - (placeholder - nameOut), "%d%s", number, rest);
    }

    // FabFilter Pro-G has separate parameters for its upward style.
    bool hasUpwardName = !strcmp(nameOut, "Threshold") || !strcmp(nameOut, "Ratio");
    if (hasUpwardName && strstr(selection.fxName, "Pro-G"))
    {
        char style[64] = "";
        TrackFX_GetFormattedParamValue(selection.track, selection.fx, PRO_G_STYLE, style, sizeof(style));
        if (!strcmp(style, "Upward"))
        {
            size_t length = strlen(nameOut);
            snprintf(nameOut + length, size - length, " (Upward)");
        }
    }
}

static void GetNameAt(const Selection& selection, int index, char* nameOut, int size)
{
    nameOut[0] = 0;
    TrackFX_GetParamName(selection.track, selection.fx, index, nameOut, size);
}

// "Freq-*3" is the third parameter whose name starts with "Freq-", unless one has just this name. ReaEQ needs it, since
// its names have the type of the band, which the user can change.
static int SearchParameter(const Selection& selection, int count, const char* name)
{
    const char* star = strrchr(name, '*');
    long position = star ? strtol(star + 1, nullptr, 10) : 0;
    int matches = 0;
    int found = -1;
    for (int i = 0; i < count; i++)
    {
        char other[NAME_SIZE] = "";
        GetNameAt(selection, i, other, sizeof(other));
        if (!strcmp(other, name))
        {
            return i;
        }
        if (position > 0 && !strncmp(other, name, star - name) && ++matches == position)
        {
            found = i;
        }
    }
    return found;
}

int FindParameter(const Selection& selection, int command, const char* name)
{
    int count = TrackFX_GetNumParams(selection.track, selection.fx);
    FoundParameter& found = state->foundParameters[command];
    char nameInFx[NAME_SIZE] = "";
    if (found.index >= 0
        && found.count == count
        && found.name == name
        && HasGuid(found.fx, selection.track, selection.fx))
    {
        GetNameAt(selection, found.index, nameInFx, sizeof(nameInFx));
        if (found.nameInFx == nameInFx)
        {
            return found.index;
        }
    }

    int index = SearchParameter(selection, count, name);
    if (index == -1)
    {
        return -1;
    }
    GetNameAt(selection, index, nameInFx, sizeof(nameInFx));
    const GUID* guid = TrackFX_GetFXGUID(selection.track, selection.fx);
    if (!guid)
    {
        return index;
    }
    if (found.index != index || found.name != name || !HasGuid(found.fx, selection.track, selection.fx))
    {
        found.value = 0.;
        found.cutOff = 0.;
    }
    found.fx = *guid;
    found.name = name;
    found.nameInFx = nameInFx;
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
        state->isChainHidden = true;
    }
    else
    {
        TrackFX_Show(selection.track, selection.fx, 1);
        state->isChainHidden = false;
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
    Selection selection = {};
    if (!IsMappable(command))
    {
        int slot = command - FIRST_FX_COMMAND;
        int fxs[COLUMN_COUNT] = {};
        MediaTrack* track = GetSelectedTrack2(nullptr, 0, true);
        if (!track || slot >= GetSupportedFxs(track, fxs, COLUMN_COUNT))
        {
            return;
        }
        state->selectedSlot = slot;
        state->previousTrack = track;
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
    if (selection.track != state->previousTrack)
    {
        state->previousTrack = selection.track;
        if (!state->isChainHidden)
        {
            TrackFX_Show(selection.track, selection.fx, 1);
        }
    }

    const ControlTarget* found = FindControlTarget(selection.fxName, command);
    if (!found)
    {
        return;
    }
    state->currentTarget = *found; // isBusy prevents a nested use
    if (IsReversed(state->currentTarget))
    {
        change = -change;
    }
    if (state->currentTarget.control == CONTROL_BAND)
    {
        ChangeBand(selection, state->currentTarget.bands, change < 0 ? -1 : 1);
        return;
    }
    char name[NAME_SIZE] = "";
    GetParameterName(selection, state->currentTarget, name, sizeof(name));
    int index = FindParameter(selection, command, name);
    if (index != -1)
    {
        ControlParameter(selection, state->currentTarget, index, change, &state->foundParameters[command]);
    }
}

void ProcessCommand(int command, int val, int relmode)
{
    if (state->isBusy)
    {
        return;
    }
    state->isBusy = true;
    RunCommand(command, IsEncoder(command) ? GetChange(val, relmode) : 1);
    state->isBusy = false;
}
} // namespace reafab
