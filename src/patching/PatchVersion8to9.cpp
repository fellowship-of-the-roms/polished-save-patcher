#include "patching/FixVersion9PGOBattleEvent.h"
#include "patching/CenterWarpV8To10.h"
#include "core/EventFlagRange.h"
#include "patching/PatchVersion8to9.h"
#include "patching/SavedSprites.h"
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
	void patchKeyItems();
	void patchPlayerData();
	void patchEvents();
	void patchMapAndPokemon();
	void prepareContinue();
	bool finish();
};

/// Translate key item IDs into the expanded v9 pocket.
void Migration::patchKeyItems() {
	// Reserve the final byte for the terminator, even when the pocket is full.
	const auto end = sym8.getPlayerDataAddress("wKeyItemsEnd");
	auto dest = sym9.getPlayerDataAddress("wKeyItems");
	clearDataBlock(sd, dest, sym9.getPlayerDataAddress("wKeyItemsEnd") - dest);
	for (auto pos = sym8.getPlayerDataAddress("wKeyItems"); pos + 1 < end; ++pos) {
		const auto item = source.getByte(pos);
		if (!item) break;
		const auto mapped = mapV8KeyItemToV9(item);
		if (mapped == 0xff) {
			js_warning << "Skipping invalid key item " << static_cast<int>(item) << "." << std::endl;
			continue;
		}
		target.setByte(dest++, mapped);
	}
}

/// Relocate inventory, scenes and the phone list in player data.
void Migration::patchPlayerData() {
	// The padding after the eight available NPC trades was removed.
	sd.copyPlayer("wNumItems", "wTradeFlags", 1);
	repairAlphabeticalDexMode(it9, sym9);

	sd.copyPlayer("wMooMooBerries", "wEcruteakHouseSceneID", 1);

	// Clear wRocketHideoutB4FSceneID
	js_info << "Clearing wRocketHideoutB4FSceneID" << std::endl;
	it9.setByte(sym9.getPlayerDataAddress("wRocketHideoutB4FSceneID"), 0x00);

	sd.copyPlayer("wElmsLabSceneID", "wEventFlags");
	sd.copyPlayer("wCurBox", "wEmotePal", 1);

	// Clear the padding and new candy counts, stopping before the saved wings.
	const auto padding = sym9.getPlayerDataAddress("wEmotePal") + 1;
	clearDataBlock(sd, padding, sym9.getPlayerDataAddress("wWingAmounts") - padding);

	sd.copyPlayer("wWingAmounts", "wHiddenGrottoContents");

	// Clear 19 unused bytes before wHiddenGrottoContents
	js_info << "Clearing 19 unused bytes before wHiddenGrottoContents" << std::endl;
	clearDataBlock(sd, sym9.getPlayerDataAddress("wHiddenGrottoContents") - RETIRED_LANDMARK_FLAG_BYTES, RETIRED_LANDMARK_FLAG_BYTES);

	sd.copyPlayer("wHiddenGrottoContents", "wPhoneListEnd");
	sd.copyPlayer("wParkBallsRemaining", "wPlayerDataEnd");
}

/// Move the saved map, party, Pokédex and Day Care blocks into the v9 layout.
void Migration::patchMapAndPokemon() {
	sd.copyMap("wCurMapData", "wCurMapDataEnd");
	sd.copyPokemon("wPokemonData", "wPartyCount", 1);

	// Clear [wPokedexCaught, wUnlockedUnowns)
	js_info << "Clearing [wPokedexCaught, wUnlockedUnowns)" << std::endl;
	clearDataBlock(sd, sym9.getPokemonDataAddress("wPokedexCaught"), sym9.getPokemonDataAddress("wUnlockedUnowns") - sym9.getPokemonDataAddress("wPokedexCaught"));

	sd.copyPokemon("wPartyMons", "wEndPokedexCaught");
	sd.copyPokemon("wPokedexSeen", "wEndPokedexSeen");

	// Copy wUnlockedUnowns
	js_info << "Copying wUnlockedUnowns" << std::endl;
	it9.setByte(sym9.getPokemonDataAddress("wUnlockedUnowns"), it8.getByte(sym8.getPokemonDataAddress("wUnlockedUnowns")));

	sd.copyPokemon("wDayCareMan", "wBestMagikarpLengthMm");
	sd.copyPokemon("wBestMagikarpLengthMm", "wPokemonDataEnd");
}

