#include "patching/SaveRepair.h"
#include "core/SymbolDatabaseContents.h"

SaveRepair::SaveRepair(const SaveBinary& source, SaveBinary& target, uint16_t version,
                       const unsigned char* symbolData, size_t symbolLength)
	: target(target), symbols(symbolData, symbolLength), version(version) {
	target = source;
}

SaveRepair SaveRepair::forVersion8(const SaveBinary& source, SaveBinary& target) {
	return SaveRepair(source, target, 8, version8_sym_data, version8_sym_len);
}

SaveRepair SaveRepair::forVersion9(const SaveBinary& source, SaveBinary& target) {
	return SaveRepair(source, target, 9, version9_sym_data, version9_sym_len);
}

bool SaveRepair::validate() const {
	const auto actual = target.getWordBE(SAVE_VERSION_ABS_ADDRESS);
	if (actual != version) {
		js_error << "Unsupported save version: " << std::hex << actual << std::endl;
		return false;
	}
	return validateSave(target, symbols);
}

bool SaveRepair::finish() const {
	return GameDataBlocks(symbols).finish(target, version);
}
