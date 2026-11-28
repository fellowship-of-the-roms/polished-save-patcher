#include "patching/PatchVersion10to11.h"
#include "patching/SavedText.h"
#include "patching/Version11Maps.h"
#include "core/CommonPatchFunctions.h"
#include "core/SymbolDatabaseContents.h"
#include "core/PokemonRecords.h"

namespace patchVersion10to11Namespace {
namespace {

// Polished Crystal v3.2.3 -> v3.3.0. See docs/v3.3.0-save-audit.md for
// provenance and the distinction between species/form bytes and dex indexes.
constexpr uint8_t ARBOK = 24;
using namespace pokemon_record;

constexpr uint8_t RAIKOU = 243, SUICUNE = 245;
constexpr uint8_t FIRST_OLD_TRAINER_ARBOK_FORM = 3, LAST_OLD_TRAINER_ARBOK_FORM = 5;
constexpr uint8_t GROTTO_POKEMON = 1;
constexpr uint8_t BATTLETOWER_RENTALMODE = 0x08;
constexpr uint8_t RELOAD_MAP = 1 << 1, RELOCATED_RETURN_WARP = 1 << 2;
constexpr uint8_t NICKNAME_OPTIONS = 0x06, NO_TEXT_PAUSE = 1 << 5;
constexpr uint8_t PLAIN_BADGE = 1 << 2;
constexpr uint8_t V10_MON_ICON = 0xef, V11_MON_ICON = 0xee;
constexpr uint8_t NO_WEATHER_DAY = 0xff;

constexpr unsigned DEX_INSERT_BIT = 0x140 - 1; // new Orange Arbok, indexes are species - 1
constexpr unsigned OLD_DEX_BITS = 0x189;
constexpr unsigned SPAWN_INDIGO = 14, SPAWN_INSERT_BIT = 15;
constexpr unsigned OLD_SPAWN_BITS = 34;
constexpr unsigned BEAT_ELITE_FOUR = 73, DECO_ABRA_DOLL = 589;
constexpr unsigned FOUGHT_HO_OH = 671, FOUGHT_SUICUNE = 717, GOT_RAINBOW_WING = 718;
constexpr unsigned TOWER_EUSINE_HIDDEN = 2154, HOUSE_EUSINE_HIDDEN = 2156;
constexpr unsigned EUSINE_LEFT = 2291, EUSINE_ENCOUNTER = 2292, EUSINE_FAREWELL = 2293;
constexpr unsigned EMERGENCY_SWITCH_EVENT = 609;
constexpr unsigned EMERGENCY_DOOR_EVENT = 620;
constexpr unsigned BETA_IN_NAVEL_ROCK_EVENT = 2259;
constexpr unsigned CINNABAR_LAB_BETA_EVENT = 2261;
constexpr unsigned BEAT_CHUCK = 745, BOULDERS_IN_CIANWOOD_GYM = 2265;
constexpr unsigned FIREBREATHER_ASHES_EVENT = 2270;

// Inclusive ranges retaining their v10 event IDs. Each comment identifies
// the gap following that range in constants/event_flags.asm.
struct EventRange {
	unsigned first, last;
};

constexpr EventRange retainedEventRanges[] = {
	{0, 605},      // Underground switches and doors (converted below)
	{621, 1728},   // Copycat 1–2
	{1731, 1859},  // Fairy books
	{1867, 2023},  // Route 5/6 Underground Path blocker
	{2025, 2183},  // Gym Leader rematches 4–6 and Copycat 3
	{2188, 2216},  // Route 10 cut trees 3–4
	{2219, 2238},  // Vermilion cut tree
	{2240, 2258},  // End of the assigned v10 events
};

constexpr uint8_t SAVE_CHECK_VALUE_1 = 97;
constexpr uint8_t SAVE_CHECK_VALUE_1_OLD = 99;
constexpr uint8_t SAVE_CHECK_VALUE_2 = 127;

/// Recognize either first marker accepted by Continue together with its second marker.
bool hasSaveMarkers(uint8_t first, uint8_t second) {
	return (first == SAVE_CHECK_VALUE_1 || first == SAVE_CHECK_VALUE_1_OLD) && second == SAVE_CHECK_VALUE_2;
}

/// Insert a zero at a bit index and repack the source flags, clearing the destination padding.
void insertFlag(SaveBinary::Iterator& source, SaveBinary::Iterator& dest, uint32_t address,
	unsigned insert, unsigned oldBits) {
	clearDataBlock(dest, address, flag_array(oldBits + 1));
	for (unsigned bit = 0; bit < oldBits; ++bit) {
		if (isFlagBitSet(source, address, bit)) {
			setFlagBit(dest, address, bit < insert ? bit : bit + 1);
		}
	}
}

/// Shift the three trainer Arbok forms past Orange Arbok. Return true if the record changed.
bool patchArbok(uint8_t species, FormFlags& form) {
	if (form.speciesId(species) != ARBOK || form.id() < FIRST_OLD_TRAINER_ARBOK_FORM
			|| form.id() > LAST_OLD_TRAINER_ARBOK_FORM) {
		return false;
	}
	form.setForm(form.id() + 1);
	return true;
}

/// Translate a stored group/number pair once, even if its result also appears as a source ID.
void patchMap(SaveBinary& save, uint32_t address) {
	const auto group = save.getByte(address);
	const auto number = save.getByte(address + 1);
	for (const auto& map : mapChanges) {
		if (group == map.oldGroup && number == map.oldNumber) {
			save.setByte(address, map.newGroup);
			save.setByte(address + 1, map.newNumber);
			return; // Apply exactly once, including changes whose output is another old ID.
		}
	}
}

/// The two payload bytes of a GROTTO_POKEMON entry hold species and form.
struct GrottoContents {
	uint8_t type, species;
	FormFlags form;
};

struct FacilitySet {
	uint8_t tier, index;
};

struct FacilityParty {
	FacilitySet members[3];
};

static_assert(sizeof(GrottoContents) == 3 && sizeof(FacilityParty) == 6);

/// A v10 source and independent v11 destination. Saved block addresses are stable
/// between the two versions. Individual records and the meanings of flags can change.
struct Migration {
	SaveBinary& source;
	SaveBinary& target;
	SymbolDatabase symbols{version11_sym_data, version11_sym_len};
	GameDataBlocks gameData{symbols};
	SaveBinary::Iterator input{source, 0};
	SaveBinary::Iterator output{target, 0};

