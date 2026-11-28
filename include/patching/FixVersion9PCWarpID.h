#pragma once

#include "core/SaveBinary.h"

namespace fixVersion9PCWarpIDNamespace {

/// Repair an invalid upstairs return warp in an otherwise valid v9 save.
bool fixVersion9PCWarpID(SaveBinary& oldsave, SaveBinary& patchedsave);

} // namespace fixVersion9PCWarpIDNamespace
