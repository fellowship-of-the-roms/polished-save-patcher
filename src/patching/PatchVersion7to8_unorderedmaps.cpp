#include "core/EventFlagRange.h"
#include "patching/PatchVersion7to8.h"

namespace patchVersion7to8Namespace {

// converts a version 7 key item to a version 8 key item
uint8_t mapV7KeyItemToV8(uint8_t v7) {
	static const std::unordered_map<uint8_t, uint8_t> indexMap = {
		{0x00, 0x01},  // BICYCLE
		{0x01, 0x02},  // OLD_ROD
		{0x02, 0x03},  // GOOD_ROD
		{0x03, 0x04},  // SUPER_ROD
		{0x04, 0x06},  // COIN_CASE
		{0x05, 0x05},  // ITEMFINDER
		{0x06, 0x0E},  // MYSTERY_EGG
		{0x07, 0x0C},  // SQUIRTBOTTLE
		{0x08, 0x0F},  // SECRETPOTION
		{0x09, 0x11},  // RED_SCALE
		{0x0A, 0x12},  // CARD_KEY
		{0x0B, 0x13},  // BASEMENT_KEY
		{0x0C, 0x1A},  // S_S_TICKET
		{0x0D, 0x1B},  // PASS
		{0x0E, 0x15},  // MACHINE_PART
		{0x0F, 0x14},  // LOST_ITEM
		{0x10, 0x16},  // RAINBOW_WING
		{0x11, 0x17},  // SILVER_WING
		{0x12, 0x18},  // CLEAR_BELL
		{0x13, 0x19},  // GS_BALL
		{0x14, 0x0B},  // BLUE_CARD
		{0x15, 0x1C},  // ORANGETICKET
		{0x16, 0x1D},  // MYSTICTICKET
		{0x17, 0x1E},  // OLD_SEA_MAP
		{0x18, 0x22},  // SHINY_CHARM
		{0x19, 0x23},  // OVAL_CHARM
		{0x1A, 0x24},  // CATCH_CHARM
		{0x1B, 0x0D},  // SILPHSCOPE2
		{0x1C, 0x07},  // APRICORN_BOX
		{0x1D, 0x09},  // TYPE_CHART
	};

	// return the corresponding version 8 key item or 0xFF if not found
	const auto found = indexMap.find(v7);
	return found != indexMap.end() ? found->second : 0xFF;
}

// converts a version 7 item to a version 8 item
uint8_t mapV7ItemToV8(uint8_t v7) {
	static const std::unordered_map<uint8_t, uint8_t> indexMap = {
		{0x00, 0x00},  // NO_ITEM
		{0x01, 0x01},  // POKE_BALL
		{0x02, 0x02},  // GREAT_BALL
		{0x03, 0x03},  // ULTRA_BALL
		{0x04, 0x04},  // MASTER_BALL
		{0x05, 0x05},  // SAFARI_BALL
		{0x06, 0x06},  // LEVEL_BALL
		{0x07, 0x07},  // LURE_BALL
		{0x08, 0x08},  // MOON_BALL
		{0x09, 0x09},  // FRIEND_BALL
		{0x0a, 0x0a},  // FAST_BALL
		{0x0b, 0x0b},  // HEAVY_BALL
		{0x0c, 0x0c},  // LOVE_BALL
		{0x0d, 0x6d},  // ABILITYPATCH
		{0x0e, 0x0d},  // REPEAT_BALL
		{0x0f, 0x0e},  // TIMER_BALL
		{0x10, 0x0f},  // NEST_BALL
		{0x11, 0x10},  // NET_BALL
		{0x12, 0x11},  // DIVE_BALL
		{0x13, 0x12},  // LUXURY_BALL
		{0x14, 0x13},  // HEAL_BALL
		{0x15, 0x14},  // QUICK_BALL
		{0x16, 0x15},  // DUSK_BALL
		{0x17, 0x16},  // DREAM_BALL
		{0x18, 0x17},  // PREMIER_BALL
		{0x19, 0x18},  // CHERISH_BALL
		{0x1a, 0x19},  // POTION
		{0x1b, 0x1a},  // SUPER_POTION
		{0x1c, 0x1b},  // HYPER_POTION
		{0x1d, 0x1c},  // MAX_POTION
		{0x1e, 0x1d},  // ANTIDOTE
		{0x1f, 0x1e},  // BURN_HEAL
		{0x20, 0x1f},  // PARALYZEHEAL
		{0x21, 0x20},  // AWAKENING
		{0x22, 0x21},  // ICE_HEAL
		{0x23, 0x22},  // FULL_HEAL
		{0x24, 0x23},  // FULL_RESTORE
		{0x25, 0x24},  // REVIVE
		{0x26, 0x25},  // MAX_REVIVE
		{0x27, 0x26},  // ETHER
		{0x28, 0x27},  // MAX_ETHER
		{0x29, 0x28},  // ELIXIR
		{0x2a, 0x29},  // MAX_ELIXIR
		{0x2b, 0x2a},  // HP_UP
		{0x2c, 0x2b},  // PROTEIN
		{0x2d, 0x2c},  // IRON
		{0x2e, 0x2d},  // CARBOS
		{0x2f, 0x2e},  // CALCIUM
		{0x30, 0x2f},  // ZINC
		{0x31, 0x30},  // RARE_CANDY
		{0x32, 0x31},  // PP_UP
		{0x33, 0x32},  // PP_MAX
		{0x34, 0x33},  // FRESH_WATER
		{0x35, 0x34},  // SODA_POP
		{0x36, 0x35},  // LEMONADE
		{0x37, 0x36},  // MOOMOO_MILK
		{0x38, 0x37},  // RAGECANDYBAR
		{0x39, 0x38},  // PEWTERCRUNCH
		{0x3a, 0x3d},  // SACRED_ASH
		{0x3b, 0x39},  // ENERGYPOWDER
		{0x3c, 0x3a},  // ENERGY_ROOT
		{0x3d, 0x3b},  // HEAL_POWDER
		{0x3e, 0x3c},  // REVIVAL_HERB
		{0x3f, 0x64},  // X_ATTACK
		{0x40, 0x65},  // X_DEFEND
		{0x41, 0x66},  // X_SPEED
		{0x42, 0x67},  // X_SP_ATK
		{0x43, 0x68},  // X_SP_DEF
		{0x44, 0x69},  // X_ACCURACY
		{0x45, 0x6a},  // DIRE_HIT
		{0x46, 0x6b},  // GUARD_SPEC
		{0x47, 0x5d},  // REPEL
		{0x48, 0x5e},  // SUPER_REPEL
		{0x49, 0x5f},  // MAX_REPEL
		{0x4a, 0x60},  // ESCAPE_ROPE
		{0x4b, 0x61},  // POKE_DOLL
		{0x4c, 0x6c},  // ABILITY_CAP
		{0x4d, 0x6e},  // LEAF_STONE
		{0x4e, 0x6f},  // FIRE_STONE
		{0x4f, 0x70},  // WATER_STONE
		{0x50, 0x71},  // THUNDERSTONE
		{0x51, 0x73},  // MOON_STONE
		{0x52, 0x74},  // SUN_STONE
		{0x53, 0x75},  // DUSK_STONE
		{0x54, 0xde},  // DAWN_STONE -> OVAL_STONE
		{0x55, 0x76},  // SHINY_STONE
		{0x56, 0x72},  // ICE_STONE
		{0x57, 0x77},  // EVERSTONE
		{0x58, 0x78},  // EXP_SHARE
		{0x59, 0x3e},  // CHERI_BERRY
		{0x5a, 0x3f},  // CHESTO_BERRY
		{0x5b, 0x40},  // PECHA_BERRY
		{0x5c, 0x41},  // RAWST_BERRY
		{0x5d, 0x42},  // ASPEAR_BERRY
		{0x5e, 0x43},  // LEPPA_BERRY
		{0x5f, 0x44},  // ORAN_BERRY
		{0x60, 0x45},  // PERSIM_BERRY
		{0x61, 0x46},  // LUM_BERRY
		{0x62, 0x47},  // SITRUS_BERRY
		{0x63, 0x48},  // FIGY_BERRY
		{0x64, 0x49},  // POMEG_BERRY
		{0x65, 0x4a},  // KELPSY_BERRY
		{0x66, 0x4b},  // QUALOT_BERRY
		{0x67, 0x4c},  // HONDEW_BERRY
		{0x68, 0x4d},  // GREPA_BERRY
		{0x69, 0x4e},  // TAMATO_BERRY
		{0x6a, 0x4f},  // LIECHI_BERRY
		{0x6b, 0x50},  // GANLON_BERRY
		{0x6c, 0x51},  // SALAC_BERRY
		{0x6d, 0x52},  // PETAYA_BERRY
		{0x6e, 0x53},  // APICOT_BERRY
		{0x6f, 0x54},  // LANSAT_BERRY
		{0x70, 0x55},  // STARF_BERRY
		{0x71, 0x56},  // ENIGMA_BERRY
		{0x72, 0x57},  // CUSTAP_BERRY
		{0x73, 0x58},  // JABOCA_BERRY
		{0x74, 0x59},  // ROWAP_BERRY
		{0x75, 0x5a},  // KEE_BERRY
		{0x76, 0x5b},  // MARANGABERRY
		{0x77, 0x5c},  // BERRY_JUICE
		{0x78, 0x79},  // SILK_SCARF
		{0x79, 0x7a},  // BLACK_BELT
		{0x7a, 0x7b},  // SHARP_BEAK
		{0x7b, 0x7c},  // POISON_BARB
		{0x7c, 0x7d},  // SOFT_SAND
		{0x7d, 0x7e},  // HARD_STONE
		{0x7e, 0x7f},  // SILVERPOWDER
		{0x7f, 0x80},  // SPELL_TAG
		{0x80, 0x81},  // METAL_COAT
		{0x81, 0x82},  // CHARCOAL
		{0x82, 0x83},  // MYSTIC_WATER
		{0x83, 0x84},  // MIRACLE_SEED
		{0x84, 0x85},  // MAGNET
		{0x85, 0x86},  // TWISTEDSPOON
		{0x86, 0x87},  // NEVERMELTICE
		{0x87, 0x88},  // DRAGON_FANG
		{0x88, 0x89},  // BLACKGLASSES
		{0x89, 0x8a},  // PINK_BOW
		{0x8a, 0x8c},  // BRIGHTPOWDER
		{0x8b, 0xbf},  // SCOPE_LENS
		{0x8c, 0x8d},  // QUICK_CLAW
		{0x8d, 0x8e},  // KINGS_ROCK
		{0x8e, 0x92},  // FOCUS_BAND
		{0x8f, 0x94},  // LEFTOVERS
		{0x90, 0x93},  // LUCKY_EGG
		{0x91, 0x8f},  // AMULET_COIN
		{0x92, 0x90},  // CLEANSE_TAG
		{0x93, 0x91},  // SMOKE_BALL
		{0x94, 0x8b},  // BERSERK_GENE
		{0x95, 0xb8},  // LIGHT_BALL
		{0x96, 0xb9},  // STICK -> LEEK
		{0x97, 0xba},  // THICK_CLUB
		{0x98, 0xbb},  // LUCKY_PUNCH
		{0x99, 0xbc},  // METAL_POWDER
		{0x9a, 0xbd},  // QUICK_POWDER
		{0x9b, 0xbe},  // ARMOR_SUIT
		{0x9c, 0xa6},  // AIR_BALLOON
		{0x9d, 0xab},  // ASSAULT_VEST
		{0x9e, 0xa3},  // BIG_ROOT
		{0x9f, 0xa8},  // BINDING_BAND
		{0xa0, 0xa0},  // DESTINY_KNOT
		{0xa1, 0xa4},  // EVIOLITE
		{0xa2, 0x99},  // EXPERT_BELT
		{0xa3, 0x9c},  // FOCUS_SASH
		{0xa4, 0xa1},  // GRIP_CLAW
		{0xa5, 0x9b},  // LIFE_ORB
		{0xa6, 0x9a},  // LIGHT_CLAY
		{0xa7, 0x9d},  // METRONOME_I
		{0xa8, 0x97},  // MUSCLE_BAND
		{0xa9, 0xad},  // PROTECT_PADS
		{0xaa, 0xa5},  // ROCKY_HELMET
		{0xab, 0xac},  // SAFE_GOGGLES
		{0xac, 0xa2},  // SHED_SHELL
		{0xad, 0x96},  // SHELL_BELL
		{0xae, 0x95},  // SOOTHE_BELL
		{0xaf, 0xaa},  // WEAK_POLICY
		{0xb0, 0xc0},  // WIDE_LENS
		{0xb1, 0x98},  // WISE_GLASSES
		{0xb2, 0xc1},  // ZOOM_LENS
		{0xb3, 0xa9},  // EJECT_BUTTON
		{0xb4, 0x9f},  // LAGGING_TAIL
		{0xb5, 0x9e},  // IRON_BALL
		{0xb6, 0xe0},  // RING_TARGET -> LINKING_CORD
		{0xb7, 0xa7},  // RED_CARD
		{0xb8, 0xb3},  // ABSORB_BULB -> CLEAR_AMULET
		{0xb9, 0xb4},  // CELL_BATTERY -> MIRROR_HERB
		{0xba, 0xb5},  // LUMINOUSMOSS -> PUNCHINGLOVE
		{0xbb, 0xb6},  // SNOWBALL -> COVERT_CLOAK
		{0xbc, 0xaf},  // EJECT_PACK
		{0xbd, 0xb2},  // ROOM_SERVICE
		{0xbe, 0xb1},  // BLUNDRPOLICY
		{0xbf, 0xae},  // THROAT_SPRAY
		{0xc0, 0xb0},  // HEAVY_BOOTS
		{0xc1, 0xb7},  // UTILUMBRELLA -> LOADED_DICE
		{0xc2, 0xc2},  // MENTAL_HERB
		{0xc3, 0xc3},  // POWER_HERB
		{0xc4, 0xc4},  // WHITE_HERB
		{0xc5, 0xc5},  // DAMP_ROCK
		{0xc6, 0xc6},  // HEAT_ROCK
		{0xc7, 0xc7},  // SMOOTH_ROCK
		{0xc8, 0xc8},  // ICY_ROCK
		{0xc9, 0xc9},  // CHOICE_BAND
		{0xca, 0xca},  // CHOICE_SCARF
		{0xcb, 0xcb},  // CHOICE_SPECS
		{0xcc, 0xcc},  // FLAME_ORB
		{0xcd, 0xcd},  // TOXIC_ORB
		{0xce, 0xce},  // BLACK_SLUDGE
		{0xcf, 0xcf},  // MACHO_BRACE
		{0xd0, 0xd0},  // POWER_WEIGHT
		{0xd1, 0xd1},  // POWER_BRACER
		{0xd2, 0xd2},  // POWER_BELT
		{0xd3, 0xd3},  // POWER_LENS
		{0xd4, 0xd4},  // POWER_BAND
		{0xd5, 0xd5},  // POWER_ANKLET
		{0xd6, 0xd6},  // DRAGON_SCALE
		{0xd7, 0xd7},  // UP_GRADE
		{0xd8, 0xd8},  // DUBIOUS_DISC
		{0xd9, 0xd9},  // PROTECTOR
		{0xda, 0xda},  // ELECTIRIZER
		{0xdb, 0xdb},  // MAGMARIZER
		{0xdc, 0xdc},  // RAZOR_FANG
		{0xdd, 0xdd},  // RAZOR_CLAW
		{0xde, 0xdf},  // ODD_SOUVENIR
		{0xdf, 0xe5},  // NUGGET
		{0xe0, 0xe6},  // BIG_NUGGET
		{0xe1, 0xe7},  // TINYMUSHROOM
		{0xe2, 0xe8},  // BIG_MUSHROOM
		{0xe3, 0xe9},  // BALMMUSHROOM
		{0xe4, 0xea},  // PEARL
		{0xe5, 0xeb},  // BIG_PEARL
		{0xe6, 0xec},  // PEARL_STRING
		{0xe7, 0xed},  // STARDUST
		{0xe8, 0xee},  // STAR_PIECE
		{0xe9, 0xef},  // BRICK_PIECE
		{0xea, 0xf0},  // RARE_BONE
		{0xeb, 0xe1},  // SILVER_LEAF
		{0xec, 0xe2},  // GOLD_LEAF
		{0xed, 0xf1},  // SLOWPOKETAIL
		{0xee, 0xe4},  // BOTTLE_CAP
		{0xef, 0xf2},  // HELIX_FOSSIL
		{0xf0, 0xf3},  // DOME_FOSSIL
		{0xf1, 0xf4},  // OLD_AMBER
		{0xf2, 0x62},  // MULCH
		{0xf3, 0x63},  // SWEET_HONEY
		{0xf4, 0xe3},  // MINT_LEAF
		{0xf5, 0xf5},  // FLOWER_MAIL
		{0xf6, 0xf6},  // SURF_MAIL
		{0xf7, 0xf7},  // LITEBLUEMAIL
		{0xf8, 0xf8},  // PORTRAITMAIL
		{0xf9, 0xf9},  // LOVELY_MAIL
		{0xfa, 0xfa},  // EON_MAIL
		{0xfb, 0xfb},  // MORPH_MAIL
		{0xfc, 0xfc},  // BLUESKY_MAIL
		{0xfd, 0xfd},  // MUSIC_MAIL
		{0xfe, 0xfe},  // MIRAGE_MAIL

	};

	// return the corresponding version 8 item or 0xFF if not found
	const auto found = indexMap.find(v7);
	return found != indexMap.end() ? found->second : 0xFF;
}

/// Map a v7 event ID to v8, returning INVALID_EVENT_FLAG for an unassigned ID.
uint16_t mapV7EventFlagToV8(uint16_t v7) {
	static constexpr EventFlagRange ranges[] = {
		{0, 75, 0}, // EVENT_TEMPORARY_UNTIL_MAP_RELOAD_1 through MANIA_TOOK_SHUCKIE_OR_LET_YOU_KEEP_HIM
		{76, 76, 2100}, // EVENT_GOT_HEAT_ROCK_FROM_RADIO_TOWER => EVENT_ICE_PATH_1F_HEAT_ROCK
		{77, 89, 77}, // EVENT_GOT_PINK_BOW_FROM_MARY through SHOWED_TOGEPI_TO_ELM
		{91, 126, 91}, // EVENT_GOT_EVIOLITE_IN_GOLDENROD through GOT_MASTER_BALL_FROM_ELM
		{129, 170, 129}, // EVENT_GOT_AIR_BALLOON_FROM_ROUTE_31_LEADER through UNION_CAVE_B1F_SOUTH_HIDDEN_FULL_RESTORE
		{171, 205, 174}, // EVENT_ILEX_FOREST_HIDDEN_ETHER through ROUTE_32_HIDDEN_SUPER_POTION_1
		{206, 207, 212}, // EVENT_ROUTE_32_COAST_HIDDEN_HYPER_POTION through ROUTE_32_COAST_HIDDEN_LEVEL_BALL
		{208, 209, 215}, // EVENT_ROUTE_34_HIDDEN_RARE_CANDY through ROUTE_34_HIDDEN_SUPER_POTION
		{210, 218, 218}, // EVENT_ROUTE_35_COAST_HIDDEN_STAR_PIECE => EVENT_ROUTE_35_COAST_SOUTH_HIDDEN_STAR_PIECE through NEW_BARK_TOWN_HIDDEN_POTION
		{219, 222, 228}, // EVENT_VIOLET_CITY_HIDDEN_POKE_BALL through ECRUTEAK_CITY_HIDDEN_HYPER_POTION
		{223, 232, 235}, // EVENT_OLIVINE_CITY_HIDDEN_RARE_CANDY through CLIFF_CAVE_HIDDEN_ULTRA_BALL
		{234, 251, 246}, // EVENT_ROUTE_47_HIDDEN_PEARL through SAW_FIRST_HIDDEN_GROTTO
		{254, 260, 266}, // EVENT_BUGGING_KURT_TOO_MUCH through ANSWERED_DRAGON_MASTER_QUIZ_WRONG
		{262, 270, 274}, // EVENT_GOT_EXP_SHARE_FROM_PROF_OAKS_AIDE through GOT_LURE_BALL_FROM_FRENCHMAN
		{272, 281, 284}, // EVENT_GOT_NET_BALL_FROM_GOLDENROD through LEARNED_ABOUT_MACHINE_PART
		{283, 303, 295}, // EVENT_MET_MANAGER_AT_POWER_PLANT through GOT_TM63_WATER_PULSE
		{304, 304, 315}, // EVENT_GOT_TM43_WILD_CHARGE => EVENT_GOT_TM57_WILD_CHARGE
		{305, 399, 317}, // EVENT_GOT_TM19_GIGA_DRAIN through ROUTE_21_HIDDEN_STARDUST_2
		{401, 464, 413}, // EVENT_FOUND_BERSERK_GENE_IN_CERULEAN_CITY through JACK_ASKED_FOR_PHONE_NUMBER
		{466, 466, 478}, // EVENT_BEVERLY_ASKED_FOR_PHONE_NUMBER
		{468, 468, 480}, // EVENT_HUEY_ASKED_FOR_PHONE_NUMBER
		{470, 525, 482}, // EVENT_GOT_PROTEIN_FROM_HUEY through DECO_POSTER_3
		{526, 635, 539}, // EVENT_DECO_SNES through TRADED_RED_SCALE
		{637, 656, 650}, // EVENT_MET_BILLS_GRANDPA through LISTENED_TO_INITIAL_RADIO
		{657, 744, 672}, // EVENT_WALL_OPENED_IN_HO_OH_CHAMBER through BEAT_BUG_CATCHER_OSCAR
		{746, 813, 761}, // EVENT_BEAT_BUG_CATCHER_DAVID through BEAT_FISHER_GIDEON
		{815, 944, 830}, // EVENT_BEAT_FISHER_HALL through BEAT_POKEMANIAC_AIDAN
		{946, 1384, 961}, // EVENT_BEAT_COSPLAYER_CLARA through BEAT_VETERANF_SYLVIE => EVENT_BEAT_VETERANF_JONET
		{1386, 1419, 1401}, // EVENT_BEAT_VETERANF_LITVYAK through BEAT_MAYLENE
		{1422, 1423, 1437}, // EVENT_BEAT_VALERIE through BEAT_KUKUI
		{1424, 1471, 1443}, // EVENT_BEAT_VICTOR through OLIVINE_LIGHTHOUSE_5F_TM_ENERGY_BALL
		{1473, 1626, 1492}, // EVENT_OLIVINE_LIGHTHOUSE_ROOF_SILVER_LEAF => EVENT_ROUTE_41_SILVER_LEAF through RADIO_TOWER_PETREL
		{1627, 1879, 1647}, // EVENT_OLIVINE_LIGHTHOUSE_JASMINE through CINNABAR_VOLCANO_1F_ESCAPE_ROPE
		{1880, 1880, 1901}, // EVENT_CINNABAR_VOLCANO_B1F_NUGGET
		{1881, 1881, 1900}, // EVENT_CINNABAR_VOLCANO_B1F_FIRE_STONE
		{1882, 2079, 1902}, // EVENT_CINNABAR_VOLCANO_B2F_FLAME_ORB through ROUTE_44_MAX_REPEL
		{2081, 2094, 2101}, // EVENT_DRAGONS_DEN_B1F_CALCIUM through MOUNT_MORTAR_B1F_PP_UP
		{2096, 2103, 2116}, // EVENT_DARK_CAVE_VIOLET_ENTRANCE_DIRE_HIT through REMATCH_GYM_LEADER_6
		{2106, 2113, 2126}, // EVENT_DO_RUINS_OF_ALPH_CLIMAX through INTRODUCED_FLANNERY
		{2115, 2176, 2135}, // EVENT_INTRODUCED_KUKUI through CHERRYGROVE_BAY_CUT_TREE
		{2177, 2177, 1646}, // EVENT_JUDGE_MACHINE_ENGINEER
		{2178, 2178, 649}, // EVENT_BRED_AN_EGG
		{2179, 2179, 214}, // EVENT_ROUTE_32_COAST_HIDDEN_ELIXIR
		{2180, 2180, 173}, // EVENT_SLOWPOKE_WELL_ENTRANCE_HIDDEN_SUPER_POTION
		{2181, 2182, 670}, // EVENT_BATTLE_TOWER_INTRO through BATTLE_FACTORY_INTRO
		{2183, 2183, 294}, // EVENT_TALKED_TO_MR_HYPER
		{2184, 2184, 538}, // EVENT_DECO_POSTER_4
		{2185, 2185, 227}, // EVENT_CHERRYGROVE_CITY_HIDDEN_NUGGET
		{2186, 2188, 209}, // EVENT_ROUTE_32_HIDDEN_GREAT_BALL_2 through ROUTE_32_HIDDEN_GOLD_LEAF
		{2189, 2189, 217}, // EVENT_ROUTE_35_HIDDEN_NUGGET
		{2190, 2191, 171}, // EVENT_UNION_CAVE_B2F_HIDDEN_CALCIUM through UNION_CAVE_B2F_HIDDEN_ULTRA_BALL
		{2192, 2194, 232}, // EVENT_ECRUTEAK_CITY_HIDDEN_RARE_CANDY through ECRUTEAK_CITY_HIDDEN_ETHER
	};
	return mapEventFlag(ranges, v7);
}

// Converts a version 7 landmark to a version 8 landmark
uint8_t mapV7LandmarkToV8(uint8_t v7) {
	static const std::unordered_map<uint8_t, uint8_t> indexMap = {
		{0x00, 0x00},  // SPECIAL_MAP
		{0x01, 0x01},  // NEW_BARK_TOWN
		{0x02, 0x02},  // ROUTE_29
		{0x03, 0x03},  // CHERRYGROVE_CITY
		{0x04, 0x04},  // CHERRYGROVE_BAY
		{0x05, 0x05},  // ROUTE_30
		{0x06, 0x06},  // ROUTE_31
		{0x07, 0x07},  // VIOLET_CITY
		{0x08, 0x08},  // SPROUT_TOWER
		{0x09, 0x09},  // VIOLET_OUTSKIRTS
		{0x0A, 0x0A},  // RUINS_OF_ALPH
		{0x0B, 0x0B},  // ROUTE_32
		{0x0C, 0x0C},  // ROUTE_32_COAST
		{0x0D, 0x0D},  // UNION_CAVE
		{0x0E, 0x0E},  // ROUTE_33
		{0x0F, 0x0F},  // AZALEA_TOWN
		{0x10, 0x10},  // SLOWPOKE_WELL
		{0x11, 0x11},  // ILEX_FOREST
		{0x12, 0x12},  // ROUTE_34
		{0x13, 0x13},  // ROUTE_34_COAST
		{0x14, 0x14},  // STORMY_BEACH
		{0x15, 0x15},  // MURKY_SWAMP
		{0x16, 0x16},  // GOLDENROD_CITY
		{0x17, 0x17},  // RADIO_TOWER
		{0x18, 0x18},  // GOLDENROD_HARBOR
		{0x19, 0x19},  // MAGNET_TUNNEL
		{0x1A, 0x1A},  // ROUTE_35
		{0x1B, 0x1B},  // ROUTE_35_COAST
		{0x1C, 0x1C},  // NATIONAL_PARK
		{0x1D, 0x1D},  // ROUTE_36
		{0x1E, 0x1E},  // ROUTE_37
		{0x1F, 0x1F},  // ECRUTEAK_CITY
		{0x20, 0x20},  // BELLCHIME_TRAIL
		{0x21, 0x21},  // TIN_TOWER
		{0x22, 0x22},  // BURNED_TOWER
		{0x23, 0x23},  // ROUTE_38
		{0x24, 0x24},  // ROUTE_39
		{0x25, 0x27},  // OLIVINE_CITY
		{0x26, 0x28},  // LIGHTHOUSE
		{0x27, 0x29},  // ROUTE_40
		{0x28, 0x2A},  // BATTLE_TOWER
		{0x29, 0x2B},  // WHIRL_ISLANDS
		{0x2A, 0x2C},  // ROUTE_41
		{0x2B, 0x2D},  // CIANWOOD_CITY
		{0x2C, 0x2E},  // CLIFF_EDGE_GATE
		{0x2D, 0x2F},  // ROUTE_47
		{0x2E, 0x30},  // CLIFF_CAVE
		{0x2F, 0x31},  // ROUTE_48
		{0x30, 0x32},  // YELLOW_FOREST
		{0x31, 0x33},  // QUIET_CAVE
		{0x32, 0x34},  // ROUTE_42
		{0x33, 0x35},  // MT_MORTAR
		{0x34, 0x36},  // MAHOGANY_TOWN
		{0x35, 0x37},  // ROUTE_43
		{0x36, 0x38},  // LAKE_OF_RAGE
		{0x37, 0x39},  // ROUTE_44
		{0x38, 0x3A},  // ICE_PATH
		{0x39, 0x3B},  // BLACKTHORN_CITY
		{0x3A, 0x3C},  // DRAGONS_DEN
		{0x3B, 0x3D},  // ROUTE_45
		{0x3C, 0x3E},  // DARK_CAVE
		{0x3D, 0x3F},  // ROUTE_46
		{0x3E, 0x40},  // SILVER_CAVE
		{0x3F, 0x41},  // FAST_SHIP
		{0x40, 0x42},  // SINJOH_RUINS
		{0x41, 0x43},  // MYSTRI_STAGE
		{0x42, 0x44},  // PALLET_TOWN
		{0x43, 0x45},  // ROUTE_1
		{0x44, 0x46},  // VIRIDIAN_CITY
		{0x45, 0x47},  // ROUTE_2
		{0x46, 0x48},  // VIRIDIAN_FOREST
		{0x47, 0x49},  // PEWTER_CITY
		{0x48, 0x4A},  // ROUTE_3
		{0x49, 0x4B},  // MT_MOON
		{0x4A, 0x4C},  // ROUTE_4
		{0x4B, 0x4D},  // CERULEAN_CITY
		{0x4C, 0x4E},  // CERULEAN_CAVE
		{0x4D, 0x4F},  // ROUTE_24
		{0x4E, 0x50},  // ROUTE_25
		{0x4F, 0x51},  // CERULEAN_CAPE
		{0x50, 0x52},  // ROUTE_5
		{0x51, 0x53},  // UNDERGROUND
		{0x52, 0x54},  // ROUTE_6
		{0x53, 0x55},  // VERMILION_CITY
		{0x54, 0x56},  // DIGLETTS_CAVE
		{0x55, 0x57},  // ROUTE_7
		{0x56, 0x58},  // ROUTE_8
		{0x57, 0x59},  // ROUTE_9
		{0x58, 0x5A},  // ROUTE_10
		{0x59, 0x5B},  // ROCK_TUNNEL
		{0x5A, 0x5C},  // POWER_PLANT
		{0x5B, 0x5D},  // DIM_CAVE
		{0x5C, 0x5E},  // LAVENDER_TOWN
		{0x5D, 0x5F},  // LAV_RADIO_TOWER
		{0x5E, 0x60},  // SOUL_HOUSE
		{0x5F, 0x61},  // CELADON_CITY
		{0x60, 0x62},  // CELADON_UNIVERSITY
		{0x62, 0x63},  // SAFFRON_CITY
		{0x63, 0x64},  // ROUTE_11
		{0x64, 0x65},  // ROUTE_12
		{0x65, 0x66},  // ROUTE_13
		{0x66, 0x67},  // ROUTE_14
		{0x67, 0x68},  // ROUTE_15
		{0x68, 0x69},  // LUCKY_ISLAND
		{0x69, 0x6A},  // ROUTE_16
		{0x6A, 0x6B},  // ROUTE_17
		{0x6B, 0x6C},  // ROUTE_18
		{0x6C, 0x6D},  // FUCHSIA_CITY
		{0x6D, 0x6E},  // SAFARI_ZONE
		{0x6E, 0x6F},  // URAGA_CHANNEL
		{0x6F, 0x70},  // SCARY_CAVE
		{0x70, 0x71},  // ROUTE_19
		{0x71, 0x72},  // ROUTE_20
		{0x72, 0x73},  // SEAFOAM_ISLANDS
		{0x73, 0x74},  // CINNABAR_ISLAND
		{0x74, 0x75},  // POKEMON_MANSION
		{0x75, 0x76},  // CINNABAR_VOLCANO
		{0x76, 0x77},  // ROUTE_21
		{0x77, 0x78},  // ROUTE_22
		{0x78, 0x79},  // ROUTE_27
		{0x79, 0x7A},  // TOHJO_FALLS
		{0x7A, 0x7B},  // ROUTE_26
		{0x7B, 0x7C},  // POKEMON_LEAGUE
		{0x7C, 0x7D},  // ROUTE_23
		{0x7D, 0x7E},  // VICTORY_ROAD
		{0x7E, 0x7F},  // INDIGO_PLATEAU
		{0x7F, 0x80},  // ROUTE_28
		{0x80, 0x81},  // CINNABAR_LAB
		{0x81, 0x82},  // SHAMOUTI_ISLAND
		{0x82, 0x83},  // BEAUTIFUL_BEACH
		{0x83, 0x84},  // ROCKY_BEACH
		{0x84, 0x85},  // NOISY_FOREST
		{0x85, 0x86},  // SHRINE_RUINS
		{0x86, 0x87},  // SHAMOUTI_TUNNEL
		{0x87, 0x88},  // WARM_BEACH
		{0x88, 0x89},  // SHAMOUTI_COAST
		{0x89, 0x8A},  // FIRE_ISLAND
		{0x8A, 0x8B},  // ICE_ISLAND
		{0x8B, 0x8C},  // LIGHTNING_ISLAND
		{0x8C, 0x8D},  // ROUTE_49
		{0x8D, 0x8E},  // VALENCIA_ISLAND
		{0x8E, 0x8F},  // NAVEL_ROCK
		{0x8F, 0x90},  // FARAWAY_ISLAND

	};

	// Return the corresponding version 8 landmark or 0xFF if not found
	const auto found = indexMap.find(v7);
	return found != indexMap.end() ? found->second : 0xFF;
}

// Converts a version 7 spawn to a version 8 spawn
uint8_t mapV7SpawnToV8(uint8_t v7) {
	static const std::unordered_map<uint8_t, uint8_t> indexMap = {
		{0x00, 0x00},  // SPAWN_HOME
		{0x01, 0x01},  // SPAWN_PALLET
		{0x02, 0x02},  // SPAWN_VIRIDIAN
		{0x03, 0x03},  // SPAWN_PEWTER
		{0x04, 0x04},  // SPAWN_MT_MOON
		{0x05, 0x05},  // SPAWN_CERULEAN
		{0x06, 0x06},  // SPAWN_CERULEAN_CAPE
		{0x07, 0x07},  // SPAWN_ROCK_TUNNEL
		{0x08, 0x08},  // SPAWN_VERMILION
		{0x09, 0x09},  // SPAWN_LAVENDER
		{0x0A, 0x0A},  // SPAWN_SAFFRON
		{0x0B, 0x0B},  // SPAWN_CELADON
		{0x0C, 0x0C},  // SPAWN_FUCHSIA
		{0x0D, 0x0D},  // SPAWN_CINNABAR
		{0x0E, 0x0E},  // SPAWN_INDIGO
		{0x0F, 0x0F},  // SPAWN_NEW_BARK
		{0x10, 0x10},  // SPAWN_CHERRYGROVE
		{0x11, 0x11},  // SPAWN_VIOLET
		{0x12, 0x12},  // SPAWN_UNION_CAVE
		{0x13, 0x13},  // SPAWN_AZALEA
		{0x14, 0x14},  // SPAWN_CIANWOOD
		{0x15, 0x15},  // SPAWN_GOLDENROD
		{0x16, 0x16},  // SPAWN_OLIVINE
		{0x17, 0x17},  // SPAWN_ECRUTEAK
		{0x18, 0x19},  // SPAWN_MAHOGANY
		{0x19, 0x1A},  // SPAWN_YELLOW_FOREST
		{0x1A, 0x1B},  // SPAWN_LAKE_OF_RAGE
		{0x1B, 0x1C},  // SPAWN_BLACKTHORN
		{0x1C, 0x1D},  // SPAWN_MT_SILVER
		{0x1D, 0x1E},  // SPAWN_FAST_SHIP

	};

	// Return the corresponding version 8 spawn or 0xFF if not found
	const auto found = indexMap.find(v7);
	return found != indexMap.end() ? found->second : 0xFF;
}

// converts a version 7 Pokémon index to a version 8 Pokémon index
uint16_t mapV7PkmnToV8(uint16_t v7) {
	static const std::unordered_map<uint16_t, uint16_t> indexMap = {
		{0x01, 0x01},  // BULBASAUR
		{0x02, 0x02},  // IVYSAUR
		{0x03, 0x03},  // VENUSAUR
		{0x04, 0x04},  // CHARMANDER
		{0x05, 0x05},  // CHARMELEON
		{0x06, 0x06},  // CHARIZARD
		{0x07, 0x07},  // SQUIRTLE
		{0x08, 0x08},  // WARTORTLE
		{0x09, 0x09},  // BLASTOISE
		{0x0A, 0x0A},  // CATERPIE
		{0x0B, 0x0B},  // METAPOD
		{0x0C, 0x0C},  // BUTTERFREE
		{0x0D, 0x0D},  // WEEDLE
		{0x0E, 0x0E},  // KAKUNA
		{0x0F, 0x0F},  // BEEDRILL
		{0x10, 0x10},  // PIDGEY
		{0x11, 0x11},  // PIDGEOTTO
		{0x12, 0x12},  // PIDGEOT
		{0x13, 0x13},  // RATTATA
		{0x14, 0x14},  // RATICATE
		{0x15, 0xB7},  // MARILL
		{0x16, 0xB8},  // AZUMARILL
		{0x17, 0x17},  // EKANS
		{0x18, 0x18},  // ARBOK
		{0x19, 0x19},  // PIKACHU
		{0x1A, 0x1A},  // RAICHU
		{0x1B, 0x1B},  // SANDSHREW
		{0x1C, 0x1C},  // SANDSLASH
		{0x1D, 0x1D},  // NIDORAN_F
		{0x1E, 0x1E},  // NIDORINA
		{0x1F, 0x1F},  // NIDOQUEEN
		{0x20, 0x20},  // NIDORAN_M
		{0x21, 0x21},  // NIDORINO
		{0x22, 0x22},  // NIDOKING
		{0x23, 0x23},  // CLEFAIRY
		{0x24, 0x24},  // CLEFABLE
		{0x25, 0x25},  // VULPIX
		{0x26, 0x26},  // NINETALES
		{0x27, 0x27},  // JIGGLYPUFF
		{0x28, 0x28},  // WIGGLYTUFF
		{0x29, 0x29},  // ZUBAT
		{0x2A, 0x2A},  // GOLBAT
		{0x2B, 0x2B},  // ODDISH
		{0x2C, 0x2C},  // GLOOM
		{0x2D, 0x2D},  // VILEPLUME
		{0x2E, 0x2E},  // PARAS
		{0x2F, 0x2F},  // PARASECT
		{0x30, 0x30},  // VENONAT
		{0x31, 0x31},  // VENOMOTH
		{0x32, 0x32},  // DIGLETT
		{0x33, 0x33},  // DUGTRIO
		{0x34, 0x34},  // MEOWTH
		{0x35, 0x35},  // PERSIAN
		{0x36, 0x36},  // PSYDUCK
		{0x37, 0x37},  // GOLDUCK
		{0x38, 0x38},  // MANKEY
		{0x39, 0x39},  // PRIMEAPE
		{0x3A, 0x3A},  // GROWLITHE
		{0x3B, 0x3B},  // ARCANINE
		{0x3C, 0x3C},  // POLIWAG
		{0x3D, 0x3D},  // POLIWHIRL
		{0x3E, 0x3E},  // POLIWRATH
		{0x3F, 0x3F},  // ABRA
		{0x40, 0x40},  // KADABRA
		{0x41, 0x41},  // ALAKAZAM
		{0x42, 0x42},  // MACHOP
		{0x43, 0x43},  // MACHOKE
		{0x44, 0x44},  // MACHAMP
		{0x45, 0x45},  // BELLSPROUT
		{0x46, 0x46},  // WEEPINBELL
		{0x47, 0x47},  // VICTREEBEL
		{0x48, 0x48},  // TENTACOOL
		{0x49, 0x49},  // TENTACRUEL
		{0x4A, 0x4A},  // GEODUDE
		{0x4B, 0x4B},  // GRAVELER
		{0x4C, 0x4C},  // GOLEM
		{0x4D, 0x4D},  // PONYTA
		{0x4E, 0x4E},  // RAPIDASH
		{0x4F, 0x4F},  // SLOWPOKE
		{0x50, 0x50},  // SLOWBRO
		{0x51, 0x51},  // MAGNEMITE
		{0x52, 0x52},  // MAGNETON
		{0x53, 0x53},  // FARFETCH_D
		{0x54, 0x54},  // DODUO
		{0x55, 0x55},  // DODRIO
		{0x56, 0x56},  // SEEL
		{0x57, 0x57},  // DEWGONG
		{0x58, 0x58},  // GRIMER
		{0x59, 0x59},  // MUK
		{0x5A, 0x5A},  // SHELLDER
		{0x5B, 0x5B},  // CLOYSTER
		{0x5C, 0x5C},  // GASTLY
		{0x5D, 0x5D},  // HAUNTER
		{0x5E, 0x5E},  // GENGAR
		{0x5F, 0x5F},  // ONIX
		{0x60, 0x60},  // DROWZEE
		{0x61, 0x61},  // HYPNO
		{0x62, 0x62},  // KRABBY
		{0x63, 0x63},  // KINGLER
		{0x64, 0x64},  // VOLTORB
		{0x65, 0x65},  // ELECTRODE
		{0x66, 0x66},  // EXEGGCUTE
		{0x67, 0x67},  // EXEGGUTOR
		{0x68, 0x68},  // CUBONE
		{0x69, 0x69},  // MAROWAK
		{0x6A, 0x6A},  // HITMONLEE
		{0x6B, 0x6B},  // HITMONCHAN
		{0x6C, 0x6D},  // KOFFING
		{0x6D, 0x6E},  // WEEZING
		{0x6E, 0x6F},  // RHYHORN
		{0x6F, 0x70},  // RHYDON
		{0x70, 0x71},  // CHANSEY
		{0x71, 0x72},  // TANGELA
		{0x72, 0x73},  // KANGASKHAN
		{0x73, 0x74},  // HORSEA
		{0x74, 0x75},  // SEADRA
		{0x75, 0xAF},  // TOGEPI
		{0x76, 0xB0},  // TOGETIC
		{0x77, 0x10F},  // TOGEKISS
		{0x78, 0x78},  // STARYU
		{0x79, 0x79},  // STARMIE
		{0x7A, 0x7A},  // MR__MIME
		{0x7B, 0x7B},  // SCYTHER
		{0x7C, 0x7C},  // JYNX
		{0x7D, 0x7D},  // ELECTABUZZ
		{0x7E, 0x7E},  // MAGMAR
		{0x7F, 0x7F},  // PINSIR
		{0x80, 0x80},  // TAUROS
		{0x81, 0x81},  // MAGIKARP
		{0x82, 0x82},  // GYARADOS
		{0x83, 0x83},  // LAPRAS
		{0x84, 0x84},  // DITTO
		{0x85, 0x85},  // EEVEE
		{0x86, 0x86},  // VAPOREON
		{0x87, 0x87},  // JOLTEON
		{0x88, 0x88},  // FLAREON
		{0x89, 0x89},  // PORYGON
		{0x8A, 0x8A},  // OMANYTE
		{0x8B, 0x8B},  // OMASTAR
		{0x8C, 0x8C},  // KABUTO
		{0x8D, 0x8D},  // KABUTOPS
		{0x8E, 0x8E},  // AERODACTYL
		{0x8F, 0x8F},  // SNORLAX
		{0x90, 0x90},  // ARTICUNO
		{0x91, 0x91},  // ZAPDOS
		{0x92, 0x92},  // MOLTRES
		{0x93, 0x93},  // DRATINI
		{0x94, 0x94},  // DRAGONAIR
		{0x95, 0x95},  // DRAGONITE
		{0x96, 0x96},  // MEWTWO
		{0x97, 0x97},  // MEW
		{0x98, 0x98},  // CHIKORITA
		{0x99, 0x99},  // BAYLEEF
		{0x9A, 0x9A},  // MEGANIUM
		{0x9B, 0x9B},  // CYNDAQUIL
		{0x9C, 0x9C},  // QUILAVA
		{0x9D, 0x9D},  // TYPHLOSION
		{0x9E, 0x9E},  // TOTODILE
		{0x9F, 0x9F},  // CROCONAW
		{0xA0, 0xA0},  // FERALIGATR
		{0xA1, 0xA1},  // SENTRET
		{0xA2, 0xA2},  // FURRET
		{0xA3, 0xA3},  // HOOTHOOT
		{0xA4, 0xA4},  // NOCTOWL
		{0xA5, 0xA5},  // LEDYBA
		{0xA6, 0xA6},  // LEDIAN
		{0xA7, 0xA7},  // SPINARAK
		{0xA8, 0xA8},  // ARIADOS
		{0xA9, 0xA9},  // CROBAT
		{0xAA, 0xAA},  // CHINCHOU
		{0xAB, 0xAB},  // LANTURN
		{0xAC, 0xAC},  // PICHU
		{0xAD, 0x106},  // MUNCHLAX
		{0xAE, 0x109},  // MAGNEZONE
		{0xAF, 0x10B},  // RHYPERIOR
		{0xB0, 0x10C},  // TANGROWTH
		{0xB1, 0xB1},  // NATU
		{0xB2, 0xB2},  // XATU
		{0xB3, 0xB3},  // MAREEP
		{0xB4, 0xB4},  // FLAAFFY
		{0xB5, 0xB5},  // AMPHAROS
		{0xB6, 0xB6},  // BELLOSSOM
		{0xB7, 0xB9},  // SUDOWOODO
		{0xB8, 0xBA},  // POLITOED
		{0xB9, 0xBF},  // SUNKERN
		{0xBA, 0xC0},  // SUNFLORA
		{0xBB, 0xC1},  // YANMA
		{0xBC, 0x110},  // YANMEGA
		{0xBD, 0xC2},  // WOOPER
		{0xBE, 0xC3},  // QUAGSIRE
		{0xBF, 0xC4},  // ESPEON
		{0xC0, 0xC5},  // UMBREON
		{0xC1, 0xC6},  // MURKROW
		{0xC2, 0x102},  // HONCHKROW
		{0xC3, 0xC7},  // SLOWKING
		{0xC4, 0xC8},  // MISDREAVUS
		{0xC5, 0x101},  // MISMAGIUS
		{0xC6, 0xC9},  // UNOWN
		{0xC7, 0xCA},  // WOBBUFFET
		{0xC8, 0xCB},  // GIRAFARIG
		{0xC9, 0xCC},  // PINECO
		{0xCA, 0xCD},  // FORRETRESS
		{0xCB, 0xCE},  // DUNSPARCE
		{0xCC, 0xCF},  // GLIGAR
		{0xCD, 0x113},  // GLISCOR
		{0xCE, 0xD0},  // STEELIX
		{0xCF, 0xD1},  // SNUBBULL
		{0xD0, 0xD2},  // GRANBULL
		{0xD1, 0xD3},  // QWILFISH
		{0xD2, 0xD4},  // SCIZOR
		{0xD3, 0xD5},  // SHUCKLE
		{0xD4, 0xD6},  // HERACROSS
		{0xD5, 0xD7},  // SNEASEL
		{0xD6, 0x108},  // WEAVILE
		{0xD7, 0xD8},  // TEDDIURSA
		{0xD8, 0xD9},  // URSARING
		{0xD9, 0xDA},  // SLUGMA
		{0xDA, 0xDB},  // MAGCARGO
		{0xDB, 0xDC},  // SWINUB
		{0xDC, 0xDD},  // PILOSWINE
		{0xDD, 0x114},  // MAMOSWINE
		{0xDE, 0xDE},  // CORSOLA
		{0xDF, 0xDF},  // REMORAID
		{0xE0, 0xE0},  // OCTILLERY
		{0xE1, 0xE2},  // MANTINE
		{0xE2, 0xE3},  // SKARMORY
		{0xE3, 0xE4},  // HOUNDOUR
		{0xE4, 0xE5},  // HOUNDOOM
		{0xE5, 0xE6},  // KINGDRA
		{0xE6, 0xE7},  // PHANPY
		{0xE7, 0xE8},  // DONPHAN
		{0xE8, 0xE9},  // PORYGON2
		{0xE9, 0x115},  // PORYGON_Z
		{0xEA, 0xEB},  // SMEARGLE
		{0xEB, 0xEC},  // TYROGUE
		{0xEC, 0xED},  // HITMONTOP
		{0xED, 0xEF},  // ELEKID
		{0xEE, 0x10D},  // ELECTIVIRE
		{0xEF, 0xF0},  // MAGBY
		{0xF0, 0x10E},  // MAGMORTAR
		{0xF1, 0xF1},  // MILTANK
		{0xF2, 0xF2},  // BLISSEY
		{0xF3, 0xF3},  // RAIKOU
		{0xF4, 0xF4},  // ENTEI
		{0xF5, 0xF5},  // SUICUNE
		{0xF6, 0xF6},  // LARVITAR
		{0xF7, 0xF7},  // PUPITAR
		{0xF8, 0xF8},  // TYRANITAR
		{0xF9, 0xF9},  // LUGIA
		{0xFA, 0xFA},  // HO_OH
		{0xFB, 0xFB},  // CELEBI
		{0xFC, 0x111},  // LEAFEON
		{0xFD, 0x112},  // GLACEON
		{0xFE, 0x116},  // SYLVEON
		{0xFF, 0xFF},  // EGG

	};

	// return the corresponding version 8 Pokémon index or INVALID_SPECIES if not found
	const auto found = indexMap.find(v7);
	return found != indexMap.end() ? found->second : INVALID_SPECIES;
}

// converts a version 7 (uint8_t group, uint8_t map) tuple to a version 8 (uint8_t group, uint8_t map) tuple
std::tuple<uint8_t, uint8_t> mapv7toV8(uint8_t v7_group, uint8_t v7_map) {
	static const std::unordered_map<std::tuple<uint8_t, uint8_t>, std::tuple<uint8_t, uint8_t>, TupleHash> mapv7toV8 = {
		{{1, 1}, {1, 1}},  // OLIVINE_POKECENTER_1F
		{{1, 2}, {1, 2}},  // OLIVINE_GYM
		{{1, 3}, {1, 3}},  // OLIVINE_TIMS_HOUSE
		{{1, 4}, {1, 4}},  // OLIVINE_PUNISHMENT_SPEECH_HOUSE
		{{1, 5}, {1, 5}},  // OLIVINE_GOOD_ROD_HOUSE
		{{1, 6}, {1, 6}},  // OLIVINE_CAFE
		{{1, 7}, {1, 7}},  // OLIVINE_MART
		{{1, 8}, {1, 8}},  // ROUTE_38_ECRUTEAK_GATE
		{{1, 9}, {1, 9}},  // ROUTE_39_BARN
		{{1, 10}, {1, 10}},  // ROUTE_39_FARMHOUSE
		{{1, 11}, {1, 11}},  // ROUTE_38
		{{1, 12}, {1, 12}},  // ROUTE_39
		{{1, 13}, {1, 13}},  // OLIVINE_CITY
		{{2, 1}, {2, 1}},  // MAHOGANY_RED_GYARADOS_SPEECH_HOUSE
		{{2, 2}, {2, 2}},  // MAHOGANY_GYM
		{{2, 3}, {2, 3}},  // MAHOGANY_POKECENTER_1F
		{{2, 4}, {2, 4}},  // ROUTE_42_ECRUTEAK_GATE
		{{2, 5}, {2, 5}},  // ROUTE_42
		{{2, 6}, {2, 6}},  // ROUTE_44
		{{2, 7}, {2, 7}},  // MAHOGANY_TOWN
		{{3, 1}, {3, 1}},  // SPROUT_TOWER_1F
		{{3, 2}, {3, 2}},  // SPROUT_TOWER_2F
		{{3, 3}, {3, 3}},  // SPROUT_TOWER_3F
		{{3, 4}, {3, 4}},  // TIN_TOWER_1F
		{{3, 5}, {3, 5}},  // TIN_TOWER_2F
		{{3, 6}, {3, 6}},  // TIN_TOWER_3F
		{{3, 7}, {3, 7}},  // TIN_TOWER_4F
		{{3, 8}, {3, 8}},  // TIN_TOWER_5F
		{{3, 9}, {3, 9}},  // TIN_TOWER_6F
		{{3, 10}, {3, 10}},  // TIN_TOWER_7F
		{{3, 11}, {3, 11}},  // TIN_TOWER_8F
		{{3, 12}, {3, 12}},  // TIN_TOWER_9F
		{{3, 13}, {3, 13}},  // TIN_TOWER_10F
		{{3, 14}, {3, 14}},  // BURNED_TOWER_1F
		{{3, 15}, {3, 15}},  // BURNED_TOWER_B1F
		{{3, 16}, {3, 16}},  // NATIONAL_PARK
		{{3, 17}, {3, 17}},  // NATIONAL_PARK_BUG_CONTEST
		{{3, 18}, {3, 18}},  // ROUTE_35_NATIONAL_PARK_GATE
		{{3, 19}, {3, 19}},  // ROUTE_36_NATIONAL_PARK_GATE
		{{3, 20}, {3, 20}},  // RADIO_TOWER_1F
		{{3, 21}, {3, 21}},  // RADIO_TOWER_2F
		{{3, 22}, {3, 22}},  // RADIO_TOWER_3F
		{{3, 23}, {3, 23}},  // RADIO_TOWER_4F
		{{3, 24}, {3, 24}},  // RADIO_TOWER_5F
		{{3, 25}, {3, 25}},  // UNION_CAVE_1F
		{{3, 26}, {3, 26}},  // UNION_CAVE_B1F_NORTH
		{{3, 27}, {3, 27}},  // UNION_CAVE_B1F_SOUTH
		{{3, 28}, {3, 28}},  // UNION_CAVE_B2F
		{{3, 29}, {3, 29}},  // SLOWPOKE_WELL_ENTRANCE
		{{3, 30}, {3, 30}},  // SLOWPOKE_WELL_B1F
		{{3, 31}, {3, 31}},  // SLOWPOKE_WELL_B2F
		{{3, 32}, {3, 32}},  // OLIVINE_LIGHTHOUSE_1F
		{{3, 33}, {3, 33}},  // OLIVINE_LIGHTHOUSE_2F
		{{3, 34}, {3, 34}},  // OLIVINE_LIGHTHOUSE_3F
		{{3, 35}, {3, 35}},  // OLIVINE_LIGHTHOUSE_4F
		{{3, 36}, {3, 36}},  // OLIVINE_LIGHTHOUSE_5F
		{{3, 37}, {3, 37}},  // OLIVINE_LIGHTHOUSE_6F
		{{3, 39}, {3, 38}},  // MAHOGANY_MART_1F
		{{3, 40}, {3, 39}},  // TEAM_ROCKET_BASE_B1F
		{{3, 41}, {3, 40}},  // TEAM_ROCKET_BASE_B2F
		{{3, 42}, {3, 41}},  // TEAM_ROCKET_BASE_B3F
		{{3, 43}, {3, 42}},  // ILEX_FOREST
		{{3, 44}, {3, 43}},  // WAREHOUSE_ENTRANCE
		{{3, 45}, {3, 44}},  // UNDERGROUND_PATH_SWITCH_ROOM_ENTRANCES
		{{3, 46}, {3, 45}},  // GOLDENROD_DEPT_STORE_B1F
		{{3, 47}, {3, 46}},  // UNDERGROUND_WAREHOUSE
		{{3, 48}, {3, 47}},  // MOUNT_MORTAR_1F_OUTSIDE
		{{3, 49}, {3, 48}},  // MOUNT_MORTAR_1F_INSIDE
		{{3, 50}, {3, 49}},  // MOUNT_MORTAR_2F_INSIDE
		{{3, 51}, {3, 50}},  // MOUNT_MORTAR_B1F
		{{3, 52}, {3, 51}},  // ICE_PATH_1F
		{{3, 53}, {3, 52}},  // ICE_PATH_B1F
		{{3, 54}, {3, 53}},  // ICE_PATH_B2F_MAHOGANY_SIDE
		{{3, 55}, {3, 54}},  // ICE_PATH_B2F_BLACKTHORN_SIDE
		{{3, 56}, {3, 55}},  // ICE_PATH_B3F
		{{3, 57}, {3, 56}},  // WHIRL_ISLAND_NW
		{{3, 58}, {3, 57}},  // WHIRL_ISLAND_NE
		{{3, 59}, {3, 58}},  // WHIRL_ISLAND_SW
		{{3, 60}, {3, 59}},  // WHIRL_ISLAND_CAVE
		{{3, 61}, {3, 60}},  // WHIRL_ISLAND_SE
		{{3, 62}, {3, 61}},  // WHIRL_ISLAND_B1F
		{{3, 63}, {3, 62}},  // WHIRL_ISLAND_B2F
		{{3, 64}, {3, 63}},  // WHIRL_ISLAND_LUGIA_CHAMBER
		{{3, 65}, {3, 64}},  // SILVER_CAVE_ROOM_1
		{{3, 66}, {3, 65}},  // SILVER_CAVE_ROOM_2
		{{3, 67}, {3, 66}},  // SILVER_CAVE_ROOM_3
		{{3, 68}, {3, 67}},  // SILVER_CAVE_ITEM_ROOMS
		{{3, 69}, {3, 68}},  // DARK_CAVE_VIOLET_ENTRANCE
		{{3, 70}, {3, 69}},  // DARK_CAVE_BLACKTHORN_ENTRANCE
		{{3, 71}, {3, 70}},  // DRAGONS_DEN_1F
		{{3, 72}, {3, 71}},  // DRAGONS_DEN_B1F
		{{3, 73}, {3, 72}},  // DRAGON_SHRINE
		{{3, 74}, {3, 73}},  // TOHJO_FALLS
		{{3, 75}, {3, 74}},  // GIOVANNIS_CAVE
		{{3, 76}, {3, 75}},  // DIGLETTS_CAVE
		{{3, 77}, {3, 76}},  // MOUNT_MOON_1F
		{{3, 78}, {3, 77}},  // MOUNT_MOON_B1F
		{{3, 79}, {3, 78}},  // MOUNT_MOON_B2F
		{{3, 80}, {3, 79}},  // UNDERGROUND
		{{3, 81}, {3, 80}},  // ROCK_TUNNEL_1F
		{{3, 82}, {3, 81}},  // ROCK_TUNNEL_B1F
		{{3, 83}, {3, 82}},  // ROCK_TUNNEL_2F
		{{3, 84}, {3, 83}},  // VICTORY_ROAD_1F
		{{3, 85}, {3, 84}},  // VICTORY_ROAD_2F
		{{3, 86}, {3, 85}},  // VICTORY_ROAD_3F
		{{4, 1}, {4, 1}},  // ECRUTEAK_HOUSE
		{{4, 2}, {4, 2}},  // WISE_TRIOS_ROOM
		{{4, 3}, {4, 3}},  // ECRUTEAK_POKECENTER_1F
		{{4, 4}, {4, 4}},  // ECRUTEAK_LUGIA_SPEECH_HOUSE
		{{4, 5}, {4, 5}},  // DANCE_THEATRE
		{{4, 6}, {4, 6}},  // ECRUTEAK_MART
		{{4, 7}, {4, 7}},  // ECRUTEAK_GYM
		{{4, 8}, {4, 8}},  // ECRUTEAK_ITEMFINDER_HOUSE
		{{4, 9}, {4, 9}},  // ECRUTEAK_CITY
		{{4, 10}, {4, 11}},  // ROUTE_36
		{{4, 11}, {4, 12}},  // ROUTE_36_RUINS_OF_ALPH_GATE
		{{4, 12}, {4, 13}},  // ROUTE_36_VIOLET_GATE
		{{4, 13}, {4, 14}},  // ROUTE_37
		{{4, 14}, {4, 15}},  // VALERIES_HOUSE
		{{4, 15}, {4, 16}},  // ECRUTEAK_CHERISH_BALL_HOUSE
		{{4, 16}, {4, 17}},  // ECRUTEAK_DESTINY_KNOT_HOUSE
		{{5, 1}, {5, 1}},  // BLACKTHORN_GYM_1F
		{{5, 2}, {5, 2}},  // BLACKTHORN_GYM_2F
		{{5, 3}, {5, 3}},  // BLACKTHORN_DRAGON_SPEECH_HOUSE
		{{5, 4}, {5, 4}},  // BLACKTHORN_EMYS_HOUSE
		{{5, 5}, {5, 5}},  // BLACKTHORN_MART
		{{5, 6}, {5, 6}},  // BLACKTHORN_POKECENTER_1F
		{{5, 7}, {5, 7}},  // MOVE_DELETERS_HOUSE
		{{5, 8}, {5, 8}},  // ROUTE_45
		{{5, 9}, {5, 9}},  // ROUTE_46
		{{5, 10}, {5, 10}},  // BLACKTHORN_CITY
		{{6, 1}, {6, 1}},  // CINNABAR_POKECENTER_1F
		{{6, 2}, {6, 2}},  // SEAFOAM_ISLANDS_1F
		{{6, 3}, {6, 3}},  // SEAFOAM_GYM
		{{6, 4}, {6, 4}},  // SEAFOAM_ISLANDS_B1F
		{{6, 5}, {6, 5}},  // SEAFOAM_ISLANDS_B2F
		{{6, 6}, {6, 6}},  // SEAFOAM_ISLANDS_B3F
		{{6, 7}, {6, 7}},  // SEAFOAM_ISLANDS_B4F
		{{6, 8}, {6, 8}},  // ROUTE_19
		{{6, 9}, {6, 9}},  // ROUTE_20
		{{6, 10}, {6, 10}},  // ROUTE_21
		{{6, 11}, {6, 11}},  // URAGA_CHANNEL_WEST
		{{6, 12}, {6, 12}},  // CINNABAR_ISLAND
		{{6, 13}, {6, 13}},  // CINNABAR_VOLCANO_1F
		{{6, 14}, {6, 14}},  // CINNABAR_VOLCANO_B1F
		{{6, 15}, {6, 15}},  // CINNABAR_VOLCANO_B2F
		{{6, 16}, {6, 16}},  // POKEMON_MANSION_1F
		{{6, 17}, {6, 17}},  // POKEMON_MANSION_B1F
		{{6, 18}, {6, 18}},  // CINNABAR_LAB
		{{6, 19}, {6, 19}},  // SCARY_CAVE_1F
		{{6, 20}, {6, 20}},  // SCARY_CAVE_B1F
		{{6, 21}, {6, 21}},  // SCARY_CAVE_SHIPWRECK
		{{6, 22}, {6, 22}},  // ROUTE_19_BEACH_HOUSE
		{{7, 1}, {7, 1}},  // CERULEAN_GYM_BADGE_SPEECH_HOUSE
		{{7, 2}, {7, 2}},  // CERULEAN_POLICE_STATION
		{{7, 3}, {7, 3}},  // CERULEAN_TRADE_SPEECH_HOUSE
		{{7, 4}, {7, 4}},  // CERULEAN_POKECENTER_1F
		{{7, 5}, {7, 5}},  // CERULEAN_GYM
		{{7, 6}, {7, 6}},  // CERULEAN_MART
		{{7, 7}, {7, 7}},  // ROUTE_10_POKECENTER_1F
		{{7, 8}, {7, 8}},  // POWER_PLANT
		{{7, 9}, {7, 9}},  // BILLS_HOUSE
		{{7, 10}, {7, 10}},  // ROUTE_4
		{{7, 11}, {7, 11}},  // ROUTE_24
		{{7, 12}, {7, 12}},  // ROUTE_25
		{{7, 13}, {7, 13}},  // CERULEAN_CAPE
		{{7, 14}, {7, 14}},  // CERULEAN_CITY
		{{7, 15}, {7, 15}},  // CERULEAN_CAVE_1F
		{{7, 16}, {7, 16}},  // CERULEAN_CAVE_2F
		{{7, 17}, {7, 17}},  // CERULEAN_CAVE_B1F
		{{7, 18}, {7, 18}},  // CERULEAN_BIKE_SHOP
		{{7, 19}, {7, 19}},  // CERULEAN_BERRY_POWDER_HOUSE
		{{7, 20}, {7, 20}},  // CERULEAN_COUPLE_HOUSE
		{{7, 21}, {7, 21}},  // CERULEAN_WATER_SHOW_SPEECH_HOUSE
		{{8, 1}, {8, 1}},  // AZALEA_POKECENTER_1F
		{{8, 2}, {8, 2}},  // CHARCOAL_KILN
		{{8, 3}, {8, 3}},  // AZALEA_MART
		{{8, 4}, {8, 4}},  // KURTS_HOUSE
		{{8, 5}, {8, 5}},  // AZALEA_GYM
		{{8, 6}, {8, 6}},  // ROUTE_33
		{{8, 7}, {8, 7}},  // AZALEA_TOWN
		{{9, 1}, {2, 8}},  // LAKE_OF_RAGE_HIDDEN_POWER_HOUSE
		{{9, 2}, {2, 9}},  // LAKE_OF_RAGE_MAGIKARP_HOUSE
		{{9, 3}, {2, 10}},  // ROUTE_43_MAHOGANY_GATE
		{{9, 4}, {2, 11}},  // ROUTE_43_GATE
		{{9, 5}, {2, 12}},  // ROUTE_43
		{{9, 6}, {2, 13}},  // LAKE_OF_RAGE
		{{10, 1}, {10, 1}},  // ROUTE_32
		{{10, 2}, {10, 2}},  // ROUTE_32_COAST
		{{10, 3}, {10, 3}},  // VIOLET_CITY
		{{10, 4}, {10, 4}},  // VIOLET_MART
		{{10, 5}, {10, 5}},  // VIOLET_GYM
		{{10, 6}, {10, 6}},  // EARLS_POKEMON_ACADEMY
		{{10, 7}, {10, 7}},  // VIOLET_NICKNAME_SPEECH_HOUSE
		{{10, 8}, {10, 8}},  // VIOLET_POKECENTER_1F
		{{10, 9}, {10, 9}},  // VIOLET_ONIX_TRADE_HOUSE
		{{10, 10}, {10, 10}},  // ROUTE_32_RUINS_OF_ALPH_GATE
		{{10, 11}, {10, 11}},  // ROUTE_32_POKECENTER_1F
		{{10, 12}, {10, 12}},  // ROUTE_32_COAST_HOUSE
		{{10, 13}, {10, 13}},  // MAGNET_TUNNEL_EAST
		{{10, 14}, {10, 14}},  // VIOLET_OUTSKIRTS
		{{11, 1}, {11, 1}},  // ROUTE_34
		{{11, 2}, {11, 2}},  // ROUTE_34_COAST
		{{11, 3}, {4, 10}},  // ROUTE_35
		{{11, 4}, {11, 4}},  // STORMY_BEACH
		{{11, 5}, {11, 5}},  // MURKY_SWAMP
		{{11, 6}, {11, 6}},  // GOLDENROD_CITY
		{{11, 7}, {11, 7}},  // GOLDENROD_GYM
		{{11, 8}, {11, 8}},  // GOLDENROD_BIKE_SHOP
		{{11, 9}, {11, 9}},  // GOLDENROD_HAPPINESS_RATER
		{{11, 10}, {11, 10}},  // GOLDENROD_BILLS_HOUSE
		{{11, 11}, {11, 11}},  // GOLDENROD_MAGNET_TRAIN_STATION
		{{11, 12}, {11, 12}},  // GOLDENROD_FLOWER_SHOP
		{{11, 13}, {11, 13}},  // GOLDENROD_PP_SPEECH_HOUSE
		{{11, 14}, {11, 14}},  // GOLDENROD_NAME_RATER
		{{11, 15}, {11, 15}},  // GOLDENROD_DEPT_STORE_1F
		{{11, 16}, {11, 16}},  // GOLDENROD_DEPT_STORE_2F
		{{11, 17}, {11, 17}},  // GOLDENROD_DEPT_STORE_3F
		{{11, 18}, {11, 18}},  // GOLDENROD_DEPT_STORE_4F
		{{11, 19}, {11, 19}},  // GOLDENROD_DEPT_STORE_5F
		{{11, 20}, {11, 20}},  // GOLDENROD_DEPT_STORE_6F
		{{11, 21}, {11, 21}},  // GOLDENROD_DEPT_STORE_ELEVATOR
		{{11, 22}, {11, 22}},  // GOLDENROD_DEPT_STORE_ROOF
		{{11, 23}, {11, 23}},  // GOLDENROD_GAME_CORNER
		{{11, 24}, {11, 24}},  // GOLDENROD_POKECOM_CENTER_1F
		{{11, 25}, {11, 25}},  // GOLDENROD_POKECOM_CENTER_OFFICE
		{{11, 26}, {11, 26}},  // ILEX_FOREST_AZALEA_GATE
		{{11, 27}, {11, 27}},  // ROUTE_34_ILEX_FOREST_GATE
		{{11, 28}, {11, 28}},  // ROUTE_35_GOLDENROD_GATE
		{{11, 29}, {11, 3}},  // DAYCARE
		{{11, 31}, {11, 30}},  // GOLDENROD_NET_BALL_HOUSE
		{{11, 32}, {11, 31}},  // GOLDENROD_BAND_HOUSE
		{{11, 33}, {11, 32}},  // GOLDENROD_MUSEUM_1F
		{{11, 34}, {11, 33}},  // GOLDENROD_MUSEUM_2F
		{{11, 35}, {11, 34}},  // MAGNET_TUNNEL_WEST
		{{11, 36}, {11, 35}},  // MAGNET_TUNNEL_INSIDE
		{{12, 1}, {12, 1}},  // ROUTE_6
		{{12, 2}, {12, 2}},  // ROUTE_11
		{{12, 3}, {12, 3}},  // VERMILION_CITY
		{{12, 4}, {12, 4}},  // VERMILION_HOUSE_FISHING_SPEECH_HOUSE
		{{12, 5}, {12, 5}},  // VERMILION_POKECENTER_1F
		{{12, 6}, {12, 6}},  // POKEMON_FAN_CLUB
		{{12, 7}, {12, 7}},  // VERMILION_MAGNET_TRAIN_SPEECH_HOUSE
		{{12, 8}, {12, 8}},  // VERMILION_MART
		{{12, 9}, {12, 9}},  // VERMILION_HOUSE_DIGLETTS_CAVE_SPEECH_HOUSE
		{{12, 10}, {12, 10}},  // VERMILION_GYM
		{{12, 11}, {12, 11}},  // ROUTE_6_SAFFRON_GATE
		{{12, 12}, {12, 12}},  // ROUTE_6_UNDERGROUND_ENTRANCE
		{{12, 13}, {12, 13}},  // ROUTE_11_GATE
		{{12, 14}, {12, 14}},  // ROUTE_11_GATE_2F
		{{12, 15}, {12, 15}},  // VERMILION_POLLUTION_SPEECH_HOUSE
		{{12, 16}, {12, 16}},  // VERMILION_S_S_ANNE_SPEECH_HOUSE
		{{12, 17}, {12, 17}},  // BATTLE_FACTORY_1F
		{{12, 18}, {12, 18}},  // BATTLE_FACTORY_HALLWAY
		{{12, 19}, {12, 19}},  // BATTLE_FACTORY_BATTLE_ROOM
		{{13, 1}, {13, 1}},  // ROUTE_1
		{{13, 2}, {13, 2}},  // PALLET_TOWN
		{{13, 3}, {13, 3}},  // REDS_HOUSE_1F
		{{13, 4}, {13, 4}},  // REDS_HOUSE_2F
		{{13, 5}, {13, 5}},  // BLUES_HOUSE_1F
		{{13, 6}, {13, 6}},  // BLUES_HOUSE_2F
		{{13, 7}, {13, 7}},  // OAKS_LAB
		{{14, 1}, {14, 1}},  // ROUTE_2_NORTH
		{{14, 2}, {14, 2}},  // ROUTE_3
		{{14, 3}, {14, 3}},  // ROUTE_3_POKECENTER_1F
		{{14, 4}, {14, 4}},  // PEWTER_CITY
		{{14, 5}, {14, 5}},  // PEWTER_NIDORAN_SPEECH_HOUSE
		{{14, 6}, {14, 6}},  // PEWTER_GYM
		{{14, 7}, {14, 7}},  // PEWTER_MART
		{{14, 8}, {14, 8}},  // PEWTER_POKECENTER_1F
		{{14, 9}, {14, 9}},  // PEWTER_SNOOZE_SPEECH_HOUSE
		{{14, 10}, {14, 10}},  // PEWTER_MUSEUM_OF_SCIENCE_1F
		{{14, 11}, {14, 11}},  // PEWTER_MUSEUM_OF_SCIENCE_2F
		{{15, 1}, {15, 1}},  // OLIVINE_PORT
		{{15, 2}, {15, 2}},  // VERMILION_PORT
		{{15, 3}, {15, 3}},  // FAST_SHIP_1F
		{{15, 4}, {15, 4}},  // FAST_SHIP_CABINS_NNW_NNE_NE
		{{15, 5}, {15, 5}},  // FAST_SHIP_CABINS_SW_SSW_NW
		{{15, 6}, {15, 6}},  // FAST_SHIP_CABINS_SE_SSE_CAPTAINS_CABIN
		{{15, 7}, {15, 7}},  // FAST_SHIP_B1F
		{{15, 9}, {15, 8}},  // MOUNT_MOON_SQUARE
		{{15, 10}, {15, 9}},  // MOUNT_MOON_GIFT_SHOP
		{{15, 11}, {15, 10}},  // TIN_TOWER_ROOF
		{{16, 1}, {16, 1}},  // ROUTE_23
		{{16, 2}, {16, 2}},  // INDIGO_PLATEAU
		{{16, 3}, {16, 3}},  // INDIGO_PLATEAU_POKECENTER_1F
		{{16, 4}, {16, 4}},  // WILLS_ROOM
		{{16, 5}, {16, 5}},  // KOGAS_ROOM
		{{16, 6}, {16, 6}},  // BRUNOS_ROOM
		{{16, 7}, {16, 7}},  // KARENS_ROOM
		{{16, 8}, {16, 8}},  // LANCES_ROOM
		{{16, 9}, {16, 9}},  // HALL_OF_FAME
		{{16, 10}, {16, 10}},  // BELLCHIME_TRAIL
		{{17, 1}, {17, 1}},  // ROUTE_12_SOUTH
		{{17, 2}, {17, 2}},  // ROUTE_13_EAST
		{{17, 3}, {17, 3}},  // ROUTE_13_WEST
		{{17, 4}, {17, 4}},  // ROUTE_14
		{{17, 5}, {17, 5}},  // ROUTE_15
		{{17, 6}, {17, 6}},  // ROUTE_18_EAST
		{{17, 7}, {17, 7}},  // FUCHSIA_CITY
		{{17, 8}, {17, 8}},  // FUCHSIA_MART
		{{17, 9}, {17, 9}},  // FUCHSIA_GYM
		{{17, 10}, {17, 10}},  // FUCHSIA_BILL_SPEECH_HOUSE
		{{17, 11}, {17, 11}},  // FUCHSIA_SAFARI_BALL_HOUSE
		{{17, 12}, {17, 12}},  // FUCHSIA_POKECENTER_1F
		{{17, 13}, {17, 13}},  // SAFARI_ZONE_WARDENS_HOME
		{{17, 14}, {17, 14}},  // SAFARI_ZONE_FUCHSIA_GATE
		{{17, 15}, {17, 15}},  // ROUTE_12_GATE
		{{17, 16}, {17, 16}},  // ROUTE_12_GATE_2F
		{{17, 17}, {17, 17}},  // ROUTE_15_FUCHSIA_GATE
		{{17, 18}, {17, 18}},  // ROUTE_15_FUCHSIA_GATE_2F
		{{17, 19}, {17, 19}},  // ROUTE_19_FUCHSIA_GATE
		{{17, 20}, {17, 20}},  // ROUTE_12_SUPER_ROD_HOUSE
		{{17, 21}, {17, 21}},  // LUCKY_ISLAND
		{{18, 1}, {18, 1}},  // ROUTE_8
		{{18, 2}, {18, 2}},  // ROUTE_8_SAFFRON_GATE
		{{18, 3}, {18, 3}},  // ROUTE_10_SOUTH
		{{18, 4}, {18, 4}},  // ROUTE_12_NORTH
		{{18, 5}, {18, 5}},  // LAVENDER_TOWN
		{{18, 6}, {18, 6}},  // LAVENDER_POKECENTER_1F
		{{18, 7}, {18, 7}},  // MR_FUJIS_HOUSE
		{{18, 8}, {18, 8}},  // LAVENDER_TOWN_SPEECH_HOUSE
		{{18, 9}, {18, 9}},  // LAVENDER_NAME_RATER
		{{18, 10}, {18, 10}},  // LAVENDER_MART
		{{18, 11}, {18, 11}},  // SOUL_HOUSE
		{{18, 12}, {18, 12}},  // SOUL_HOUSE_B1F
		{{18, 13}, {18, 13}},  // SOUL_HOUSE_B2F
		{{18, 14}, {18, 14}},  // SOUL_HOUSE_B3F
		{{18, 15}, {18, 15}},  // LAV_RADIO_TOWER_1F
		{{18, 16}, {18, 16}},  // LAV_RADIO_TOWER_2F
		{{18, 17}, {18, 17}},  // LAV_RADIO_TOWER_3F
		{{18, 18}, {18, 18}},  // LAV_RADIO_TOWER_4F
		{{18, 19}, {18, 19}},  // LAV_RADIO_TOWER_5F
		{{18, 20}, {18, 20}},  // HAUNTED_RADIO_TOWER_2F
		{{18, 21}, {18, 21}},  // HAUNTED_RADIO_TOWER_3F
		{{18, 22}, {18, 22}},  // HAUNTED_RADIO_TOWER_4F
		{{18, 23}, {18, 23}},  // HAUNTED_RADIO_TOWER_5F
		{{18, 24}, {18, 24}},  // HAUNTED_RADIO_TOWER_6F
		{{19, 1}, {19, 1}},  // ROUTE_28
		{{19, 2}, {19, 2}},  // SILVER_CAVE_OUTSIDE
		{{19, 3}, {19, 3}},  // SILVER_CAVE_POKECENTER_1F
		{{19, 4}, {19, 4}},  // ROUTE_28_FAMOUS_SPEECH_HOUSE
		{{19, 5}, {19, 5}},  // NAVEL_ROCK_OUTSIDE
		{{19, 6}, {19, 6}},  // NAVEL_ROCK_INSIDE
		{{19, 7}, {19, 7}},  // NAVEL_ROCK_ROOF
		{{19, 8}, {19, 8}},  // FARAWAY_ISLAND
		{{19, 9}, {19, 9}},  // FARAWAY_JUNGLE
		{{19, 10}, {19, 10}},  // SEAGALLOP_FERRY_VERMILION_GATE
		{{19, 11}, {19, 11}},  // SEAGALLOP_FERRY_NAVEL_GATE
		{{19, 12}, {19, 12}},  // SEAGALLOP_FERRY_SHAMOUTI_GATE
		{{20, 1}, {20, 1}},  // POKECENTER_2F
		{{20, 2}, {20, 2}},  // TRADE_CENTER
		{{20, 3}, {20, 3}},  // COLOSSEUM
		{{20, 4}, {20, 4}},  // HIDDEN_TREE_GROTTO
		{{20, 5}, {20, 5}},  // HIDDEN_CAVE_GROTTO
		{{20, 6}, {20, 6}},  // YELLOW_FOREST_GATE
		{{20, 7}, {20, 7}},  // YELLOW_FOREST
		{{20, 8}, {37, 1}},  // ECRUTEAK_SHRINE_OUTSIDE
		{{20, 9}, {37, 2}},  // ECRUTEAK_SHRINE_INSIDE
		{{21, 1}, {21, 1}},  // ROUTE_7
		{{21, 2}, {21, 2}},  // ROUTE_16_NORTHEAST
		{{21, 3}, {21, 3}},  // ROUTE_16_SOUTH
		{{21, 4}, {21, 4}},  // ROUTE_17
		{{21, 5}, {21, 5}},  // ROUTE_18_WEST
		{{21, 6}, {21, 6}},  // URAGA_CHANNEL_EAST
		{{21, 7}, {21, 7}},  // CELADON_CITY
		{{21, 8}, {21, 8}},  // CELADON_DEPT_STORE_1F
		{{21, 9}, {21, 9}},  // CELADON_DEPT_STORE_2F
		{{21, 10}, {21, 10}},  // CELADON_DEPT_STORE_3F
		{{21, 11}, {21, 11}},  // CELADON_DEPT_STORE_4F
		{{21, 12}, {21, 12}},  // CELADON_DEPT_STORE_5F
		{{21, 13}, {21, 13}},  // CELADON_DEPT_STORE_6F
		{{21, 14}, {21, 14}},  // CELADON_DEPT_STORE_ELEVATOR
		{{21, 15}, {21, 15}},  // CELADON_MANSION_1F
		{{21, 16}, {21, 16}},  // CELADON_MANSION_2F
		{{21, 17}, {21, 17}},  // CELADON_MANSION_3F
		{{21, 18}, {21, 18}},  // CELADON_MANSION_ROOF
		{{21, 19}, {21, 19}},  // CELADON_MANSION_ROOF_HOUSE
		{{21, 20}, {21, 20}},  // CELADON_POKECENTER_1F
		{{21, 21}, {21, 21}},  // CELADON_GAME_CORNER
		{{21, 22}, {21, 22}},  // CELADON_GAME_CORNER_PRIZE_ROOM
		{{21, 23}, {21, 23}},  // CELADON_GYM
		{{21, 24}, {21, 24}},  // CELADON_CAFE
		{{21, 25}, {21, 25}},  // CELADON_CHIEF_HOUSE
		{{21, 26}, {21, 26}},  // CELADON_HOTEL_1F
		{{21, 27}, {21, 27}},  // CELADON_HOTEL_2F
		{{21, 28}, {21, 28}},  // CELADON_HOTEL_ROOM_1
		{{21, 29}, {21, 29}},  // CELADON_HOTEL_ROOM_2
		{{21, 30}, {21, 30}},  // CELADON_HOTEL_ROOM_3
		{{21, 31}, {21, 31}},  // CELADON_HOTEL_POOL
		{{21, 32}, {21, 32}},  // EUSINES_HOUSE
		{{21, 33}, {21, 33}},  // PSYCHIC_INVERS_HOUSE
		{{21, 34}, {21, 34}},  // ROUTE_16_FUCHSIA_SPEECH_HOUSE
		{{21, 35}, {21, 35}},  // ROUTE_16_GATE
		{{21, 36}, {21, 36}},  // ROUTE_16_17_GATE
		{{21, 37}, {21, 37}},  // ROUTE_16_17_GATE_2F
		{{21, 38}, {21, 38}},  // ROUTE_7_SAFFRON_GATE
		{{21, 39}, {21, 39}},  // ROUTE_18_GATE
		{{21, 40}, {21, 40}},  // ROUTE_18_GATE_2F
		{{21, 41}, {21, 41}},  // CELADON_HOME_DECOR_STORE_1F
		{{21, 42}, {21, 42}},  // CELADON_HOME_DECOR_STORE_2F
		{{21, 43}, {21, 43}},  // CELADON_HOME_DECOR_STORE_3F
		{{21, 44}, {21, 44}},  // CELADON_HOME_DECOR_STORE_4F
		{{21, 45}, {21, 45}},  // CELADON_UNIVERSITY_1F
		{{21, 46}, {21, 46}},  // CELADON_UNIVERSITY_2F
		{{21, 47}, {21, 47}},  // CELADON_UNIVERSITY_LIBRARY_1F
		{{21, 48}, {21, 48}},  // CELADON_UNIVERSITY_LIBRARY_2F
		{{21, 49}, {21, 49}},  // CELADON_UNIVERSITY_PRINCIPALS_OFFICE
		{{21, 50}, {21, 50}},  // CELADON_UNIVERSITY_WESTWOODS_OFFICE
		{{21, 51}, {21, 51}},  // CELADON_UNIVERSITY_WILLOWS_OFFICE
		{{21, 52}, {21, 53}},  // CELADON_UNIVERSITY_LOUNGE
		{{21, 53}, {21, 54}},  // CELADON_UNIVERSITY_CAFETERIA
		{{21, 54}, {21, 55}},  // CELADON_UNIVERSITY_HYPER_TEST_ROOM
		{{21, 55}, {21, 56}},  // CELADON_UNIVERSITY_POOL
		{{21, 56}, {21, 57}},  // CELADON_UNIVERSITY_CLASSROOM_1
		{{21, 57}, {21, 58}},  // CELADON_UNIVERSITY_CLASSROOM_2
		{{21, 58}, {21, 59}},  // CELADON_UNIVERSITY_CLASSROOM_3
		{{21, 59}, {21, 60}},  // CELADON_UNIVERSITY_CLASSROOM_4
		{{21, 60}, {21, 61}},  // CELADON_OLD_MAN_SPEECH_HOUSE
		{{21, 61}, {21, 62}},  // CELADON_DEVELOPMENT_SPEECH_HOUSE
		{{22, 1}, {9, 8}},  // ROUTE_40
		{{22, 2}, {22, 1}},  // ROUTE_41
		{{22, 3}, {22, 2}},  // CIANWOOD_CITY
		{{22, 4}, {22, 3}},  // MANIAS_HOUSE
		{{22, 5}, {22, 4}},  // CIANWOOD_GYM
		{{22, 6}, {22, 5}},  // CIANWOOD_POKECENTER_1F
		{{22, 7}, {22, 6}},  // CIANWOOD_PHARMACY
		{{22, 8}, {22, 7}},  // CIANWOOD_CITY_PHOTO_STUDIO
		{{22, 9}, {22, 8}},  // CIANWOOD_LUGIA_SPEECH_HOUSE
		{{22, 10}, {22, 9}},  // MOVE_MANIACS_HOUSE
		{{22, 11}, {9, 1}},  // BATTLE_TOWER_1F
		{{22, 12}, {9, 2}},  // BATTLE_TOWER_2F
		{{22, 13}, {9, 3}},  // BATTLE_TOWER_BATTLE_ROOM
		{{22, 14}, {9, 4}},  // BATTLE_TOWER_ELEVATOR
		{{22, 15}, {9, 5}},  // BATTLE_TOWER_HALLWAY
		{{22, 16}, {9, 6}},  // ROUTE_40_BATTLE_TOWER_GATE
		{{22, 17}, {9, 7}},  // BATTLE_TOWER_OUTSIDE
		{{23, 1}, {23, 1}},  // ROUTE_2_SOUTH
		{{23, 2}, {23, 2}},  // ROUTE_22
		{{23, 3}, {23, 3}},  // VIRIDIAN_CITY
		{{23, 4}, {23, 4}},  // VIRIDIAN_GYM
		{{23, 5}, {23, 5}},  // VIRIDIAN_NICKNAME_SPEECH_HOUSE
		{{23, 6}, {23, 6}},  // VIRIDIAN_SCHOOL_HOUSE
		{{23, 7}, {23, 7}},  // TRAINER_HOUSE_1F
		{{23, 8}, {23, 8}},  // TRAINER_HOUSE_B1F
		{{23, 9}, {23, 9}},  // VIRIDIAN_MART
		{{23, 10}, {23, 10}},  // VIRIDIAN_POKECENTER_1F
		{{23, 11}, {23, 11}},  // ROUTE_2_NUGGET_SPEECH_HOUSE
		{{23, 12}, {23, 12}},  // ROUTE_2_GATE
		{{23, 13}, {23, 13}},  // POKEMON_LEAGUE_GATE
		{{23, 14}, {23, 14}},  // VIRIDIAN_FOREST
		{{23, 15}, {23, 15}},  // VIRIDIAN_FOREST_VIRIDIAN_GATE
		{{23, 16}, {23, 16}},  // VIRIDIAN_FOREST_PEWTER_GATE
		{{23, 17}, {23, 17}},  // ROUTE_1_VIRIDIAN_GATE
		{{23, 18}, {23, 18}},  // ROUTE_16_NORTHWEST
		{{23, 19}, {18, 25}},  // ROUTE_16_WEST
		{{24, 1}, {24, 1}},  // ROUTE_26
		{{24, 2}, {24, 2}},  // ROUTE_27
		{{24, 3}, {24, 3}},  // ROUTE_29
		{{24, 4}, {24, 4}},  // NEW_BARK_TOWN
		{{24, 5}, {24, 5}},  // ELMS_LAB
		{{24, 6}, {24, 6}},  // PLAYERS_HOUSE_1F
		{{24, 7}, {24, 7}},  // PLAYERS_HOUSE_2F
		{{24, 8}, {24, 8}},  // PLAYERS_NEIGHBORS_HOUSE
		{{24, 9}, {24, 9}},  // LYRAS_HOUSE_1F
		{{24, 10}, {24, 10}},  // LYRAS_HOUSE_2F
		{{24, 11}, {24, 11}},  // ELMS_HOUSE
		{{24, 12}, {24, 12}},  // ROUTE_26_HEAL_SPEECH_HOUSE
		{{24, 13}, {24, 13}},  // ROUTE_26_DAY_OF_WEEK_SIBLINGS_HOUSE
		{{24, 14}, {24, 14}},  // ROUTE_27_REST_HOUSE
		{{24, 15}, {24, 15}},  // ROUTE_29_46_GATE
		{{25, 1}, {25, 1}},  // FIGHTING_DOJO
		{{25, 2}, {25, 2}},  // SAFFRON_GYM
		{{25, 3}, {25, 3}},  // SAFFRON_MART
		{{25, 4}, {25, 4}},  // SAFFRON_POKECENTER_1F
		{{25, 5}, {25, 5}},  // MR_PSYCHICS_HOUSE
		{{25, 6}, {25, 6}},  // SAFFRON_TRAIN_STATION
		{{25, 7}, {25, 7}},  // SILPH_CO_1F
		{{25, 8}, {25, 8}},  // SILPH_CO_2F
		{{25, 9}, {25, 9}},  // SILPH_CO_3F
		{{25, 10}, {25, 10}},  // COPYCATS_HOUSE_1F
		{{25, 11}, {25, 11}},  // COPYCATS_HOUSE_2F
		{{25, 12}, {25, 12}},  // ROUTE_5
		{{25, 13}, {25, 13}},  // ROUTE_5_UNDERGROUND_ENTRANCE
		{{25, 14}, {25, 14}},  // ROUTE_5_SAFFRON_CITY_GATE
		{{25, 15}, {25, 15}},  // ROUTE_5_CLEANSE_TAG_SPEECH_HOUSE
		{{25, 16}, {25, 16}},  // POKEMON_TRAINER_FAN_CLUB
		{{25, 17}, {25, 17}},  // SAFFRON_HITMONTOP_KID_HOUSE
		{{25, 18}, {25, 18}},  // SAFFRON_BOOK_SPEECH_HOUSE
		{{25, 19}, {25, 19}},  // SAFFRON_ORRE_SPEECH_HOUSE
		{{25, 20}, {25, 20}},  // SAFFRON_RICH_SPEECH_HOUSE
		{{26, 1}, {26, 1}},  // ROUTE_30
		{{26, 2}, {26, 2}},  // ROUTE_31
		{{26, 3}, {26, 3}},  // CHERRYGROVE_BAY
		{{26, 4}, {26, 4}},  // CHERRYGROVE_CITY
		{{26, 5}, {26, 5}},  // CHERRYGROVE_MART
		{{26, 6}, {26, 6}},  // CHERRYGROVE_POKECENTER_1F
		{{26, 7}, {26, 7}},  // CHERRYGROVE_GYM_SPEECH_HOUSE
		{{26, 8}, {26, 8}},  // GUIDE_GENTS_HOUSE
		{{26, 9}, {26, 9}},  // CHERRYGROVE_EVOLUTION_SPEECH_HOUSE
		{{26, 10}, {26, 10}},  // ROUTE_30_BERRY_SPEECH_HOUSE
		{{26, 11}, {26, 11}},  // MR_POKEMONS_HOUSE
		{{26, 12}, {26, 12}},  // ROUTE_31_VIOLET_GATE
		{{27, 1}, {27, 1}},  // CLIFF_EDGE_GATE
		{{27, 2}, {27, 2}},  // CLIFF_CAVE
		{{27, 3}, {27, 3}},  // ROUTE_47
		{{27, 4}, {27, 4}},  // ROUTE_48
		{{27, 5}, {27, 5}},  // QUIET_CAVE_1F
		{{27, 6}, {27, 6}},  // QUIET_CAVE_B1F
		{{27, 7}, {27, 7}},  // QUIET_CAVE_B2F
		{{27, 8}, {27, 8}},  // QUIET_CAVE_B3F
		{{28, 1}, {28, 1}},  // ROUTE_9
		{{28, 2}, {28, 2}},  // ROUTE_10_NORTH
		{{28, 3}, {28, 3}},  // DIM_CAVE_1F
		{{28, 4}, {28, 4}},  // DIM_CAVE_2F
		{{28, 5}, {28, 5}},  // DIM_CAVE_3F
		{{28, 6}, {28, 6}},  // DIM_CAVE_4F
		{{28, 7}, {28, 7}},  // DIM_CAVE_5F
		{{29, 1}, {29, 1}},  // GOLDENROD_HARBOR
		{{29, 2}, {29, 2}},  // GOLDENROD_HARBOR_GATE
		{{30, 1}, {30, 1}},  // RUINS_OF_ALPH_OUTSIDE
		{{30, 2}, {30, 2}},  // RUINS_OF_ALPH_HO_OH_CHAMBER
		{{30, 3}, {30, 3}},  // RUINS_OF_ALPH_KABUTO_CHAMBER
		{{30, 4}, {30, 4}},  // RUINS_OF_ALPH_OMANYTE_CHAMBER
		{{30, 5}, {30, 5}},  // RUINS_OF_ALPH_AERODACTYL_CHAMBER
		{{30, 6}, {30, 6}},  // RUINS_OF_ALPH_ENTRANCE_CHAMBER
		{{30, 7}, {30, 7}},  // RUINS_OF_ALPH_INNER_CHAMBER
		{{30, 8}, {30, 8}},  // RUINS_OF_ALPH_RESEARCH_CENTER
		{{30, 9}, {30, 9}},  // RUINS_OF_ALPH_HO_OH_ITEM_ROOM
		{{30, 10}, {30, 10}},  // RUINS_OF_ALPH_KABUTO_ITEM_ROOM
		{{30, 11}, {30, 11}},  // RUINS_OF_ALPH_OMANYTE_ITEM_ROOM
		{{30, 12}, {30, 12}},  // RUINS_OF_ALPH_AERODACTYL_ITEM_ROOM
		{{30, 13}, {30, 13}},  // RUINS_OF_ALPH_HO_OH_WORD_ROOM
		{{30, 14}, {30, 14}},  // RUINS_OF_ALPH_KABUTO_WORD_ROOM
		{{30, 15}, {30, 15}},  // RUINS_OF_ALPH_OMANYTE_WORD_ROOM
		{{30, 16}, {30, 16}},  // RUINS_OF_ALPH_AERODACTYL_WORD_ROOM
		{{30, 17}, {30, 17}},  // RUINS_OF_ALPH_SINJOH_CHAMBER
		{{30, 18}, {30, 18}},  // ROUTE_22_PAST
		{{31, 1}, {31, 1}},  // SHAMOUTI_ISLAND
		{{31, 2}, {31, 2}},  // BEAUTIFUL_BEACH
		{{31, 3}, {31, 3}},  // WARM_BEACH
		{{31, 4}, {31, 4}},  // SHAMOUTI_COAST
		{{31, 5}, {31, 5}},  // ROCKY_BEACH
		{{31, 6}, {31, 6}},  // SHAMOUTI_TUNNEL
		{{31, 7}, {31, 7}},  // NOISY_FOREST
		{{31, 8}, {31, 8}},  // SHAMOUTI_POKECENTER_1F
		{{31, 9}, {31, 9}},  // SHAMOUTI_HOTEL_1F
		{{31, 10}, {31, 10}},  // SHAMOUTI_HOTEL_2F
		{{31, 11}, {31, 11}},  // SHAMOUTI_HOTEL_3F
		{{31, 12}, {31, 12}},  // SHAMOUTI_HOTEL_ROOM_2A
		{{31, 13}, {31, 13}},  // SHAMOUTI_HOTEL_ROOM_2B
		{{31, 14}, {31, 14}},  // SHAMOUTI_HOTEL_ROOM_3B
		{{31, 15}, {31, 15}},  // SHAMOUTI_HOTEL_ROOM_3C
		{{31, 16}, {31, 16}},  // SHAMOUTI_HOTEL_RESTAURANT
		{{31, 17}, {31, 17}},  // SHAMOUTI_TOURIST_CENTER
		{{31, 18}, {31, 18}},  // SHAMOUTI_MERCHANT
		{{31, 19}, {31, 19}},  // SHAMOUTI_HOUSE
		{{31, 20}, {31, 20}},  // BEAUTIFUL_BEACH_VILLA
		{{31, 21}, {31, 21}},  // WARM_BEACH_SHACK
		{{31, 22}, {31, 22}},  // WARM_BEACH_HOUSE
		{{31, 23}, {31, 23}},  // ROCKY_BEACH_HOUSE
		{{31, 24}, {31, 24}},  // FIRE_ISLAND
		{{31, 25}, {31, 25}},  // FIRE_ISLAND_ROOF
		{{31, 26}, {31, 26}},  // ICE_ISLAND
		{{31, 27}, {31, 27}},  // ICE_ISLAND_ROOF
		{{31, 28}, {31, 28}},  // LIGHTNING_ISLAND
		{{31, 29}, {31, 29}},  // LIGHTNING_ISLAND_ROOF
		{{32, 1}, {32, 1}},  // SAFARI_ZONE_HUB
		{{32, 2}, {32, 2}},  // SAFARI_ZONE_EAST
		{{32, 3}, {32, 3}},  // SAFARI_ZONE_NORTH
		{{32, 4}, {32, 4}},  // SAFARI_ZONE_WEST
		{{32, 5}, {32, 5}},  // SAFARI_ZONE_HUB_REST_HOUSE
		{{32, 6}, {32, 6}},  // SAFARI_ZONE_EAST_REST_HOUSE
		{{32, 7}, {32, 7}},  // SAFARI_ZONE_NORTH_REST_HOUSE
		{{32, 8}, {32, 8}},  // SAFARI_ZONE_WEST_REST_HOUSE_1
		{{32, 9}, {32, 9}},  // SAFARI_ZONE_WEST_REST_HOUSE_2
		{{33, 1}, {33, 1}},  // VALENCIA_ISLAND
		{{33, 2}, {33, 2}},  // ROUTE_49
		{{33, 3}, {33, 3}},  // IVYS_LAB
		{{33, 4}, {33, 4}},  // IVYS_HOUSE
		{{33, 5}, {33, 5}},  // VALENCIA_HOUSE
		{{33, 6}, {33, 6}},  // VALENCIA_PORT
		{{34, 1}, {34, 1}},  // SINJOH_RUINS
		{{34, 2}, {34, 2}},  // SINJOH_RUINS_HOUSE
		{{34, 3}, {34, 3}},  // MYSTRI_STAGE
		{{34, 4}, {34, 4}},  // EMBEDDED_TOWER
		{{35, 1}, {35, 1}},  // SAFFRON_CITY
		{{35, 2}, {35, 2}},  // SHAMOUTI_SHRINE_RUINS

	};

	auto key = std::make_tuple(v7_group, v7_map);
	auto it = mapv7toV8.find(key);
	if (it != mapv7toV8.end()) {
		return it->second;
	} else {
		return std::make_tuple(0, 0);
	}
}

// Converts a version 7 (uint16_t species, uint8_t form) tuple to a version 8 unint16_t extspecies
// If the species is not in the map, it returns 0xFFFF; We only care about species that have a form
uint16_t mapV7SpeciesFormToV8Extspecies(uint16_t species, uint8_t form) {
	static const std::unordered_map<std::tuple<uint8_t, uint8_t>, uint16_t, TupleHash> mapv7toV8 = {
		{{0xC6, 0x02}, 0x124}, // UNOWN_B_FORM
		{{0xC6, 0x03}, 0x125}, // UNOWN_C_FORM
		{{0xC6, 0x04}, 0x126}, // UNOWN_D_FORM
		{{0xC6, 0x05}, 0x127}, // UNOWN_E_FORM
		{{0xC6, 0x06}, 0x128}, // UNOWN_F_FORM
		{{0xC6, 0x07}, 0x129}, // UNOWN_G_FORM
		{{0xC6, 0x08}, 0x12A}, // UNOWN_H_FORM
		{{0xC6, 0x09}, 0x12B}, // UNOWN_I_FORM
		{{0xC6, 0x0A}, 0x12C}, // UNOWN_J_FORM
		{{0xC6, 0x0B}, 0x12D}, // UNOWN_K_FORM
		{{0xC6, 0x0C}, 0x12E}, // UNOWN_L_FORM
		{{0xC6, 0x0D}, 0x12F}, // UNOWN_M_FORM
		{{0xC6, 0x0E}, 0x130}, // UNOWN_N_FORM
		{{0xC6, 0x0F}, 0x131}, // UNOWN_O_FORM
		{{0xC6, 0x10}, 0x132}, // UNOWN_P_FORM
		{{0xC6, 0x11}, 0x133}, // UNOWN_Q_FORM
		{{0xC6, 0x12}, 0x134}, // UNOWN_R_FORM
		{{0xC6, 0x13}, 0x135}, // UNOWN_S_FORM
		{{0xC6, 0x14}, 0x136}, // UNOWN_T_FORM
		{{0xC6, 0x15}, 0x137}, // UNOWN_U_FORM
		{{0xC6, 0x16}, 0x138}, // UNOWN_V_FORM
		{{0xC6, 0x17}, 0x139}, // UNOWN_W_FORM
		{{0xC6, 0x18}, 0x13A}, // UNOWN_X_FORM
		{{0xC6, 0x19}, 0x13B}, // UNOWN_Y_FORM
		{{0xC6, 0x1A}, 0x13C}, // UNOWN_Z_FORM
		{{0xC6, 0x1B}, 0x13D}, // UNOWN_EXCLAMATION_FORM
		{{0xC6, 0x1C}, 0x13E}, // UNOWN_QUESTION_FORM
		{{0x18, 0x02}, 0x13F}, // ARBOK_KANTO_FORM
		{{0x18, 0x03}, 0x140}, // ARBOK_KOGA_FORM
		{{0x18, 0x04}, 0x141}, // ARBOK_AGATHA_FORM
		{{0x18, 0x05}, 0x142}, // ARBOK_ARIANA_FORM
		{{0x19, 0x02}, 0x143}, // PIKACHU_FLY_FORM
		{{0x19, 0x03}, 0x144}, // PIKACHU_SURF_FORM
		{{0x19, 0x04}, 0x145}, // PIKACHU_RED_FORM
		{{0x19, 0x05}, 0x146}, // PIKACHU_YELLOW_FORM
		{{0x19, 0x06}, 0x147}, // PIKACHU_SPARK_FORM
		{{0xAC, 0x02}, 0x148}, // PICHU_SPIKY_EARED_FORM
		{{0x81, 0x02}, 0x149}, // MAGIKARP_SKELLY_FORM
		{{0x81, 0x03}, 0x14A}, // MAGIKARP_CALICO1_FORM
		{{0x81, 0x04}, 0x14B}, // MAGIKARP_CALICO2_FORM
		{{0x81, 0x05}, 0x14C}, // MAGIKARP_CALICO3_FORM
		{{0x81, 0x06}, 0x14D}, // MAGIKARP_TWO_TONE_FORM
		{{0x81, 0x07}, 0x14E}, // MAGIKARP_ORCA_FORM
		{{0x81, 0x08}, 0x14F}, // MAGIKARP_DAPPLES_FORM
		{{0x81, 0x09}, 0x150}, // MAGIKARP_TIGER_FORM
		{{0x81, 0x0A}, 0x151}, // MAGIKARP_ZEBRA_FORM
		{{0x81, 0x0B}, 0x152}, // MAGIKARP_STRIPE_FORM
		{{0x81, 0x0C}, 0x153}, // MAGIKARP_BUBBLES_FORM
		{{0x81, 0x0D}, 0x156}, // MAGIKARP_FOREHEAD_FORM
		{{0x81, 0x0E}, 0x157}, // MAGIKARP_MASK_FORM
		{{0x81, 0x0F}, 0x15A}, // MAGIKARP_SAUCY_FORM
		{{0x81, 0x10}, 0x15B}, // MAGIKARP_RAINDROP_FORM
		{{0x82, 0x11}, 0x15C}, // GYARADOS_RED_FORM
		{{0x96, 0x02}, 0x15D}, // MEWTWO_ARMORED_FORM
		{{0x13, 0x02}, 0x15F}, // RATTATA_ALOLAN_FORM
		{{0x14, 0x02}, 0x160}, // RATICATE_ALOLAN_FORM
		{{0x1B, 0x02}, 0x162}, // SANDSHREW_ALOLAN_FORM
		{{0x1C, 0x02}, 0x163}, // SANDSLASH_ALOLAN_FORM
		{{0x25, 0x02}, 0x164}, // VULPIX_ALOLAN_FORM
		{{0x26, 0x02}, 0x165}, // NINETALES_ALOLAN_FORM
		{{0x32, 0x02}, 0x166}, // DIGLETT_ALOLAN_FORM
		{{0x33, 0x02}, 0x167}, // DUGTRIO_ALOLAN_FORM
		{{0x34, 0x02}, 0x168}, // MEOWTH_ALOLAN_FORM
		{{0x35, 0x02}, 0x169}, // PERSIAN_ALOLAN_FORM
		{{0x4A, 0x02}, 0x16A}, // GEODUDE_ALOLAN_FORM
		{{0x4B, 0x02}, 0x16B}, // GRAVELER_ALOLAN_FORM
		{{0x4C, 0x02}, 0x16C}, // GOLEM_ALOLAN_FORM
		{{0x58, 0x02}, 0x16D}, // GRIMER_ALOLAN_FORM
		{{0x59, 0x02}, 0x16E}, // MUK_ALOLAN_FORM
		{{0x1A, 0x02}, 0x161}, // RAICHU_ALOLAN_FORM
		{{0x67, 0x02}, 0x16F}, // EXEGGUTOR_ALOLAN_FORM
		{{0x69, 0x02}, 0x170}, // MAROWAK_ALOLAN_FORM
		{{0x4D, 0x03}, 0x172}, // PONYTA_GALARIAN_FORM
		{{0x4E, 0x03}, 0x173}, // RAPIDASH_GALARIAN_FORM
		{{0x4F, 0x03}, 0x174}, // SLOWPOKE_GALARIAN_FORM
		{{0x50, 0x03}, 0x175}, // SLOWBRO_GALARIAN_FORM
		{{0xC3, 0x03}, 0x17C}, // SLOWKING_GALARIAN_FORM
		{{0x6D, 0x03}, 0x177}, // WEEZING_GALARIAN_FORM
		{{0x90, 0x03}, 0x179}, // ARTICUNO_GALARIAN_FORM
		{{0x91, 0x03}, 0x17A}, // ZAPDOS_GALARIAN_FORM
		{{0x92, 0x03}, 0x17B}, // MOLTRES_GALARIAN_FORM
	};

	auto key = std::make_tuple(species, form);
	auto it = mapv7toV8.find(key);
	if (it != mapv7toV8.end()) {
		return it->second;
	} else {
		return 0xFFFF;
	}
}

// converts a version 7 magikarp form to a version 8 magikarp form
uint8_t mapV7MagikarpFormToV8(uint8_t v7) {
	static const std::unordered_map<uint8_t, uint8_t> indexMap = {
		{0x01, 0x01}, // MAGIKARP_PLAIN_FORM
		{0x02, 0x02}, // MAGIKARP_SKELLY_FORM
		{0x03, 0x03}, // MAGIKARP_CALICO1_FORM
		{0x04, 0x04}, // MAGIKARP_CALICO2_FORM
		{0x05, 0x05}, // MAGIKARP_CALICO3_FORM
		{0x06, 0x06}, // MAGIKARP_TWO_TONE_FORM
		{0x07, 0x07}, // MAGIKARP_ORCA_FORM
		{0x08, 0x08}, // MAGIKARP_DAPPLES_FORM
		{0x09, 0x09}, // MAGIKARP_TIGER_FORM
		{0x0a, 0x0a}, // MAGIKARP_ZEBRA_FORM
		{0x0b, 0x0b}, // MAGIKARP_STRIPE_FORM
		{0x0c, 0x0c}, // MAGIKARP_BUBBLES_FORM
		{0x0d, 0x0f}, // MAGIKARP_FOREHEAD_FORM
		{0x0e, 0x10}, // MAGIKARP_MASK_FORM
		{0x0f, 0x13}, // MAGIKARP_SAUCY_FORM
		{0x10, 0x14}, // MAGIKARP_RAINDROP_FORM
	};

	// return the corresponding version 8 magikarp form or 0xFF if not found
	const auto found = indexMap.find(v7);
	return found != indexMap.end() ? found->second : 0xFF;
}

// converts a version 7 theme to a version 8 theme
uint8_t mapV7ThemeToV8(uint8_t v7) {
	static const std::unordered_map<uint8_t, uint8_t> indexMap = {
		{0x00, 0x00},  // THEME_STANDARD
		{0x01, 0x01},  // THEME_PRO
		{0x02, 0x02},  // THEME_MOBILE
		{0x03, 0x03},  // THEME_CLASSIC
		{0x04, 0x04},  // THEME_BLISS
		{0x05, 0x05},  // THEME_CONTRAST
		{0x06, 0x06},  // THEME_NATURE
		{0x07, 0x09},  // THEME_TRUTH
		{0x08, 0x0A},  // THEME_IDEALS
		{0x09, 0x0B},  // THEME_LIGHT
		{0x0A, 0x0C},  // THEME_DARKNESS
		{0x0B, 0x0D},  // THEME_MATTE
		{0x0C, 0x0F},  // THEME_NORMAL
		{0x0D, 0x10},  // THEME_FIGHTING
		{0x0E, 0x11},  // THEME_FLYING
		{0x0F, 0x12},  // THEME_POISON
		{0x10, 0x13},  // THEME_GROUND
		{0x11, 0x14},  // THEME_ROCK
		{0x12, 0x15},  // THEME_BUG
		{0x13, 0x16},  // THEME_GHOST
		{0x14, 0x17},  // THEME_STEEL
		{0x15, 0x18},  // THEME_FIRE
		{0x16, 0x19},  // THEME_WATER
		{0x17, 0x1A},  // THEME_GRASS
		{0x18, 0x1B},  // THEME_ELECTRIC
		{0x19, 0x1C},  // THEME_PSYCHIC
		{0x1A, 0x1D},  // THEME_ICE
		{0x1B, 0x1E},  // THEME_DRAGON
		{0x1C, 0x1F},  // THEME_DARK
		{0x1D, 0x20},  // THEME_FAIRY
	};
	// return the corresponding version 8 theme or 0xFF if not found
	const auto found = indexMap.find(v7);
	return found != indexMap.end() ? found->second : 0xFF;
}

// converts a version 7 charmap to a version 8 charmap
uint8_t mapV7CharToV8(uint8_t v7) {
	static const std::unordered_map<uint8_t, uint8_t> charMap = {
		{0x54, 0x5e},  // "¯"
		{0x5a, 0x52},  // "<DONE>"
		{0x5b, 0x54},  // "<PROMPT>"
		{0x5c, 0x5a},  // "<TARGET>"
		{0x5d, 0x5b},  // "<USER>"
		{0x5e, 0x5c},  // "<ENEMY>"
		{0x5f, 0x62},  // "<BALL>"
		{0x60, 0x5f},  // "<MALE>"
		{0x61, 0x60},  // "<FEMALE>"
		{0x62, 0x61},  // "<STAR>"
		// don't care about the rest of the battle characters.
		{0xeb, 0xee},  // "▲"
		{0xec, 0xed},  // "▼"
		{0xed, 0xef},  // "◀"
		{0xee, 0xf0},  // "▶"
		{0xef, 0xf1},  // "▷"
		{0xf0, 0xeb},  // "…"
		{0xf1, 0xf6},  // "<PHONE>"
		{0xf2, 0xf7},  // "<BLACK>"
		{0xf6, 0xec},  // "★"
		{0xf7, 0xf2},  // "↑"
		{0xf8, 0xf3},  // "↓"
		{0xfa, 0xf8},  // "┌"
		{0xfb, 0xf9},  // "─"
		{0xfc, 0xfa},  // "┐"
		{0xfd, 0xfc},  // "┃"
		{0xfe, 0xfd},  // "└"
		// The other letter groups keep their codes, except "thing" which expands in mail.
		{0x4d, 0x4c},  // "attle"
		{0x4e, 0x4d},  // "#"
		{0x4f, 0x4e},  // "#mon"
		{0x50, 0x4f},  // "<PLAYER>"
		{0x51, 0x50},  // "<RIVAL>"
		{0x52, 0x51},  // "<TRENDY>"
	};
	// return the corresponding version 8 char or original char if not found
	const auto found = charMap.find(v7);
	return found != charMap.end() ? found->second : v7;
}

}
