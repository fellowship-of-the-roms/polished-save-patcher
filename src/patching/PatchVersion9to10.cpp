#include "patching/LegacyCenterWarp.h"
#include "core/EventFlagRange.h"
#include "patching/PatchVersion9to10.h"
#include "core/CommonPatchFunctions.h"
#include "core/SymbolDatabase.h"
#include "core/Logging.h"
#include "core/SymbolDatabaseContents.h"

namespace patchVersion9to10Namespace {

	bool patchVersion9to10(SaveBinary& save9, SaveBinary& save10) {
		// copy the old save file to the new save file
		save10 = save9;

		// create the iterators
		SaveBinary::Iterator it9(save9, 0);
		SaveBinary::Iterator it10(save10, 0);

		// Load the version 9 and 10 sym files
		SymbolDatabase sym9(version9_sym_data, version9_sym_len);
		SymbolDatabase sym10(version10_sym_data, version10_sym_len);

		SourceDest sd = { it9, it10, sym9, sym10 };

		if (!GameDataBlocks(sym9).verify(save9)) return false;

		// check if the player is in the PKMN Center 2nd Floor
		uint8_t map_group = it9.getByte(sym9.getMapDataAddress("wMapGroup"));
		it9.next();
		uint8_t map_num = it9.getByte();
		if (map_group != MON_CENTER_2F_GROUP || map_num != MON_CENTER_2F_MAP) {
			js_error << "Player is not in the PKMN Center 2nd Floor. Go to where you heal in game, and head upstairs. Then re-save your game and try again." << std::endl;
			return false;
		}

		js_info << "Patching text speed..." << std::endl;
		uint8_t opt1_byte = it10.getByte(sym10.getOptionsAddress("wOptions1"));
		uint8_t originalBits = opt1_byte & TEXT_DELAY_MASK;
		// write a case to print what is set
		uint8_t reversedBits = TEXT_DELAY_MASK - originalBits;
		switch (originalBits) {
		case 0x00:
			js_info << "Text speed is set to instant." << std::endl;
			if (reversedBits != 0x03) {
				js_error << "Text speed is set to an invalid value." << std::endl;
			}
			break;
		case 0x01:
			js_info << "Text speed is set to fast." << std::endl;
			if (reversedBits != 0x02) {
				js_error << "Text speed is set to an invalid value." << std::endl;
			}
			break;
		case 0x02:
			js_info << "Text speed is set to medium." << std::endl;
			if (reversedBits != 0x01) {
				js_error << "Text speed is set to an invalid value." << std::endl;
			}
			break;
		case 0x03:
			js_info << "Text speed is set to slow." << std::endl;
			if (reversedBits != 0x00) {
				js_error << "Text speed is set to an invalid value." << std::endl;
			}
			break;
		default:
			js_error << "Text speed is set to an invalid value." << std::endl;
			return false;
		}
		it10.setByte(sym10.getOptionsAddress("wOptions1"), (opt1_byte & ~TEXT_DELAY_MASK) | reversedBits);

		// Ensure the new NO_EXP_OPT bit in wInitialOptions2 is cleared by default
		js_info << "Clearing NO_EXP_OPT in wInitialOptions2..." << std::endl;
		it10.resetBit(sym10.getOptionsAddress("wInitialOptions2"), NO_EXP_OPT);

		// Reset Initial Options so the game asks the player to set them again.
		js_info << "Resetting Initial Options..." << std::endl;
		it10.setBit(RESET_INIT_OPTS);

		// check if wMagikarpRecordHoldersName is equal to Ralph@ (0x91, 0xa0, 0xab, 0xaf, 0xa7, 0x53)
		it9.seek(sym9.getPokemonDataAddress("wMagikarpRecordHoldersName"));
		bool isRalph = true;
		for (size_t i = 0; i < sizeof(ralphName); i++) {
			if (it9.getByte() != ralphName[i]) {
				isRalph = false;
				break;
			}
			it9.next();
		}
		if (isRalph) {
			js_info << "Magikarp Record Holder's name is Ralph. Checking length..." << std::endl;
			uint16_t magikarpLength = it9.getWordBE(sym9.getPokemonDataAddress("wBestMagikarpLengthMm"));
			if (magikarpLength == 0x0306) {
				js_info << "Magikarp Record Holder's length is 0x" << std::hex << magikarpLength << " patching to 0x042B" << std::endl;
				it10.setWordBE(sym10.getPokemonDataAddress("wBestMagikarpLengthMm"), 0x042B);
			} else {
				js_info << "Magikarp Record Holder's length is 0x" << std::hex << magikarpLength << " not patching." << std::endl;
			}
		} else {
			js_info << "Magikarp Record Holder's name is not Ralph. Not patching." << std::endl;
		}

		remapEventFlags(sd, NUM_EVENTS, flag_array(NUM_EVENTS), mapV9EventFlagToV10);

		convertMailRecords(sd, convertMailmsgV9toV10);

		clearCachedSceneScripts(it10, sym10);

		repairLegacyCenterWarp(it10, sym10);

		// write the new save version number big endian
		js_info << "Writing new save version number..." << std::endl;
		uint16_t new_save_version = 0x0A;
		save10.setWordBE(SAVE_VERSION_ABS_ADDRESS, new_save_version);

		// copy sGameData to sBackupGameData
		js_info << "Copying sGameData to sBackupGameData..." << std::endl;
		copyDataBlock(sd, sym10.getSRAMAddress("sGameData"), sym10.getSRAMAddress("sBackupGameData"), sym10.getSRAMAddress("sGameDataEnd") - sym10.getSRAMAddress("sGameData"));

		// write the new checksums to the version 10 save file
		js_info << "Writing new checksums..." << std::endl;
		GameDataBlocks(sym10).writeChecksums(save10);

		js_info << "Successfully patched version 9 save file to version 10." << std::endl;
		return true;
	}

