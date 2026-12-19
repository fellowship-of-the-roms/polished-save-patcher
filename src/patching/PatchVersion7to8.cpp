#include "patching/PatchVersion7to8.h"
#include "patching/SavedText.h"
#include "core/CommonPatchFunctions.h"
#include "core/SymbolDatabase.h"
#include "core/Logging.h"
#include "core/SymbolDatabaseContents.h"
#include <algorithm>
#include <bitset>

namespace patchVersion7to8Namespace {

namespace {
constexpr uint8_t UNOWN_V7 = 0xc6;
constexpr uint8_t MAGIKARP_V7 = 0x81;
constexpr uint8_t EGG_FLAG = 1 << 6;
constexpr uint8_t END_OF_TEAM = 0xff;
constexpr uint8_t END_OF_NAME = 0x53;

/// Surf and Fly are distinguished by the first matching move in party order.
template <typename Mon>
uint8_t sourceForm(const Mon& mon) {
	if (mon.species == PIKACHU_V7) {
		for (const auto move : mon.moves) {
			if (move == SURF_V7) return PIKACHU_SURF_FORM_V7;
			if (move == FLY_V7) return PIKACHU_FLY_FORM_V7;
		}
	}
	return mon.personality.form.id();
}

/// Indexed by one-based v8 species or form ID, with zero unused.
using DexIds = std::bitset<NUM_UNIQUE_POKEMON_V8 + 1>;
struct DexEvidence {
	DexIds seen, caught, owned;
	bool unownSeen = false, unownCaught = false, magikarpSeenOnly = false;

	void record(uint8_t species, uint8_t form, bool isOwned) {
		if (!species || species == END_OF_TEAM) return;
		const auto base = mapV7PkmnToV8(species);
		if (base == INVALID_SPECIES) return;
		const auto variant = mapV7SpeciesFormToV8Extspecies(species, form);
		const auto id = variant == INVALID_SPECIES ? base : variant;
		seen[id] = caught[id] = true;
		if (isOwned) owned[base] = true;
		if (species == UNOWN_V7) unownSeen = unownCaught = true;
	}
};

/// State for one v7 to v8 conversion, including Pokédex evidence collected across records.
struct Migration {
	SaveBinary& source;
	SaveBinary& target;
	const SymbolDatabase sym7{version7_sym_data, version7_sym_len};
	const SymbolDatabase sym8{version8_sym_data, version8_sym_len};
	SaveBinary::Iterator it7{source, 0};
	SaveBinary::Iterator it8{target, 0};
	SourceDest sd{it7, it8, sym7, sym8};
	DexEvidence evidence{};

