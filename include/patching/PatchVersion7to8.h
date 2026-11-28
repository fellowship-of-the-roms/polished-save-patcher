#ifndef PATCHVERSION7TO8_H
#define PATCHVERSION7TO8_H

#include "core/SaveBinary.h"
#include "core/PokemonRecords.h"
#include "core/SymbolDatabase.h"
#include "core/PatcherConstants.h"
#include "core/CommonPatchFunctions.h"

namespace patchVersion7to8Namespace {
	constexpr int NUM_OBJECT_STRUCTS = 13;
	constexpr int OBJECT_PALETTE_V7 = 0x06;
	constexpr int OBJECT_LENGTH_V7 = 0x21;
	constexpr int OBJECT_LENGTH_V8 = 0x22;
	constexpr int NUM_KEY_ITEMS_V7 = 0x1D;
	constexpr int NUM_APRICORNS = 0x07;
	constexpr int NUM_EVENTS = 0x8ff;
	constexpr int NUM_FRUIT_TREES_V7 = 0x23;
	constexpr int NUM_FRUIT_TREES_V8 = 0x2e;
	constexpr int NUM_LANDMARKS_V8 = 0x91;
	constexpr int CONTACT_LIST_SIZE_V7 = 30;
	constexpr int NUM_PHONE_CONTACTS_V8 = 0x25;
	constexpr int NUM_SPAWNS_V7 = 30;
	constexpr int NUM_SPAWNS_V8 = 34;
	constexpr int PARTYMON_STRUCT_LENGTH = 0x30;
	constexpr int PARTY_LENGTH = 6;
	constexpr int PLAYER_NAME_LENGTH = 8;
	constexpr int MON_NAME_LENGTH = 11;
	constexpr uint8_t CAUGHT_TIME_MASK = 0b01100000;
	constexpr uint8_t CAUGHT_BALL_MASK = 0b00011111;
	constexpr int NUM_POKEMON_V7 = 0xfe;
	constexpr int NUM_UNIQUE_POKEMON_V8 = 0x188;
	constexpr int MONDB_ENTRIES_V7 = 167;
	constexpr int MONDB_ENTRIES_A_V8 = 167;
	constexpr int MONDB_ENTRIES_B_V8 = 28;
	constexpr int MONDB_ENTRIES_C_V8 = 12;
	constexpr int MONDB_ENTRIES_V8 = MONDB_ENTRIES_A_V8 + MONDB_ENTRIES_B_V8 + MONDB_ENTRIES_C_V8;
	constexpr int MONS_PER_BOX = 20;
	constexpr int MIN_MONDB_SLACK = 10;
	constexpr int NUM_BOXES_V7 = (MONDB_ENTRIES_V7 * 2 - MIN_MONDB_SLACK) / MONS_PER_BOX;
	constexpr int NUM_BOXES_V8 = (MONDB_ENTRIES_V8 * 2 - MIN_MONDB_SLACK) / MONS_PER_BOX;
	constexpr int BOX_NAME_LENGTH = 9;
	constexpr int NEWBOX_SIZE = MONS_PER_BOX + ((MONS_PER_BOX + 7) / 8) + BOX_NAME_LENGTH + 1;
	constexpr int BATTLETOWER_PARTYDATA_SIZE = 6;
	constexpr int NUM_HOF_TEAMS_V8 = 10;
	constexpr uint16_t INVALID_SPECIES = -1;
	constexpr uint16_t INVALID_EVENT_FLAG = -1;
	constexpr uint8_t MAGIKARP_V8 = 0x81;
	constexpr uint8_t GYARADOS_V8 = 0x82;
	constexpr uint8_t GYARADOS_RED_FORM_V7 = 0x11;
	constexpr uint8_t GYARADOS_RED_FORM_V8 = 0x15;
	constexpr uint8_t PIKACHU_V8 = 0x19;
	constexpr uint8_t PIKACHU_SURF_FORM_V7 = 0x03;
	constexpr uint8_t PIKACHU_FLY_FORM_V7 = 0x02;
	constexpr uint8_t SURF_V7 = 0x39;
	constexpr uint8_t FLY_V7 = 0x13;
	constexpr int AFFECTION_OPT = 5;
	constexpr int EVS_OPT_CLASSIC = 1;
	constexpr int RESET_INIT_OPTS = 7;
	constexpr uint16_t HO_OH_V8 = 0xfa;
	constexpr uint16_t LUGIA_V8 = 0xf9;
	constexpr uint16_t RAIKOU_V8 = 0xf3;
	constexpr uint16_t ENTEI_V8 = 0xf4;
	constexpr uint16_t SUICUNE_V8 = 0xf5;
	constexpr uint16_t ARTICUNO_V8 = 0x90;
	constexpr uint16_t ZAPDOS_V8 = 0x91;
	constexpr uint16_t MOLTRES_V8 = 0x92;
	constexpr uint16_t MEW_V8 = 0x97;
	constexpr uint16_t MEWTWO_V8 = 0x96;
	constexpr uint16_t CELEBI_V8 = 0xfb;
	constexpr uint16_t SUDOWOODO_V8 = 0xb9;
	constexpr int EVENT_CRYS_IN_NAVEL_ROCK = 0x108;
	constexpr std::pair<uint8_t, uint8_t> SHAMOUTI_POKECENTER_1F = { 31, 8 };
	using breedmon_struct_v8 = pokemon_record::BreedMon;
	using party_struct_v8 = pokemon_record::PartyMon;
	using savemon_struct_v8 = pokemon_record::BoxMon;
	using hofmon_struct_v8 = pokemon_record::HallOfFameMon;
	using roam_struct_v8 = pokemon_record::Roamer;

