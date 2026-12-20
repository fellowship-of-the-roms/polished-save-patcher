#ifndef COMMON_PATCH_FUNCTIONS_H
#define COMMON_PATCH_FUNCTIONS_H
#include <cstring>
#include <functional>
#include <type_traits>
#include "SaveBinary.h"
#include "SymbolDatabase.h"
#include "PatcherConstants.h"
#include "Logging.h"

/// Cursors and symbol layouts for a migration between different save versions.
struct SourceDest {
	SaveBinary::Iterator &sourceSave;
	SaveBinary::Iterator &destSave;
	const SymbolDatabase &sourceSym;
	const SymbolDatabase &destSym;

	/// Copy a source interval [first, end) to the same named field in the
	/// destination. Include the last field's width if there is no end label.
	void copyPlayer(const char* first, const char* end, unsigned lastBytes = 0);
	void copyPokemon(const char* first, const char* end, unsigned lastBytes = 0);
	void copyMap(const char* first, const char* end);
	void copySRAM(const char* first, const char* end, unsigned lastBytes = 0);
};

/// Validate the ROM's Continue markers, checksums, backup status and party size.
bool validateSave(const SaveBinary& source, const SymbolDatabase& symbols);

/// Require a complete save taken upstairs in a Pokémon Center.
bool validateUpstairsSave(const SaveBinary& source, const SymbolDatabase& symbols);

/// Check the saved map against the shared upstairs Pokémon Center location.
bool checkPokemonCenterUpstairs(const SaveBinary& source, const SymbolDatabase& symbols);

/// Counted inventory pockets store item/quantity pairs followed by one terminator.
struct ItemPocket {
	const char *count, *items, *end;
	static constexpr uint8_t TERMINATOR = 0xff;
	struct Stack { uint8_t item, quantity; };
};
static_assert(sizeof(ItemPocket::Stack) == 2);
inline constexpr ItemPocket BAG_ITEMS{"wNumItems", "wItems", "wItemsEnd"};
inline constexpr ItemPocket PC_ITEMS{"wNumPCItems", "wPCItems", "wPCItemsEnd"};

/// mailmsg in macros/ram.asm. The text encoding can change independently of these byte widths.
#pragma pack(push, 1)
struct MailMessage {
	uint8_t message[32], message_end, author[8];
	uint16_t nationality, author_id;
	uint8_t species, type;
};
#pragma pack(pop)
static_assert(sizeof(MailMessage) == 47);

/// Visit party and mailbox letters in both independent mail areas.
void forEachMailAddress(const SymbolDatabase& symbols, const std::function<void(uint32_t)>& visit);
/// Convert complete letters after copying them to the destination layout.
void convertMailRecords(SaveBinary& save, const SymbolDatabase& symbols, MailMessage (*convert)(const MailMessage&));

/// Pre-v11 Continue restores saved scene pointers. Clear them and their counts before resuming.
void clearCachedSceneScripts(SaveBinary::Iterator& save, const SymbolDatabase& symbols);

/// Map the v7 A–Z listing to National numbering, including previously upgraded saves.
void repairAlphabeticalDexMode(SaveBinary::Iterator& save, const SymbolDatabase& symbols);

/// Clear the shared padding in the v8 and v9 layouts after relocating the saved fields.
void clearPaddingV8V9(SourceDest& sd);

/// Translate occupied Select shortcuts. Empty or unrecognized entries stay empty.
void migrateRegisteredItems(SourceDest& sd, uint8_t (*mapItem)(uint8_t));

/// A checksummed SRAM span. The end address is exclusive.
struct SaveChecksumBlock {
	uint32_t begin, end, checksum;
};

/// Resolve both independently checksummed game-data copies for one ROM revision.
struct GameDataBlocks {
	explicit GameDataBlocks(const SymbolDatabase& symbols);
	SaveChecksumBlock primary, backup;

	/// Verify each stored sum against its own data and report a mismatched copy.
	bool verify(const SaveBinary& save) const;
	/// Mirror the finished game data, sign both copies and stamp the save version.
	[[nodiscard]] bool finish(SaveBinary& target, uint16_t version) const;

private:
	bool validLayout;
};

/// Sum the bytes in [start, end) modulo 65536.
uint16_t calculateSaveChecksum(const SaveBinary& save, uint32_t start, uint32_t end);

/// Copy length bytes from source to dest.
void copyDataBlock(SourceDest &sd, uint32_t source, uint32_t dest, int length);

/// Copy a single byte from source to dest.
void copyDataByte(SourceDest &sd, uint32_t source, uint32_t dest);

/// Clear (0x00) length bytes starting at dest.
void clearDataBlock(SourceDest &sd, uint32_t dest, int length);
void clearDataBlock(SaveBinary::Iterator &it, uint32_t dest, int length);

/// Fill length bytes starting at dest with value.
void fillDataBlock(SourceDest &sd, uint32_t dest, int length, uint8_t value);

/// Assert that the iterator is at the specified address.
bool assertAddress(const SaveBinary::Iterator &it, uint32_t address);

/// Calculate the number of bytes needed to store index_size bits.
int flag_array(uint32_t index_size);

/// Set the specified bit based on bit index in the flag array from the base address.
void setFlagBit(SaveBinary::Iterator &it, uint32_t baseAddress, int bitIndex);

/// Clear the specified bit based on bit index in the flag array from the base address.
void clearFlagBit(SaveBinary::Iterator &it, uint32_t baseAddress, int bitIndex);

/// Set or clear the indexed flag while preserving neighboring bits.
void writeFlagBit(SaveBinary::Iterator &it, uint32_t baseAddress, int bitIndex, bool value);

/// Check if the specified bit based on bit index in the flag array from the base address is set.
bool isFlagBitSet(SaveBinary::Iterator &it, uint32_t baseAddress, int bitIndex);

/// Compute the weighted checksum of the 49-byte box record, masking the name high bits.
uint16_t calculateNewboxChecksum(const SaveBinary& save, uint32_t startAddress);

/// Read the sixteen checksum bits embedded in the encoded names.
uint16_t extractStoredNewboxChecksum(const SaveBinary& save, uint32_t startAddress);

/// Check both the 16-bit sum and its zero padding bit, as the PC does on load.
bool newboxChecksumMatches(const SaveBinary& save, uint32_t startAddress);

/// Store the sixteen checksum bits and zero padding in the high bits of the names.
void writeNewboxChecksum(SaveBinary& save, uint32_t startAddress);

/// Read a packed record at address and leave the cursor just past its last byte.
template <typename T>
T loadStruct(SaveBinary::Iterator& it, uint32_t address) {
	static_assert(std::is_trivially_copyable_v<T>);
	T data;
	it.seek(address);

	// Access the raw memory of the struct
	uint8_t* structPtr = reinterpret_cast<uint8_t*>(&data);

	// Copy data byte-by-byte into the struct
	for (size_t i = 0; i < sizeof(T); i++) {
		structPtr[i] = it.getByte();
		it.next();
	}

	return data;
}

/// Write the exact object representation of a packed record and advance past it.
template <typename T>
void writeStruct(SaveBinary::Iterator& it, uint32_t address, const T& data) {
	static_assert(std::is_trivially_copyable_v<T>);
	it.seek(address);

	// Access the raw memory of the struct
	const uint8_t* structPtr = reinterpret_cast<const uint8_t*>(&data);

	// Write data byte-by-byte
	for (size_t i = 0; i < sizeof(T); i++) {
		it.setByte(structPtr[i]);
		it.next();
	}
}

#endif
