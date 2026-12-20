#include "core/PokemonRecords.h"
#include <array>
#include <optional>

namespace pokemon_record {
namespace {

struct BoxRegion { uint32_t begin, end; };
using BoxBank = std::array<BoxRegion, 3>;

// OpenPokeDB numbers records consecutively from one in each logical bank.
// v7 has a single region. Later saves split each bank across A, B and C.
BoxBank boxBank(const SymbolDatabase& symbols, BoxLayout layout, bool second) {
	const auto region = [&](const char* begin, const char* end) {
		return BoxRegion{symbols.getSRAMAddress(begin), symbols.getSRAMAddress(end)};
	};
	if (layout == BoxLayout::V7) {
		return {second ? region("sBoxMons2Mons", "sBoxMons2End") : region("sBoxMons1Mons", "sBoxMons1End")};
	}
	if (second) {
		return {region("sBoxMons2AMons", "sBoxMons2AEnd"), region("sBoxMons2BMons", "sBoxMons2BEnd"),
			region("sBoxMons2CMons", "sBoxMons2CEnd")};
	}
	return {region("sBoxMons1AMons", "sBoxMons1AEnd"), region("sBoxMons1BMons", "sBoxMons1BEnd"),
		region("sBoxMons1CMons", "sBoxMons1CEnd")};
}

// Zero is an empty directory entry, but SRAM offset zero is a valid record.
std::optional<uint32_t> boxRecordAddress(const BoxBank& bank, unsigned index) {
	if (!index) return std::nullopt;
	for (const auto& region : bank) {
		const auto count = (region.end - region.begin) / sizeof(BoxMon);
		if (index <= count) return region.begin + (index - 1) * sizeof(BoxMon);
		index -= count;
	}
	return std::nullopt;
}

} // namespace

void forEachBoxedMon(SaveBinary& save, const SymbolDatabase& symbols, BoxLayout layout,
	const std::function<void(const BoxMon&, uint32_t)>& visit) {
	const BoxBank banks[] = {boxBank(symbols, layout, false), boxBank(symbols, layout, true)};
	// LoadStorageSystem overwrites unsaved PC edits with the backup directory.
	// Released records can still have valid checksums, so never scan the pool for ownership.
	const auto first = symbols.getSRAMAddress("sBackupNewBox1Entries");
	const auto slots = symbols.getSRAMAddress("sBackupNewBox1Banks") - first;
	const auto stride = symbols.getSRAMAddress("sBackupNewBox2Entries") - first;
	const auto end = first + (symbols.getSRAMAddress("sNewBoxEnd") - symbols.getSRAMAddress("sNewBox1"));
	if (!symbols.valid() || !stride) return;

	SaveBinary::Iterator cursor(save, 0);
	for (auto box = first; box < end; box += stride) {
		for (unsigned slot = 0; slot < slots; ++slot) {
			const bool second = isFlagBitSet(cursor, box + slots, slot);
			const auto address = boxRecordAddress(banks[second], save.getByte(box + slot));
			if (!address || !newboxChecksumMatches(save, *address)) continue;
			visit(loadStruct<BoxMon>(cursor, *address), *address + offsetof(BoxMon, ot));
		}
	}
}

void patchBoxRecords(SaveBinary& save, const SymbolDatabase& symbols, const std::function<bool(BoxMon&)>& edit) {
	SaveBinary::Iterator cursor(save, 0);
	for (bool second : {false, true}) {
		for (const auto& region : boxBank(symbols, BoxLayout::Expanded, second)) {
			for (auto address = region.begin; address < region.end; address += sizeof(BoxMon)) {
				if (!newboxChecksumMatches(save, address)) continue;
				auto mon = loadStruct<BoxMon>(cursor, address);
				if (edit(mon)) {
					writeStruct(cursor, address, mon);
					writeNewboxChecksum(save, address);
				}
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
