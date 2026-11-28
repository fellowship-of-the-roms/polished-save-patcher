#include "patching/FixVersion9PGOBattleEvent.h"
#include "patching/CenterWarpV9V10.h"
#include "core/EventFlagRange.h"
#include "patching/PatchVersion8to9.h"
#include "patching/SavedText.h"
#include "core/CommonPatchFunctions.h"
#include "core/SymbolDatabase.h"
#include "core/Logging.h"
#include "core/SymbolDatabaseContents.h"

namespace patchVersion8to9Namespace {

namespace {

constexpr unsigned RETIRED_LANDMARK_FLAG_BYTES = 19;

/// State for one v8 to v9 conversion.
struct Migration {
	SaveBinary& source;
	SaveBinary& target;
	const SymbolDatabase sym8{version8_sym_data, version8_sym_len};
	const SymbolDatabase sym9{version9_sym_data, version9_sym_len};
	SaveBinary::Iterator it8{source, 0};
	SaveBinary::Iterator it9{target, 0};
	SourceDest sd{it8, it9, sym8, sym9};

	bool validate() const { return validateUpstairsSave(source, sym8); }
	void clearClockPadding();
	void patchKeyItems();
	void patchPlayerData();
	void patchMapAndPokemon();
	void patchRegisteredItems();
	void clearRetiredPlayerData();
	void prepareContinue();
	void finish();
};

/// Clear the retired clock and time-of-day palette bytes.
void Migration::clearClockPadding() {
	// clear unused bytes after wRTC, [wRTC + 4, wRTC + 8)
	js_info << "Clearing 4 unused bytes after wRTC" << std::endl;
	clearDataBlock(sd, sym9.getPlayerDataAddress("wRTC") + 4, 4);

	// clear unused bytes after wTimeOfDayPal, [wTimeOfDayPal + 1, wTimeOfDayPal + 5)
	js_info << "Clearing 4 unused bytes after wTimeOfDayPal" << std::endl;
	clearDataBlock(sd, sym8.getPlayerDataAddress("wTimeOfDayPal") + 1, 4);
}

/// Translate key item IDs into the expanded v9 pocket.
void Migration::patchKeyItems() {
	// Clear v9 wKeyItems space
	js_info << "Clearing v9 wKeyItems space..." << std::endl;
	clearDataBlock(sd, sym9.getPlayerDataAddress("wKeyItems"), sym9.getPlayerDataAddress("wKeyItemsEnd") - sym9.getPlayerDataAddress("wKeyItems"));

	// Copy v8 wKeyItems to v9 wKeyItems
	js_info << "Copying v8 wKeyItems to v9 wKeyItems..." << std::endl;
	copyDataBlock(sd, sym8.getPlayerDataAddress("wKeyItems"), sym9.getPlayerDataAddress("wKeyItems"), sym8.getPlayerDataAddress("wKeyItemsEnd") - sym8.getPlayerDataAddress("wKeyItems"));

	js_info << "Patching wKeyItems..." << std::endl;
	it8.seek(sym8.getPlayerDataAddress("wKeyItems"));
	it9.seek(sym9.getPlayerDataAddress("wKeyItems"));
	for (int i = 0; i < NUM_KEY_ITEMS_V9; i++) {
		uint8_t key_item_v8 = it8.getByte();
		if (key_item_v8 == 0x00) {
			break;
		}
		uint8_t key_item_v9 = mapV8KeyItemToV9(key_item_v8);
		if (key_item_v9 == 0xFF) {
			js_error << "Key Item " << std::hex << key_item_v9 << " not found in version 9 key item list." << std::endl;
		}
		else if (key_item_v8 != key_item_v9) {
			it9.setByte(key_item_v9);
			js_info << "Key Item " << std::hex << static_cast<int>(key_item_v8) << " converted to " << std::hex << static_cast<int>(key_item_v9) << std::endl;
		}
		it8.next();
		it9.next();
	}
}

/// Relocate inventory, scenes, event flags and the phone list in player data.
void Migration::patchPlayerData() {
	// Copy from [wNumItems, wMooMooBerries - 1)
	js_info << "Copying [wNumItems, wMooMooBerries - 1)" << std::endl;
	copyDataBlock(sd, sym8.getPlayerDataAddress("wNumItems"), sym9.getPlayerDataAddress("wNumItems"), sym8.getPlayerDataAddress("wMooMooBerries") - 1 - sym8.getPlayerDataAddress("wNumItems"));

	// Copy from [wMooMooBerries, wEcruteakHouseSceneID]
	js_info << "Copying [wMooMooBerries, wEcruteakHouseSceneID]" << std::endl;
	copyDataBlock(sd, sym8.getPlayerDataAddress("wMooMooBerries"), sym9.getPlayerDataAddress("wMooMooBerries"), sym8.getPlayerDataAddress("wEcruteakHouseSceneID") + 1 - sym8.getPlayerDataAddress("wMooMooBerries"));

	// Clear wRocketHideoutB4FSceneID
	js_info << "Clearing wRocketHideoutB4FSceneID" << std::endl;
	it9.setByte(sym9.getPlayerDataAddress("wRocketHideoutB4FSceneID"), 0x00);

	// Copy from [wElmsLabSceneID, wEventFlags)
	js_info << "Copying [wElmsLabSceneID, wEventFlags)" << std::endl;
	copyDataBlock(sd, sym8.getPlayerDataAddress("wElmsLabSceneID"), sym9.getPlayerDataAddress("wElmsLabSceneID"), sym8.getPlayerDataAddress("wEventFlags") - sym8.getPlayerDataAddress("wElmsLabSceneID"));

	remapEventFlags(sd, NUM_EVENTS, sym9.getPlayerDataAddress("wCurBox") - sym9.getPlayerDataAddress("wEventFlags"), mapV8EventFlagToV9);

	// Copy from [wCurBox, wEmotePal]
	js_info << "Copying [wCurBox, wEmotePal]" << std::endl;
	copyDataBlock(sd, sym8.getPlayerDataAddress("wCurBox"), sym9.getPlayerDataAddress("wCurBox"), sym8.getPlayerDataAddress("wEmotePal") + 1 - sym8.getPlayerDataAddress("wCurBox"));

	// Clear (64 unused bytes + 5 candy bytes) after wEmotePal
	js_info << "Clearing (64 unused bytes + 5 candy bytes) after wEmotePal" << std::endl;
	clearDataBlock(sd, sym9.getPlayerDataAddress("wEmotePal") + 1, 69);

	// Copy from [wWingAmounts, wHiddenGrottoContents)
	js_info << "Copying [wWingAmounts, wHiddenGrottoContents)" << std::endl;
	copyDataBlock(sd, sym8.getPlayerDataAddress("wWingAmounts"), sym9.getPlayerDataAddress("wWingAmounts"), sym8.getPlayerDataAddress("wHiddenGrottoContents") - sym8.getPlayerDataAddress("wWingAmounts"));

	// Clear 19 unused bytes before wHiddenGrottoContents
	js_info << "Clearing 19 unused bytes before wHiddenGrottoContents" << std::endl;
	clearDataBlock(sd, sym9.getPlayerDataAddress("wHiddenGrottoContents") - RETIRED_LANDMARK_FLAG_BYTES, RETIRED_LANDMARK_FLAG_BYTES);

	// copy [wHiddenGrottoContents, wPhoneListEnd)
	js_info << "Copying [wHiddenGrottoContents, wPhoneListEnd)" << std::endl;
	copyDataBlock(sd, sym8.getPlayerDataAddress("wHiddenGrottoContents"), sym9.getPlayerDataAddress("wHiddenGrottoContents"), sym8.getPlayerDataAddress("wPhoneListEnd") - sym8.getPlayerDataAddress("wHiddenGrottoContents"));

	// set wPhoneListEnd to 0
	js_info << "Set wPhoneListEnd to 0" << std::endl;
	it9.setByte(sym9.getPlayerDataAddress("wPhoneListEnd"), 0);

	// Copy from [wParkBallsRemaining, wPlayerDataEnd)
	js_info << "Copying [wParkBallsRemaining, wPlayerDataEnd)" << std::endl;
	copyDataBlock(sd, sym8.getPlayerDataAddress("wParkBallsRemaining"), sym9.getPlayerDataAddress("wParkBallsRemaining"), sym8.getPlayerDataAddress("wPlayerDataEnd") - sym8.getPlayerDataAddress("wParkBallsRemaining"));
}

/// Move the saved map, party, Pokédex and Day Care blocks into the v9 layout.
void Migration::patchMapAndPokemon() {
	// Copy [wCurMapData, wCurMapDataEnd)
	js_info << "Copying [wCurMapData, wCurMapDataEnd)" << std::endl;
	copyDataBlock(sd, sym8.getMapDataAddress("wCurMapData"), sym9.getMapDataAddress("wCurMapData"), sym8.getMapDataAddress("wCurMapDataEnd") - sym8.getMapDataAddress("wCurMapData"));

	// Copy [wPokemonData, wPartyCount]
	js_info << "Copying [wPokemonData, wPartyCount]" << std::endl;
	copyDataBlock(sd, sym8.getPokemonDataAddress("wPokemonData"), sym9.getPokemonDataAddress("wPokemonData"), sym8.getPokemonDataAddress("wPartyCount") + 1 - sym8.getPokemonDataAddress("wPokemonData"));

	// Clear 7 unused bytes after wPartyCount
	js_info << "Clearing 7 unused bytes after wPartyCount" << std::endl;
	clearDataBlock(sd, sym9.getPokemonDataAddress("wPartyCount") + 1, 7);

	// Clear [wPokedexCaught, wUnlockedUnowns)
	js_info << "Clearing [wPokedexCaught, wUnlockedUnowns)" << std::endl;
	clearDataBlock(sd, sym9.getPokemonDataAddress("wPokedexCaught"), sym9.getPokemonDataAddress("wUnlockedUnowns") - sym9.getPokemonDataAddress("wPokedexCaught"));

	// Copy [wPartyMons, wEndPokedexCaught)
	js_info << "Copying [wPartyMons, wEndPokedexCaught)" << std::endl;
	copyDataBlock(sd, sym8.getPokemonDataAddress("wPartyMons"), sym9.getPokemonDataAddress("wPartyMons"), sym8.getPokemonDataAddress("wEndPokedexCaught") - sym8.getPokemonDataAddress("wPartyMons"));

	// Copy [wPokedexSeen, wEndPokedexSeen)
	js_info << "Copying [wPokedexSeen, wEndPokedexSeen)" << std::endl;
	copyDataBlock(sd, sym8.getPokemonDataAddress("wPokedexSeen"), sym9.getPokemonDataAddress("wPokedexSeen"), sym8.getPokemonDataAddress("wEndPokedexSeen") - sym8.getPokemonDataAddress("wPokedexSeen"));

	// Copy wUnlockedUnowns
	js_info << "Copying wUnlockedUnowns" << std::endl;
	it9.setByte(sym9.getPokemonDataAddress("wUnlockedUnowns"), it8.getByte(sym8.getPokemonDataAddress("wUnlockedUnowns")));

	// Clear 2 unused bytes after wUnlockedUnowns
	js_info << "Clearing 2 unused bytes after wUnlockedUnowns" << std::endl;
	clearDataBlock(sd, sym9.getPokemonDataAddress("wUnlockedUnowns") + 1, 2);

	// Copy [wDayCareMan, wBestMagikarpLengthMm)
	js_info << "Copying [wDayCareMan, wBestMagikarpLengthMm)" << std::endl;
	copyDataBlock(sd, sym8.getPokemonDataAddress("wDayCareMan"), sym9.getPokemonDataAddress("wDayCareMan"), sym8.getPokemonDataAddress("wBestMagikarpLengthMm") - sym8.getPokemonDataAddress("wDayCareMan"));

	// Clear 4 unused bytes before wBestMagikarpLengthMm
	js_info << "Clearing 4 unused bytes before wBestMagikarpLengthMm" << std::endl;
	clearDataBlock(sd, sym9.getPokemonDataAddress("wBestMagikarpLengthMm") - 4, 4);

	// Copy [wBestMagikarpLengthMm, wPokemonDataEnd)
	js_info << "Copying [wBestMagikarpLengthMm, wPokemonDataEnd)" << std::endl;
	copyDataBlock(sd, sym8.getPokemonDataAddress("wBestMagikarpLengthMm"), sym9.getPokemonDataAddress("wBestMagikarpLengthMm"), sym8.getPokemonDataAddress("wPokemonDataEnd") - sym8.getPokemonDataAddress("wBestMagikarpLengthMm"));
}

/// Preserve the four Select-menu shortcuts using the same key-item IDs as the v9 pocket.
void Migration::patchRegisteredItems() {
	const auto oldSlots = sym8.getPokemonDataAddress("wRegisteredItems");
	const auto newSlots = sym9.getPokemonDataAddress("wRegisteredItems");
	for (unsigned slot = 0; slot < REGISTERED_ITEM_SLOTS; ++slot) {
		const auto item = source.getByte(oldSlots + slot);
		const auto mapped = mapV8KeyItemToV9(item);
		target.setByte(newSlots + slot, mapped == 0xff ? 0 : mapped);
	}
}

/// Clear the old Nuzlocke landmark flags after the overlapping source fields have been copied.
void Migration::clearRetiredPlayerData() {
	const auto oldFlags = sym8.getPlayerDataAddress("wHiddenGrottoContents") - RETIRED_LANDMARK_FLAG_BYTES;
	clearDataBlock(sd, oldFlags, RETIRED_LANDMARK_FLAG_BYTES);
}

/// Reset the leader events and cached scripts and repair the upstairs return warp.
void Migration::prepareContinue() {
	fixVersion9PGOBattleEventNamespace::clearLeaderEvents(it9, sym9.getPlayerDataAddress("wEventFlags"));

	clearCachedSceneScripts(it9, sym9);

	repairCenterWarpV9V10(it9, sym9);
}

/// Store the source snapshot in the backup and sign the v9 save.
void Migration::finish() {
	finishWithSourceBackup(sd, target, 9);
}

} // namespace

bool patchVersion8to9(SaveBinary& save8, SaveBinary& save9) {
	save9 = save8;
	Migration migration{save8, save9};
	if (!migration.validate()) return false;

	migration.clearClockPadding();
	migration.patchKeyItems();
	migration.patchPlayerData();
	migration.patchMapAndPokemon();
	migration.patchRegisteredItems();
	migration.clearRetiredPlayerData();
	migration.prepareContinue();
	saved_text::repairV7TrendyPhrase(save9, migration.sym9);
	saved_text::repairV7Stars(save9, migration.sym9);
	migration.finish();
	js_info << "Successfully patched to 3.1.0 save version 9!" << std::endl;
	return true;
}

