#include "patching/FixVersion9RoamMap.h"

#include "core/SymbolDatabaseContents.h"

namespace fixVersion9RoamMapNamespace {
	bool fixVersion9RoamMap(SaveBinary& oldsave, SaveBinary& patchedsave) {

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

		constexpr uint8_t NO_MAP = 0xff;
		for (const auto name : {"wRoamMon1", "wRoamMon2", "wRoamMon3"}) {
			const auto address = sym9.getPokemonDataAddress(name);
			auto roamer = loadStruct<pokemon_record::Roamer>(itnew, address);
			js_info << "Fix " << name << "..." << std::endl;
			if (roamer.species == 0 || (roamer.map_group == 0 && roamer.map_number == 0)) {
				js_info << name << (roamer.species == 0 ? " species is 0x00" : " group/map is (0,0)")
					<< ", setting map to (-1, -1)" << std::endl;
				roamer.setMap({NO_MAP, NO_MAP});
				writeStruct(itnew, address, roamer);
			}
		}

		// write the new checksums to the version 9 save file
		js_info << "Write new checksums..." << std::endl;
		gameData.writeChecksums(patchedsave);

		js_info << "Sucessfully applied the PGO Battle Events Fix!" << std::endl;
		return true;

	}
}