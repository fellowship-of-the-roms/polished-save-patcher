#pragma once

#include "core/SaveBinary.h"
#include "core/SymbolDatabase.h"

/// Restore the upstairs return map and stairs shared by save versions 8 through 10.
void repairCenterWarpV8To10(SaveBinary::Iterator& save, const SymbolDatabase& symbols);
