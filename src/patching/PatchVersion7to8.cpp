#include "patching/PatchVersion7to8.h"
#include "patching/CenterWarpV8To10.h"
#include "patching/SavedSprites.h"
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

	bool validate() const { return validateUpstairsSave(source, sym7); }
	void migrateBoxes();
	void migrateRecordsAndOptions();
	void migratePlayerObjects();
	void copyPlayerFlags(const char* name, unsigned count, const char* end);
	void migrateGrottos();
	bool migrateInventory();
	void migrateScenesAndEvents();
	void migratePlayerProgress();
	void migrateMapData();
	void translateMap(uint32_t from, uint32_t to);
	void migratePartyAndDayCare();
	void migrateHallOfFame();
	void patchDex();
	bool matchesTrainer(uint16_t id, uint32_t ot, bool packed) const;
	void collectStoredPokemon();
	void collectFormHistory();
	void rebuildDexFlags(const char* name, const DexIds& recorded, bool hasUnownHistory);
	void writeNativeCatchFlags();
	bool finish();
};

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

	// Each old bank moves intact into its A region. No v7 records occupy B or C.
	struct BoxBank { const char *source, *a, *b, *c; };
	static constexpr BoxBank banks[] = {
		{"sBoxMons1", "sBoxMons1A", "sBoxMons1B", "sBoxMons1C"},
		{"sBoxMons2", "sBoxMons2A", "sBoxMons2B", "sBoxMons2C"},
	};
	for (const auto& bank : banks) {
		copyDataBlock(sd, sym7.getSRAMAddress(bank.source), sym8.getSRAMAddress(bank.a),
			MONDB_ENTRIES_A_V8 * sizeof(savemon_struct_v8));
		clearDataBlock(sd, sym8.getSRAMAddress(bank.b), MONDB_ENTRIES_B_V8 * sizeof(savemon_struct_v8));
		clearDataBlock(sd, sym8.getSRAMAddress(bank.c), MONDB_ENTRIES_C_V8 * sizeof(savemon_struct_v8));
	}

	// Only the two A regions contain v7 records. The new B and C regions are zeroed above.
	pokemon_record::patchBoxRecords(target, sym8, [](savemon_struct_v8& mon) {
		mon = convertSavemonV7toV8(mon);
		return true;
	});
}

/// Move link records, facility state, mail and options into their v8 slots.
void Migration::migrateRecordsAndOptions() {
	sd.copySRAM("sLinkBattleResults", "sLinkBattleStatsEnd");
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

	sd.copySRAM("sPartyMail", "sSaveVersion");

	convertMailRecords(target, sym8, convertMailV7toV8);

	sd.copySRAM("sUpgradeStep", "sWritingBackup", 1);
	sd.copySRAM("sRTCStatusFlags", "sLuckyIDNumber", 2);

	// Both headers stay at their v7 addresses. The Nuzlocke bit becomes Affection,
	// and the new two-bit EV field takes the Classic value before option review.
	for (const auto block : {"sOptions", "sBackupOptions"}) {
		it8.resetBit(sym8.getOptionsAddress("wInitialOptions", block), AFFECTION_OPT);
		it8.setByte(sym8.getOptionsAddress("wInitialOptions2", block), EVS_OPT_CLASSIC | (1 << RESET_INIT_OPTS));
	}
}

/// Expand each object with its palette index and move the surrounding player state.
void Migration::migratePlayerObjects() {
	sd.copyPlayer("wPlayerData", "wObjectStructs");

	// Each expanded object ends in a new palette index. Resolve the start
	// of each record independently so the different strides never mix.
	for (int i = 0; i < NUM_OBJECT_STRUCTS; ++i) {
		const auto label = i == 0 ? "wPlayerStruct" : "wObject" + std::to_string(i) + "Struct";
		const auto from = sym7.getPlayerDataAddress(label);
		const auto to = sym8.getPlayerDataAddress(label);
		copyDataBlock(sd, from, to, OBJECT_LENGTH_V7);
		target.setByte(to + OBJECT_LENGTH_V7, source.getByte(from + OBJECT_PALETTE_V7) & 0x0f);
	}

	sd.copyPlayer("wObjectStructsEnd", "wBattleFactorySwapCount", 1);
	sd.copyPlayer("wMapObjects", "wEnteredMapFromContinue");

	// copy it7 wEnteredMapFromContinue to it8 wEnteredMapFromContinue
	js_info <<  "Copy wEnteredMapFromContinue" << std::endl;
	copyDataByte(sd, sym7.getPlayerDataAddress("wEnteredMapFromContinue"), sym8.getPlayerDataAddress("wEnteredMapFromContinue"));

	js_info <<  "Copy wStatusFlags3" << std::endl;
	// copy it7 wStatusFlags3 to it8 wStatusFlags3
	copyDataByte(sd, sym7.getPlayerDataAddress("wStatusFlags3"), sym8.getPlayerDataAddress("wStatusFlags3"));

	sd.copyPlayer("wTimeOfDayPal", "wBadgesEnd");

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
	sd.copyPlayer("wTMsHMs", "wTMsHMsEnd");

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

	sd.copyPlayer("wApricorns", "wPokegearFlags");
	return true;
}