	/// Resolve a ROM label in its corresponding save block.
	uint32_t player(const char* name) const { return symbols.getPlayerDataAddress(name); }
	uint32_t pokemon(const char* name) const { return symbols.getPokemonDataAddress(name); }
	uint32_t map(const char* name) const { return symbols.getMapDataAddress(name); }
	uint32_t sram(const char* name) const { return symbols.getSRAMAddress(name); }

	bool validate() const;
	void patchDexAndFly();
	void patchPokemon();
	bool patchMapWarps();
	void patchEvents();
	void patchEusine(uint32_t events);
	void patchScenes();
	void initializeWeatherAndPalettes();
	void patchOptions();
	void prepareContinue();
	void patchBattleTower();
	void finish();
};

/// Check version, Continue markers, checksums, backup state, upstairs location and party capacity.
bool Migration::validate() const {
	if (source.getWordBE(SAVE_VERSION_ABS_ADDRESS) != 10) {
		js_error << "The v3.3.0 migration requires a version 10 save." << std::endl;
		return false;
	}
	if (!hasSaveMarkers(source.getByte(sram("sCheckValue1")), source.getByte(sram("sCheckValue2")))
		&& !hasSaveMarkers(source.getByte(sram("sBackupCheckValue1")), source.getByte(sram("sBackupCheckValue2")))) {
		js_error << "Neither save copy has the markers required for Continue." << std::endl;
		return false;
	}
	if (!gameData.verify(source)) {
		js_error << "Primary or backup checksum mismatch. Re-save in v3.2.3 before patching." << std::endl;
		return false;
	}
	if (source.getByte(sram("sWritingBackup")) == 1) {
		js_error << "The save was interrupted while writing its backup. Re-save in v3.2.3 before patching." << std::endl;
		return false;
	}
	if (source.getByte(map("wMapGroup")) != MON_CENTER_2F_GROUP
		|| source.getByte(map("wMapNumber")) != MON_CENTER_2F_MAP) {
		js_error << "Save upstairs in a Pokemon Center near the stairs before patching to v3.3.0." << std::endl;
		return false;
	}
	if (source.getByte(pokemon("wPartyCount")) > PARTY_LENGTH) {
		js_error << "Invalid party count." << std::endl;
		return false;
	}

	return true;
}

/// Insert Orange Arbok and the League Gate in their packed dex and Fly arrays.
void Migration::patchDexAndFly() {
	for (const auto name : {"wPokedexCaught", "wPokedexSeen"}) {
		insertFlag(input, output, pokemon(name), DEX_INSERT_BIT, OLD_DEX_BITS);
	}
	insertFlag(input, output, map("wVisitedSpawns"), SPAWN_INSERT_BIT, OLD_SPAWN_BITS);
	// The gate officer and Route 23 badge checks record visits before Indigo Plateau.
	const auto badgeChecks = source.getByte(player("wRoute23SceneID"));
	const bool visitedLeagueGate = isFlagBitSet(input, map("wVisitedSpawns"), SPAWN_INDIGO)
		|| source.getByte(player("wPokemonLeagueGateSceneID")) == 1
		|| (badgeChecks >= 1 && badgeChecks <= 8);
	writeFlagBit(output, map("wVisitedSpawns"), SPAWN_INSERT_BIT, visitedLeagueGate);
}

/// Convert every storage format that can hold a form, including inactive party slots.
void Migration::patchPokemon() {
	js_info << "Updating Arbok forms in the party, Day Care, boxes, and Hall of Fame..." << std::endl;
	// Each party member starts with a breed_struct, also used by the Day Care.
	const auto patchBreedMon = [&](uint32_t address) {
		auto mon = loadStruct<BreedMon>(output, address);
		if (patchArbok(mon.species, mon.personality.form)) writeStruct(output, address, mon);
	};
	for (unsigned i = 0; i < PARTY_LENGTH; ++i) {
		patchBreedMon(pokemon("wPartyMon1") + i * sizeof(PartyMon));
	}
	for (const auto name : {"wBreedMon1", "wBreedMon2", "wLevelUpMon", "wContestMon"}) {
		patchBreedMon(pokemon(name));
	}
	patchRoamers(target, symbols, [](Roamer& mon) {
		if (mon.species >= RAIKOU && mon.species <= SUICUNE) {
			// Version 10 left the entire form byte uninitialized on these roamers.
			mon.personality.form.bits = PLAIN_FORM;
			return true;
		}
		return patchArbok(mon.species, mon.personality.form);
	});
	for (auto address = player("wHiddenGrottoContents"); address < player("wLastMapYCoord"); address += sizeof(GrottoContents)) {
		auto grotto = loadStruct<GrottoContents>(output, address);
		if (grotto.type == GROTTO_POKEMON && patchArbok(grotto.species, grotto.form)) {
			writeStruct(output, address, grotto);
		}
	}
	patchBoxRecords(target, symbols, [](BoxMon& mon) {
		// v11 also requires the padding bit following the 16 checksum bits to be zero.
		return !(mon.ot[sizeof(mon.ot) - 1] & 0x80) && patchArbok(mon.species, mon.personality.form);
	});
	for (auto address = sram("sHallOfFame"); address < sram("sHallOfFameEnd"); address += sizeof(HallOfFameTeam)) {
		auto team = loadStruct<HallOfFameTeam>(output, address);
		for (auto& mon : team.party) patchArbok(mon.species, mon.personality.form);
		writeStruct(output, address, team);
	}
}

/// Find the v11 staircase and outdoor return warp for the translated first-floor map.
const CenterWarp* findCenter(MapId map) {
	for (const auto& center : centerWarps) {
		if (center.group == map.group && center.number == map.number) return &center;
	}
	return nullptr;
}

/// Translate persistent map IDs and select an upstairs exit, applying the badge fallback if needed.
bool Migration::patchMapWarps() {
	js_info << "Updating map references and the Pokemon Center return warp..." << std::endl;
	for (const auto name : {"wDigMapGroup", "wBackupMapGroup", "wLastSpawnMapGroup"}) patchMap(target, map(name));
	patchMap(target, player("wYanmaMapGroup"));
	for (const auto name : {"wDunsparceMapGroup", "wRoamMon1MapGroup", "wRoamMon2MapGroup", "wRoamMon3MapGroup"}) {
		patchMap(target, pokemon(name));
	}
	const auto* center = findCenter({target.getByte(map("wBackupMapGroup")), target.getByte(map("wBackupMapNumber"))});
	const bool redirected = !center || center->relocated;
	if (!center) {
		// Older patch chains sometimes returned to the player's house. A known
		// center also avoids using stale warp indexes from removed/split maps.
		const bool hasPlainBadge = (target.getByte(player("wJohtoBadges")) & PLAIN_BADGE) != 0;
		js_warning << "Invalid upstairs return map; redirecting the stairs to "
			<< (hasPlainBadge ? "Goldenrod" : "Cherrygrove") << " Pokemon Center." << std::endl;
		center = findCenter(hasPlainBadge ? GOLDENROD_POKECOM_CENTER_1F : CHERRYGROVE_POKECENTER_1F);
	}
	if (!center) return false;
	// The ROM consumes these two previously unused bits on Continue.
	const auto status = player("wStatusFlags3");
	target.setByte(status, (source.getByte(status) & ~RELOCATED_RETURN_WARP) | RELOAD_MAP
		| (redirected ? RELOCATED_RETURN_WARP : 0));
	target.setByte(map("wBackupMapGroup"), center->group);
	target.setByte(map("wBackupMapNumber"), center->number);
	target.setByte(map("wBackupWarpNumber"), center->warp);
	target.setByte(map("wDigMapGroup"), center->outsideGroup);
	target.setByte(map("wDigMapNumber"), center->outsideNumber);
	target.setByte(map("wDigWarpNumber"), center->outsideWarp);

	return true;
}

/// Rebuild the event array from retained v10 flags, then derive changed story and puzzle state.
void Migration::patchEvents() {
	const auto events = player("wEventFlags");
	clearDataBlock(output, events, player("wCurBox") - events);
	for (const auto& [first, last] : retainedEventRanges) {
		for (unsigned bit = first; bit <= last; ++bit) {
			if (isFlagBitSet(input, events, bit)) setFlagBit(output, events, bit);
		}
	}
	// Keep defeated Chuck available for his post-battle dialogue and TM reward.
	writeFlagBit(output, events, BOULDERS_IN_CIANWOOD_GYM, isFlagBitSet(input, events, BEAT_CHUCK));
	patchEusine(events);
	setFlagBit(output, events, BETA_IN_NAVEL_ROCK_EVENT);
	setFlagBit(output, events, FIREBREATHER_ASHES_EVENT);
	// The new avatar's time-travel double is never visible for an old avatar.
	setFlagBit(output, events, CINNABAR_LAB_BETA_EVENT);
	writeFlagBit(output, events, EMERGENCY_DOOR_EVENT, isFlagBitSet(input, events, EMERGENCY_SWITCH_EVENT));
}

/// Infer Eusine's three milestones and visibility from the evidence available in a released save.
void Migration::patchEusine(uint32_t events) {
	// Old tower visibility cannot distinguish a farewell from a missed encounter.
	constexpr uint8_t CAUGHT_HO_OH = 1 << 0;
	constexpr uint8_t CAUGHT_ALL_BEASTS = (1 << 2) | (1 << 3) | (1 << 4);
	const auto caught = source.getByte(player("wPlayerCaught"));
	const bool suicune = isFlagBitSet(input, events, FOUGHT_SUICUNE);
	const bool eligible = isFlagBitSet(input, events, GOT_RAINBOW_WING)
		|| (isFlagBitSet(input, events, BEAT_ELITE_FOUR) && (caught & CAUGHT_ALL_BEASTS) == CAUGHT_ALL_BEASTS);
	const bool farewell = isFlagBitSet(input, events, DECO_ABRA_DOLL);
	const bool encounter = farewell || (caught & CAUGHT_HO_OH) || isFlagBitSet(input, events, FOUGHT_HO_OH);
	const bool left = encounter || (suicune && isFlagBitSet(input, events, HOUSE_EUSINE_HIDDEN) && eligible);
	writeFlagBit(output, events, EUSINE_LEFT, left);
	writeFlagBit(output, events, EUSINE_ENCOUNTER, encounter);
	writeFlagBit(output, events, EUSINE_FAREWELL, farewell);
	writeFlagBit(output, events, HOUSE_EUSINE_HIDDEN, !suicune || left);
	writeFlagBit(output, events, TOWER_EUSINE_HIDDEN, !encounter || farewell);
	const char* progress = "searching for Suicune";
	if (farewell) progress = "farewell complete";
	else if (encounter) progress = "farewell pending";
	else if (left) progress = "left Celadon";
	else if (suicune) progress = "researching at home";
	js_info << "Eusine: " << progress << ". Earlier encounters lost to a League reset may be unrecoverable." << std::endl;
}

/// Initialize repurposed scene state and preserve progress through the inserted cutscenes.
void Migration::patchScenes() {
	// The old switch-position byte is now follower synchronization state.
	target.setByte(player("wFollowInSync"), 0);
	const auto opponent = source.getByte(player("wDailyTrainerHouseOpponent"));
	constexpr uint8_t V10_EN = 4, V10_MADOKA = 5;
	if (opponent == V10_EN || opponent == V10_MADOKA) target.setByte(player("wDailyTrainerHouseOpponent"), opponent + 1);
	// New scenes reuse old numeric values without moving the saved bytes.
	// Preserve the pending rival battle / completed state, rather than replaying
	// Burned Tower's introduction or Olivine's new lighthouse exit animation.
	const auto burnedTower = source.getByte(player("wBurnedTower1FSceneID"));
	constexpr uint8_t V10_RIVAL_BATTLE = 1, V10_TOWER_NOOP = 2;
	if (burnedTower == V10_RIVAL_BATTLE || burnedTower == V10_TOWER_NOOP) {
		target.setByte(player("wBurnedTower1FSceneID"), burnedTower + 1);
	}
	constexpr uint8_t V10_OLIVINE_NOOP = 1, V11_OLIVINE_NOOP = 2;
	if (source.getByte(player("wOlivineCitySceneID")) == V10_OLIVINE_NOOP) {
		target.setByte(player("wOlivineCitySceneID"), V11_OLIVINE_NOOP);
	}
}

/// Start the new weather generator on its first day and clear the saved palette state.
void Migration::initializeWeatherAndPalettes() {
	// Previously unused bytes now hold persistent weather/palette state.
	clearDataBlock(output, player("wPaletteSwapAddress"), player("wTimeOfDayPalFlags") - player("wPaletteSwapAddress"));
	clearDataBlock(output, player("wOvercastRandomDay"), player("wCandyAmounts") - player("wOvercastRandomDay"));
	target.setByte(player("wOvercastRandomDay"), NO_WEATHER_DAY); // generate weather on first load
}

/// Default the nickname prompt and clear the transient text flag in each options copy.
void Migration::patchOptions() {
	for (const auto name : {"sOptions3", "sBackupOptions3"}) {
		target.setByte(sram(name), target.getByte(sram(name)) & ~NICKNAME_OPTIONS); // default nickname prompt
	}
	const auto textboxFlags = symbols.getOptionsAddress("wTextboxFlags") - sram("sOptions");
	for (const auto name : {"sOptions", "sBackupOptions"}) {
		const auto address = sram(name) + textboxFlags;
		// PR #1390 uses a formerly unused saved bit for temporary menu text.
		target.setByte(address, target.getByte(address) & ~NO_TEXT_PAUSE);
	}
}

/// Reset arrival scenes, retire unused object storage and select normal indoor walking on Continue.
void Migration::prepareContinue() {
	// The first two former ferry slots are idle transport scenes upstairs.
	// The third slot, formerly Vermilion's ferry scene, is now unused.
	const auto ferryScenes = player("wSeagallopFerryGatesSceneID");
	clearDataBlock(output, ferryScenes, player("wShamoutiHotelRestaurantSceneID") - ferryScenes);
	// Packing the 21 map objects leaves a contiguous tail before the masks.
	const auto objectsEnd = player("wMapObjectsEnd");
	clearDataBlock(output, objectsEnd, player("wObjectMasks") - objectsEnd);
	// OBJECT_FLAGS2 bit 7 is now reserved on the player and every NPC.
	const auto objectLength = player("wPlayerStructEnd") - player("wPlayerStruct");
	for (auto flags2 = player("wPlayerFlags") + 1; flags2 < player("wObjectStructsEnd"); flags2 += objectLength) {
		clearFlagBit(output, flags2, 7);
	}
	// Continue rebuilds the object snapshot. These two persistent fields select
	// indoor walking and the normal upstairs scene after the rebuild.
	target.setByte(player("wPlayerState"), 0);
	target.setByte(player("wPokecenter2FSceneID"), 0);
	for (auto address = player("wVariableSprites"); address < player("wStatusFlags3"); ++address) {
		if (target.getByte(address) == V10_MON_ICON) target.setByte(address, V11_MON_ICON);
	}
}

/// Translate valid B/A-tier rental set indexes in the rental party and opponent histories.
void Migration::patchBattleTower() {
	// PR #1566 added Bloodmoon Ursaluna to tiers B and A.
	struct SetInsertion {
		uint8_t tier, firstShiftedSet, oldSetCount;
	};
	static constexpr SetInsertion insertions[] = {
		{2, 101, 143}, // tier B
		{3, 51, 88},   // tier A
	};
	const auto patchFacilityParty = [&](uint32_t address) {
		auto party = loadStruct<FacilityParty>(output, address);
		for (auto& member : party.members) {
			for (const auto& insertion : insertions) {
				if (member.tier == insertion.tier && member.index >= insertion.firstShiftedSet
						&& member.index < insertion.oldSetCount) {
					++member.index;
					break;
				}
			}
		}
		writeStruct(output, address, party);
	};
	// In normal Tower mode this SRAM union contains player party selections,
	// not rental set IDs. Trainer table indexes, streaks, and rewards are stable.
	if (source.getByte(sram("sBattleTowerChallengeState")) & BATTLETOWER_RENTALMODE) {
		patchFacilityParty(sram("sBT_MonParty"));
	}
	for (const auto name : {"sBT_OTMonParty1", "sBT_OTMonParty2", "sBT_OTMonParty3"}) {
		patchFacilityParty(sram(name));
	}
}

/// Mirror migrated primary game data, sign both copies and write the new big-endian version.
void Migration::finish() {
	// As in earlier migrations, make the backup agree with the migrated primary.
	SaveBinary::Iterator primary(target, gameData.primary.begin);
	output.seek(gameData.backup.begin);
	output.copy(primary, gameData.primary.end - gameData.primary.begin);
	gameData.writeChecksums(target);
	target.setWordBE(SAVE_VERSION_ABS_ADDRESS, 11);
}

} // namespace

bool patchVersion10to11(SaveBinary& save10, SaveBinary& save11) {
	Migration migration{save10, save11};
	if (!migration.validate()) return false;

	save11 = save10;
	js_info << "Migrating v3.2.3 save data to v3.3.0 (save version 11)..." << std::endl;
	migration.patchDexAndFly();
	migration.patchPokemon();
	if (!migration.patchMapWarps()) return false;
	migration.patchEvents();
	migration.patchScenes();
	migration.initializeWeatherAndPalettes();
	migration.patchOptions();
	migration.prepareContinue();
	migration.patchBattleTower();
	saved_text::repairDefaultNames(save11, migration.symbols);
	saved_text::repairV7Stars(save11, migration.symbols);
	migration.finish();
	js_info << "Migrated to v3.3.0. Exit the Pokemon Center upstairs before interacting with anything." << std::endl;
	return true;
}

} // namespace patchVersion10to11Namespace