	/// Map a v9 event ID to v10, returning INVALID_EVENT_FLAG for an unassigned ID.
	uint16_t mapV9EventFlagToV10(uint16_t v9) {
		static constexpr EventFlagRange ranges[] = {
			{0, 126, 0}, // EVENT_TEMPORARY_UNTIL_MAP_RELOAD_1 through GOT_MASTER_BALL_FROM_ELM
			{129, 130, 143}, // EVENT_GOT_AIR_BALLOON_FROM_ROUTE_31_LEADER through GOT_MIRACLE_SEED_FROM_ROUTE_32_LEADER
			{131, 131, 142}, // EVENT_INTRODUCED_ROUTE_LEADERS
			{132, 139, 145}, // EVENT_GOT_BIG_NUGGET_FROM_ROUTE_34_LEADER through GOT_CHOICE_SPECS_FROM_ROUTE_27_LEADER
			{140, 182, 156}, // EVENT_LISTENED_TO_DEFENSE_CURL_INTRO through WAREHOUSE_ENTRANCE_HIDDEN_ANTIDOTE
			{183, 261, 200}, // EVENT_UNDERGROUND_PATH_SWITCH_ROOM_ENTRANCES_HIDDEN_MAX_POTION through QUIET_CAVE_B3F_HIDDEN_MAX_REVIVE
			{262, 264, 283}, // EVENT_GIOVANNIS_CAVE_HIDDEN_BERSERK_GENE through CRYS_IN_NAVEL_ROCK
			{266, 351, 286}, // EVENT_BUGGING_KURT_TOO_MUCH through GOT_LUCKY_EGG_FROM_LUCKY_ISLAND
			{352, 359, 374}, // EVENT_LISTENED_TO_AQUA_TAIL_INTRO through LISTENED_TO_SWAGGER_INTRO
			{360, 367, 383}, // EVENT_LISTENED_TO_ZEN_HEADBUTT_INTRO through GOT_MOON_STONE_FROM_IVY
			{368, 368, 393}, // EVENT_LISTENED_TO_BODY_SLAM_INTRO
			{369, 460, 395}, // EVENT_DIGLETTS_CAVE_HIDDEN_MAX_REVIVE through SCARY_CAVE_1F_HIDDEN_PEARL
			{461, 476, 490}, // EVENT_NOISY_FOREST_HIDDEN_ULTRA_BALL through JACK_ASKED_FOR_PHONE_NUMBER
			{478, 478, 506}, // EVENT_BEVERLY_ASKED_FOR_PHONE_NUMBER
			{480, 480, 507}, // EVENT_HUEY_ASKED_FOR_PHONE_NUMBER
			{482, 750, 508}, // EVENT_GOT_PROTEIN_FROM_HUEY through BEAT_YOUNGSTER_TYLER
			{751, 759, 778}, // EVENT_BEAT_BUG_CATCHER_WADE through BEAT_BUG_CATCHER_OSCAR
			{761, 793, 787}, // EVENT_BEAT_BUG_CATCHER_DAVID through BEAT_PICNICKER_LILY
			{794, 796, 821}, // EVENT_BEAT_PICNICKER_GINGER through BEAT_PICNICKER_ADRIAN
			{797, 797, 820}, // EVENT_BEAT_PICNICKER_PIPER
			{798, 828, 825}, // EVENT_BEAT_TWINS_AMY_AND_MAY through BEAT_FISHER_GIDEON
			{830, 946, 856}, // EVENT_BEAT_FISHER_HALL through BEAT_OFFICERF_JENNY
			{947, 957, 975}, // EVENT_BEAT_POKEMANIAC_BRENT through BEAT_POKEMANIAC_ZACH
			{958, 959, 987}, // EVENT_BEAT_POKEMANIAC_MILLER through BEAT_POKEMANIAC_AIDAN
			{961, 964, 989}, // EVENT_BEAT_COSPLAYER_CLARA through BEAT_COSPLAYER_KUROKO
			{965, 984, 994}, // EVENT_BEAT_SUPER_NERD_STAN through BEAT_SUPER_NERD_KOUTA
			{985, 996, 1015}, // EVENT_BEAT_LASS_DANA through BEAT_LASS_MIRIAM
			{997, 1003, 1028}, // EVENT_BEAT_LASS_LAYLA through BEAT_LASS_DUPLICA
			{1004, 1096, 1036}, // EVENT_BEAT_BEAUTY_VICTORIA through BEAT_HEX_MANIAC_BETHANY
			{1097, 1113, 1130}, // EVENT_BEAT_SAGE_CHOW through BEAT_KIMONO_GIRL_MIKI
			{1114, 1137, 1150}, // EVENT_BEAT_ELDER_LI through BEAT_RICH_BOY_IRVING
			{1138, 1244, 1175}, // EVENT_BEAT_LADY_JESSICA through BEAT_SCIENTIST_PIOTR
			{1245, 1271, 1283}, // EVENT_BEAT_ROCKET_SCIENTIST_ROSS through BEAT_BLACKBELT_TAKEO
			{1272, 1278, 1311}, // EVENT_BEAT_BATTLE_GIRL_SUBARU through BEAT_BATTLE_GIRL_EMY
			{1279, 1290, 1319}, // EVENT_BEAT_DRAGON_TAMER_PAUL through BEAT_ENGINEER_HOWARD
			{1291, 1295, 1334}, // EVENT_BEAT_TEACHER_COLETTE through BEAT_TEACHER_CLARICE
			{1296, 1367, 1340}, // EVENT_BEAT_GUITARISTM_CLYDE through BEAT_COOLTRAINERM_FERGUS
			{1368, 1399, 1413}, // EVENT_BEAT_COOLTRAINERF_BETH through BEAT_VETERANF_JONET
			{1401, 1415, 1445}, // EVENT_BEAT_VETERANF_LITVYAK through BEAT_PALMER
			{1417, 1440, 1461}, // EVENT_BEAT_LORELEI through BEAT_PIERS_AGAIN
			{1443, 1484, 1486}, // EVENT_BEAT_VICTOR through UNION_CAVE_B2F_HYPER_POTION
			{1485, 1609, 1529}, // EVENT_SLOWPOKE_WELL_B1F_SUPER_POTION through MURKY_SWAMP_MULCH
			{1610, 1819, 1662}, // EVENT_TEACHER_NEW_BARK_TOWN through YELLOW_FOREST_SKARMORY
			{1820, 1838, 1876}, // EVENT_MYSTRI_UNOWN_W through CELADON_HOTEL_ROOM_1_POKE_DOLL
			{1839, 1847, 1896}, // EVENT_DIGLETTS_CAVE_RARE_BONE through ROCK_TUNNEL_2F_ELECTIRIZER
			{1848, 1945, 1906}, // EVENT_SOUL_HOUSE_B3F_ESCAPE_ROPE through LUCKY_ISLAND_LUCKY_EGG
			{1946, 2013, 2016}, // EVENT_ROUTE_24_ROCKET through LUCKY_ISLAND_CIVILIANS
			{2017, 2017, 1872}, // EVENT_MURKY_SWAMP_CHERYL
			{2018, 2019, 2085}, // EVENT_DIM_CAVE_RILEY through CINNABAR_VOLCANO_BUCK
			{2020, 2020, 1874}, // EVENT_QUIET_CAVE_MARLEY
			{2021, 2046, 2087}, // EVENT_SCARY_CAVE_MIRA through NOISY_FOREST_PIKABLU
			{2050, 2162, 2113}, // EVENT_KURTS_HOUSE_GRANDDAUGHTER_1 through ROUTE_16_CUT_TREE
			{2164, 2196, 2226}, // EVENT_ROUTE_16_WEST_CUT_TREE_2 = > EVENT_ROUTE_16_WEST_CUT_TREE through CHERRYGROVE_BAY_CUT_TREE
			{2197, 2197, 279}, // EVENT_MAGNET_TUNNEL_HIDDEN_METAL_POWDER
			{2198, 2200, 1331}, // EVENT_BEAT_ENGINEER_GRADEN through BEAT_ENGINEER_NICOLAS
			{2201, 2201, 1654}, // EVENT_MAGNET_TUNNEL_TM_GYRO_BALL
			{2203, 2203, 128}, // EVENT_GOT_CLEAR_AMULET_IN_AZALEA
			{2204, 2204, 1895}, // EVENT_GOT_ROOM_SERVICE_IN_CELADON_HOTEL => EVENT_CELADON_HOTEL_ROOM_3_ROOM_SERVICE
			{2205, 2205, 199}, // EVENT_WAREHOUSE_ENTRANCE_HIDDEN_X_SP_ATK
			{2206, 2207, 129}, // EVENT_INTRODUCED_PIERS through GOT_THROAT_SPRAY_FROM_PIERS
			{2208, 2208, 394}, // EVENT_LISTENED_TO_ENDURE_INTRO
			{2209, 2211, 1147}, // EVENT_BEAT_KIMONO_GIRL_MAKO through BEAT_KIMONO_GIRL_MINA
			{2212, 2214, 131}, // EVENT_GOT_RARE_CANDY_FROM_KIMONO_GIRL_MAKO through GOT_ABILITYPATCH_FROM_KIMONO_GIRL_MINA
			{2215, 2215, 1905}, // EVENT_OLIVINE_PORT_GO_GOGGLES
			{2216, 2217, 973}, // EVENT_BEAT_NURSE_BEATRICE through BEAT_NURSE_KEIKO
			{2218, 2219, 1655}, // EVENT_RUGGED_ROAD_SOUTH_IRON_BALL through RUGGED_ROAD_SOUTH_REVIVE
			{2220, 2220, 280}, // EVENT_RUGGED_ROAD_SOUTH_HIDDEN_IRON
			{2221, 2222, 1657}, // EVENT_RUGGED_ROAD_NORTH_X_ATTACK through RUGGED_ROAD_NORTH_HYPER_POTION
			{2223, 2223, 281}, // EVENT_RUGGED_ROAD_NORTH_HIDDEN_RARE_BONE
			{2224, 2226, 1659}, // EVENT_SNOWTOP_MOUNTAIN_INSIDE_ETHER through SNOWTOP_MOUNTAIN_INSIDE_COVERT_CLOAK
			{2227, 2227, 282}, // EVENT_SNOWTOP_MOUNTAIN_INSIDE_HIDDEN_ZINC
			{2228, 2228, 391}, // EVENT_INTRODUCED_KATY
			{2229, 2229, 1485}, // EVENT_BEAT_KATY
			{2230, 2230, 392}, // EVENT_GOT_SWEET_HONEY_FROM_KATY
			{2231, 2231, 1460}, // EVENT_BEAT_THORTON
			{2232, 2232, 1528}, // EVENT_UNION_CAVE_B2F_LINKING_CORD
			{2233, 2233, 134}, // EVENT_GOT_LOADED_DICE_FROM_GOLDENROD
			{2234, 2234, 154}, // EVENT_LISTENED_TO_BATON_PASS_INTRO
			{2235, 2236, 135}, // EVENT_CAUGHT_HISUIAN_TYPHLOSION through TALKED_TO_VIOLET_CEMETERY_CARETAKER
			{2237, 2237, 1875}, // EVENT_VIOLET_CEMETERY_CARETAKER
			{2238, 2238, 137}, // EVENT_GOT_CANDY_JAR
			{2239, 2239, 372}, // EVENT_ENABLE_DIPLOMA_PRINTING
			{2240, 2240, 138}, // EVENT_GOT_RARE_CANDY_FROM_RUGGED_ROAD_GATE
			{2241, 2241, 1310}, // EVENT_BEAT_BLACK_BELT_RYLAN  => EVENT_BEAT_BLACKBELT_RYLAN
			{2242, 2242, 1282}, // EVENT_BEAT_SCIENTIST_SANDERS
			{2243, 2243, 824}, // EVENT_BEAT_PICNICKER_ZANE
			{2244, 2244, 1318}, // EVENT_BEAT_BATTLE_GIRL_SASHA
			{2245, 2245, 1035}, // EVENT_BEAT_LASS_MAVIS
			{2246, 2247, 2004}, // EVENT_PICKED_UP_MOON_STONE_FROM_ROCKET_HIDEOUT_B1F => EVENT_ROCKET_HIDEOUT_B1F_MOON_STONE through PICKED_UP_ZINC_FROM_ROCKET_HIDEOUT_B1F => EVENT_ROCKET_HIDEOUT_B1F_ZINC
			{2248, 2248, 487}, // EVENT_ROCKET_HIDEOUT_B1F_HIDDEN_MAX_REVIVE
			{2249, 2249, 1129}, // EVENT_BEAT_HEX_MANIAC_CORYN
			{2250, 2253, 2006}, // EVENT_PICKED_UP_ULTRA_BALL_FROM_ROCKET_HIDEOUT_B2F => EVENT_ROCKET_HIDEOUT_B2F_ULTRA_BALL through PICKED_UP_RARE_CANDY_FROM_ROCKET_HIDEOUT_B2F => EVENT_ROCKET_HIDEOUT_B2F_RARE_CANDY
			{2254, 2254, 993}, // EVENT_BEAT_COSPLAYER_LYRIC
			{2255, 2255, 1412}, // EVENT_BEAT_COOL_DUDE_DARIC
			{2256, 2257, 2010}, // EVENT_PICKED_UP_CARBOS_FROM_ROCKET_HIDEOUT_B3F => EVENT_ROCKET_HIDEOUT_B3F_CARBOS through PICKED_UP_ELIXIR_FROM_ROCKET_HIDEOUT_B3F => EVENT_ROCKET_HIDEOUT_B3F_ELIXIR
			{2258, 2258, 488}, // EVENT_ROCKET_HIDEOUT_B3F_HIDDEN_FULL_HEAL
			{2259, 2259, 777}, // EVENT_BEAT_YOUNGSTER_ARDEN
			{2260, 2260, 2012}, // EVENT_PICKED_UP_LIFT_KEY_FROM_ROCKET_HIDEOUT_B4F => EVENT_ROCKET_HIDEOUT_B4F_LIFT_KEY
			{2261, 2261, 1339}, // EVENT_BEAT_TEACHER_SERENA
			{2262, 2262, 1014}, // EVENT_BEAT_SUPER_NERD_NOLAN
			{2263, 2263, 489}, // EVENT_ROCKET_HIDEOUT_B4F_HIDDEN_MAX_POTION
			{2264, 2266, 2013}, // EVENT_PICKED_UP_X_SP_ATK_FROM_ROCKET_HIDEOUT_B4F => EVENT_ROCKET_HIDEOUT_B4F_X_SP_ATK through PICKED_UP_DUBIOUS_DISC_FROM_ROCKET_HIDEOUT_B4F => EVENT_ROCKET_HIDEOUT_B4F_DUBIOUS_DISC
			{2267, 2269, 139}, // EVENT_CHERRYGROVE_BAY_FOUGHT_GALARIAN_ARTICUNO through CHERRYGROVE_BAY_FOUGHT_GALARIAN_MOLTRES
			{2270, 2270, 373}, // EVENT_PUSHED_GAME_CORNER_SWITCH
			{2271, 2271, 2084}, // EVENT_RICH_BOY_TOBIN => EVENT_CELADON_GAME_CORNER_RICH_BOY_TOBIN
			{2272, 2272, 1174}, // EVENT_BEAT_RICH_BOY_TOBIN
		};
		return mapEventFlag(ranges, v9);
	}

