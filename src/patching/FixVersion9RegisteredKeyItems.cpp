#include "patching/FixVersion9RegisteredKeyItems.h"

#include "core/SymbolDatabaseContents.h"

namespace fixVersion9RegisteredKeyItemsNamespace {
	bool fixVersion9RegisteredKeyItems(SaveBinary& oldsave, SaveBinary& patchedsave) {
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

		// fix wRegisteredItems...
		js_info << "Fix wRegisteredItems..." << std::endl;
		for (int i = 0; i < 4; i++) {
			uint8_t item = itnew.getByte(sym9.getPokemonDataAddress("wRegisteredItems") + i);
			if (item == 0xff) {
				// found a bad 0xff, set it to 0x00
				js_info << "Found bad 0xff at wRegisteredItems[" << i << "], setting to 0x00" << std::endl;
				itnew.setByte(sym9.getPokemonDataAddress("wRegisteredItems") + i, 0x00);
			}
		}

		// write the new checksums to the version 9 save file
		js_info << "Write new checksums..." << std::endl;
		gameData.writeChecksums(patchedsave);


		// write the modified save file to the output file and print success message
		js_info << "Sucessfully applied the Version 9 Registered Key Items fix!" << std::endl;
		return true;
	}
}