#include "reafab.h"

#include <algorithm>

// Names of FX and parameters are shorter, and a script hardly maps more FX. What is not enough grows.
#define RESERVED_FX_COUNT  64
#define RESERVED_ID_LENGTH 128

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

// For Encoder2, a target with bands stands for a row, with one encoder for each band. The first row of an FX without
// bands repeats its encoders 1 to 8. scripts/reafab_dump.lua has the same mappings, as Fab_Dump() writes them.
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

    {"Pro-C 3", 1, "Threshold", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 2, "Ratio", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 3, "Attack", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 4, "Release", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 5, "Hold", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 6, "Knee", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 7, "Dry Gain", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 8, "Wet Gain", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 9, "Auto Threshold", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 17, "-Style", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 18, "Style", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 19, "Auto Gain", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 20, "Auto Release", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 21, "-Character", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 22, "Character", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 41, "Range", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 42, "Lookahead", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 43, "Character Drive", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 44, "Stereo Link", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 45, "Side Chain Level", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 46, "Mix", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 47, "Input Level", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 48, "Output Level", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 49, "Side Chain EQ Band 00 Frequency", CONTROL_DIRECT, 6, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-C 3", 57, "Side Chain EQ Band 00 Gain", CONTROL_DIRECT, 6, DEFAULT_STEP, 3., false, 0., 0.},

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
    {"Pro-DS", 41, "Input Level", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-DS", 42, "Output Level", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},

    {"Pro-G", 1, "Threshold", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 2, "Ratio", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 3, "Attack", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 4, "Release", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 5, "Hold", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 6, "Knee", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 7, "Range", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 17, "-Style", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 18, "Style", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 41, "Lookahead", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 42, "High Pass Frequency", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 43, "Low Pass Frequency", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 44, "Left Side Chain Level", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 45, "Right Side Chain Level", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 46, "Dry Level", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 47, "Wet Level", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-G", 48, "Output Level", CONTROL_DIRECT, 0, DEFAULT_STEP, 3., false, 0., 0.},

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
    {"Pro-MB", 33, "Band 00 Threshold", CONTROL_DIRECT, 6, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-MB", 41, "Band 00 Range", CONTROL_DIRECT, 6, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-MB", 49, "Band 00 High Crossover", CONTROL_DIRECT, 6, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-MB", 57, "Band 00 Level", CONTROL_DIRECT, 6, DEFAULT_STEP, 3., false, 0., 0.},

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
    {"Pro-Q 3", 33, "Band 00 Frequency", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 3", 41, "Band 00 Gain", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 3", 49, "Band 00 Q", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 3", 57, "Band 00 Dynamic Range", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},

    {"Pro-Q 4", 1, "Band 00 Frequency", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 2, "Band 00 Gain", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 3, "Band 00 Q", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 4, "Band 00 Dynamic Range", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 5, "Band 00 Threshold", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 6, "Band 00 Attack", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 7, "Band 00 Release", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 8, "Band 00 Spectral Density", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 9, "Band 00 Used", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 10, "Band 00 Gain", CONTROL_INVERT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 11, "Band 00 Enabled", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 12, "Band 00 Dynamics Enabled", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 13, "Band 00 Dynamics Auto", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 16, "Band 00 Spectral Enabled", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 17, "-band", CONTROL_BAND, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 18, "band", CONTROL_BAND, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 19, "-Band 00 Shape", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 20, "Band 00 Shape", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 21, "-Band 00 Slope", CONTROL_DIRECT, 24, 0.1, 3., false, 0., 0.},
    {"Pro-Q 4", 22, "Band 00 Slope", CONTROL_DIRECT, 24, 0.1, 3., false, 0., 0.},
    {"Pro-Q 4", 23, "-Band 00 Stereo Placement", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 24, "Band 00 Stereo Placement", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 33, "Band 00 Frequency", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 41, "Band 00 Gain", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 49, "Band 00 Q", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},
    {"Pro-Q 4", 57, "Band 00 Dynamic Range", CONTROL_DIRECT, 24, DEFAULT_STEP, 3., false, 0., 0.},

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
    {"ReEQ", 33, "Filter00 Frequency", CONTROL_CONTINUOUS, 5, 0.4, 1., false, 0., 0.},
    {"ReEQ", 41, "Filter00 Gain", CONTROL_CONTINUOUS, 5, 0.4, 1., false, 0., 0.},
    {"ReEQ", 49, "Filter00 Q", CONTROL_CONTINUOUS, 5, 0.4, 1., false, 0., 0.},
    {"ReEQ", 57, "Filter00 Type", CONTROL_DIRECT, 5, DEFAULT_STEP, 1., false, 0., 0.},

    {"ReEQ2", 1, "Filter00 Frequency", CONTROL_CONTINUOUS, 16, 0.4, 1., false, 0., 0.},
    {"ReEQ2", 2, "Filter00 Gain", CONTROL_CONTINUOUS, 16, 0.4, 1., false, 0., 0.},
    {"ReEQ2", 3, "Filter00 Q", CONTROL_CONTINUOUS, 16, 0.4, 1., false, 0., 0.},
    {"ReEQ2", 4, "Filter00 Dynamic Range", CONTROL_CONTINUOUS, 16, 0.4, 1., false, 0., 0.},
    {"ReEQ2", 5, "Filter00 Dynamic Threshold", CONTROL_CONTINUOUS, 16, 0.4, 1., false, 0., 0.},
    {"ReEQ2", 6, "Filter00 Dynamic Attack", CONTROL_CONTINUOUS, 16, 1., 1., false, 0., 0.},
    {"ReEQ2", 7, "Filter00 Dynamic Release", CONTROL_CONTINUOUS, 16, 5., 1., false, 0., 0.},
    {"ReEQ2", 8, "Filter00 Dynamic Ratio", CONTROL_CONTINUOUS, 16, 0.1, 1., false, 0., 0.},
    {"ReEQ2", 9, "Filter00 Mode", CONTROL_TOGGLE_RANGE, 16, 1., 1., true, 0., 2.},
    {"ReEQ2", 10, "Filter00 Gain", CONTROL_INVERT, 16, DEFAULT_STEP, 1., false, 0., 0.},
    {"ReEQ2", 11, "Filter00 Mode", CONTROL_TOGGLE_RANGE, 16, 1., 1., true, 1., 2.},
    {"ReEQ2", 12, "Filter00 Dynamic", CONTROL_DIRECT, 16, DEFAULT_STEP, 1., false, 0., 0.},
    {"ReEQ2", 17, "-band", CONTROL_BAND, 16, DEFAULT_STEP, 1., false, 0., 0.},
    {"ReEQ2", 18, "band", CONTROL_BAND, 16, DEFAULT_STEP, 1., false, 0., 0.},
    {"ReEQ2", 19, "-Filter00 Type", CONTROL_DIRECT, 16, DEFAULT_STEP, 1., false, 0., 0.},
    {"ReEQ2", 20, "Filter00 Type", CONTROL_DIRECT, 16, DEFAULT_STEP, 1., false, 0., 0.},
    {"ReEQ2", 21, "-Filter00 Slope", CONTROL_DIRECT, 16, DEFAULT_STEP, 1., false, 0., 0.},
    {"ReEQ2", 22, "Filter00 Slope", CONTROL_DIRECT, 16, DEFAULT_STEP, 1., false, 0., 0.},
    {"ReEQ2", 23, "-Filter00 Group", CONTROL_DIRECT, 16, DEFAULT_STEP, 1., false, 0., 0.},
    {"ReEQ2", 24, "Filter00 Group", CONTROL_DIRECT, 16, DEFAULT_STEP, 1., false, 0., 0.},
    {"ReEQ2", 33, "Filter00 Frequency", CONTROL_CONTINUOUS, 16, 0.4, 1., false, 0., 0.},
    {"ReEQ2", 41, "Filter00 Gain", CONTROL_CONTINUOUS, 16, 0.4, 1., false, 0., 0.},
    {"ReEQ2", 49, "Filter00 Q", CONTROL_CONTINUOUS, 16, 0.4, 1., false, 0., 0.},
    {"ReEQ2", 57, "Filter00 Dynamic Range", CONTROL_CONTINUOUS, 16, 0.4, 1., false, 0., 0.},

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
    {"ReaComp", 41, "Pre-comp", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaComp", 42, "Hipass", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaComp", 43, "Lowpass", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},

    {"ReaEQ", 1, "Freq-*00", CONTROL_DIRECT, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaEQ", 2, "Gain-*00", CONTROL_DIRECT, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaEQ", 3, "BW-*00", CONTROL_DIRECT, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaEQ", 17, "-band", CONTROL_BAND, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaEQ", 18, "band", CONTROL_BAND, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaEQ", 33, "Freq-*00", CONTROL_DIRECT, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaEQ", 41, "Gain-*00", CONTROL_DIRECT, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaEQ", 49, "BW-*00", CONTROL_DIRECT, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},

    {"ReaEQ (ReaPlugs Edition)", 1, "00-Freq", CONTROL_DIRECT, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaEQ (ReaPlugs Edition)", 2, "00-Gain", CONTROL_DIRECT, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaEQ (ReaPlugs Edition)", 3, "00-Q", CONTROL_DIRECT, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaEQ (ReaPlugs Edition)", 17, "-band", CONTROL_BAND, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaEQ (ReaPlugs Edition)", 18, "band", CONTROL_BAND, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaEQ (ReaPlugs Edition)", 33, "00-Freq", CONTROL_DIRECT, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaEQ (ReaPlugs Edition)", 41, "00-Gain", CONTROL_DIRECT, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaEQ (ReaPlugs Edition)", 49, "00-Q", CONTROL_DIRECT, 8, DEFAULT_STEP * 2, 1., false, 0., 0.},

    {"ReaGate", 1, "Threshold", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaGate", 2, "Hold", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaGate", 3, "Attack", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaGate", 4, "Release", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaGate", 5, "Hysteresis", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaGate", 6, "RMS size", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaGate", 7, "Dry", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaGate", 8, "Wet", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaGate", 17, "Invert Wet", CONTROL_TOGGLE, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaGate", 41, "Pre-open", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaGate", 42, "Hipass", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaGate", 43, "Lowpass", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaGate", 44, "Noise level", CONTROL_DIRECT, 0, DEFAULT_STEP * 2, 1., false, 0., 0.},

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
    {"ReaXcomp", 33, "00-Threshold", CONTROL_DIRECT, 24, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaXcomp", 41, "00-Ratio", CONTROL_DIRECT, 24, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaXcomp", 49, "00-Band top frequency", CONTROL_DIRECT, 24, DEFAULT_STEP * 2, 1., false, 0., 0.},
    {"ReaXcomp", 57, "00-Gain", CONTROL_DIRECT, 24, DEFAULT_STEP * 2, 1., false, 0., 0.},
    // clang-format on
};

std::vector<FxMapping> fxMappings;
int fxMappingCount = 0;

static void ReserveMappings(int count)
{
    int first = (int)fxMappings.size();
    fxMappings.resize(count);
    for (int i = first; i < count; i++)
    {
        fxMappings[i].fxName.reserve(RESERVED_ID_LENGTH);
        for (ControlTarget& target : fxMappings[i].targets)
        {
            target.paramId.reserve(RESERVED_ID_LENGTH);
        }
    }
}

static int FindMapping(const char* fxName)
{
    int index = 0;
    while (index < fxMappingCount && fxMappings[index].fxName < fxName)
    {
        index++;
    }
    return index;
}

ControlTarget* AddControlTarget(const char* fxName, int command)
{
    int index = FindMapping(fxName);
    if (index == fxMappingCount || fxMappings[index].fxName != fxName)
    {
        if (fxMappingCount == (int)fxMappings.size())
        {
            ReserveMappings(fxMappingCount * 2);
        }
        for (int i = fxMappingCount; i > index; i--)
        {
            std::swap(fxMappings[i], fxMappings[i - 1]);
        }
        fxMappingCount++;
        fxMappings[index].fxName = fxName;
        for (ControlTarget& target : fxMappings[index].targets)
        {
            target.control = 0;
        }
    }
    return &fxMappings[index].targets[command];
}

bool RemoveMapping(const char* fxName)
{
    int index = FindMapping(fxName);
    if (index == fxMappingCount || fxMappings[index].fxName != fxName)
    {
        return false;
    }
    fxMappingCount--;
    for (int i = index; i < fxMappingCount; i++)
    {
        std::swap(fxMappings[i], fxMappings[i + 1]);
    }
    return true;
}

void ClearMappings()
{
    fxMappingCount = 0;
}

void MapPlugins()
{
    ClearMappings();
    ReserveMappings(std::max(RESERVED_FX_COUNT, (int)fxMappings.size()));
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
        if (builtIn.command < FIRST_ENCODER2 || builtIn.bands == 0)
        {
            *AddControlTarget(builtIn.fxName, builtIn.command) = target;
            continue;
        }
        target.bands = 0;
        std::string paramId = builtIn.paramId;
        for (int band = 1; band <= builtIn.bands && band <= COLUMN_COUNT; band++)
        {
            target.paramId = paramId;
            target.paramId.replace(paramId.find("00"), 2, std::to_string(band));
            *AddControlTarget(builtIn.fxName, builtIn.command + band - 1) = target;
        }
    }

    for (int i = 0; i < fxMappingCount; i++)
    {
        ControlTarget* targets = fxMappings[i].targets;
        for (int encoder = 1; encoder <= ENCODER_COUNT; encoder++)
        {
            if (targets[encoder].control != 0 && targets[encoder].bands == 0)
            {
                targets[FIRST_ENCODER2 + encoder - 1] = targets[encoder];
            }
        }
    }
}

} // namespace reafab