/// Reset cached scripts and repair the upstairs return warp.
void Migration::prepareContinue() {
	clearCachedSceneScripts(it9, sym9);

	repairCenterWarpV8To10(it9, sym9);
}

/// Mirror the converted game data and sign the v9 save.
bool Migration::finish() {
	clearPaddingV8V9(sd);
	return sym8.valid() && GameDataBlocks(sym9).finish(target, 9);
}

/// Copy only assigned event ranges before applying version-specific changes.
void Migration::patchEvents() {
	static constexpr EventFlagRange ranges[] = {
		{0, 126}, // EVENT_TEMPORARY_UNTIL_MAP_RELOAD_1 through GOT_MASTER_BALL_FROM_ELM
		{129, 264}, // EVENT_GOT_AIR_BALLOON_FROM_ROUTE_31_LEADER through CRYS_IN_NAVEL_ROCK
		{266, 476}, // EVENT_BUGGING_KURT_TOO_MUCH through JACK_ASKED_FOR_PHONE_NUMBER
		{478, 478}, // EVENT_BEVERLY_ASKED_FOR_PHONE_NUMBER
		{480, 480}, // EVENT_HUEY_ASKED_FOR_PHONE_NUMBER
		{482, 759}, // EVENT_GOT_PROTEIN_FROM_HUEY through BEAT_BUG_CATCHER_OSCAR
		{761, 828}, // EVENT_BEAT_BUG_CATCHER_DAVID through BEAT_FISHER_GIDEON
		{830, 959}, // EVENT_BEAT_FISHER_HALL through BEAT_POKEMANIAC_AIDAN
		{961, 1399}, // EVENT_BEAT_COSPLAYER_CLARA through BEAT_VETERANF_JONET
		{1401, 1440}, // EVENT_BEAT_VETERANF_LITVYAK through BEAT_PIERS_AGAIN
		{1443, 2013}, // EVENT_BEAT_VICTOR through LUCKY_ISLAND_CIVILIANS
		{2017, 2046}, // EVENT_MURKY_SWAMP_CHERYL through NOISY_FOREST_PIKABLU
		{2050, 2201}, // EVENT_KURTS_HOUSE_GRANDDAUGHTER_1 through MAGNET_TUNNEL_TM_GYRO_BALL
		{2203, 2237}, // EVENT_GOT_CLEAR_AMULET_IN_AZALEA through VIOLET_CEMETERY_CARETAKER
	};
	remapEventFlags<ranges>(sd, BILL_V8_V9);
	fixVersion9PGOBattleEventNamespace::clearLeaderEvents(it9, sym9.getPlayerDataAddress("wEventFlags"));
}

} // namespace

bool patchVersion8to9(SaveBinary& save8, SaveBinary& save9) {
	save9 = save8;
	Migration migration{save8, save9};
	if (!migration.validate()) return false;

	migration.patchKeyItems();
	migration.patchPlayerData();
	migration.patchEvents();
	migration.patchMapAndPokemon();
	migrateRegisteredItems(migration.sd, mapV8KeyItemToV9);
	migration.prepareContinue();
	saved_text::repairV7TrendyPhrase(save9, migration.sym9);
	saved_text::repairV7Stars(save9, migration.sym9);
	migrateVariableSprites(save9, migration.sym9, 8);
	if (!migration.finish()) return false;
	js_info << "Successfully patched to 3.1.0 save version 9!" << std::endl;
	return true;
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