	bool validate() const;
	void migrateBoxes();
	void migrateRecordsAndOptions();
	void migratePlayerObjects();
	void copyPlayerFlags(const char* name, unsigned count, const char* end);
	void migrateGrottos();
	bool migrateInventory();
	void migrateScenesAndEvents();
	void migratePlayerProgress();
	void migrateMapData();
	void migratePartyAndDayCare();
	void migrateHallOfFame();
	void patchDex();
	bool matchesTrainer(uint16_t id, uint32_t ot, bool packed) const;
	void collectStoredPokemon();
	void collectFormHistory();
	void rebuildDexFlags(const char* name, const DexIds& recorded, bool hasUnownHistory);
	void writeNativeCatchFlags();
	void finish();
};

/// Exclude Shamouti Center, whose v7 upstairs block layout cannot be restored in v8.
bool Migration::validate() const {
	if (!validateUpstairsSave(source, sym7)) return false;
	const auto group = source.getByte(sym7.getMapDataAddress("wBackupMapGroup"));
	const auto number = source.getByte(sym7.getMapDataAddress("wBackupMapNumber"));
	if (group == SHAMOUTI_POKECENTER_1F.first && number == SHAMOUTI_POKECENTER_1F.second) {
		js_error << "Due to a change in map blocks, we cannot support saving in the Shamouti PKMN center!" << std::endl;
		return false;
	}
	return true;
}

/// v7 CheckOwnMonAnywhere accepts traded Pokémon with the Always OT option.
/// Otherwise it checks both trainer ID and name, including the terminator.
bool Migration::matchesTrainer(uint16_t id, uint32_t ot, bool packed) const {
	constexpr uint8_t TRADED_AS_OT = 1 << 4;
	if (source.getByte(sym7.getOptionsAddress("wInitialOptions", "sOptions")) & TRADED_AS_OT) return true;
	if (id != source.getWord(sym7.getPlayerDataAddress("wPlayerID"))) return false;
	const auto name = sym7.getPlayerDataAddress("wPlayerName");
	for (unsigned i = 0; i < PLAYER_NAME_LENGTH; ++i) {
		uint8_t glyph = END_OF_NAME;
		if (!packed) {
			glyph = source.getByte(ot + i);
		} else if (i < PLAYER_NAME_LENGTH - 1) {
			// The final terminator is implicit. Bit 7 belongs to the box checksum.
			glyph = source.getByte(ot + i) | 0x80;
			if (glyph == 0xfa) glyph = 0x7f; // space
			else if (glyph == 0xfb) glyph = END_OF_NAME;
			else if (glyph == 0xfc) glyph = 0;
		}
		if (glyph != source.getByte(name + i)) return false;
		if (glyph == END_OF_NAME) return true;
	}
	return false;
}

/// A valid checksum alone does not establish that a box slot is occupied.
/// Released Pokémon can remain in the database until the ROM reuses the entry.
void Migration::collectStoredPokemon() {
	const auto record = [&](const auto& mon, uint32_t ot, bool packed) {
		if (mon.personality.form.bits & EGG_FLAG) return;
		evidence.record(mon.species, sourceForm(mon), matchesTrainer(mon.id, ot, packed));
	};
	const auto party = sym7.getPokemonDataAddress("wPartyMons");
	const auto names = sym7.getPokemonDataAddress("wPartyMonOTs");
	const auto count = source.getByte(sym7.getPokemonDataAddress("wPartyCount"));
	for (unsigned i = 0; i < count; ++i) {
		record(loadStruct<breedmon_struct_v8>(it7, party + i * sizeof(party_struct_v8)),
			names + i * (PLAYER_NAME_LENGTH + 3), false);
	}
	constexpr uint8_t DAYCARE_HAS_MON = 1;
	struct DayCare { const char *flags, *mon, *ot; };
	static constexpr DayCare parents[] = {
		{"wDayCareMan", "wBreedMon1", "wBreedMon1OT"},
		{"wDayCareLady", "wBreedMon2", "wBreedMon2OT"},
	};
	for (const auto& parent : parents) {
		if (source.getByte(sym7.getPokemonDataAddress(parent.flags)) & DAYCARE_HAS_MON) {
			record(loadStruct<breedmon_struct_v8>(it7, sym7.getPokemonDataAddress(parent.mon)),
				sym7.getPokemonDataAddress(parent.ot), false);
		}
	}
	// Continue restores the saved directory over any unsaved PC edits.
	// Interrupted backups are rejected before migration.
	for (int n = 1; n <= NUM_BOXES_V7; ++n) {
		const auto entries = sym7.getSRAMAddress("sBackupNewBox" + std::to_string(n));
		for (int slot = 0; slot < MONS_PER_BOX; ++slot) {
			const auto index = source.getByte(entries + slot);
			if (!index || index > MONDB_ENTRIES_V7) continue;
			const bool second = isFlagBitSet(it7, entries + MONS_PER_BOX, slot);
			const auto bank = sym7.getSRAMAddress(second ? "sBoxMons2" : "sBoxMons1");
			const auto address = bank + (index - 1) * sizeof(savemon_struct_v8);
			if (!newboxChecksumMatches(source, address)) continue;
			record(loadStruct<savemon_struct_v8>(it7, address), address + offsetof(savemon_struct_v8, ot), true);
		}
	}
}

/// v7 saved a separate ordered list of Unown catches, even after release,
/// and recorded the first Unown and Magikarp encounters independently.
void Migration::collectFormHistory() {
	const auto list = sym7.getPokemonDataAddress("wUnownDex");
	const auto end = sym7.getPokemonDataAddress("wUnlockedUnowns");
	for (auto pos = list; pos < end; ++pos) {
		const auto form = source.getByte(pos);
		if (!form) break;
		if (form <= end - list) evidence.record(UNOWN_V7, form, false);
	}
	const auto firstSeen = [&](uint8_t species, const char* field) {
		if (!isFlagBitSet(it7, sym7.getPokemonDataAddress("wPokedexSeen"), species - 1)) return;
		const auto form = source.getByte(sym7.getPokemonDataAddress(field));
		const auto variant = mapV7SpeciesFormToV8Extspecies(species, form);
		if (variant != INVALID_SPECIES) evidence.seen[variant] = true;
		else if (form == pokemon_record::PLAIN_FORM) evidence.seen[mapV7PkmnToV8(species)] = true;
		else return;
		if (species == UNOWN_V7) evidence.unownSeen = true;
		// For a caught Magikarp the first sighting may not be the catch.
		if (species == MAGIKARP_V7) {
			evidence.magikarpSeenOnly = !isFlagBitSet(it7, sym7.getPokemonDataAddress("wPokedexCaught"), species - 1);
		}
	};
	firstSeen(UNOWN_V7, "wFirstUnownSeen");
	firstSeen(MAGIKARP_V7, "wFirstMagikarpSeen");
}

/// Preserve the species-level fallback when the old save has no form history.
void Migration::rebuildDexFlags(const char* name, const DexIds& recorded, bool hasUnownHistory) {
	const auto oldFlags = sym7.getPokemonDataAddress(name);
	const auto dest = sym8.getPokemonDataAddress(name);
	clearDataBlock(sd, dest, flag_array(NUM_UNIQUE_POKEMON_V8));
	for (uint16_t bit = 0; bit < NUM_POKEMON_V7; ++bit) {
		if (!isFlagBitSet(it7, oldFlags, bit)) continue;
		// A species-wide Unown bit is not proof of having seen or caught A.
		if (bit + 1 == UNOWN_V7 && hasUnownHistory) continue;
		if (bit + 1 == MAGIKARP_V7 && evidence.magikarpSeenOnly) continue;
		const auto species = mapV7PkmnToV8(bit + 1);
		if (species != INVALID_SPECIES) setFlagBit(it8, dest, species - 1);
	}
	for (unsigned id = 1; id <= NUM_UNIQUE_POKEMON_V8; ++id) {
		if (recorded[id]) setFlagBit(it8, dest, id - 1);
	}
}

/// Record native catches in the ROM's two flag bytes, in its species order.
void Migration::writeNativeCatchFlags() {
	static constexpr uint16_t speciesByBit[] = {
		HO_OH_V8, LUGIA_V8, RAIKOU_V8, ENTEI_V8, SUICUNE_V8, ARTICUNO_V8, ZAPDOS_V8, MOLTRES_V8,
		MEW_V8, MEWTWO_V8, CELEBI_V8, SUDOWOODO_V8,
	};
	const auto first = sym8.getPlayerDataAddress("wPlayerCaught");
	const auto second = sym8.getPlayerDataAddress("wPlayerCaught2");
	it8.setByte(first, 0);
	it8.setByte(second, 0);
	for (unsigned bit = 0; bit < std::size(speciesByBit); ++bit) {
		if (evidence.owned[speciesByBit[bit]]) {
			setFlagBit(it8, bit < 8 ? first : second, bit % 8);
		}
	}
}

/// Expand the box database and convert every checksummed entry in the two source banks.
void Migration::migrateBoxes() {
	migrateBoxData(sd, "sNewBox");
	migrateBoxData(sd, "sBackupNewBox");

	// copy sBoxMons1 to sBoxMons1A
	js_info <<  "Copying from sBoxMons1 to sBoxMons1A..." << std::endl;
	copyDataBlock(sd, sym7.getSRAMAddress("sBoxMons1"), sym8.getSRAMAddress("sBoxMons1A"), MONDB_ENTRIES_A_V8 * sizeof(savemon_struct_v8));

	js_info << "Clearing " << "sBoxMons1B" << "..." << std::endl;
	clearDataBlock(sd, sym8.getSRAMAddress("sBoxMons1B"), MONDB_ENTRIES_B_V8 * sizeof(savemon_struct_v8));
	js_info << "Clearing " << "sBoxMons1C" << "..." << std::endl;
	clearDataBlock(sd, sym8.getSRAMAddress("sBoxMons1C"), MONDB_ENTRIES_C_V8 * sizeof(savemon_struct_v8));

	// copy sBoxMons2 to SBoxMons2A
	js_info <<  "Copying from sBoxMons2 to sBoxMons2A..." << std::endl;
	copyDataBlock(sd, sym7.getSRAMAddress("sBoxMons2"), sym8.getSRAMAddress("sBoxMons2A"), MONDB_ENTRIES_A_V8 * sizeof(savemon_struct_v8));

	js_info << "Clearing " << "sBoxMons2B" << "..." << std::endl;
	clearDataBlock(sd, sym8.getSRAMAddress("sBoxMons2B"), MONDB_ENTRIES_B_V8 * sizeof(savemon_struct_v8));
	js_info << "Clearing " << "sBoxMons2C" << "..." << std::endl;
	clearDataBlock(sd, sym8.getSRAMAddress("sBoxMons2C"), MONDB_ENTRIES_C_V8 * sizeof(savemon_struct_v8));

	// Only the two A regions contain v7 records. The new B and C regions are zeroed above.
	pokemon_record::patchBoxRecords(target, sym8, [](savemon_struct_v8& mon) {
		mon = convertSavemonV7toV8(mon);
		return true;
	});
}

/// Move link records, facility state, mail and options into their v8 slots.
void Migration::migrateRecordsAndOptions() {
	// copy from [sLinkBattleResults, sLinkBattleStatsEnd)
	js_info << "Copying from [sLinkBattleResults, sLinkBattleStatsEnd)" << std::endl;
	copyDataBlock(sd, sym7.getSRAMAddress("sLinkBattleResults"), sym8.getSRAMAddress("sLinkBattleResults"), sym7.getSRAMAddress("sLinkBattleStatsEnd") - sym7.getSRAMAddress("sLinkBattleResults"));
	// v8 moved the trainer ID from after the name to before it. Battle totals
	// and each opponent's win/loss/draw counts retain their relative positions.
	const auto first = sym7.getSRAMAddress("sLinkBattleRecord1Name");
	const auto id = sym7.getSRAMAddress("sLinkBattleRecord1ID");
	const auto stride = sym7.getSRAMAddress("sLinkBattleRecord2Name") - first;
	for (unsigned offset = 0; first + offset < sym7.getSRAMAddress("sLinkBattleStatsEnd"); offset += stride) {
		copyDataBlock(sd, first + offset, sym8.getSRAMAddress("sLinkBattleRecord1Name") + offset, id - first);
		copyDataBlock(sd, id + offset, sym8.getSRAMAddress("sLinkBattleRecord1ID") + offset, sizeof(uint16_t));
	}

	// A Center save has no active challenge. v8 removed two padding bytes
	// and replaced all four rental tiers. BeginChallenge builds fresh teams.
	// The four streaks and Battle Points live separately in player data.
	const auto tower = sym8.getSRAMAddress("sBattleTower");
	const auto towerEnd = sym8.getSRAMAddress("sBT_OTMonParty3") + BATTLETOWER_PARTYDATA_SIZE;
	it8.setByte(sym8.getSRAMAddress("sBattleTowerChallengeState"), 0);
	fillDataBlock(sd, tower, towerEnd - tower, 0xff);

	// copy from [sPartyMail, sSaveVersion)
	js_info << "Copying from [sPartyMail, sSaveVersion)" << std::endl;
	copyDataBlock(sd, sym7.getSRAMAddress("sPartyMail"), sym8.getSRAMAddress("sPartyMail"), sym7.getSRAMAddress("sSaveVersion") - sym7.getSRAMAddress("sPartyMail"));

	// This SRAM area was already relocated. Convert its destination bytes in place.
	SourceDest mail{it8, it8, sym8, sym8};
	convertMailRecords(mail, convertMailmsgV7toV8);

	// copy from [sUpgradeStep, sWritingBackup]
	js_info << "Copying from [sUpgradeStep, sWritingBackup + 1]" << std::endl;
	copyDataBlock(sd, sym7.getSRAMAddress("sUpgradeStep"), sym8.getSRAMAddress("sUpgradeStep"), sym7.getSRAMAddress("sWritingBackup") + 1 - sym7.getSRAMAddress("sUpgradeStep"));

	// copy from [sRTCStatusFlags, sLuckyIDNumber]
	js_info << "Copying from [sRTCStatusFlags, sLuckyIDNumber]" << std::endl;
	copyDataBlock(sd, sym7.getSRAMAddress("sRTCStatusFlags"), sym8.getSRAMAddress("sRTCStatusFlags"), sym7.getSRAMAddress("sLuckyIDNumber") + 2 - sym7.getSRAMAddress("sRTCStatusFlags"));

	// Both headers stay at their v7 addresses. The Nuzlocke bit becomes Affection,
	// and the new two-bit EV field takes the Classic value before option review.
	for (const auto block : {"sOptions", "sBackupOptions"}) {
		it8.resetBit(sym8.getOptionsAddress("wInitialOptions", block), AFFECTION_OPT);
		it8.setByte(sym8.getOptionsAddress("wInitialOptions2", block), EVS_OPT_CLASSIC | (1 << RESET_INIT_OPTS));
	}
}

/// Expand each object with its palette index and move the surrounding player state.
void Migration::migratePlayerObjects() {
	// copy from [wPlayerData, wObjectStructs)
	js_info <<  "Copying from [wPlayerData, wObjectStructs)" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wPlayerData"), sym8.getPlayerDataAddress("wPlayerData"), sym7.getPlayerDataAddress("wObjectStructs") - sym7.getPlayerDataAddress("wPlayerData"));

	// clear unused bytes after wRTC, [wRTC + 4, wRTC + 8)
	js_info << "Clearing 4 unused bytes after wRTC" << std::endl;
	clearDataBlock(sd, sym8.getPlayerDataAddress("wRTC") + 4, 4);

	js_info <<  "Patching Object Structs..." << std::endl;

	// version 8 expanded each object struct by 1 byte to add the palette index byte at the end.
	// we need to copy the lower nybble of OBJECT_PALETTE_V7 to the new OBJECT_PAL_INDEX_V8
	// and then copy the rest of the object struct from version 7 to version 8
	for (int i = 0; i < NUM_OBJECT_STRUCTS; i++) {
		it7.seek(sym7.getPlayerDataAddress("wObjectStructs") + i * OBJECT_LENGTH_V7);
		it8.seek(sym8.getPlayerDataAddress("wObjectStructs") + i * OBJECT_LENGTH_V8);

		// string is equal to "wObject" + string(i) + "Structs"
		std::string objectStruct;
		if (i == 0) {
			objectStruct = "wPlayerStruct";
		} else {
			objectStruct = "wObject" + std::to_string(i) + "Struct";
		}
		// assert that current address is equal to objectStruct
		if (it7.getAddress() != sym7.getPlayerDataAddress(objectStruct)) {
			js_error <<  "Unexpected address for " << objectStruct << " in version 7 save file: " << std::hex << it7.getAddress() << ", expected: " << sym7.getPlayerDataAddress(objectStruct) << std::endl;
		}
		if (it8.getAddress() != sym8.getPlayerDataAddress(objectStruct)) {
			js_error <<  "Unexpected address for " << objectStruct << " in version 8 save file: " << std::hex << it8.getAddress() << ", expected: " << sym8.getPlayerDataAddress(objectStruct) << std::endl;
		}
		it8.copy(it7, OBJECT_LENGTH_V7);
		// copy the lower nybble of OBJECT_PALETTE_V7 to OBJECT_PAL_INDEX_V8
		uint8_t palette = source.getByte(sym7.getPlayerDataAddress("wObjectStructs") + i * OBJECT_LENGTH_V7 + OBJECT_PALETTE_V7) & 0x0F;
		js_info <<  objectStruct << " Palette: " << std::hex << static_cast<int>(palette) << std::endl;
		it8.setByte(palette);
	}

	// copy from [wStoneTableAddress, wBattleFactorySwapCount]
	js_info <<  "Copying from [wStoneTableAddress, wBattleFactorySwapCount]" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wObjectStructsEnd"), sym8.getPlayerDataAddress("wObjectStructsEnd"), sym7.getPlayerDataAddress("wBattleFactorySwapCount") + 1 - sym7.getPlayerDataAddress("wObjectStructsEnd"));

	// copy from [wMapObjects, wEnteredMapFromContinue)
	js_info <<  "Copying from [wMapObjects, wEnteredMapFromContinue)" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wMapObjects"), sym8.getPlayerDataAddress("wMapObjects"), sym7.getPlayerDataAddress("wEnteredMapFromContinue") - sym7.getPlayerDataAddress("wMapObjects"));

	// copy it7 wEnteredMapFromContinue to it8 wEnteredMapFromContinue
	js_info <<  "Copy wEnteredMapFromContinue" << std::endl;
	copyDataByte(sd, sym7.getPlayerDataAddress("wEnteredMapFromContinue"), sym8.getPlayerDataAddress("wEnteredMapFromContinue"));

	js_info <<  "Copy wStatusFlags3" << std::endl;
	// copy it7 wStatusFlags3 to it8 wStatusFlags3
	copyDataByte(sd, sym7.getPlayerDataAddress("wStatusFlags3"), sym8.getPlayerDataAddress("wStatusFlags3"));

	// copy from [wTimeOfDayPal, wBadgesEnd)
	js_info <<  "Copying from [wTimeOfDayPal, wBadgesEnd)" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wTimeOfDayPal"), sym8.getPlayerDataAddress("wTimeOfDayPal"), sym7.getPlayerDataAddress("wBadgesEnd") - sym7.getPlayerDataAddress("wTimeOfDayPal"));

	// clear unused bytes after wTimeOfDayPal, [wTimeOfDayPal + 1, wTimeOfDayPal + 5)
	js_info << "Clearing 4 unused bytes after wTimeOfDayPal" << std::endl;
	clearDataBlock(sd, sym8.getPlayerDataAddress("wTimeOfDayPal") + 1, 4);

	constexpr unsigned NUM_JOURNALS_V7 = 33;
	copyPlayerFlags("wPokemonJournals", NUM_JOURNALS_V7, "wPokemonJournalsEnd");
}

/// These tables grow into v7 padding. Only the original bits represent progress.
void Migration::copyPlayerFlags(const char* name, unsigned count, const char* end) {
	const auto from = sym7.getPlayerDataAddress(name);
	const auto to = sym8.getPlayerDataAddress(name);
	clearDataBlock(sd, to, sym8.getPlayerDataAddress(end) - to);
	for (unsigned bit = 0; bit < count; ++bit) {
		if (isFlagBitSet(it7, from, bit)) setFlagBit(it8, to, bit);
	}
}

/// TryResetHiddenGrottoes discards the whole table on the first visit of a new day.
void Migration::migrateGrottos() {
	using pokemon_record::GrottoContents;
	const auto start = sym8.getPlayerDataAddress("wHiddenGrottoContents");
	// Include the new last-map coordinates and the inactive grotto selector.
	clearDataBlock(sd, start, sym8.getPlayerDataAddress("wCurHiddenGrotto") + 1 - start);
	constexpr uint8_t ALL_HIDDEN_GROTTOES = 1 << 5;
	if (!(source.getByte(sym7.getPlayerDataAddress("wDailyFlags4")) & ALL_HIDDEN_GROTTOES)) return;

	// The only populated v7 rows were Route 32, Ilex Forest, Route 35 and Lake of Rage.
	constexpr unsigned destIds[] = {1, 2, 3, 16};
	constexpr uint8_t EKANS_V7 = 23, JOHTO_FORM = 1;
	struct Entry { uint8_t type, id; };
	const auto old = sym7.getPlayerDataAddress("wHiddenGrottoContents");
	for (unsigned i = 0; i < std::size(destIds); ++i) {
		const auto entry = loadStruct<Entry>(it7, old + i * sizeof(Entry));
		GrottoContents result{entry.type, 0, {}};
		if (entry.type == GrottoContents::POKEMON) {
			const auto species = mapV7PkmnToV8(entry.id);
			if (species == INVALID_SPECIES || entry.id == END_OF_TEAM) continue;
			result.form.setSpeciesId(result.id, species);
			// HiddenGrottoData specifies a form only for Route 32's Ekans.
			if (entry.id == EKANS_V7) result.form.setForm(JOHTO_FORM);
		} else if (entry.type == GrottoContents::ITEM || entry.type == GrottoContents::HIDDEN_ITEM) {
			result.id = mapV7ItemToV8(entry.id);
			if (!result.id || result.id == 0xff) continue;
		} else if (entry.type != GrottoContents::EMPTY) continue;
		writeStruct(it8, start + (destIds[i] - 1) * sizeof(result), result);
	}
}

/// Convert the key-item bitset and remap bag and PC item IDs.
bool Migration::migrateInventory() {
	// copy from [wTMsHMs, wTMsHMsEnd)
	js_info <<  "Copying from [wTMsHMs, wTMsHMsEnd)" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wTMsHMs"), sym8.getPlayerDataAddress("wTMsHMs"), sym7.getPlayerDataAddress("wTMsHMsEnd") - sym7.getPlayerDataAddress("wTMsHMs"));

	// The v7 bitset becomes a zero-terminated list of one-based item IDs.
	const auto oldKeys = sym7.getPlayerDataAddress("wKeyItems");
	const auto newKeys = sym8.getPlayerDataAddress("wKeyItems");
	clearDataBlock(sd, newKeys, sym8.getPlayerDataAddress("wKeyItemsEnd") - newKeys);
	auto nextKey = newKeys;
	for (int bit = 0; bit < NUM_KEY_ITEMS_V7; ++bit) {
		if (!isFlagBitSet(it7, oldKeys, bit)) continue;
		const auto key = mapV7KeyItemToV8(bit);
		if (key != 0xff) target.setByte(nextKey++, key);
	}

	// Each counted pocket ends with a single $ff after its (item, quantity) pairs.
	// Never interpret that byte or the following pocket as another entry.
	struct Pocket { const char *count, *items, *end; };
	static constexpr Pocket pockets[] = {
		{"wNumItems", "wItems", "wItemsEnd"},
		{"wNumMedicine", "wMedicine", "wMedicineEnd"},
		{"wNumBalls", "wBalls", "wBallsEnd"},
		{"wNumBerries", "wBerries", "wBerriesEnd"},
		{"wNumPCItems", "wPCItems", "wPCItemsEnd"},
	};
	for (const auto& pocket : pockets) {
		const auto count = source.getByte(sym7.getPlayerDataAddress(pocket.count));
		const auto from = sym7.getPlayerDataAddress(pocket.items);
		const auto to = sym8.getPlayerDataAddress(pocket.items);
		const auto bytes = count * 2u;
		if (from + bytes >= sym7.getPlayerDataAddress(pocket.end) || to + bytes >= sym8.getPlayerDataAddress(pocket.end)) {
			js_error << "Invalid item count in " << pocket.items << "." << std::endl;
			return false;
		}
		target.setByte(sym8.getPlayerDataAddress(pocket.count), count);
		for (unsigned offset = 0; offset < bytes; offset += 2) {
			const auto item = mapV7ItemToV8(source.getByte(from + offset));
			if (item == 0xff) {
				js_error << "Invalid item in " << pocket.items << "." << std::endl;
				return false;
			}
			target.setByte(to + offset, item);
			target.setByte(to + offset + 1, source.getByte(from + offset + 1));
		}
		target.setByte(to + bytes, 0xff);
	}

	// copy from [wApricorns, wApricorns + NUM_APRICORNS)
	js_info << "Copying from [wApricorns, wApricorns + NUM_APRICORNS)" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wApricorns"), sym8.getPlayerDataAddress("wApricorns"), NUM_APRICORNS);
	return true;
}

/// Move persistent scenes, translate event IDs and initialize the Navel Rock event.
void Migration::migrateScenesAndEvents() {
	// copy from [wPokegearFlags, wAlways0SceneID)
	js_info <<  "Copy from [wPok*gearFlags, wAlways0SceneID)" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wPokegearFlags"), sym8.getPlayerDataAddress("wPokegearFlags"), sym7.getPlayerDataAddress("wAlways0SceneID") - sym7.getPlayerDataAddress("wPokegearFlags"));

	// clear byte before wMooMooBerries
	js_info << "Clearing byte before wMooMooBerries..." << std::endl;
	it8.setByte(sym8.getPlayerDataAddress("wMooMooBerries") - 1, 0x00);

	// copy from [wAlways0SceneID, wEcruteakHouseSceneID]
	js_info <<  "Copy from [wAlways0SceneID, wEcru****HouseSceneID]" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wAlways0SceneID"), sym8.getPlayerDataAddress("wAlways0SceneID"), sym7.getPlayerDataAddress("wEcruteakHouseSceneID") + 1 - sym7.getPlayerDataAddress("wAlways0SceneID"));

	// clear wEcruteakPokecenter1FSceneID as it is no longer used
	js_info <<  "Clear wEcru********center1FSceneID..." << std::endl;
	it8.setByte(sym8.getPlayerDataAddress("wEcruteakHouseSceneID") + 1, 0x00);

	// copy from [wElmsLabSceneID, wEventFlags)
	js_info <<  "Copy from [wE***LabSceneID, wEventFlags)" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wElmsLabSceneID"), sym8.getPlayerDataAddress("wElmsLabSceneID"), sym7.getPlayerDataAddress("wEventFlags") - sym7.getPlayerDataAddress("wElmsLabSceneID"));

	remapEventFlags(sd, NUM_EVENTS, flag_array(NUM_EVENTS), mapV7EventFlagToV8);

	// Initialize EVENT_CRYS_IN_NAVEL_ROCK
	js_info << "Initialize EVENT_CRYS_IN_NAVEL_ROCK..." << std::endl;
	setFlagBit(it8, sym8.getPlayerDataAddress("wEventFlags"), EVENT_CRYS_IN_NAVEL_ROCK);
}

/// Move the remaining player data and convert phone contacts to a bitset.
void Migration::migratePlayerProgress() {
	// copy v7 wCurBox to v8 wCurBox
	js_info <<  "Copy wCurBox" << std::endl;
	copyDataByte(sd, sym7.getPlayerDataAddress("wCurBox"), sym8.getPlayerDataAddress("wCurBox"));

	// clear from [wUsedObjectPals, wNeededPalIndex]
	js_info <<  "Clear from [wUsedObjectPals, wNeededPalIndex]" << std::endl;
	clearDataBlock(sd, sym8.getPlayerDataAddress("wUsedObjectPals"), sym8.getPlayerDataAddress("wNeededPalIndex") + 1 - sym8.getPlayerDataAddress("wUsedObjectPals"));

	// set it8 wLoadedObjPal0-7 to -1
	js_info <<  "Set wLoadedObjPal0-7 to -1..." << std::endl;
	fillDataBlock(sd, sym8.getPlayerDataAddress("wLoadedObjPal0"), 8, 0xFF);

	// The new wing counters overlap the v7 Celebi event and its padding.
	const auto emote = sym8.getPlayerDataAddress("wEmotePal");
	clearDataBlock(sd, emote, sym8.getPlayerDataAddress("wCelebiEvent") - emote);

	// copy from [wCelebiEvent, wCurMapCallbacksPointer]
	js_info <<  "Copy from [wCel***Event, wCurMapCallbacksPointer]" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wCelebiEvent"), sym8.getPlayerDataAddress("wCelebiEvent"), sym7.getPlayerDataAddress("wCurMapCallbacksPointer") + 2 - sym7.getPlayerDataAddress("wCelebiEvent"));
	it8.setByte(sym8.getPlayerDataAddress("wDailyTrainerHouseOpponent"), 0); // previously unused

	// clear byte before wDecoBed
	js_info << "Clear unused byte before wDecoBed..." << std::endl;
	it8.setByte(sym8.getPlayerDataAddress("wDecoBed") - 1, 0x00);

	// copy from wDecoBed to wFruitTreeFlags
	js_info <<  "Copy from wDecoBed to wFruitTreeFlags..." << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wDecoBed"), sym8.getPlayerDataAddress("wDecoBed"), sym7.getPlayerDataAddress("wFruitTreeFlags") - sym7.getPlayerDataAddress("wDecoBed"));

	// Also clear the retired Nuzlocke landmark flags after the fruit trees.
	copyPlayerFlags("wFruitTreeFlags", NUM_FRUIT_TREES_V7, "wHiddenGrottoContents");
	migrateGrottos();

	// copy from [wLuckyNumberDayBuffer, wPhoneList)
	js_info <<  "Copy from [wLuckyNumberDayBuffer, wPhoneList)" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wLuckyNumberDayBuffer"), sym8.getPlayerDataAddress("wLuckyNumberDayBuffer"), sym7.getPlayerDataAddress("wPhoneList") - sym7.getPlayerDataAddress("wLuckyNumberDayBuffer"));
	mapAndWriteMapGroupNumber(sd, sym7.getPlayerDataAddress("wYanmaMapGroup"), sym8.getPlayerDataAddress("wYanmaMapGroup"),
		sym7.getPlayerDataAddress("wYanmaMapNumber"), sym8.getPlayerDataAddress("wYanmaMapNumber"), "wYanmaMap");

	// Clear v8 wPhoneList
	js_info <<  "Clear wPhoneList..." << std::endl;
	clearDataBlock(sd, sym8.getPlayerDataAddress("wPhoneList"), flag_array(NUM_PHONE_CONTACTS_V8));

	// Deleted contacts leave holes. Only valid IDs can index the v8 bit array.
	const auto contacts = sym7.getPlayerDataAddress("wPhoneList");
	for (int i = 0; i < CONTACT_LIST_SIZE_V7; i++) {
		const auto id = source.getByte(contacts + i);
		if (id && id <= NUM_PHONE_CONTACTS_V8) {
			setFlagBit(it8, sym8.getPlayerDataAddress("wPhoneList"), id - 1);
		}
	}

	// clear unused byte after wPhoneList (wPhoneListEnd)
	js_info << "Clear unused byte after wPhoneList..." << std::endl;
	it8.setByte(sym8.getPlayerDataAddress("wPhoneListEnd"), 0x00);

	// copy from [wParkBallsRemaining, wPlayerDataEnd)
	js_info <<  "Copy from [wParkBallsRemaining, wPlayerDataEnd)" << std::endl;
	copyDataBlock(sd, sym7.getPlayerDataAddress("wParkBallsRemaining"), sym8.getPlayerDataAddress("wParkBallsRemaining"), sym7.getPlayerDataAddress("wPlayerDataEnd") - sym7.getPlayerDataAddress("wParkBallsRemaining"));
}

/// Translate Fly flags and persistent map references into the new map layout.
void Migration::migrateMapData() {
	// clear wVisitedSpawns in v8 before patching
	js_info <<  "Clear wVisitedSpawns..." << std::endl;
	clearDataBlock(sd, sym8.getMapDataAddress("wVisitedSpawns"), flag_array(NUM_SPAWNS_V8));

	// wVisitedSpawns is a flag_array of NUM_SPAWNS bits. If v7 bit is set, lookup the bit index in the map and set the corresponding bit in v8
	js_info <<  "Patching wVisitedSpawns..." << std::endl;
	it7.seek(sym7.getMapDataAddress("wVisitedSpawns"));
	it8.seek(sym8.getMapDataAddress("wVisitedSpawns"));
	// print current address
	js_info <<  "Current Address: " << std::hex << it7.getAddress() << std::endl;
	for (int i = 0; i < NUM_SPAWNS_V7; i++) {
		// check if the bit is set
		if (isFlagBitSet(it7, sym7.getMapDataAddress("wVisitedSpawns"), i)) {
			// get the spawn index is equal to the bit index
			uint8_t spawnIndex = i;
			// map the version 7 spawn to the version 8 spawn
			uint8_t spawnIndexV8 = mapV7SpawnToV8(spawnIndex);
			// if the spawn is found set the corresponding bit in it8
			if (spawnIndexV8 != 0xFF) {
				// print found spawnv7 and converted spawnv8
				if (spawnIndex != spawnIndexV8){
					js_info <<  "Spawn " << std::hex << static_cast<int>(spawnIndex) << " converted to " << std::hex << static_cast<int>(spawnIndexV8) << std::endl;
				}
				// set the bit
				setFlagBit(it8, sym8.getMapDataAddress("wVisitedSpawns"), spawnIndexV8);
			}
		}
	}

	// Copy from [wDigWarpNumber, wCurMapDataEnd)
	js_info <<  "Copy from [wDigWarpNumber, wCurMapDataEnd)" << std::endl;
	copyDataBlock(sd, sym7.getMapDataAddress("wDigWarpNumber"), sym8.getMapDataAddress("wDigWarpNumber"), sym7.getMapDataAddress("wCurMapDataEnd") - sym7.getMapDataAddress("wDigWarpNumber"));

	mapAndWriteMapGroupNumber(sd, sym7.getMapDataAddress("wDigMapGroup"), sym8.getMapDataAddress("wDigMapGroup"), sym7.getMapDataAddress("wDigMapNumber"), sym8.getMapDataAddress("wDigMapNumber"), "wDigMap");
	mapAndWriteMapGroupNumber(sd, sym7.getMapDataAddress("wBackupMapGroup"), sym8.getMapDataAddress("wBackupMapGroup"), sym7.getMapDataAddress("wBackupMapNumber"), sym8.getMapDataAddress("wBackupMapNumber"), "wBackupMap");
	mapAndWriteMapGroupNumber(sd, sym7.getMapDataAddress("wLastSpawnMapGroup"), sym8.getMapDataAddress("wLastSpawnMapGroup"), sym7.getMapDataAddress("wLastSpawnMapNumber"), sym8.getMapDataAddress("wLastSpawnMapNumber"), "wLastSpawnMap");
	mapAndWriteMapGroupNumber(sd, sym7.getMapDataAddress("wMapGroup"), sym8.getMapDataAddress("wMapGroup"), sym7.getMapDataAddress("wMapNumber"), sym8.getMapDataAddress("wMapNumber"), "wMap");
}

/// Convert the party, Day Care and contest records and move the surrounding Pokémon data.
void Migration::migratePartyAndDayCare() {
	// Copy wPartyCount
	js_info <<  "Copy wPartyCount..." << std::endl;
	copyDataByte(sd, sym7.getPokemonDataAddress("wPartyCount"), sym8.getPokemonDataAddress("wPartyCount"));

	// clear 7 unused bytes after wPartyCount
	js_info << "Clear 7 unused bytes after wPartyCount..." << std::endl;
	clearDataBlock(sd, sym8.getPokemonDataAddress("wPartyCount") + 1, 7);

	// copy wPartyMons sizeof(party_struct_v7) * PARTY_LENGTH
	js_info <<  "Copy wPartyMons..." << std::endl;
	copyDataBlock(sd, sym7.getPokemonDataAddress("wPartyMons"), sym8.getPokemonDataAddress("wPartyMons"), sizeof(party_struct_v8) * PARTY_LENGTH);

	party_struct_v8 partymon;
	// fix the party mons
	js_info <<  "Fix party mons..." << std::endl;
	for (int i = 0; i < PARTY_LENGTH; i++) {
		uint16_t species = it8.getByte(sym8.getPokemonDataAddress("wPartyMons") + i * sizeof(party_struct_v8));
		if (species == 0x00) {
			continue;
		}
		partymon = convertPartyV7toV8(loadStruct<party_struct_v8>(it8, sym8.getPokemonDataAddress("wPartyMons") + i * sizeof(party_struct_v8)));
		writeStruct<party_struct_v8>(it8, sym8.getPokemonDataAddress("wPartyMons") + i * sizeof(party_struct_v8), partymon);
	}

	// copy wPartyMonOTs
	js_info <<  "Copy wPartyMonOTs..." << std::endl;
	copyDataBlock(sd, sym7.getPokemonDataAddress("wPartyMonOTs"), sym8.getPokemonDataAddress("wPartyMonOTs"), PARTY_LENGTH * (PLAYER_NAME_LENGTH + 3));

	// copy wPartyMonNicknames PARTY_LENGTH * MON_NAME_LENGTH
	js_info <<  "Copy wPartyMonNicknames..." << std::endl;
	copyDataBlock(sd, sym7.getPokemonDataAddress("wPartyMonNicknames"), sym8.getPokemonDataAddress("wPartyMonNicknames"), MON_NAME_LENGTH * PARTY_LENGTH);

	// clear unused byte after wPartyMonNicknames
	js_info << "Clear unused byte after wPartyMonNicknames..." << std::endl;
	it8.setByte(sym8.getPokemonDataAddress("wPartyMonNicknamesEnd"), 0x00);

	// We will convert the pokedex caught flags last as we need the full list of caught mons

	// clear unused byte after wPokedexCaught
	js_info << "Clear unused byte after wPok*dexCaught..." << std::endl;
	it8.setByte(sym8.getPokemonDataAddress("wEndPokedexCaught"), 0x00);

	// We will convert the pokedex seen flags last as we need the full list of seen mons

	// clear unused byte after wPokedexSeen
	js_info << "Clear unused byte after wPok*dexSeen..." << std::endl;
	it8.setByte(sym8.getPokemonDataAddress("wEndPokedexSeen"), 0x00);

	// copy wUnlockedUnowns
	js_info <<  "Copy wUnlockedUnowns..." << std::endl;
	copyDataByte(sd, sym7.getPokemonDataAddress("wUnlockedUnowns"), sym8.getPokemonDataAddress("wUnlockedUnowns"));

	// clear 2 unused bytes after wUnlockedUnowns
	js_info << "Clear 2 unused bytes after wUnlockedUnowns..." << std::endl;
	clearDataBlock(sd, sym8.getPokemonDataAddress("wUnlockedUnowns") + 1, 2);

	// Copy from [wDayCareMan, wBreedMon2 + sizeof(breed_struct_mon)
	js_info <<  "Copy [wDayCareMan, wBreedMon2 + sizeof(breed_struct_mon)" << std::endl;
	copyDataBlock(sd, sym7.getPokemonDataAddress("wDayCareMan"), sym8.getPokemonDataAddress("wDayCareMan"), sym7.getPokemonDataAddress("wBreedMon2") + sizeof(breedmon_struct_v8) - sym7.getPokemonDataAddress("wDayCareMan"));

	breedmon_struct_v8 breedmon;
	// fix and copy wBreedMon1
	js_info <<  "fix and copy wBreedMon1..." << std::endl;
	uint16_t species = it8.getByte(sym8.getPokemonDataAddress("wBreedMon1Species"));
	if (species != 0x00) {
		breedmon = convertBreedmonV7toV8(loadStruct<breedmon_struct_v8>(it8, sym8.getPokemonDataAddress("wBreedMon1")));
		writeStruct<breedmon_struct_v8>(it8, sym8.getPokemonDataAddress("wBreedMon1"), breedmon);
	}

	// fix wBreedMon2...
	js_info <<  "Fix wBreedMon2Species..." << std::endl;
	species = it8.getByte(sym8.getPokemonDataAddress("wBreedMon2Species"));
	if (species != 0x00) {
		breedmon = convertBreedmonV7toV8(loadStruct<breedmon_struct_v8>(it8, sym8.getPokemonDataAddress("wBreedMon2")));
		writeStruct<breedmon_struct_v8>(it8, sym8.getPokemonDataAddress("wBreedMon2"), breedmon);
	}

	// Clear from [wLevelUpMonNickname to wBugContestBackupPartyCount)
	js_info <<  "Clear from [wLevelUpMonNickname to wBugContestBackupPartyCount)" << std::endl;
	clearDataBlock(sd, sym8.getPokemonDataAddress("wLevelUpMonNickname"), sym8.getPokemonDataAddress("wBugContestBackupPartyCount") - sym8.getPokemonDataAddress("wLevelUpMonNickname"));

	// Clear wBugContestBackupPartyCount
	js_info <<  "Clear wBugContestBackupPartyCount..." << std::endl;
	it8.setByte(sym8.getPokemonDataAddress("wBugContestBackupPartyCount"), 0x00);

	// copy from wContestMon to wPokemonDataEnd
	js_info <<  "Copy from wContestMon to w****monDataEnd..." << std::endl;
	copyDataBlock(sd, sym7.getPokemonDataAddress("wContestMon"), sym8.getPokemonDataAddress("wContestMon"), sym7.getPokemonDataAddress("wPokemonDataEnd") - sym7.getPokemonDataAddress("wContestMon"));

	// fix wContestMonSpecies and wContestMonExtSpecies
	js_info <<  "Fix wContestMon..." << std::endl;
	species = it8.getByte(sym8.getPokemonDataAddress("wContestMonSpecies"));
	if (species != 0x00) {
		partymon = convertPartyV7toV8(loadStruct<party_struct_v8>(it8, sym8.getPokemonDataAddress("wContestMon")));
		writeStruct<party_struct_v8>(it8, sym8.getPokemonDataAddress("wContestMon"), partymon);
	}

	mapAndWriteMapGroupNumber(sd, sym7.getPokemonDataAddress("wDunsparceMapGroup"), sym8.getPokemonDataAddress("wDunsparceMapGroup"), sym7.getPokemonDataAddress("wDunsparceMapNumber"), sym8.getPokemonDataAddress("wDunsparceMapNumber"), "wDunsp****");

	pokemon_record::patchRoamers(target, sym8, [](roam_struct_v8& roamer) {
		if (roamer.species != 0) roamer = convertRoamV7toV8(roamer);
		else roamer.setMap({0xff, 0xff});
		return true;
	});

	// clear 4 unused bytes after wRoamMon3
	js_info << "Clear 4 unused bytes after wRoamMon3..." << std::endl;
	clearDataBlock(sd, sym8.getPokemonDataAddress("wRoamMon3") + sizeof(roam_struct_v8), 4);

	// fix wRegisteredItems...
	js_info << "Fix wRegisteredItems..." << std::endl;
	for (unsigned i = 0; i < REGISTERED_ITEM_SLOTS; ++i) {
		uint8_t item = it8.getByte(sym8.getPokemonDataAddress("wRegisteredItems") + i);
		if (item == 0x00) { continue; }
		item = mapV7KeyItemToV8(item - 1);
		if (item != 0xFF) {
			it8.setByte(sym8.getPokemonDataAddress("wRegisteredItems") + i, item);
		} else {
			js_warning << "Registered Item " << std::hex << static_cast<int>(it8.getByte(sym8.getPokemonDataAddress("wRegisteredItems") + i)) << " not found in version 8 key item list." << std::endl;
			it8.setByte(sym8.getPokemonDataAddress("wRegisteredItems") + i, 0x00);
		}
	}
}

/// Collect Pokédex evidence from Hall of Fame teams before finalizing the backup.
void Migration::migrateHallOfFame() {
	// copy from sHallOfFame to sHallOfFameEnd
	js_info <<  "Copy from sHallOfFame to sHallOfFameEnd..." << std::endl;
	copyDataBlock(sd, sym7.getSRAMAddress("sHallOfFame"), sym8.getSRAMAddress("sHallOfFame"), sym8.getSRAMAddress("sHallOfFameEnd") - sym8.getSRAMAddress("sHallOfFame"));

	const auto firstTeam = sym8.getSRAMAddress("sHallOfFame");
	for (int team = 0; team < NUM_HOF_TEAMS_V8; ++team) {
		const auto address = firstTeam + team * sizeof(pokemon_record::HallOfFameTeam);
		auto record = loadStruct<pokemon_record::HallOfFameTeam>(it8, address);
		for (auto& mon : record.party) {
			if (!mon.species || mon.species == END_OF_TEAM) break;
			// Teams retain form history but omit the original trainer's name.
			if (record.winCount && !(mon.personality.form.bits & EGG_FLAG)) {
				evidence.record(mon.species, mon.personality.form.id(), false);
			}
			mon = convertHofmonV7toV8(mon);
		}
		writeStruct(it8, address, record);
	}
}

/// Rebuild seen, caught and native-catch flags after every source of form evidence has been read.
void Migration::patchDex() {
	collectStoredPokemon();
	collectFormHistory();
	rebuildDexFlags("wPokedexCaught", evidence.caught, evidence.unownCaught);
	rebuildDexFlags("wPokedexSeen", evidence.seen, evidence.unownSeen);
	writeNativeCatchFlags();
}

/// Discard cached scene scripts and sign the v8 save.
void Migration::finish() {
	clearCachedSceneScripts(it8, sym8);
	GameDataBlocks(sym8).finish(target, 8);
}

} // namespace

bool patchVersion7to8(SaveBinary& save7, SaveBinary& save8) {
	save8 = save7;
	Migration migration{save7, save8};
	if (!migration.validate()) return false;

	migration.migrateBoxes();
	migration.migrateRecordsAndOptions();
	migration.migratePlayerObjects();
	if (!migration.migrateInventory()) return false;
	migration.migrateScenesAndEvents();
	migration.migratePlayerProgress();
	migration.migrateMapData();
	migration.migratePartyAndDayCare();
	migration.migrateHallOfFame();
	migration.patchDex();
	saved_text::repairV7TrendyPhrase(save8, migration.sym8);
	saved_text::repairV7Stars(save8, migration.sym8);
	migration.finish();
	js_info << "Successfully patched to 3.0.0 save version 8!" << std::endl;
	return true;
}

// InitializeBoxes uses "Box " followed by the two digits for boxes 17–20.
void writeDefaultBoxName(SaveBinary::Iterator& it, int boxNum) {
	constexpr uint8_t ZERO = 0xe0;
	const uint8_t box_name_char[] = {0x81, 0xae, 0xb7, 0x7f,
		static_cast<uint8_t>(ZERO + boxNum / 10), static_cast<uint8_t>(ZERO + boxNum % 10), END_OF_NAME};
	for (uint8_t box_char : box_name_char) {
		it.setByte(box_char);
		it.next();
	}
}

// Migrate the newbox box data from version 7 to version 8
void migrateBoxData(SourceDest &sd, const std::string &prefix) {
	for (int n = 1; n <= NUM_BOXES_V7; ++n) {
		const auto label = prefix + std::to_string(n);
		copyDataBlock(sd, sd.sourceSym.getSRAMAddress(label), sd.destSym.getSRAMAddress(label), NEWBOX_SIZE);
		const auto theme = sd.destSym.getSRAMAddress(label + "Theme");
		sd.destSave.setByte(theme, mapV7ThemeToV8(sd.destSave.getByte(theme)));
	}

	// v8 BillsPC_DefaultBoxThemes already uses the destination theme IDs.
	constexpr uint8_t STEEL = 0x17, FAIRY = 0x20, HEART = 7, SOUL = 8;
	constexpr uint8_t newThemes[] = {STEEL, FAIRY, HEART, SOUL};
	static_assert(std::size(newThemes) == NUM_BOXES_V8 - NUM_BOXES_V7);
	for (int n = NUM_BOXES_V7 + 1; n <= NUM_BOXES_V8; ++n) {
		const auto label = prefix + std::to_string(n);
		clearDataBlock(sd, sd.destSym.getSRAMAddress(label), NEWBOX_SIZE);
		sd.destSave.seek(sd.destSym.getSRAMAddress(label + "Name"));
		writeDefaultBoxName(sd.destSave, n);
		sd.destSave.setByte(sd.destSym.getSRAMAddress(label + "Theme"), newThemes[n - NUM_BOXES_V7 - 1]);
	}
}

// Helper to map a map group/number pair
void mapAndWriteMapGroupNumber(SourceDest &sd, uint32_t mapGroupAddr7, uint32_t mapGroupAddr8, uint32_t mapNumberAddr7, uint32_t mapNumberAddr8, const std::string &mapName) {
	uint8_t groupV7 = sd.sourceSave.getByte(mapGroupAddr7);
	uint8_t numberV7 = sd.sourceSave.getByte(mapNumberAddr7);
	js_info << "Patching " << mapName << "..." << std::endl;
	js_info << "V7 Group " << std::hex << static_cast<int>(groupV7) << " V7 Number " << std::hex << static_cast<int>(numberV7) << std::endl;
	auto v8Map = mapv7toV8(groupV7, numberV7);
	if (groupV7 != std::get<0>(v8Map) || numberV7 != std::get<1>(v8Map)) {
		js_info << mapName << " Group " << std::hex << static_cast<int>(groupV7)
				<< " Number " << std::hex << static_cast<int>(numberV7)
				<< " converted to Group " << std::hex << (int)std::get<0>(v8Map)
				<< " Number " << std::hex << (int)std::get<1>(v8Map) << std::endl;
	}
	sd.destSave.setByte(mapGroupAddr8, std::get<0>(v8Map));
	sd.destSave.setByte(mapNumberAddr8, std::get<1>(v8Map));
}

namespace {
/// Translate the common fields of breed_struct and savemon_struct. Starting from the
/// original record preserves each format's distinct PP, stat, name and extra bytes.
template <typename Mon>
Mon convertStoredMon(const Mon& old) {
	const auto species = mapV7PkmnToV8(old.species);
	if (species == INVALID_SPECIES) {
		js_error << "Unmapped v7 species " << std::hex << static_cast<int>(old.species) << std::endl;
		return old;
	}
	Mon result = old;
	auto& form = result.personality.form;
	form.setSpeciesId(result.species, species);
	if (form.id() == 0) form.setForm(pokemon_record::PLAIN_FORM);

	if (old.species == PIKACHU_V7) {
		const auto id = sourceForm(old);
		if (id) form.setForm(id);
	}
	if (species == MAGIKARP_V8) {
		const auto mapped = mapV7MagikarpFormToV8(old.personality.form.id());
		if (mapped == 0xff) {
			js_warning << "Unmapped v7 Magikarp form " << std::hex << static_cast<int>(old.personality.form.id()) << std::endl;
		} else {
			form.setForm(mapped);
		}
	} else if (species == GYARADOS_V8 && old.personality.form.id() == GYARADOS_RED_FORM_V7) {
		form.setForm(GYARADOS_RED_FORM_V8);
	}

	const auto item = mapV7ItemToV8(old.item);
	const auto ball = mapV7ItemToV8(old.caughtdata & CAUGHT_BALL_MASK);
	const auto location = mapV7LandmarkToV8(old.caughtlocation);
	if (item == 0xff) js_error << "Unmapped held item " << std::hex << static_cast<int>(old.item) << std::endl;
	if (ball == 0xff) js_error << "Unmapped caught ball " << std::hex << (old.caughtdata & CAUGHT_BALL_MASK) << std::endl;
	if (!location) js_warning << "Unmapped caught location " << std::hex << static_cast<int>(old.caughtlocation) << std::endl;
	result.item = item == 0xff ? 0 : item;
	result.caughtdata = (old.caughtdata & CAUGHT_TIME_MASK) | (ball == 0xff ? 0 : ball & CAUGHT_BALL_MASK);
	result.caughtlocation = location.value_or(0); // SPECIAL_MAP, no location text
	return result;
}
} // namespace

savemon_struct_v8 convertSavemonV7toV8(const savemon_struct_v8& mon) {
	return convertStoredMon(mon);
}

breedmon_struct_v8 convertBreedmonV7toV8(const breedmon_struct_v8& mon) {
	return convertStoredMon(mon);
}

party_struct_v8 convertPartyV7toV8(const party_struct_v8& party) {
	auto new_party = party;
	new_party.breedmon = convertBreedmonV7toV8(party.breedmon);
	return new_party;
}

hofmon_struct_v8 convertHofmonV7toV8(const hofmon_struct_v8& hofmon) {
	auto new_hofmon = hofmon;
	uint16_t species_v8 = mapV7PkmnToV8(hofmon.species);
	if (species_v8 == INVALID_SPECIES) {
		js_error << "Hofmon species " << std::hex << static_cast<int>(hofmon.species) << " not found in version 8 mon list." << std::endl;
		return hofmon;
	}
	if (hofmon.species != species_v8) {
		js_info << "Hofmon species " << std::hex << static_cast<int>(hofmon.species) << " converted to " << std::hex << static_cast<int>(species_v8) << std::endl;
	}
	new_hofmon.personality.form.setSpeciesId(new_hofmon.species, species_v8);
	if (!new_hofmon.personality.form.id()) new_hofmon.personality.form.setForm(pokemon_record::PLAIN_FORM);
	// Can't do pikachu surf/fly here because we don't have the moves
	if (species_v8 == MAGIKARP_V8) {
		uint8_t form = mapV7MagikarpFormToV8(hofmon.personality.form.id());
		if (form == 0xFF) {
			js_warning << "Magikarp form " << std::hex << static_cast<int>(hofmon.personality.form.id()) << " not found in version 8 form list." << std::endl;
		}
		else {
			new_hofmon.personality.form.setForm(form);
		}
	}
	if (species_v8 == GYARADOS_V8) {
		if (hofmon.personality.form.id() == GYARADOS_RED_FORM_V7) {
			new_hofmon.personality.form.setForm(GYARADOS_RED_FORM_V8);
		}
	}
	return new_hofmon;
}

roam_struct_v8 convertRoamV7toV8(const roam_struct_v8& roam) {
	auto new_roam = roam;
	uint16_t species_v8 = mapV7PkmnToV8(roam.species);
	if (species_v8 == INVALID_SPECIES) {
		js_error << "Roam species " << std::hex << static_cast<int>(roam.species) << " not found in version 8 mon list." << std::endl;
		return roam;
	}
	if (roam.species != species_v8) {
		js_info << "Roam species " << std::hex << static_cast<int>(roam.species) << " converted to " << std::hex << static_cast<int>(species_v8) << std::endl;
	}
	new_roam.personality.form.setSpeciesId(new_roam.species, species_v8);
	std::tuple <uint8_t, uint8_t> map_v8 = mapv7toV8(roam.map_group, roam.map_number);
	if (std::get<0>(map_v8) == 0 && std::get<1>(map_v8) == 0) {
		new_roam.setMap(std::tuple <uint8_t, uint8_t>(-1, -1));
		// print that the map was not found so we set map group/number to -1
		js_info << "Roam map group " << std::hex << static_cast<int>(roam.map_group) << " number " << std::hex << static_cast<int>(roam.map_number) << " not found in version 8 map list. Setting to -1." << std::endl;
	} else {
		new_roam.setMap(map_v8);
	}
	if (!new_roam.personality.form.id()) new_roam.personality.form.setForm(pokemon_record::PLAIN_FORM);

	return new_roam;
}

mailmsg_struct_v8 convertMailmsgV7toV8(const mailmsg_struct_v8& mailmsg) {
	auto new_mailmsg = mailmsg;
	// Keep the original one-byte conversion for the whole fixed-size mail record.
	std::transform(std::begin(mailmsg.message), std::end(mailmsg.message), new_mailmsg.message, mapV7CharToV8);
	constexpr uint8_t V7_THING = 0x4c, V8_TH = 0x0d, V8_ING = 0x3f;
	size_t dest = 0;
	for (const auto byte : mailmsg.message) {
		if (dest == sizeof(new_mailmsg.message)) break;
		if (byte == V7_THING) {
			new_mailmsg.message[dest++] = V8_TH;
			if (dest < sizeof(new_mailmsg.message)) new_mailmsg.message[dest++] = V8_ING;
		} else {
			new_mailmsg.message[dest++] = mapV7CharToV8(byte);
		}
		if (byte == 0x53 || byte == 0x5a) break; // v7 @ or <DONE>
	}
	return new_mailmsg;
}

}