	mailmsg_struct_v10 convertMailmsgV9toV10(const mailmsg_struct_v10& mailmsg) {
		mailmsg_struct_v10 new_mailmsg;
		std::vector<uint8_t> decoded_chars = decodeV9ToChar(mailmsg.message, sizeof(mailmsg.message));
		if (decoded_chars.size() > sizeof(new_mailmsg.message)) {
			js_error << "Decoded mail message is too large to fit in v10 message buffer ("
				<< decoded_chars.size() << " > " << sizeof(new_mailmsg.message) << ")" << std::endl;
		}
		memset(new_mailmsg.message, 0, sizeof(new_mailmsg.message));
		size_t copy_len = std::min(decoded_chars.size(), sizeof(new_mailmsg.message));
		memcpy(new_mailmsg.message, decoded_chars.data(), copy_len);
		new_mailmsg.message_end = mailmsg.message_end;
		memcpy(new_mailmsg.author, mailmsg.author, sizeof(mailmsg.author));
		new_mailmsg.nationality = mailmsg.nationality;
		new_mailmsg.author_id = mailmsg.author_id;
		new_mailmsg.species = mailmsg.species;
		new_mailmsg.type = mailmsg.type;

		return new_mailmsg;
	}

	std::vector<uint8_t> decodeV9ToChar(const uint8_t* data, size_t length) {
		static const std::unordered_map<uint8_t, std::vector<uint8_t>> v9NgramMap = {
			{0x09, {0xA4, 0x7F}},
			{0x0A, {0x7F, 0xB3}},
			{0x0B, {0xAE, 0xB4}},
			{0x0C, {0xA8, 0xAD}},
			{0x0D, {0xB3, 0xA7}},
			{0x0E, {0xA7, 0xA4}},
			{0x0F, {0xB3, 0x7F}},
			{0x10, {0xA4, 0xB1}},
			{0x11, {0xAE, 0xAD}},
			{0x12, {0xB1, 0xA4}},
			{0x13, {0xB2, 0x7F}},
			{0x14, {0xA0, 0xB3}},
			{0x15, {0xA0, 0xAD}},
			{0x16, {0xB3, 0xAE}},
			{0x17, {0xA7, 0xA0}},
			{0x18, {0xAD, 0xA6}},
			{0x19, {0xA8, 0xB3}},
			{0x1A, {0xA8, 0xB2}},
			{0x1B, {0xA4, 0xA0}},
			{0x1C, {0xB5, 0xA4}},
			{0x1D, {0xA0, 0xB1}},
			{0x1E, {0xB2, 0xB3}},
			{0x1F, {0xAB, 0xA4}},
			{0x20, {0xAE, 0xB1}},
			{0x21, {0xB3, 0xA4}},
			{0x22, {0xA0, 0xB2}},
			{0x23, {0xB8, 0xAE}},
			{0x24, {0xB8, 0x7F}},
			{0x25, {0xB1, 0x7F}},
			{0x26, {0x7F, 0xA1}},
			{0x27, {0xA4, 0xAD}},
			{0x28, {0xAC, 0xA4}},
			{0x29, {0xA4, 0x7F, 0xB3}},
			{0x2A, {0x9D, 0x7F}},
			{0x2B, {0xA4, 0xB2}},
			{0x2C, {0xA4, 0x7F, 0xB8, 0xAE, 0xB4}},
			{0x2D, {0xB2, 0xA4}},
			{0x2E, {0xAD, 0xA4}},
			{0x2F, {0x7F, 0xA7}},
			{0x30, {0x88, 0x7F}},
			{0x31, {0xAE, 0xB4, 0xB1}},
			{0x32, {0x98, 0xAE, 0xB4}},
			{0x33, {0xAD, 0xA3}},
			{0x34, {0xAE, 0xB6}},
			{0x35, {0x7F, 0xA2}},
			{0x36, {0x7F, 0xB6, 0xA0}},
			{0x37, {0xAE, 0xAC, 0xA4}},
			{0x38, {0xA0, 0xB1, 0xA4}},
			{0x39, {0x93, 0xA7, 0xA4}},
			{0x3A, {0xB3, 0xC0, 0xB2}},
			{0x3B, {0xB4, 0xB3}},
			{0x3C, {0xAD, 0xB3}},
			{0x3D, {0xB3, 0xA7, 0xA4}},
			{0x3E, {0xB8, 0xAE, 0xB4}},
			{0x3F, {0xA8, 0xAD, 0xA6}},
			{0x40, {0xA7, 0xA0, 0xB3}},
			{0x41, {0xA0, 0xAD, 0xA3}},
			{0x42, {0xA5, 0xAE, 0xB1}},
			{0x43, {0xA0, 0xAB, 0xAB}},
			{0x44, {0xA7, 0xA4, 0xB1, 0xA4}},
			{0x45, {0xB3, 0xA7, 0xA0, 0xB3}},
			{0x46, {0xA7, 0xA0, 0xB5, 0xA4}},
			{0x47, {0xB1, 0xA0, 0xA8, 0xAD}},
			{0x48, {0xB3, 0xA7, 0xA8, 0xB2}},
			{0x49, {0xA8, 0xA6, 0xA7, 0xB3}},
			{0x4A, {0xB6, 0xA8, 0xB3, 0xA7}},
			{0x4B, {0xAE, 0xB4, 0xAB, 0xA3}},
			{0x4C, {0xA0, 0xB3, 0xB3, 0xAB, 0xA4}},
		};

		std::vector<uint8_t> decoded;
		decoded.reserve(length);

		// 3) Walk each byte, decode or pass-through
		for (size_t i = 0; i < length; i++)
		{
			uint8_t b = data[i];

			// If b is in our n-gram map, expand it
			auto it = v9NgramMap.find(b);
			if (it != v9NgramMap.end()) {
				const std::vector<uint8_t>& expansion = it->second;
				decoded.insert(decoded.end(), expansion.begin(), expansion.end());
			}
			else {
				// Not in 0x09..0x51 (or it�s an unlisted code).
				// => treat as a single "character code"
				decoded.push_back(b);
				if (b == 0x52 || b == 0x53) {
					// <DONE> or @ character found, stop decoding
					break;
				}
			}
		}
		return decoded;
	}

}
