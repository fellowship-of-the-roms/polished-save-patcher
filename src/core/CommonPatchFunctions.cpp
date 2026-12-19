#include "core/CommonPatchFunctions.h"
#include "core/PokemonRecords.h"
#include <limits>

void SourceDest::copyPlayer(const char* first, const char* end, unsigned lastBytes) {
	const auto start = sourceSym.getPlayerDataAddress(first);
	copyDataBlock(*this, start, destSym.getPlayerDataAddress(first), sourceSym.getPlayerDataAddress(end) + lastBytes - start);
}

void SourceDest::copyPokemon(const char* first, const char* end, unsigned lastBytes) {
	const auto start = sourceSym.getPokemonDataAddress(first);
	copyDataBlock(*this, start, destSym.getPokemonDataAddress(first), sourceSym.getPokemonDataAddress(end) + lastBytes - start);
}

void SourceDest::copyMap(const char* first, const char* end) {
	const auto start = sourceSym.getMapDataAddress(first);
	copyDataBlock(*this, start, destSym.getMapDataAddress(first), sourceSym.getMapDataAddress(end) - start);
}

void SourceDest::copySRAM(const char* first, const char* end, unsigned lastBytes) {
	const auto start = sourceSym.getSRAMAddress(first);
	copyDataBlock(*this, start, destSym.getSRAMAddress(first), sourceSym.getSRAMAddress(end) + lastBytes - start);
}

void clearPaddingV8V9(SourceDest& sd) {
	const auto player = [&](const char* label) { return sd.destSym.getPlayerDataAddress(label); };
	const auto pokemon = [&](const char* label) { return sd.destSym.getPokemonDataAddress(label); };
	const auto gap = [&](uint32_t start, uint32_t end) { clearDataBlock(sd, start, end - start); };
	constexpr unsigned RTC_BYTES = 4; // day, hour, minute, second
	gap(player("wRTC") + RTC_BYTES, player("wDST"));
	gap(player("wTimeOfDayPal") + 1, player("wTimeOfDayPalFlags"));
	gap(player("wPhoneListEnd"), player("wParkBallsRemaining"));
	gap(pokemon("wPartyCount") + 1, pokemon("wPartyMons"));
	gap(pokemon("wUnlockedUnowns") + 1, pokemon("wDayCareMan"));
	gap(pokemon("wRoamMon3") + sizeof(pokemon_record::Roamer), pokemon("wBestMagikarpLengthMm"));
}

void migrateRegisteredItems(SourceDest& sd, uint8_t (*mapItem)(uint8_t)) {
	const auto from = sd.sourceSym.getPokemonDataAddress("wRegisteredItems");
	const auto to = sd.destSym.getPokemonDataAddress("wRegisteredItems");
	for (unsigned slot = 0; slot < REGISTERED_ITEM_SLOTS; ++slot) {
		const auto item = sd.sourceSave.getByte(from + slot);
		const auto mapped = item ? mapItem(item) : 0;
		sd.destSave.setByte(to + slot, mapped == 0xff ? 0 : mapped);
	}
}

// calculate save checksum
uint16_t calculateSaveChecksum(const SaveBinary& save, uint32_t start, uint32_t end) {
	if (start >= end) {
		js_error << "Invalid start and end addresses for calculateSaveChecksum:  " << start << " " << end << std::endl;
		return 0;
	}
	uint16_t checksum = 0;
	for (uint32_t i = start; i < end; i++) {
		checksum += save.getByte(i);
	}
	return checksum;
}

void forEachMailAddress(const SymbolDatabase& symbols, const std::function<void(uint32_t)>& visit) {
	struct MailRegion { const char* symbol; unsigned count; };
	constexpr unsigned MAILBOX_CAPACITY = 10;
	static constexpr MailRegion regions[] = {
		{"sPartyMail", pokemon_record::PARTY_LENGTH}, {"sPartyMailBackup", pokemon_record::PARTY_LENGTH},
		{"sMailbox", MAILBOX_CAPACITY}, {"sMailboxBackup", MAILBOX_CAPACITY},
	};
	for (const auto& region : regions) {
		const auto start = symbols.getSRAMAddress(region.symbol);
		for (unsigned slot = 0; slot < region.count; ++slot) {
			visit(start + slot * sizeof(MailMessage));
		}
	}
}