	using mailmsg_struct_v8 = MailMessage;

	/// Converts a version 7 key item to a version 8 key item.
	uint8_t mapV7KeyItemToV8(uint8_t v7);

	/// Converts a version 7 item to a version 8 item.
	uint8_t mapV7ItemToV8(uint8_t v7);

	/// Converts a version 7 event flag to a version 8 event flag.
	uint16_t mapV7EventFlagToV8(uint16_t v7);

	/// Converts a version 7 landmark to a version 8 landmark.
	uint8_t mapV7LandmarkToV8(uint8_t v7);

	/// Converts a version 7 spawn to a version 8 spawn.
	uint8_t mapV7SpawnToV8(uint8_t v7);

	/// Converts a version 7 Pokémon index to a version 8 Pokémon index.
	uint16_t mapV7PkmnToV8(uint16_t v7);

	/// Struct for hashing tuples.
	struct TupleHash {
		template <typename T>
		std::size_t operator()(const T& tuple) const {
			auto [first, second] = tuple;
			return std::hash<unsigned char>()(first) ^ std::hash<unsigned char>()(second);
		}
	};

	/// Converts a version 7 (uint8_t group, uint8_t map) tuple to a version 8 (uint8_t group, uint8_t map) tuple.
	std::tuple<uint8_t, uint8_t> mapv7toV8(uint8_t v7_group, uint8_t v7_map);

	/// Converts a version 7 (uint16_t species, uint8_t form) tuple to a version 8 uint16_t extspecies.
	uint16_t mapV7SpeciesFormToV8Extspecies(uint16_t species, uint8_t form);

	/// Converts a version 7 magikarp form to a version 8 magikarp form.
	uint8_t mapV7MagikarpFormToV8(uint8_t v7);

	/// Converts a version 7 theme to a version 8 theme.
	uint8_t mapV7ThemeToV8(uint8_t v7);

	/// Converts a version 7 char to a version 8 char.
	uint8_t mapV7CharToV8(uint8_t v7);

	/// Writes the default box name for the given box number.
	void writeDefaultBoxName(SaveBinary::Iterator& it, int boxNum);

	/// Migrate the newbox box data from version 7 to version 8.
	void migrateBoxData(SourceDest& sd, const std::string& prefix);

	/// Remap item IDs and preserve quantities in a counted inventory list.
	void convertItemList(SourceDest& sd, uint32_t numItemsAddr7, uint32_t itemsAddr7, uint32_t numItemsAddr8, uint32_t itemsAddr8, const std::string& itemListName);

	/// Helper to map a map group/number pair.
	void mapAndWriteMapGroupNumber(SourceDest& sd, uint32_t mapGroupAddr7, uint32_t mapGroupAddr8, uint32_t mapNumberAddr7, uint32_t mapNumberAddr8, const std::string& mapName);

	/// Rebuild the v8 save layout, convert Pokémon and items, and reconstruct the Pokédex.
	bool patchVersion7to8(SaveBinary& save7, SaveBinary& save8);

	/// Translate a checksummed box record and collect its v8 Pokédex evidence.
	savemon_struct_v8 convertSavemonV7toV8(const savemon_struct_v8& savemon, std::vector<uint16_t>& seen_mons, std::vector<uint16_t>& caught_mons);

	/// Translate Day Care Pokémon data and collect its special-form dex evidence.
	breedmon_struct_v8 convertBreedmonV7toV8(const breedmon_struct_v8& breedmon, std::vector<uint16_t>& seen_mons, std::vector<uint16_t>& caught_mons);

	/// Convert the party record’s breed data while retaining its battle stats.
	party_struct_v8 convertPartyV7toV8(const party_struct_v8& party, std::vector<uint16_t>& seen_mons, std::vector<uint16_t>& caught_mons);

	/// Translate a Hall of Fame entry and collect form evidence available without a move list.
	hofmon_struct_v8 convertHofmonV7toV8(const hofmon_struct_v8& hofmon, std::vector<uint16_t>& seen_mons, std::vector<uint16_t>& caught_mons);

	/// Translate a roaming Pokémon’s species, form and map.
	roam_struct_v8 convertRoamV7toV8(const roam_struct_v8& roam);

	/// Translate v7 mail message and author characters into the v8 encoding.
	mailmsg_struct_v8 convertMailmsgV7toV8(const mailmsg_struct_v8& mailmsg);

}

#endif
