#include "core/SymbolDatabase.h"
#include "core/PatcherConstants.h"
#include "core/Logging.h"
#include <charconv>
#include <sstream>

SymbolDatabase::SymbolDatabase(const unsigned char* buffer, std::size_t length) {
	// filter_sym.py retains lines of the form "01:d000 Label".
	std::istringstream input(std::string(reinterpret_cast<const char*>(buffer), length));
	std::string line;
	while (std::getline(input, line)) {
		if (!line.empty() && line.back() == '\r') line.pop_back();
		if (line.size() < 9 || line[2] != ':' || line[7] != ' ') continue;
		const char* start = line.data();
		Symbol value{};
		auto bank = std::from_chars(start, start + 2, value.bank, 16);
		auto address = std::from_chars(start + 3, start + 7, value.address, 16);
		if (bank.ec == std::errc{} && bank.ptr == start + 2 &&
		    address.ec == std::errc{} && address.ptr == start + 7) {
			symbols.emplace(line.substr(8), value);
		}
	}
}

const SymbolDatabase::Symbol* SymbolDatabase::getSymbol(const std::string& name) const {
	auto it = symbols.find(name);
	if (it == symbols.end()) {
		validLayout = false;
		js_error << "Missing save symbol " << name << std::endl;
		return nullptr;
	}
	return &it->second;
}

uint32_t SymbolDatabase::getSRAMAddress(const std::string& name) const {
	const Symbol* symbol = getSymbol(name);
	if (!symbol) return 0;
	if (symbol->bank >= NUM_SRAM_BANKS || symbol->address < SRAM_START_ADDRESS ||
	    symbol->address >= WRAM0_START_ADDRESS) {
		validLayout = false;
		js_error << "Symbol " << name << " is outside save SRAM." << std::endl;
		return 0;
	}
	return symbol->bank * SRAM_BANK_SIZE + symbol->address - SRAM_START_ADDRESS;
}

uint32_t SymbolDatabase::getSavedAddress(const std::string& name, const char* first, const char* end,
                                         const std::string& block) const {
	const auto* field = getSymbol(name);
	const auto* begin = getSymbol(first);
	const auto* limit = getSymbol(end);
	if (!field || !begin || !limit) return 0;

	// An end label may serve as the exclusive boundary of a copy.
	if (begin->bank != limit->bank || field->bank != begin->bank ||
	    begin->address < WRAM0_START_ADDRESS || limit->address > ECHO_WRAM_START_ADDRESS ||
	    field->address < begin->address || field->address > limit->address) {
		validLayout = false;
		js_error << "Symbol " << name << " is outside " << first << " through " << end << "." << std::endl;
		return 0;
	}
	return getSRAMAddress(block) + field->address - begin->address;
}

uint32_t SymbolDatabase::getOptionsAddress(const std::string& name, const std::string& block) const {
	return getSavedAddress(name, "wOptions", "wOptionsEnd", block);
}

uint32_t SymbolDatabase::getPlayerDataAddress(const std::string& name) const {
	return getSavedAddress(name, "wPlayerData", "wPlayerDataEnd", "sPlayerData");
}

uint32_t SymbolDatabase::getMapDataAddress(const std::string& name) const {
	return getSavedAddress(name, "wCurMapData", "wCurMapDataEnd", "sMapData");
}

uint32_t SymbolDatabase::getPokemonDataAddress(const std::string& name) const {
	return getSavedAddress(name, "wPokemonData", "wPokemonDataEnd", "sPokemonData");
}