void convertMailRecords(SaveBinary& save, const SymbolDatabase& symbols, MailMessage (*convert)(const MailMessage&)) {
	SaveBinary::Iterator cursor{save, 0};
	forEachMailAddress(symbols, [&](uint32_t address) {
		const auto letter = loadStruct<MailMessage>(cursor, address);
		writeStruct(cursor, address, convert(letter));
	});
}

void clearCachedSceneScripts(SaveBinary::Iterator& save, const SymbolDatabase& symbols) {
	save.setByte(symbols.getPlayerDataAddress("wCurMapSceneScriptCount"), 0);
	save.setByte(symbols.getPlayerDataAddress("wCurMapCallbackCount"), 0);
	save.setWord(symbols.getPlayerDataAddress("wCurMapSceneScriptPointer"), 0);
}

void repairAlphabeticalDexMode(SaveBinary::Iterator& save, const SymbolDatabase& symbols) {
	// From v8 on, A–Z is a search order. Cursor 2 now opens the Unown page
	// even if it is still locked. National mode keeps the old A–Z numbering.
	constexpr uint8_t ALPHABETICAL_V7 = 2, NATIONAL = 1;
	const auto mode = symbols.getPlayerDataAddress("wPokedexMode");
	if (save.getByte(mode) == ALPHABETICAL_V7) save.setByte(mode, NATIONAL);
}

GameDataBlocks::GameDataBlocks(const SymbolDatabase& symbols)
	: primary{symbols.getSRAMAddress("sGameData"), symbols.getSRAMAddress("sGameDataEnd"),
	          symbols.getSRAMAddress("sChecksum")},
	  backup{symbols.getSRAMAddress("sBackupGameData"), symbols.getSRAMAddress("sBackupGameDataEnd"),
	         symbols.getSRAMAddress("sBackupChecksum")},
	  validLayout(symbols.valid() && primary.begin < primary.end && backup.begin < backup.end &&
	              primary.end - primary.begin == backup.end - backup.begin) {
	if (!validLayout) js_error << "Invalid save layout. No file will be written." << std::endl;
}

bool GameDataBlocks::verify(const SaveBinary& save) const {
	if (!validLayout) return false;
	for (const auto* block : {&primary, &backup}) {
		const auto expected = calculateSaveChecksum(save, block->begin, block->end);
		const auto stored = save.getWord(block->checksum);
		if (stored != expected) {
			if (block == &primary) {
				js_error << "sGameData: " << std::hex << block->begin << std::endl;
				js_error << "sGameDataEnd: " << std::hex << block->end << std::endl;
			}
			js_error << (block == &primary ? "Checksum" : "Backup checksum")
				<< " mismatch! Expected: " << std::hex << expected << ", got: " << stored << std::endl;
			return false;
		}
	}
	return true;
}

bool GameDataBlocks::finish(SaveBinary& target, uint16_t version) const {
	if (!validLayout) return false;
	// Recovery must load the final layout, including changes made after the initial copy.
	// The two option headers and the separate Options3 bytes are outside this span.
	SaveBinary::Iterator from(target, primary.begin);
	SaveBinary::Iterator to(target, backup.begin);
	to.copy(from, primary.end - primary.begin);
	for (const auto& block : {primary, backup}) {
		target.setWord(block.checksum, calculateSaveChecksum(target, block.begin, block.end));
	}
	target.setWordBE(SAVE_VERSION_ABS_ADDRESS, version);
	return true;
}

