#pragma once

#include "core/SaveBinary.h"

namespace fixVersion9RoamMapNamespace {

/// Reset missing or unassigned roamer maps to the v9 no-map sentinel.
bool fixVersion9RoamMap(SaveBinary& oldsave, SaveBinary& patchedsave);

} // namespace fixVersion9RoamMapNamespace
