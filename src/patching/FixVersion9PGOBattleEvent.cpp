#include "patching/FixVersion9PGOBattleEvent.h"

#include "patching/SaveRepair.h"

namespace fixVersion9PGOBattleEventNamespace {
void clearLeaderEvents(SaveBinary::Iterator& destination, uint32_t events) {
	js_info << "Resetting PGO battle event flags..." << std::endl;
	for (const auto event : {EVENT_BEAT_CANDELA, EVENT_BEAT_BLANCHE, EVENT_BEAT_SPARK}) {
		js_info << "Clearing flag " << std::hex << event << std::endl;
		clearFlagBit(destination, events, event);
	}
}

bool fixVersion9PGOBattleEvent(SaveBinary& oldsave, SaveBinary& patchedsave) {
	auto repair = SaveRepair::forVersion9(oldsave, patchedsave);
	if (!repair.validate()) return false;

	clearLeaderEvents(repair.cursor, repair.symbols.getPlayerDataAddress("wEventFlags"));
	repair.finish();
	return true;
}

} // namespace fixVersion9PGOBattleEventNamespace