/// Move persistent scenes, translate event IDs and initialize the Navel Rock event.
void Migration::migrateScenesAndEvents() {
	sd.copyPlayer("wPokegearFlags", "wAlways0SceneID");

	// clear byte before wMooMooBerries
	js_info << "Clearing byte before wMooMooBerries..." << std::endl;
	it8.setByte(sym8.getPlayerDataAddress("wMooMooBerries") - 1, 0x00);

	sd.copyPlayer("wAlways0SceneID", "wEcruteakHouseSceneID", 1);

	// The Route 39 gate, Rugged Road bridge and Snowtop scenes occupy v7 padding.
	const auto gate = sym8.getPlayerDataAddress("wRoute39RuggedRoadGateSceneID");
	clearDataBlock(sd, gate, sym8.getPlayerDataAddress("wBattleTowerOutsideSceneID") - gate);

	// Retired wEcruteakPokecenter1FSceneID.
	it8.setByte(sym8.getPlayerDataAddress("wEcruteakHouseSceneID") + 1, 0x00);

	sd.copyPlayer("wElmsLabSceneID", "wEventFlags");

	migrateV7Events(sd);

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

	sd.copyPlayer("wCelebiEvent", "wCurMapCallbacksPointer", 2);
	it8.setByte(sym8.getPlayerDataAddress("wDailyTrainerHouseOpponent"), 0); // previously unused

	// clear byte before wDecoBed
	js_info << "Clear unused byte before wDecoBed..." << std::endl;
	it8.setByte(sym8.getPlayerDataAddress("wDecoBed") - 1, 0x00);

	sd.copyPlayer("wDecoBed", "wFruitTreeFlags");

	// Also clear the retired Nuzlocke landmark flags after the fruit trees.
	copyPlayerFlags("wFruitTreeFlags", NUM_FRUIT_TREES_V7, "wHiddenGrottoContents");
	migrateGrottos();

	sd.copyPlayer("wLuckyNumberDayBuffer", "wPhoneList");
	translateMap(sym7.getPlayerDataAddress("wYanmaMapGroup"), sym8.getPlayerDataAddress("wYanmaMapGroup"));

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

	sd.copyPlayer("wParkBallsRemaining", "wPlayerDataEnd");
}

/// Map group and number are consecutive bytes in all saved map references.
void Migration::translateMap(uint32_t from, uint32_t to) {
	const auto [group, number] = mapv7toV8(source.getByte(from), source.getByte(from + 1));
	target.setByte(to, group);
	target.setByte(to + 1, number);
}

/// Translate Fly flags and persistent map references into the new map layout.
void Migration::migrateMapData() {
	const auto oldSpawns = sym7.getMapDataAddress("wVisitedSpawns");
	const auto newSpawns = sym8.getMapDataAddress("wVisitedSpawns");
	clearDataBlock(sd, newSpawns, flag_array(NUM_SPAWNS_V8));
	for (int i = 0; i < NUM_SPAWNS_V7; i++) {
		if (!isFlagBitSet(it7, oldSpawns, i)) continue;
		const auto spawn = mapV7SpawnToV8(i);
		if (spawn < NUM_SPAWNS_V8) setFlagBit(it8, newSpawns, spawn);
	}

	sd.copyMap("wDigWarpNumber", "wCurMapDataEnd");

	for (const auto name : {"wDigMapGroup", "wBackupMapGroup", "wLastSpawnMapGroup", "wMapGroup"}) {
		translateMap(sym7.getMapDataAddress(name), sym8.getMapDataAddress(name));
	}

	// v7 PokeCenter2FTileCallback used Kanto blocks plus two overrides
	// on Shamouti. Versions 8–10 restore the cached view over a Johto room.
	if (source.getByte(sym7.getMapDataAddress("wBackupMapGroup")) == SHAMOUTI_POKECENTER_1F.first &&
		source.getByte(sym7.getMapDataAddress("wBackupMapNumber")) == SHAMOUTI_POKECENTER_1F.second) {
		constexpr uint8_t KANTO_FIRST = 0x30, KANTO_LAST = 0x3f, JOHTO_FIRST = 0x20;
		constexpr uint8_t SHAMOUTI_WALL = 0x4a, JOHTO_WALL = 0x21;
		constexpr uint8_t KANTO_FLOOR = 0x45, JOHTO_FLOOR = 0x44;
		const auto end = sym8.getMapDataAddress("wCurMapDataEnd");
		for (auto pos = sym8.getMapDataAddress("wScreenSave"); pos < end; ++pos) {
			const auto block = target.getByte(pos);
			if (block >= KANTO_FIRST && block <= KANTO_LAST) {
				// Includes the staircase at (0, 6), $3c in v7 and $2c in v8.
				target.setByte(pos, JOHTO_FIRST + block - KANTO_FIRST);
			} else if (block == SHAMOUTI_WALL) {
				target.setByte(pos, JOHTO_WALL);
			} else if (block == KANTO_FLOOR) {
				target.setByte(pos, JOHTO_FLOOR);
			}
		}
	}
}

