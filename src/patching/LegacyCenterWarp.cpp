#include "patching/LegacyCenterWarp.h"
#include "core/CommonPatchFunctions.h"

namespace {
struct MapId {
	uint8_t group, number;
};

struct ReturnWarp {
	MapId map;
	uint8_t warp;
};

constexpr unsigned PLAIN_BADGE_BIT = 2;
constexpr ReturnWarp GOLDENROD_POKECOM_CENTER_1F{{11, 24}, 4};
constexpr ReturnWarp PLAYERS_HOUSE_1F{{24, 6}, 3};

constexpr MapId validCenters[] = {
	{  1,  1 }, // OLIVINE_POKECENTER_1F
	{  2,  3 }, // MAHOGANY_POKECENTER_1F
	{  4,  3 }, // ECRUTEAK_POKECENTER_1F
	{  5,  6 }, // BLACKTHORN_POKECENTER_1F
	{  6,  1 }, // CINNABAR_POKECENTER_1F
	{  7,  4 }, // CERULEAN_POKECENTER_1F
	{  7,  8 }, // ROUTE_10_POKECENTER_1F
	{  8,  1 }, // AZALEA_POKECENTER_1F
	{ 10,  8 }, // VIOLET_POKECENTER_1F
	{ 10, 11 }, // ROUTE_32_POKECENTER_1F
	{ 11, 24 }, // GOLDENROD_POKECOM_CENTER_1F
	{ 12,  5 }, // VERMILION_POKECENTER_1F
	{ 14,  3 }, // ROUTE_3_POKECENTER_1F
	{ 14,  8 }, // PEWTER_POKECENTER_1F
	{ 16,  3 }, // INDIGO_PLATEAU_POKECENTER_1F
	{ 17, 12 }, // FUCHSIA_POKECENTER_1F
	{ 18,  6 }, // LAVENDER_POKECENTER_1F
	{ 19,  3 }, // SILVER_CAVE_POKECENTER_1F
	{ 21, 20 }, // CELADON_POKECENTER_1F
	{ 22,  5 }, // CIANWOOD_POKECENTER_1F
	{ 23, 11 }, // VIRIDIAN_POKECENTER_1F
	{ 25,  4 }, // SAFFRON_POKECENTER_1F
	{ 26,  6 }, // CHERRYGROVE_POKECENTER_1F
	{ 31,  8 }, // SHAMOUTI_POKECENTER_1F
	{ 36,  5 }, // SNOWTOP_POKECENTER_1F
};
} // namespace

bool repairLegacyCenterWarp(SaveBinary::Iterator& save, const SymbolDatabase& symbols) {
	const auto group = symbols.getMapDataAddress("wBackupMapGroup");
	const auto number = symbols.getMapDataAddress("wBackupMapNumber");
	const MapId previous{save.getByte(group), save.getByte(number)};
	for (const auto& center : validCenters) {
		if (previous.group == center.group && previous.number == center.number) {
			js_info << "Player's previous map is a valid PKMN Center warp ID. No need to fix the warp ID." << std::endl;
			return false;
		}
	}

	js_warning << "Player's previous map is not a valid PKMN Center Warp ID! We will reset it to one." << std::endl;
	const bool hasBadge = isFlagBitSet(save, symbols.getPlayerDataAddress("wJohtoBadges"), PLAIN_BADGE_BIT);
	const auto& destination = hasBadge ? GOLDENROD_POKECOM_CENTER_1F : PLAYERS_HOUSE_1F;
	js_warning << (hasBadge ? "Player has the PLAINBADGE, the stairs will now take you to Goldenrod PKMN Center."
		: "Player does not have the PLAINBADGE, the stairs will now warp you to your house.") << std::endl;
	save.setByte(symbols.getMapDataAddress("wBackupWarpNumber"), destination.warp);
	save.setByte(group, destination.map.group);
	save.setByte(number, destination.map.number);
	return true;
}