	/// Map a v8 event ID to v9, returning INVALID_EVENT_FLAG for an unassigned ID.
	uint16_t mapV8EventFlagToV9(uint16_t v8) {
		static constexpr EventFlagRange ranges[] = {
			{0, 126, 0}, // EVENT_TEMPORARY_UNTIL_MAP_RELOAD_1 through GOT_MASTER_BALL_FROM_ELM
			{129, 264, 129}, // EVENT_GOT_AIR_BALLOON_FROM_ROUTE_31_LEADER through CRYS_IN_NAVEL_ROCK
			{266, 476, 266}, // EVENT_BUGGING_KURT_TOO_MUCH through JACK_ASKED_FOR_PHONE_NUMBER
			{478, 478, 478}, // EVENT_BEVERLY_ASKED_FOR_PHONE_NUMBER
			{480, 480, 480}, // EVENT_HUEY_ASKED_FOR_PHONE_NUMBER
			{482, 759, 482}, // EVENT_GOT_PROTEIN_FROM_HUEY through BEAT_BUG_CATCHER_OSCAR
			{761, 828, 761}, // EVENT_BEAT_BUG_CATCHER_DAVID through BEAT_FISHER_GIDEON
			{830, 959, 830}, // EVENT_BEAT_FISHER_HALL through BEAT_POKEMANIAC_AIDAN
			{961, 1399, 961}, // EVENT_BEAT_COSPLAYER_CLARA through BEAT_VETERANF_JONET
			{1401, 1440, 1401}, // EVENT_BEAT_VETERANF_LITVYAK through BEAT_PIERS_AGAIN
			{1443, 2013, 1443}, // EVENT_BEAT_VICTOR through LUCKY_ISLAND_CIVILIANS
			{2017, 2046, 2017}, // EVENT_MURKY_SWAMP_CHERYL through NOISY_FOREST_PIKABLU
			{2050, 2201, 2050}, // EVENT_KURTS_HOUSE_GRANDDAUGHTER_1 through MAGNET_TUNNEL_TM_GYRO_BALL
			{2203, 2237, 2203}, // EVENT_GOT_CLEAR_AMULET_IN_AZALEA through VIOLET_CEMETERY_CARETAKER
		};
		return mapEventFlag(ranges, v8);
	}

