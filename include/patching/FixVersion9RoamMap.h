#pragma once
#ifndef FIXVERSION9ROAMMAP_H
#define FIXVERSION9ROAMMAP_H

#include "core/SaveBinary.h"
#include "core/PokemonRecords.h"
#include "core/SymbolDatabase.h"
#include "core/PatcherConstants.h"
#include "core/CommonPatchFunctions.h"

namespace fixVersion9RoamMapNamespace {
	/// Reset missing or unassigned roamer maps to the v9 no-map sentinel.
	bool fixVersion9RoamMap(SaveBinary& oldsave, SaveBinary& patchedsave);

}
#endif