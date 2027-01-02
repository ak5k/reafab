#include "state.h"

// Names of FX and parameters are shorter, and a script hardly maps more FX
#define RESERVED_FX_COUNT  64
#define RESERVED_ID_LENGTH 128

// More FX than anyone changes the band of while REAPER runs
#define RESERVED_BAND_COUNT 1024

// For about 100 characters for each mapping
#define RESERVED_DUMP_SIZE (512 * 1024)

namespace reafab
{

std::unique_ptr<State> state;

FoundParameter::FoundParameter()
{
    name.reserve(NAME_SIZE);
    nameInFx.reserve(NAME_SIZE);
}

FxMapping::FxMapping()
{
    fxName.reserve(RESERVED_ID_LENGTH);
    for (ControlTarget& target : targets)
    {
        target.paramId.reserve(RESERVED_ID_LENGTH);
    }
}

State::State()
{
    fxMappings.resize(RESERVED_FX_COUNT);
    dumpText.reserve(RESERVED_DUMP_SIZE);
    fxBands.reserve(RESERVED_BAND_COUNT);
    currentTarget.paramId.reserve(NAME_SIZE);
}
} // namespace reafab