/// Convert the party, Day Care and contest records and move the surrounding Pokémon data.
void Migration::migratePartyAndDayCare() {
	copyDataByte(sd, sym7.getPokemonDataAddress("wPartyCount"), sym8.getPokemonDataAddress("wPartyCount"));
	sd.copyPokemon("wPartyMons", "wPartyMonNicknamesEnd");
	const auto convertPartySlot = [&](uint32_t address) {
		if (!target.getByte(address)) return;
		const auto mon = loadStruct<party_struct_v8>(it8, address);
		writeStruct(it8, address, convertPartyV7toV8(mon));
	};
	const auto party = sym8.getPokemonDataAddress("wPartyMons");
	for (unsigned slot = 0; slot < PARTY_LENGTH; ++slot) {
		convertPartySlot(party + slot * sizeof(party_struct_v8));
	}

	// Each old dex array has a spare byte in v8. The dex itself is rebuilt last.
	for (const auto name : {"wPartyMonNicknamesEnd", "wEndPokedexCaught", "wEndPokedexSeen"}) {
		it8.setByte(sym8.getPokemonDataAddress(name), 0);
	}
	copyDataByte(sd, sym7.getPokemonDataAddress("wUnlockedUnowns"), sym8.getPokemonDataAddress("wUnlockedUnowns"));

	sd.copyPokemon("wDayCareMan", "wBreedMon2", sizeof(breedmon_struct_v8));

	for (const auto name : {"wBreedMon1", "wBreedMon2"}) {
		const auto address = sym8.getPokemonDataAddress(name);
		if (!target.getByte(address)) continue;
		const auto mon = loadStruct<breedmon_struct_v8>(it8, address);
		writeStruct(it8, address, convertBreedmonV7toV8(mon));
	}

	// The extra Day Care slot and contest backup count are new.
	const auto levelUp = sym8.getPokemonDataAddress("wLevelUpMonNickname");
	clearDataBlock(sd, levelUp, sym8.getPokemonDataAddress("wContestMon") - levelUp);
	sd.copyPokemon("wContestMon", "wPokemonDataEnd");
	convertPartySlot(sym8.getPokemonDataAddress("wContestMon"));

	translateMap(sym7.getPokemonDataAddress("wDunsparceMapGroup"), sym8.getPokemonDataAddress("wDunsparceMapGroup"));

	pokemon_record::patchRoamers(target, sym8, [](roam_struct_v8& roamer) {
		if (roamer.species != 0) roamer = convertRoamV7toV8(roamer);
		else roamer.setMap({0xff, 0xff});
		return true;
	});

	// v7 shortcuts store the zero-based key item index plus one.
	migrateRegisteredItems(sd, [](uint8_t item) { return mapV7KeyItemToV8(item - 1); });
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
	repairAlphabeticalDexMode(it8, sym8);
	collectStoredPokemon();
	collectFormHistory();
	rebuildDexFlags("wPokedexCaught", evidence.caught, evidence.unownCaught);
	rebuildDexFlags("wPokedexSeen", evidence.seen, evidence.unownSeen);
	writeNativeCatchFlags();
}

/// Discard cached scene scripts and sign the v8 save.
bool Migration::finish() {
	clearPaddingV8V9(sd);
	clearCachedSceneScripts(it8, sym8);
	repairCenterWarpV8To10(it8, sym8);
	return sym7.valid() && GameDataBlocks(sym8).finish(target, 8);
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
	migrateVariableSprites(save8, migration.sym8, 7);
	if (!migration.finish()) return false;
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

MailMessage convertMailV7toV8(const MailMessage& mailmsg) {
	auto new_mailmsg = mailmsg;
	// ReadAnyMail takes the species byte from the letter. Portrait Mail takes
	// the form (including the species high bit) from the current party member.
	constexpr uint8_t FLOWER_MAIL = 0xf5, MIRAGE_MAIL = 0xfe;
	if (mailmsg.type >= FLOWER_MAIL && mailmsg.type <= MIRAGE_MAIL && mailmsg.species) {
		const auto species = mapV7PkmnToV8(mailmsg.species);
		if (species != INVALID_SPECIES) new_mailmsg.species = static_cast<uint8_t>(species);
	}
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
