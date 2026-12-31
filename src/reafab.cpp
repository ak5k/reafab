#include "reafab.h"

#include <algorithm>
#include <string.h>

namespace reafab
{

MediaTrack* prevTrack{0};
MediaTrack* track{0}; // current track
bool hidden{false};
char bufOut[BUFSIZ]{0};
int inputValue{0};
size_t currentFXindex{0};
std::map<GUID*, int> previousBand;
std::map<int, int> actions;
std::map<std::string, std::map<int, ControlTarget>> controlMap;
std::mutex m;
std::vector<int> fxIndices;

bool isValid()
{
    if (fxIndices.size() > currentFXindex)
        return true;
    return false;
}

const ControlTarget* FindControlTarget(int command)
{
    TrackFX_GetFXName(track, fxIndices[currentFXindex], bufOut, BUFSIZ);
    std::string fxName(bufOut);
    for (const std::pair<const std::string, std::map<int, ControlTarget>>& mapping : controlMap)
    {
        if (fxName.find(mapping.first) == std::string::npos)
            continue;
        std::map<int, ControlTarget>::const_iterator target = mapping.second.find(command);
        return target == mapping.second.end() ? nullptr : &target->second;
    }
    return nullptr;
}

int FindParameter(const ControlTarget& target)
{
    int fx = fxIndices[currentFXindex];
    std::string name = target.paramId;
    size_t placeholder = name.find("00");
    if (target.bands > 0 && placeholder != std::string::npos)
    {
        std::map<GUID*, int>::const_iterator band = previousBand.find(TrackFX_GetFXGUID(track, fx));
        name.replace(placeholder, 2, std::to_string(band == previousBand.end() ? 1 : band->second));
    }
    if (name.rfind("-", 0) == 0) // reversed direction
        name.erase(0, 1);

    // FabFilter Pro-G has separate parameters for its upward style
    TrackFX_GetFXName(track, fx, bufOut, BUFSIZ);
    if (strstr(bufOut, "Pro-G") && (name == "Threshold" || name == "Ratio"))
    {
        TrackFX_GetFormattedParamValue(track, fx, 5, bufOut, BUFSIZ);
        if (!strcmp(bufOut, "Upward"))
            name += " (Upward)";
    }

    for (int i = 0; i < TrackFX_GetNumParams(track, fx); i++)
    {
        TrackFX_GetParamName(track, fx, i, bufOut, BUFSIZ);
        if (name == bufOut)
            return i;
    }
    return -1;
}

void ExecuteCommand(int command)
{
    const ControlTarget* target = FindControlTarget(command);
    if (!target)
        return;
    int fx = fxIndices[currentFXindex];
    ControlTarget currentControlTarget = *target;

    double step = currentControlTarget.step;

    double newValue{0};
    int control = currentControlTarget.control;
    bool isReversed = currentControlTarget.paramId.rfind("-", 0) == 0;

    if (control == 2) // change band
    {
        std::map<GUID*, int>::iterator band = previousBand.emplace(TrackFX_GetFXGUID(track, fx), 1).first;
        band->second = std::clamp(band->second + (isReversed ? -1 : 1), 1, std::max(1, currentControlTarget.bands));
        return;
    }

    if (isReversed)
        inputValue = -1 * inputValue;

    int param = FindParameter(currentControlTarget);
    if (param == -1)
        return;

    // get parameter parameters
    double minvalOut{0}, maxvalOut{0}, midvalOut{0};
    double stepOut{0}, smallstepOut{0}, largestepOut{0};
    bool istoggleOut{false};
    double currentValue = TrackFX_GetParamEx(track, fx, param, &minvalOut, &maxvalOut, &midvalOut);
    TrackFX_GetParameterStepSizes(track, fx, param, &stepOut, &smallstepOut, &largestepOut, &istoggleOut);

    // force range
    if (control == 6 || control == 7)
    {
        minvalOut = currentControlTarget.minval;
        maxvalOut = currentControlTarget.maxval;
        if (control == 6)
            control = 1;
    }

    // force toggle
    if (control == 5 || control == 7)
    {
        istoggleOut = true;
        control = 1;
    }

    // force continous
    if (control == 8)
    {
        stepOut = 0.;
        control = 1;
    }

    // direct
    if (control == 1)
    {
        if (stepOut != 0.)
        {
            step = stepOut;
        }
        else
        {
            // step = step * currentControlTarget.step;
        }
        newValue = step * inputValue;
        if (abs(inputValue) > 1)
            newValue = newValue * currentControlTarget.accel;
        newValue = currentValue + newValue;
        if (istoggleOut)
        {
            if (currentValue == minvalOut)
                newValue = maxvalOut;
            else
                newValue = minvalOut;
        }
    }

    // cycle
    if (control == 3)
    {
        if (stepOut != 0.)
            step = stepOut;
        newValue = step * inputValue;
        newValue = currentValue + newValue;
    }

    // invert
    if (control == 4)
        newValue = (currentValue - midvalOut) * -1 + midvalOut;

    // keep values between min and max
    if (newValue > maxvalOut)
    {
        newValue = maxvalOut;
        if (control == 3)
        { // cycle overflow
            newValue = minvalOut;
        }
    }
    if (newValue < minvalOut)
        newValue = minvalOut;

    TrackFX_SetParam(track, fx, param, newValue);
    return;
}

void Initialize()
{
    fxIndices.clear();
    track = GetSelectedTrack2(0, 0, true);
    if (!track)
        return;

    // find fx indices for supported plugins based on names
    for (int i = 0; i < TrackFX_GetCount(track); i++)
    {
        TrackFX_GetFXName(track, i, bufOut, BUFSIZ);
        std::string fx_name(bufOut);
        for (const auto& j : controlMap)
        {
            if (fx_name.find(j.first) != std::string::npos)
            {
                fxIndices.push_back(i);
                break;
            }
        }
    }

    return;
}

void ShowTrackFXChain()
{
    if (TrackFX_GetOpen(track, fxIndices[currentFXindex]))
    {
        TrackFX_Show(track, fxIndices[currentFXindex], 0);
        TrackFX_Show(track, fxIndices[currentFXindex], 2);
        hidden = true;
    }
    else
    {
        TrackFX_Show(track, fxIndices[currentFXindex], 1);
        hidden = false;
    }
    return;
}

void ProcessCommand(int command, int val, int relmode)
{
    std::scoped_lock<std::mutex> lock{m};
    if (command < 33)
    {
        inputValue = val;
        if (relmode == 1)
        {
            if (val > 64)
                inputValue = val - 128;
        }
        if (relmode == 2)
            inputValue = val - 64;
        if (relmode == 3)
        {
            if (val > 64)
                inputValue = -1 * (val - 64);
        }
        if (command > 8)
            inputValue = 1;

        Initialize();
        if (command > 24)
        {
            currentFXindex = command - 24 - 1;
            if (isValid())
                ShowTrackFXChain();
            return;
        }
        else if (isValid())
        {
            if (track != prevTrack)
            {
                prevTrack = track;
                if (!hidden)
                    TrackFX_Show(track, fxIndices[currentFXindex], 1);
            }
            ExecuteCommand(command);
        }
    }
    return;
}

bool OnAction(KbdSectionInfo* sec, int command, int val, int valhw, int relmode, HWND hwnd)
{
    // treat unused variables 'pedantically'
    (void)hwnd;
    (void)sec;
    (void)valhw;

    std::map<int, int>::const_iterator action = actions.find(command);
    if (action == actions.end())
        return false;
    if (action->second < 9 && relmode == 0)
    {
        ShowConsoleMsg("Not MIDI Relative\n");
        return true;
    }
    ProcessCommand(action->second, val, relmode);
    return true;
}
} // namespace reafab
