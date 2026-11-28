#pragma once

#include "core/SaveBinary.h"
#include "core/SymbolDatabase.h"

/// Repair the upstairs return warp using the v9/v10 map table. Returns true
/// when it writes a replacement. The one-off repair uses this to skip a no-op save update.
bool repairLegacyCenterWarp(SaveBinary::Iterator& save, const SymbolDatabase& symbols);
