#pragma once
#ifndef FIXVERSION9PGOBATTLEEVENT_H
#define FIXVERSION9PGOBATTLEEVENT_H

#include "core/SaveBinary.h"
#include "core/SymbolDatabase.h"
#include "core/PatcherConstants.h"
#include "core/CommonPatchFunctions.h"

namespace fixVersion9PGOBattleEventNamespace {
	/// Clear the three v9 trainer victories which older saves could inherit incorrectly.
	void clearLeaderEvents(SaveBinary::Iterator& destination, uint32_t events);

	constexpr int EVENT_BEAT_CANDELA = 0x596;
	constexpr int EVENT_BEAT_BLANCHE = 0x597;
	constexpr int EVENT_BEAT_SPARK = 0x598;
	/// Reset the three Pokémon GO leader victory flags in a v9 save.
	bool fixVersion9PGOBattleEvent(SaveBinary& oldsave, SaveBinary& patchedsave);

}

#endif