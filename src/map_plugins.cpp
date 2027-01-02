#include "reafab.h"

namespace reafab
{

struct BuiltInTarget
{
    const char* fxName;
    int command;
    const char* paramId;
    int control;
    int bands;
    double step;
    double accel;
    bool hasLimits;
    double minval;
    double maxval;
};

// scripts/reafab_dump.lua has the same mappings, as Fab_Dump() writes them.
static const BuiltInTarget BUILT_IN_TARGETS[] = {
    // clang-format off
    {"Pro-C 2", 1, "Threshold", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 2", 2, "Ratio", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 2", 3, "Attack", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 2", 4, "Release", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 2", 5, "Hold", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 2", 6, "Knee", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 2", 7, "Dry Gain", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 2", 8, "Wet Gain", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 2", 17, "-Style", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 2", 18, "Style", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 2", 19, "Auto Gain", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 2", 20, "Auto Release", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},

    {"Pro-DS", 1, "Threshold", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-DS", 2, "Range", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-DS", 3, "High-Pass Frequency", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-DS", 4, "Low-Pass Frequency", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-DS", 5, "Stereo Link", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-DS", 7, "Lookahead", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-DS", 17, "Mode", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-DS", 18, "Band Processing", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-DS", 19, "Stereo Link Mode", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-DS", 20, "Lookahead Enabled", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},

    {"Pro-G", 1, "Threshold", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 2, "Ratio", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 3, "Attack", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 4, "Release", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 5, "Hold", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 6, "Knee", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 7, "Range", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 17, "-Style", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 18, "Style", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},

    {"Pro-L 2", 1, "Gain", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-L 2", 2, "Output Level", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-L 2", 3, "Attack", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-L 2", 4, "Release", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-L 2", 5, "Channel Link Transients", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-L 2", 6, "Channel Link Release", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-L 2", 7, "Lookahead", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-L 2", 17, "-Style", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-L 2", 18, "Style", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-L 2", 19, "Unity Gain", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},

    {"Pro-MB", 1, "Band 00 Threshold", CONTROL_DIRECT, 6, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-MB", 2, "Band 00 Ratio", CONTROL_DIRECT, 6, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-MB", 3, "Band 00 Attack", CONTROL_DIRECT, 6, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-MB", 4, "Band 00 Release", CONTROL_DIRECT, 6, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-MB", 5, "Band 00 Knee", CONTROL_DIRECT, 6, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-MB", 6, "Band 00 Range", CONTROL_DIRECT, 6, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-MB", 7, "Band 00 High Crossover", CONTROL_DIRECT, 6, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-MB", 8, "Band 00 Level", CONTROL_DIRECT, 6, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-MB", 9, "Band 00 State", CONTROL_TOGGLE_RANGE, 6, 1., 3., true, 0.5, 1.},
    {"Pro-MB", 17, "-band", CONTROL_BAND, 6, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-MB", 18, "band", CONTROL_BAND, 6, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-MB", 19, "Band 00 Dynamics Mode", CONTROL_DIRECT, 6, DEFAULT_STEP, 3., false, 0., 0.},

    {"Pro-Q 3", 1, "Band 00 Frequency", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 3", 2, "Band 00 Gain", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 3", 3, "Band 00 Q", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 3", 4, "Band 00 Dynamic Range", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 3", 5, "Band 00 Threshold", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 3", 9, "Band 00 Used", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 3", 10, "Band 00 Gain", CONTROL_INVERT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 3", 17, "-band", CONTROL_BAND, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 3", 18, "band", CONTROL_BAND, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 3", 19, "-Band 00 Shape", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 3", 20, "Band 00 Shape", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 3", 21, "-Band 00 Slope", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 3", 22, "Band 00 Slope", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},

    {"ReEQ", 1, "Filter00 Frequency", CONTROL_CONTINUOUS, 5, 0.4, 1., false, 0., 0.},
    {"ReEQ", 2, "Filter00 Gain", CONTROL_CONTINUOUS, 5, 0.4, 1., false, 0., 0.},
    {"ReEQ", 3, "Filter00 Q", CONTROL_CONTINUOUS, 5, 0.4, 1., false, 0., 0.},
    {"ReEQ", 4, "Filter00 Type", CONTROL_DIRECT, 5, DEFAULT_STEP, 1., false, 0., 0.},
    {"ReEQ", 5, "Filter00 Slope", CONTROL_DIRECT, 5, DEFAULT_STEP, 1., false, 0., 0.},
    {"ReEQ", 9, "Filter00 Mode", CONTROL_TOGGLE_RANGE, 5, 1., 1., true, 1., 2.},
    {"ReEQ", 10, "Filter00 Gain", CONTROL_INVERT, 5, DEFAULT_STEP, 1., false, 0., 0.},
    {"ReEQ", 17, "-band", CONTROL_BAND, 5, DEFAULT_STEP, 1., false, 0., 0.},
    {"ReEQ", 18, "band", CONTROL_BAND, 5, DEFAULT_STEP, 1., false, 0., 0.},
    {"ReEQ", 19, "-Filter00 Type", CONTROL_DIRECT, 5, DEFAULT_STEP, 1., false, 0., 0.},
    {"ReEQ", 20, "Filter00 Type", CONTROL_DIRECT, 5, DEFAULT_STEP, 1., false, 0., 0.},
    {"ReEQ", 21, "-Filter00 Slope", CONTROL_DIRECT, 5, DEFAULT_STEP, 1., false, 0., 0.},
    {"ReEQ", 22, "Filter00 Slope", CONTROL_DIRECT, 5, DEFAULT_STEP, 1., false, 0., 0.},

    {"ReaComp", 1, "Threshold", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaComp", 2, "Ratio", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaComp", 3, "Attack", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaComp", 4, "Release", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaComp", 5, "Knee", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaComp", 6, "RMS size", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaComp", 7, "Dry", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaComp", 8, "Wet", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaComp", 17, "Auto Make Up Gain", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaComp", 18, "Auto Release", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},

    {"ReaEQ", 1, "Freq-*00", CONTROL_DIRECT, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaEQ", 2, "Gain-*00", CONTROL_DIRECT, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaEQ", 3, "BW-*00", CONTROL_DIRECT, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaEQ", 17, "-band", CONTROL_BAND, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaEQ", 18, "band", CONTROL_BAND, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},

    {"ReaEQ (ReaPlugs Edition)", 1, "00-Freq", CONTROL_DIRECT, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaEQ (ReaPlugs Edition)", 2, "00-Gain", CONTROL_DIRECT, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaEQ (ReaPlugs Edition)", 3, "00-Q", CONTROL_DIRECT, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaEQ (ReaPlugs Edition)", 17, "-band", CONTROL_BAND, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaEQ (ReaPlugs Edition)", 18, "band", CONTROL_BAND, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},

    {"ReaGate", 1, "Threshold", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaGate", 2, "Hold", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaGate", 3, "Attack", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaGate", 4, "Release", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaGate", 5, "Hysteresis", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaGate", 6, "RMS size", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaGate", 7, "Dry", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaGate", 8, "Wet", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaGate", 17, "Invert Wet", CONTROL_TOGGLE, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},

    {"ReaLimit", 1, "Threshold", CONTROL_DIRECT, 0, DEFAULT_STEP, 1., false, 0., 0.},
    {"ReaLimit", 2, "Ceiling", CONTROL_DIRECT, 0, DEFAULT_STEP, 1., false, 0., 0.},
    {"ReaLimit", 3, "Release", CONTROL_DIRECT, 0, DEFAULT_STEP, 1., false, 0., 0.},

    {"ReaXcomp", 1, "00-Threshold", CONTROL_DIRECT, 24, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaXcomp", 2, "00-Ratio", CONTROL_DIRECT, 24, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaXcomp", 3, "00-Attack", CONTROL_DIRECT, 24, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaXcomp", 4, "00-Release", CONTROL_DIRECT, 24, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaXcomp", 5, "00-Knee", CONTROL_DIRECT, 24, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaXcomp", 6, "00-RMS", CONTROL_DIRECT, 24, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaXcomp", 7, "00-Band top frequency", CONTROL_DIRECT, 24, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaXcomp", 9, "00-Active", CONTROL_TOGGLE, 24, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaXcomp", 17, "-band", CONTROL_BAND, 24, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaXcomp", 18, "band", CONTROL_BAND, 24, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaXcomp", 19, "00-Make Up Gain", CONTROL_TOGGLE, 24, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaXcomp", 20, "00-Auto Release", CONTROL_TOGGLE, 24, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaXcomp", 21, "00-FeedBack Detector", CONTROL_TOGGLE, 24, DEFAULT_STEP * 2, 1., false, 0., 0.},
    // clang-format on
};

void MapPlugins()
{
    controlMap.clear();
    for (const BuiltInTarget& builtIn : BUILT_IN_TARGETS)
    {
        ControlTarget target;
        target.paramId = builtIn.paramId;
        target.control = builtIn.control;
        target.bands = builtIn.bands;
        target.step = builtIn.step;
        target.accel = builtIn.accel;
        target.minval = builtIn.minval;
        target.maxval = builtIn.maxval;
        target.hasMinimum = builtIn.hasLimits;
        target.hasMaximum = builtIn.hasLimits;
        controlMap[builtIn.fxName][builtIn.command] = target;
    }
}

} // namespace reafab
