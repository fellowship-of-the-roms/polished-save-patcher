#include "patching/SavedText.h"
#include "core/CommonPatchFunctions.h"
#include "core/PokemonRecords.h"
#include <algorithm>
#include <initializer_list>
#include <iterator>
#include <string_view>

namespace saved_text {
namespace {
constexpr uint8_t END = 0x53, V7_STAR = 0xf6, STAR = 0xec;
constexpr unsigned NAME_LENGTH = 11, TRAINER_LENGTH = 8, BOX_NAME_LENGTH = 9;

constexpr uint8_t letterGlyph(char letter) {
	return letter < 'a' ? 0x80 + letter - 'A' : 0xa0 + letter - 'a';
}

// Compare through the terminator. InitName may leave unrelated bytes after it.
void replaceDefault(SaveBinary& save, uint32_t address, std::initializer_list<uint8_t> encoded,
                    std::string_view spelling) {
	auto cursor = address;
	for (const auto byte : encoded) {
		if (save.getByte(cursor++) != byte) return;
	}
	if (save.getByte(cursor) != END) return;
	for (const char letter : spelling) {
		save.setByte(address++, letterGlyph(letter));
	}
	save.setByte(address, END);
}

void repairStars(SaveBinary& save, uint32_t address, unsigned length) {
	for (unsigned i = 0; i < length; ++i) {
		const auto byte = save.getByte(address + i);
		if (byte == END || byte == 0) break;
		if (byte == V7_STAR) save.setByte(address + i, STAR);
	}
}

// BoxMon stores seven data bits per character, with checksum bits in bit 7.
template<size_t N>
bool repairPackedStars(uint8_t (&name)[N]) {
	constexpr uint8_t DATA = 0x7f, PACKED_END = 0x7b, PACKED_NULL = 0x7c;
	bool changed = false;
	for (auto& byte : name) {
		const auto glyph = byte & DATA;
		if (glyph == PACKED_END || glyph == PACKED_NULL) break;
		if (glyph == (V7_STAR & DATA)) {
			byte = (byte & ~DATA) | (STAR & DATA);
			changed = true;
		}
	}
	return changed;
}
}

MailMessage expandV9Mail(const MailMessage& mail) {
	// v9 charmap.asm in byte order. The Poké and Pokémon tokens at $4d/$4e
	// still print through NgramStrings. Keep them and all control codes intact.
	constexpr uint8_t FIRST_GROUP = 0x09, POKE = 0x4d, DONE = 0x52;
	constexpr uint8_t SPACE = 0x7f, COMMA = 0x9d, APOSTROPHE_S = 0xc5;
	static constexpr std::string_view groups[] = {
		"e ", " t", "ou", "in", "th", "he", "t ", "er", "on", "re", "s ", "at", "an", "to", "ha", "ng",
		"it", "is", "ea", "ve", "ar", "st", "le", "or", "te", "as", "yo", "y ", "r ", " b", "en", "me",
		"e t", ", ", "es", "e you", "se", "ne", " h", "I ", "our", "You", "nd", "ow", " c", " wa", "ome",
		"are", "The", "t's", "ut", "nt", "the", "you", "ing", "hat", "and", "for", "all", "here", "that",
		"have", "rain", "this", "ight", "with", "ould", "attle",
	};
	static_assert(std::size(groups) == POKE - FIRST_GROUP);

	auto result = mail;
	std::fill(std::begin(result.message), std::end(result.message), 0);
	size_t count = 0;
	auto emit = [&](uint8_t glyph) {
		if (count < sizeof(result.message)) result.message[count] = glyph;
		++count;
	};
	for (const auto byte : mail.message) {
		if (byte < FIRST_GROUP || byte >= POKE) {
			emit(byte);
			if (byte == DONE || byte == END) break;
			continue;
		}
		const auto text = groups[byte - FIRST_GROUP];
		for (size_t i = 0; i < text.size(); ++i) {
			switch (text[i]) {
			case ' ': emit(SPACE); break;
			case ',': emit(COMMA); break;
			case '\'': emit(APOSTROPHE_S); ++i; break; // 's is a single tile
			default: emit(letterGlyph(text[i])); break;
			}
		}
	}
	if (count > sizeof(result.message)) {
		js_warning << "Expanded mail exceeds the fixed message length. Keeping the first "
		           << sizeof(result.message) << " tiles." << std::endl;
	}
	return result;
}

void repairV7TrendyPhrase(SaveBinary& save, const SymbolDatabase& symbols) {
	// v7 stored "No" + "thing". In v8 the same token expands to "attle".
	replaceDefault(save, symbols.getPlayerDataAddress("wTrendyPhrase"), {0x8d, 0xae, 0x4c}, "Nothing");
}

void repairDefaultNames(SaveBinary& save, const SymbolDatabase& symbols) {
	repairV7TrendyPhrase(save, symbols);
	const auto phrase = symbols.getPlayerDataAddress("wTrendyPhrase");
	replaceDefault(save, phrase, {0x8d, 0xae, 0x0d, 0x3f}, "Nothing"); // v8/v9: No + th + ing
	replaceDefault(save, phrase, {0x8d, 0xae, 0x0b, 0x40}, "Nothing"); // early v10, before rawchar
	replaceDefault(save, phrase, {0x8f, 0xb1, 0x1a, 0xac}, "Prism"); // v7–v9: is
	replaceDefault(save, phrase, {0x8f, 0xb1, 0x2a, 0xac}, "Prism"); // v10: is
	const auto rival = symbols.getPlayerDataAddress("wRivalName");
	replaceDefault(save, rival, {0x92, 0xa8, 0xab, 0x1c, 0xb1}, "Silver"); // v7–v9: Sil + ve + r
	replaceDefault(save, rival, {0x92, 0xa8, 0xab, 0xb5, 0x0e}, "Silver"); // early v10: Silv + er
}

void repairV7Stars(SaveBinary& save, const SymbolDatabase& symbols) {
	for (auto name : {"wPlayerName", "wRivalName", "wBackupName", "wTrendyPhrase"})
		repairStars(save, symbols.getPlayerDataAddress(name), NAME_LENGTH);
	repairStars(save, symbols.getPokemonDataAddress("wMagikarpRecordHoldersName"), NAME_LENGTH);
	for (auto name : {"wBreedMon1Nickname", "wBreedMon2Nickname", "wLevelUpMonNickname"})
		repairStars(save, symbols.getPokemonDataAddress(name), NAME_LENGTH);
	for (auto name : {"wBreedMon1OT", "wBreedMon2OT", "wLevelUpMonOT"})
		repairStars(save, symbols.getPokemonDataAddress(name), TRAINER_LENGTH);
	const auto firstOT = symbols.getPokemonDataAddress("wPartyMon1OT");
	const auto otStride = symbols.getPokemonDataAddress("wPartyMon2OT") - firstOT; // three extra data bytes after each OT
	for (unsigned i = 0; i < pokemon_record::PARTY_LENGTH; ++i) {
		repairStars(save, symbols.getPokemonDataAddress("wPartyMon1Nickname") + i * NAME_LENGTH, NAME_LENGTH);
		repairStars(save, firstOT + i * otStride, TRAINER_LENGTH);
	}

	// Traverse each SRAM table with its own stride. This also visits independently
	// saved mail and box metadata backups.
	const auto column = [&](const char* first, const char* second, unsigned count, unsigned length) {
		const auto start = symbols.getSRAMAddress(first);
		const auto stride = symbols.getSRAMAddress(second) - start;
		for (unsigned i = 0; i < count; ++i) repairStars(save, start + i * stride, length);
	};
	constexpr unsigned BOXES = 20, LINK_RECORDS = 5;
	column("sNewBox1Name", "sNewBox2Name", BOXES, BOX_NAME_LENGTH);
	column("sBackupNewBox1Name", "sBackupNewBox2Name", BOXES, BOX_NAME_LENGTH);
	column("sLinkBattleRecord1Name", "sLinkBattleRecord2Name", LINK_RECORDS, NAME_LENGTH - 1);
	forEachMailAddress(symbols, [&](uint32_t address) {
		repairStars(save, address + offsetof(MailMessage, author), sizeof(MailMessage::author));
	});

	using namespace pokemon_record;
	for (auto team = symbols.getSRAMAddress("sHallOfFame"); team < symbols.getSRAMAddress("sHallOfFameEnd");
	     team += sizeof(HallOfFameTeam)) {
		auto mon = team + offsetof(HallOfFameTeam, party);
		for (unsigned i = 0; i < PARTY_LENGTH; ++i, mon += sizeof(HallOfFameMon))
			repairStars(save, mon + offsetof(HallOfFameMon, nickname), sizeof(HallOfFameMon::nickname));
	}
	patchBoxRecords(save, symbols, [](BoxMon& mon) {
		const bool nickname = repairPackedStars(mon.nickname);
		return repairPackedStars(mon.ot) || nickname;
	});
}
}