	/// Map a v8 key item to its v9 ID. An unknown ID returns 0xff.
	uint8_t mapV8KeyItemToV9(uint8_t v8) {
		static const std::unordered_map<uint8_t, uint8_t> indexMap = {
			{0x01, 0x01},  // BICYCLE
			{0x02, 0x02},  // OLD_ROD
			{0x03, 0x03},  // GOOD_ROD
			{0x04, 0x04},  // SUPER_ROD
			{0x05, 0x05},  // ITEMFINDER
			{0x06, 0x06},  // COIN_CASE
			{0x07, 0x07},  // APRICORN_BOX
			{0x08, 0x08},  // WING_CASE
			{0x09, 0x0a},  // TYPE_CHART
			{0x0a, 0x0b},  // GBC_SOUNDS
			{0x0b, 0x0c},  // BLUE_CARD
			{0x0c, 0x0d},  // SQUIRTBOTTLE
			{0x0d, 0x0e},  // SILPHSCOPE2
			{0x0e, 0x0f},  // MYSTERY_EGG
			{0x0f, 0x10},  // SECRETPOTION
			{0x10, 0x11},  // GO_GOGGLES
			{0x11, 0x12},  // RED_SCALE
			{0x12, 0x13},  // CARD_KEY
			{0x13, 0x14},  // BASEMENT_KEY
			{0x14, 0x15},  // LOST_ITEM
			{0x15, 0x16},  // MACHINE_PART
			{0x16, 0x17},  // RAINBOW_WING
			{0x17, 0x18},  // SILVER_WING
			{0x18, 0x19},  // CLEAR_BELL
			{0x19, 0x1a},  // GS_BALL
			{0x1a, 0x1b},  // S_S_TICKET
			{0x1b, 0x1c},  // PASS
			{0x1c, 0x1d},  // ORANGETICKET
			{0x1d, 0x1e},  // MYSTICTICKET
			{0x1e, 0x1f},  // OLD_SEA_MAP
			{0x1f, 0x21},  // HARSH_LURE
			{0x20, 0x22},  // POTENT_LURE
			{0x21, 0x23},  // MALIGN_LURE
			{0x22, 0x24},  // SHINY_CHARM
			{0x23, 0x25},  // OVAL_CHARM
			{0x24, 0x26},  // CATCH_CHARM
		};

		const auto found = indexMap.find(v8);
		return found != indexMap.end() ? found->second : 0xFF;
	}

}
