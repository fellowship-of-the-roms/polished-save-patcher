#ifndef PATCHVERSION8TO9_H
#define PATCHVERSION8TO9_H

#include "core/SaveBinary.h"

namespace patchVersion8to9Namespace {

	/// Translate a v8 key item to v9, returning 0xff for an unmapped ID.
	uint8_t mapV8KeyItemToV9(uint8_t v8);

	/// Move player data, translate event and key-item IDs, and initialize the v9 return warp.
	bool patchVersion8to9(SaveBinary& save8, SaveBinary& save9);
}

#endif