bool validateSave(const SaveBinary& source, const SymbolDatabase& symbols) {
	// CheckPrimarySaveFile and CheckBackupSaveFile accept both historical first markers.
	const auto recognized = [&](const char* first, const char* second) {
		constexpr uint8_t SAVE_CHECK_VALUE_1 = 97, SAVE_CHECK_VALUE_1_OLD = 99, SAVE_CHECK_VALUE_2 = 127;
		const auto value = source.getByte(symbols.getSRAMAddress(first));
		return (value == SAVE_CHECK_VALUE_1 || value == SAVE_CHECK_VALUE_1_OLD)
			&& source.getByte(symbols.getSRAMAddress(second)) == SAVE_CHECK_VALUE_2;
	};
	if (!recognized("sCheckValue1", "sCheckValue2") && !recognized("sBackupCheckValue1", "sBackupCheckValue2")) {
		js_error << "Neither save copy has the markers required for Continue." << std::endl;
		return false;
	}
	if (!GameDataBlocks(symbols).verify(source)) {
		js_error << "Re-save in the original game before patching." << std::endl;
		return false;
	}
	if (source.getByte(symbols.getSRAMAddress("sWritingBackup")) == 1) {
		js_error << "The save was interrupted while writing its backup. Re-save in the original game before patching." << std::endl;
		return false;
	}
	if (source.getByte(symbols.getPokemonDataAddress("wPartyCount")) > pokemon_record::PARTY_LENGTH) {
		js_error << "Invalid party count." << std::endl;
		return false;
	}
	return true;
}

bool validateUpstairsSave(const SaveBinary& source, const SymbolDatabase& symbols) {
	return validateSave(source, symbols) && checkPokemonCenterUpstairs(source, symbols);
}

bool checkPokemonCenterUpstairs(const SaveBinary& source, const SymbolDatabase& symbols) {
	if (source.getByte(symbols.getMapDataAddress("wMapGroup")) != MON_CENTER_2F_GROUP ||
	    source.getByte(symbols.getMapDataAddress("wMapNumber")) != MON_CENTER_2F_MAP) {
		js_error << "Player is not in the PKMN Center 2nd Floor. Go to where you heal in game, and head upstairs. Then re-save your game and try again." << std::endl;
		return false;
	}
	return true;
}

// copy length bytes from source to dest
void copyDataBlock(SourceDest &sd, uint32_t source, uint32_t dest, int length) {
	if (length <= 0) {
		js_error << "Invalid length for copyDataBlock:  " << length << std::endl;
		return;
	}
	sd.sourceSave.seek(source);
	sd.destSave.seek(dest);
	sd.destSave.copy(sd.sourceSave, length);
}

// copy a single byte from source to dest
void copyDataByte(SourceDest &sd, uint32_t source, uint32_t dest) {
	sd.sourceSave.seek(source);
	sd.destSave.seek(dest);
	sd.destSave.setByte(sd.sourceSave.getByte());
}

// clear (0x00) length bytes starting at dest
void clearDataBlock(SourceDest &sd, uint32_t dest, int length) {
	clearDataBlock(sd.destSave, dest, length);
}

void clearDataBlock(SaveBinary::Iterator &it, uint32_t dest, int length) {
	if (length <= 0) {
		js_error << "Invalid length for clearDataBlock:  " << length << std::endl;
		return;
	}
	it.seek(dest);
	for (int i = 0; i < length; i++) {
		it.setByte(0);
		it.next();
	}
}

// fill length bytes starting at dest with value
void fillDataBlock(SourceDest &sd, uint32_t dest, int length, uint8_t value) {
	if (length <= 0) {
		js_error << "Invalid length for fillDataBlock:  " << length << std::endl;
		return;
	}
	sd.destSave.seek(dest);
	for (int i = 0; i < length; i++) {
		sd.destSave.setByte(value);
		sd.destSave.next();
	}
}

// assert that the iterator is at the specified address
bool assertAddress(const SaveBinary::Iterator &it, uint32_t address) {
	if (it.getAddress() != address) {
		js_error << "Address mismatch: Expected " << std::hex << address << " but got " << it.getAddress() << std::endl;
		return false;
	}
	return true;
}

// calculate the number of bytes needed to store index_size bits
int flag_array(uint32_t index_size) {
	if (index_size <= 0) {
		js_error << "Invalid index_size for flag_array:  " << index_size << std::endl;
		return 0;
	}
	return (index_size + 7) / 8;
}

