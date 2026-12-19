#pragma once

#include "PatcherConstants.h"
#include <cstddef>
#include <functional>
#include <tuple>

// On-disk records from polishedcrystal's macros/ram.asm. Multi-byte fields
// are copied as stored. Game IDs and form values are interpreted by each patch.
class SaveBinary;
class SymbolDatabase;

namespace pokemon_record {

constexpr unsigned PARTY_LENGTH = 6;
constexpr uint8_t PLAIN_FORM = 1;

/// Second personality byte, shared by party, box, Hall of Fame and roamer records.
struct FormFlags {
	static constexpr uint8_t FORM_MASK = 0x1f;
	static constexpr uint8_t EXT_SPECIES = 0x20;
	uint8_t bits;

	/// Read the five-bit form ID without the gender, egg or extended-species flags.
	uint8_t id() const { return bits & FORM_MASK; }

	/// Replace only the form ID, preserving the other three bits.
	void setForm(uint8_t id) { bits = (bits & ~FORM_MASK) | (id & FORM_MASK); }

	/// Combine the species byte with its ninth bit stored in this field.
	uint16_t speciesId(uint8_t species) const {
		return species | ((bits & EXT_SPECIES) ? 0x100 : 0);
	}

	/// Store the ninth species bit alongside the existing gender, egg and form.
	void setSpeciesId(uint8_t& species, uint16_t id) {
		species = static_cast<uint8_t>(id);
		bits = (bits & ~EXT_SPECIES) | ((id & 0x100) ? EXT_SPECIES : 0);
	}
};

struct Personality {
	uint8_t traits; // shiny, ability slot and nature
	FormFlags form;
};

#pragma pack(push, 1)
/// breed_struct, also the prefix of every party_struct.
struct BreedMon {
	uint8_t species;
	uint8_t item;
	uint8_t moves[NUM_MOVES];
	uint16_t id;
	uint8_t exp[3];
	uint8_t evs[6];
	uint8_t dvs[3];
	Personality personality;
	uint8_t pp[NUM_MOVES];
	uint8_t happiness, pkrus, caughtdata, caughtlevel, caughtlocation, level;
};

struct PartyMon {
	BreedMon breedmon;
	uint8_t status, unused;
	uint16_t hp, maxhp, stats[5];
};

/// savemon_struct stores PP Ups in one byte and includes both encoded names.
struct BoxMon {
	uint8_t species;
	uint8_t item;
	uint8_t moves[NUM_MOVES];
	uint16_t id;
	uint8_t exp[3];
	uint8_t evs[6];
	uint8_t dvs[3];
	Personality personality;
	uint8_t ppups;
	uint8_t happiness, pkrus, caughtdata, caughtlevel, caughtlocation, level;
	uint8_t extra[3];
	uint8_t nickname[10];
	uint8_t ot[7];
};

struct HallOfFameMon {
	uint8_t species;
	uint16_t id;
	Personality personality;
	uint8_t level;
	uint8_t nickname[10];
};

struct HallOfFameTeam {
	uint8_t winCount;
	HallOfFameMon party[PARTY_LENGTH];
	uint8_t end;
};

struct Roamer {
	uint8_t species, level, map_group, map_number, hp;
	uint8_t dvs[3];
	Personality personality;
	uint8_t status;

	/// Set both bytes of the roamer's last known map.
	void setMap(std::tuple<uint8_t, uint8_t> map) { std::tie(map_group, map_number) = map; }
};

/// From v8 on, a species and form share their two bytes with an item ID.
struct GrottoContents {
	static constexpr uint8_t POKEMON = 1, ITEM = 2, HIDDEN_ITEM = 3, EMPTY = 4;
	uint8_t type, id;
	FormFlags form;
};
#pragma pack(pop)

static_assert(sizeof(GrottoContents) == 3);
static_assert(sizeof(BreedMon) == 32 && sizeof(PartyMon) == 48 && sizeof(BoxMon) == 49);
static_assert(sizeof(HallOfFameMon) == 16 && sizeof(HallOfFameTeam) == 98 && sizeof(Roamer) == 11);
static_assert(sizeof(Personality) == 2 && offsetof(Personality, form) == 1);
static_assert(offsetof(BreedMon, personality) == 20 && offsetof(BoxMon, personality) == 20);
static_assert(offsetof(Roamer, personality) == 8 && offsetof(HallOfFameMon, personality) == 3);
static_assert(offsetof(BoxMon, nickname) == 32);

/// Visit every checksummed record in all six box regions. When edit returns true,
/// write the record and rebuild its embedded checksum. Each migration decides
/// which species, form and padding values it accepts.
void patchBoxRecords(SaveBinary& save, const SymbolDatabase& symbols, const std::function<bool(BoxMon&)>& edit);

/// Visit the three saved roamers. Write back records changed by the version-specific repair.
void patchRoamers(SaveBinary& save, const SymbolDatabase& symbols, bool (*edit)(Roamer&));

/// Apply a same-version form repair to the six party slots, both Day Care
/// parents and the contest backup. Empty slots are skipped.
void repairPartyAndDayCare(SaveBinary& save, const SymbolDatabase& symbols, bool (*edit)(uint8_t, FormFlags&));

} // namespace pokemon_record
