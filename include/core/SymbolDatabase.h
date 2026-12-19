#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>

/// Resolve labels from one embedded RGBDS symbol table into save-file offsets.
class SymbolDatabase {
public:
	SymbolDatabase(const unsigned char* buffer, std::size_t length);

	/// A missing or misplaced field invalidates this conversion, even at SRAM offset zero.
	bool valid() const { return validLayout; }
	uint32_t getSRAMAddress(const std::string& name) const;
	uint32_t getOptionsAddress(const std::string& name, const std::string& block) const;
	uint32_t getPlayerDataAddress(const std::string& name) const;
	uint32_t getMapDataAddress(const std::string& name) const;
	uint32_t getPokemonDataAddress(const std::string& name) const;

private:
	struct Symbol {
		uint8_t bank;
		uint16_t address;
	};
	std::unordered_map<std::string, Symbol> symbols;
	mutable bool validLayout = true;

	const Symbol* getSymbol(const std::string& name) const;
	uint32_t getSavedAddress(const std::string& name, const char* first, const char* end,
	                         const std::string& block) const;
};
