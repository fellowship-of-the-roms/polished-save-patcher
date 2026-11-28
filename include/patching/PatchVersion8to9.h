#ifndef PATCHVERSION8TO9_H
#define PATCHVERSION8TO9_H

#include "core/SaveBinary.h"

namespace patchVersion8to9Namespace {
	constexpr int NUM_KEY_ITEMS_V9 = 0x26;
	constexpr uint16_t INVALID_EVENT_FLAG = -1;
	constexpr int NUM_EVENTS = 0x8ff;
	/// Translate a v8 event ID to v9, returning INVALID_EVENT_FLAG for an unmapped ID.
	uint16_t mapV8EventFlagToV9(uint16_t v8);

	/// Translate a v8 key item to v9, returning 0xff for an unmapped ID.
	uint8_t mapV8KeyItemToV9(uint8_t v8);

	/// Move player data, translate event and key-item IDs, and initialize the v9 return warp.
	bool patchVersion8to9(SaveBinary& save8, SaveBinary& save9);
}

#endif