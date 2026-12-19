#include "core/PokemonRecords.h"
#include "core/CommonPatchFunctions.h"

namespace pokemon_record {

void patchBoxRecords(SaveBinary& save, const SymbolDatabase& symbols, const std::function<bool(BoxMon&)>& edit) {
	struct Region { const char* begin; const char* end; };
	static constexpr Region regions[] = {
		{"sBoxMons1AMons", "sBoxMons1AEnd"}, {"sBoxMons1BMons", "sBoxMons1BEnd"}, {"sBoxMons1CMons", "sBoxMons1CEnd"},
		{"sBoxMons2AMons", "sBoxMons2AEnd"}, {"sBoxMons2BMons", "sBoxMons2BEnd"}, {"sBoxMons2CMons", "sBoxMons2CEnd"},
	};
	SaveBinary::Iterator cursor(save, 0);
	for (const auto& region : regions) {
		const auto end = symbols.getSRAMAddress(region.end);
		for (auto address = symbols.getSRAMAddress(region.begin); address < end; address += sizeof(BoxMon)) {
			if (!newboxChecksumMatches(save, address)) continue;
			auto mon = loadStruct<BoxMon>(cursor, address);
			if (edit(mon)) {
				writeStruct(cursor, address, mon);
				writeNewboxChecksum(save, address);
			}
		}
	}
}

void patchRoamers(SaveBinary& save, const SymbolDatabase& symbols, bool (*edit)(Roamer&)) {
	SaveBinary::Iterator cursor(save, 0);
	for (const auto name : {"wRoamMon1", "wRoamMon2", "wRoamMon3"}) {
		const auto address = symbols.getPokemonDataAddress(name);
		auto mon = loadStruct<Roamer>(cursor, address);
		if (edit(mon)) writeStruct(cursor, address, mon);
	}
}

void patchStoredForms(SaveBinary& save, const SymbolDatabase& symbols, bool (*edit)(uint8_t, FormFlags&)) {
	SaveBinary::Iterator cursor(save, 0);
	// A party member starts with the same breed_struct used by the Day Care.
	const auto repair = [&](uint32_t address) {
		auto mon = loadStruct<BreedMon>(cursor, address);
		if (mon.species && edit(mon.species, mon.personality.form)) writeStruct(cursor, address, mon);
	};
	for (const auto name : {"wBreedMon1", "wBreedMon2", "wLevelUpMon", "wContestMon"}) {
		repair(symbols.getPokemonDataAddress(name));
	}
	const auto party = symbols.getPokemonDataAddress("wPartyMons");
	for (unsigned slot = 0; slot < PARTY_LENGTH; ++slot) repair(party + slot * sizeof(PartyMon));
	patchBoxRecords(save, symbols, [edit](BoxMon& mon) {
		return mon.species && edit(mon.species, mon.personality.form);
	});
}

} // namespace pokemon_record
