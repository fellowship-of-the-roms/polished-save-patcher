#pragma once
#ifndef FIXVERSION9PCWARPID_H
#define FIXVERSION9PCWARPID_H

#include "core/SaveBinary.h"
#include "core/SymbolDatabase.h"
#include "core/PatcherConstants.h"
#include "core/CommonPatchFunctions.h"

namespace fixVersion9PCWarpIDNamespace {

	/// Repair an invalid upstairs return warp in an otherwise valid v9 save.
	bool fixVersion9PCWarpID(SaveBinary& oldsave, SaveBinary& patchedsave);
}

#endif
