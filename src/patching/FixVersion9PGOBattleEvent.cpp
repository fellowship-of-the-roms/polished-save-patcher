#include "patching/FixVersion9PGOBattleEvent.h"

#include "core/SymbolDatabaseContents.h"

namespace fixVersion9PGOBattleEventNamespace {
	void clearLeaderEvents(SaveBinary::Iterator& destination, uint32_t events) {
		js_info << "Resetting PGO battle event flags..." << std::endl;
		for (const auto event : {EVENT_BEAT_CANDELA, EVENT_BEAT_BLANCHE, EVENT_BEAT_SPARK}) {
			js_info << "Clearing flag " << std::hex << event << std::endl;
			clearFlagBit(destination, events, event);
		}
	}

	bool fixVersion9PGOBattleEvent(SaveBinary& oldsave, SaveBinary& patchedsave) {

		// copy the old save file to the new save file
		patchedsave = oldsave;

		// create the iterator
		SaveBinary::Iterator itnew(patchedsave, 0);

		// Load the version 9 sym file
		SymbolDatabase sym9(version9_sym_data, version9_sym_len);

		// verify the save version number
		uint16_t saveVersion = oldsave.getWordBE(SAVE_VERSION_ABS_ADDRESS);
		if (saveVersion != 0x09) {
			js_error << "Unsupported save version: " << std::hex << saveVersion << std::endl;
			return false;
		}

		const GameDataBlocks gameData(sym9);
		if (!gameData.verify(patchedsave)) return false;

		fixVersion9PGOBattleEventNamespace::clearLeaderEvents(itnew, sym9.getPlayerDataAddress("wEventFlags"));

		// write the new checksums to the version 9 save file
		js_info << "Write new checksums..." << std::endl;
		gameData.writeChecksums(patchedsave);

		js_info << "Sucessfully applied the PGO Battle Events Fix!" << std::endl;
		return true;
	}
}