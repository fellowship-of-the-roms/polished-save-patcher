#include "patching/LegacyCenterWarp.h"
#include "patching/FixVersion9PCWarpID.h"

#include "core/SymbolDatabaseContents.h"

namespace fixVersion9PCWarpIDNamespace {
	bool fixVersion9PCWarpID(SaveBinary& oldsave, SaveBinary& patchedsave) {
		// copy the old save file to the new save file
		patchedsave = oldsave;

		// create the iterators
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

		// check if the player in the PKMN Center 2nd Floor
		uint8_t map_group = itnew.getByte(sym9.getMapDataAddress("wMapGroup"));
		itnew.next();
		uint8_t map_num = itnew.getByte();
		if (map_group != MON_CENTER_2F_GROUP || map_num != MON_CENTER_2F_MAP) {
			js_error << "Player is not in the PKMN Center 2nd Floor. Go to where you heal in game, and head upstairs. Then re-save your game and try again." << std::endl;
			return false;
		}

		if (!repairLegacyCenterWarp(itnew, sym9)) return true;

		// write the new checksums to the version 9 save file
		js_info << "Write new checksums..." << std::endl;
		gameData.writeChecksums(patchedsave);

		// write the modified save file to the output file and print success message
		js_info << "Sucessfully applied the Version 9 PKMN Center Warp ID Fix!" << std::endl;
		return true;

	}
}
