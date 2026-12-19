#include "patching/SavedSprites.h"
#include "core/SaveBinary.h"
#include "core/SymbolDatabase.h"

namespace {
// wVariableSprites is indexed relative to SPRITE_VARS. The order is stable
// even when the sprite constants change. v8 adds the final link trainer.
enum Slot {
	CONSOLE, LEFT_DOLL, RIGHT_DOLL, BIG_DOLL,
	GYM_1, GYM_2, GYM_3, GYM_4, COPYCAT, JANINE_IMPERSONATOR, LINK_TRAINER
};

constexpr uint8_t V7_LEFT_DOLL = 0xf1, V7_RIGHT_DOLL = 0xf2;
constexpr uint8_t V9_CUTE_GIRL = 0x64, V9_LASS = 0x73, V9_PICNICKER = 0x7a;
constexpr uint8_t V9_SCHOOLBOY = 0x86, V9_CRYS = 0xc6;
constexpr uint8_t V10_MON_ICON = 0xef, V11_MON_ICON = 0xee;

// Some different decorations share an ID across the two layouts. Use the
// selected decoration to distinguish an old sprite from an already fixed one.
struct Decoration {
	uint8_t id, spriteV9;
};
// Pairs from data/decorations/attributes.asm and constants/sprite_constants.asm.
constexpr Decoration consoles[] = {
	{0x16, 0xb6}, {0x17, 0xb7}, {0x18, 0xb8}, {0x19, 0xb9} // SNES, N64, GameCube, Wii
};
constexpr Decoration bigDolls[] = {
	{0x1b, 0xab}, {0x1c, 0xad}, {0x1d, 0xac} // Snorlax, Onix, Lapras
};
constexpr Decoration ornaments[] = {
	{0x21, 0xa9}, {0x3d, 0xbb}, {0x3e, 0xba} // Surfing Pikachu, Gold Trophy, Silver Trophy
};
}

void migrateVariableSprites(SaveBinary& save, const SymbolDatabase& symbols, unsigned sourceVersion) {
	const auto base = symbols.getPlayerDataAddress("wVariableSprites");
	auto replace = [&](Slot slot, uint8_t old, uint8_t updated) {
		if (save.getByte(base + slot) == old) save.setByte(base + slot, updated);
	};
	if (sourceVersion == 7) {
		// This address held wEnteredMapFromContinue before it moved.
		save.setByte(base + LINK_TRAINER, 0);
	}
	replace(LEFT_DOLL, V7_LEFT_DOLL, V7_LEFT_DOLL - 1);
	replace(RIGHT_DOLL, V7_RIGHT_DOLL, V7_RIGHT_DOLL - 1);
	if (sourceVersion < 9) return;

	// v10 inserted Mary. Older patches left the prior IDs in v10 saves.
	// Only update values legal for that slot in v9 and obsolete there in v10.
	// Janine's disguise and the player avatars Chris and Kris never moved.
	auto shift = [&](Slot slot, uint8_t sprite) { replace(slot, sprite, sprite + 1); };
	for (auto slot : {GYM_1, GYM_2, GYM_3, JANINE_IMPERSONATOR}) shift(slot, V9_CUTE_GIRL);
	for (auto slot : {GYM_1, GYM_2, COPYCAT}) shift(slot, V9_LASS);
	shift(GYM_3, V9_PICNICKER);
	shift(GYM_4, V9_SCHOOLBOY);
	shift(COPYCAT, V9_CRYS);
	shift(LINK_TRAINER, V9_CRYS);

	auto decoration = [&](Slot slot, const char* field, const auto& choices) {
		const auto selected = save.getByte(symbols.getPlayerDataAddress(field));
		for (const auto& choice : choices) {
			if (selected == choice.id) shift(slot, choice.spriteV9);
		}
	};
	decoration(CONSOLE, "wDecoConsole", consoles);
	decoration(LEFT_DOLL, "wDecoLeftOrnament", ornaments);
	decoration(RIGHT_DOLL, "wDecoRightOrnament", ornaments);
	decoration(BIG_DOLL, "wDecoBigDoll", bigDolls);

	if (sourceVersion == 10) {
		// Aquarium sprites took the old generic Pokémon icon ID in v11.
		const auto end = symbols.getPlayerDataAddress("wStatusFlags3");
		for (auto pos = base; pos < end; ++pos) {
			if (save.getByte(pos) == V10_MON_ICON) save.setByte(pos, V11_MON_ICON);
		}
	}
}
