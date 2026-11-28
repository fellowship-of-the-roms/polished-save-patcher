#include "patching/SavedText.h"
#include "core/CommonPatchFunctions.h"
#include "core/PokemonRecords.h"
#include <initializer_list>
#include <string_view>

namespace saved_text {
namespace {
constexpr uint8_t END = 0x53, V7_STAR = 0xf6, STAR = 0xec;
constexpr unsigned NAME_LENGTH = 11, TRAINER_LENGTH = 8, BOX_NAME_LENGTH = 9;

// Compare through the terminator. InitName may leave unrelated bytes after it.
void replaceDefault(SaveBinary& save, uint32_t address, std::initializer_list<uint8_t> encoded,
                    std::string_view spelling) {
	auto cursor = address;
	for (const auto byte : encoded) {
		if (save.getByte(cursor++) != byte) return;
	}
	if (save.getByte(cursor) != END) return;
	for (const char letter : spelling) {
		const auto glyph = letter < 'a' ? 0x80 + letter - 'A' : 0xa0 + letter - 'a';
		save.setByte(address++, glyph);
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
	constexpr unsigned BOXES = 20, MAILBOX_CAPACITY = 10, LINK_RECORDS = 5;
	column("sNewBox1Name", "sNewBox2Name", BOXES, BOX_NAME_LENGTH);
	column("sBackupNewBox1Name", "sBackupNewBox2Name", BOXES, BOX_NAME_LENGTH);
	column("sLinkBattleRecord1Name", "sLinkBattleRecord2Name", LINK_RECORDS, NAME_LENGTH - 1);
	column("sPartyMon1MailAuthor", "sPartyMon2MailAuthor", pokemon_record::PARTY_LENGTH, TRAINER_LENGTH);
	column("sPartyMon1MailBackupAuthor", "sPartyMon2MailBackupAuthor", pokemon_record::PARTY_LENGTH, TRAINER_LENGTH);
	column("sMailbox1Author", "sMailbox2Author", MAILBOX_CAPACITY, TRAINER_LENGTH);
	column("sMailbox1BackupAuthor", "sMailbox2BackupAuthor", MAILBOX_CAPACITY, TRAINER_LENGTH);

	using namespace pokemon_record;
	for (auto team = symbols.getSRAMAddress("sHallOfFame"); team < symbols.getSRAMAddress("sHallOfFameEnd");
	     team += sizeof(HallOfFameTeam)) {
		auto mon = team + offsetof(HallOfFameTeam, party);
		for (unsigned i = 0; i < PARTY_LENGTH; ++i, mon += sizeof(HallOfFameMon))
			repairStars(save, mon + offsetof(HallOfFameMon, nickname), sizeof(HallOfFameMon::nickname));
	}
	patchBoxRecords(save, symbols, [](BoxMon& mon) {
		if (mon.ot[sizeof(mon.ot) - 1] & 0x80) return false; // Invalid checksum padding
		const bool nickname = repairPackedStars(mon.nickname);
		return repairPackedStars(mon.ot) || nickname;
	});
}
}