// set the specified bit based on bit index in the flag array from the base address
void setFlagBit(SaveBinary::Iterator &it, uint32_t baseAddress, int bitIndex) {
	if (bitIndex < 0) {
		js_error << "Invalid bitIndex for setFlagBit:  " << bitIndex << std::endl;
		return;
	}
	it.setBit(baseAddress + (bitIndex / 8), bitIndex % 8);
}


// clear the specified bit based on bit index in the flag array from the base address
void clearFlagBit(SaveBinary::Iterator &it, uint32_t baseAddress, int bitIndex) {
	if (bitIndex < 0) {
		js_error << "Invalid bitIndex for clearFlagBit:  " << bitIndex << std::endl;
		return;
	}
	it.resetBit(baseAddress + (bitIndex / 8), bitIndex % 8);
}

void writeFlagBit(SaveBinary::Iterator &it, uint32_t baseAddress, int bitIndex, bool value) {
	if (value) {
		setFlagBit(it, baseAddress, bitIndex);
	} else {
		clearFlagBit(it, baseAddress, bitIndex);
	}
}

// check if the specified bit based on bit index in the flag array from the base address is set
bool isFlagBitSet(SaveBinary::Iterator &it, uint32_t baseAddress, int bitIndex) {
	if (bitIndex < 0) {
		js_error << "Invalid bitIndex for isFlagBitSet:  " << bitIndex << std::endl;
		return false;
	}
	return it.getBit(baseAddress + (bitIndex / 8), bitIndex % 8);
}

namespace {
// The ROM gives the name bytes different weights and stores the checksum MSB first.
constexpr unsigned BOX_NAMES_OFFSET = offsetof(pokemon_record::BoxMon, nickname);
constexpr unsigned CHECKSUM_BITS = std::numeric_limits<uint16_t>::digits;
constexpr uint8_t NAME_DATA_MASK = 0x7f, CHECKSUM_BIT = 0x80;
constexpr unsigned CHECKSUM_PADDING = BOX_NAMES_OFFSET + CHECKSUM_BITS;
static_assert(CHECKSUM_PADDING + 1 == sizeof(pokemon_record::BoxMon));
} // namespace

uint16_t calculateNewboxChecksum(const SaveBinary& save, uint32_t startAddress) {
	uint16_t checksum = 127; // initial sum in the ROM's newbox routine
	for (unsigned i = 0; i < BOX_NAMES_OFFSET; ++i) {
		checksum += save.getByte(startAddress + i) * (i + 1);
	}
	for (unsigned i = BOX_NAMES_OFFSET; i < sizeof(pokemon_record::BoxMon); ++i) {
		checksum += (save.getByte(startAddress + i) & NAME_DATA_MASK) * (i + 2);
	}
	return checksum;
}

uint16_t extractStoredNewboxChecksum(const SaveBinary& save, uint32_t startAddress) {
	uint16_t checksum = 0;
	for (unsigned bit = 0; bit < CHECKSUM_BITS; ++bit) {
		const bool set = save.getByte(startAddress + BOX_NAMES_OFFSET + bit) & CHECKSUM_BIT;
		checksum = (checksum << 1) | set;
	}
	return checksum;
}

bool newboxChecksumMatches(const SaveBinary& save, uint32_t startAddress) {
	// ChecksumTempMon compares all 17 high bits, including the zero after the sum.
	if (save.getByte(startAddress + CHECKSUM_PADDING) & CHECKSUM_BIT) return false;
	return calculateNewboxChecksum(save, startAddress) == extractStoredNewboxChecksum(save, startAddress);
}

void writeNewboxChecksum(SaveBinary& save, uint32_t startAddress) {
	const auto checksum = calculateNewboxChecksum(save, startAddress);
	for (unsigned bit = 0; bit < CHECKSUM_BITS; ++bit) {
		const auto address = startAddress + BOX_NAMES_OFFSET + bit;
		const auto name = save.getByte(address) & NAME_DATA_MASK;
		const bool set = checksum & (1u << (CHECKSUM_BITS - 1 - bit));
		save.setByte(address, name | (set ? CHECKSUM_BIT : 0));
	}
	const auto padding = startAddress + CHECKSUM_PADDING;
	save.setByte(padding, save.getByte(padding) & NAME_DATA_MASK);
}
