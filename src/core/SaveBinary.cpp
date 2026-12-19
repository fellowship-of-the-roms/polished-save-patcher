// Include necessary headers
#include <iostream>
#include <fstream>
#include "core/PatcherConstants.h"
#include "core/SaveBinary.h"
#include "core/Logging.h"

// Constructor
SaveBinary::SaveBinary(const std::string& saveFilePath) : m_locked(false) {
	// Open the file
	std::ifstream file(saveFilePath, std::ios::binary);
	if (!file.is_open()) {
		js_error <<  "Failed to open save file: " << saveFilePath << std::endl;
		return;
	}

	// Read the file size
	file.seekg(0, std::ios::end);
	auto fileSize = file.tellg();
	if (fileSize < 0 || static_cast<uint64_t>(fileSize) > m_data.max_size()) {
		js_error << "Cannot determine a readable save size for " << saveFilePath << std::endl;
		return;
	}
	if (fileSize < MIN_SAVE_SIZE) {
		js_error <<  "Save file size is too small: " << saveFilePath << ". Expected minimum size: " << MIN_SAVE_SIZE << ", Actual size: " << fileSize << std::endl;
		file.close();
		return;
	}

	// Resize buffer and read the file
	m_data.resize(fileSize);
	file.seekg(0, std::ios::beg);
	if (!file.read(reinterpret_cast<char*>(m_data.data()), m_data.size())) {
		m_data.clear();
		js_error << "Failed to read the complete save file: " << saveFilePath << std::endl;
	}
}

// Destructor
SaveBinary::~SaveBinary() {
}

// Get the byte at the specified address
uint8_t SaveBinary::getByte(uint32_t address) const {
	if (address >= m_data.size()) {
		js_error <<  "Address out of bounds: " << std::hex << address << std::endl;
		return 0;
	}
	return m_data[address];
}

// get the word at the specified address (little endian)
uint16_t SaveBinary::getWord(uint32_t address) const {
	if (address + 1 >= m_data.size()) {
		js_error <<  "Address out of bounds: " << std::hex << address << std::endl;
		return 0;
	}
	return m_data[address] | (m_data[address + 1] << 8);
}

// get the word at the specified address (big endian)
uint16_t SaveBinary::getWordBE(uint32_t address) const {
	if (address + 1 >= m_data.size()) {
		js_error <<  "Address out of bounds: " << std::hex << address << std::endl;
		return 0;
	}
	return (m_data[address] << 8) | m_data[address + 1];
}

// update the byte at the specified address
void SaveBinary::setByte(uint32_t address, uint8_t value) {
	// error if locked
	if (m_locked) {
		js_error <<  "Save file is locked" << std::endl;
		return;
	}
	// error if address out of bounds
	if (address >= m_data.size()) {
		js_error <<  "Address out of bounds: " << std::hex << address << std::endl;
		return;
	}
	m_data[address] = value;
}

// update the word at the specified address (little endian)
void SaveBinary::setWord(uint32_t address, uint16_t value) {
	// error if locked
	if (m_locked) {
		js_error <<  "Save file is locked" << std::endl;
		return;
	}
	// error if address out of bounds
	if (address + 1 >= m_data.size()) {
		js_error <<  "Address out of bounds: " << std::hex << address << std::endl;
		return;
	}
	m_data[address] = value & 0xFF;
	m_data[address + 1] = (value >> 8) & 0xFF;
}

// update the word at the specified address (big endian)
void SaveBinary::setWordBE(uint32_t address, uint16_t value) {
	// error if locked
	if (m_locked) {
		js_error <<  "Save file is locked" << std::endl;
		return;
	}
	// error if address out of bounds
	if (address + 1 >= m_data.size()) {
		js_error <<  "Address out of bounds: " << std::hex << address << std::endl;
		return;
	}
	m_data[address] = (value >> 8) & 0xFF;
	m_data[address + 1] = value & 0xFF;
}

// lock the class to prevent further modification
void SaveBinary::lock() {
	m_locked = true;
}

// unlock the class to allow modification
void SaveBinary::unlock() {
	m_locked = false;
}

// save the data to the specified file
bool SaveBinary::save(const std::string& saveFilePath) const {
	// Open the file
	std::ofstream file(saveFilePath, std::ios::binary);
	if (!file.is_open()) {
		js_error <<  "Failed to open save file: " << saveFilePath << std::endl;
		return false;
	}
	// Write the data
	file.write(reinterpret_cast<const char*>(m_data.data()), m_data.size());
	file.close();
	if (!file) {
		js_error << "Failed to write the complete save file: " << saveFilePath << std::endl;
		return false;
	}
	return true;
}

// Iterator constructor
SaveBinary::Iterator::Iterator(SaveBinary& saveBinary, uint32_t address) : m_saveBinary(saveBinary), m_address(address) {
}

// Iterator destructor
SaveBinary::Iterator::~Iterator() {
}

// Get the byte at the current address
uint8_t SaveBinary::Iterator::getByte() const {
	return m_saveBinary.getByte(m_address);
}

// Get the byte at the requested address
uint8_t SaveBinary::Iterator::getByte(uint32_t address) {
	// seek to address
	seek(address);
	return m_saveBinary.getByte(m_address);
}

// Get the word at the current address (little endian)
uint16_t SaveBinary::Iterator::getWord() const {
	return m_saveBinary.getWord(m_address);
}

// Get the word at the requested address (little endian)
uint16_t SaveBinary::Iterator::getWord(uint32_t address) {
	// seek to address
	seek(address);
	return m_saveBinary.getWord(m_address);
}

// Get the word at the current address (big endian)
uint16_t SaveBinary::Iterator::getWordBE() const {
	return m_saveBinary.getWordBE(m_address);
}

// Get the word at the requested address (big endian)
uint16_t SaveBinary::Iterator::getWordBE(uint32_t address) {
	// seek to address
	seek(address);
	return m_saveBinary.getWordBE(m_address);
}

// get the specified bit from the byte at the current address
bool SaveBinary::Iterator::getBit(uint8_t bit) const {
	return m_saveBinary.getByte(m_address) & (1 << bit);
}

// get the specified bit from the byte at the requested address
bool SaveBinary::Iterator::getBit(uint32_t address, uint8_t bit) {
	// seek to address
	seek(address);
	return m_saveBinary.getByte(m_address) & (1 << bit);
}

// Update the byte at the current address
void SaveBinary::Iterator::setByte(uint8_t value) {
	m_saveBinary.setByte(m_address, value);
}

// Update the byte at the requested address
void SaveBinary::Iterator::setByte(uint32_t address, uint8_t value) {
	// seek to address
	seek(address);
	m_saveBinary.setByte(m_address, value);
}

// Update the word at the current address (little endian)
void SaveBinary::Iterator::setWord(uint16_t value) {
	m_saveBinary.setWord(m_address, value);
}

// Update the word at the requested address (little endian)
void SaveBinary::Iterator::setWord(uint32_t address, uint16_t value) {
	// seek to address
	seek(address);
	m_saveBinary.setWord(m_address, value);
}

// Update the word at the current address (big endian)
void SaveBinary::Iterator::setWordBE(uint16_t value) {
	m_saveBinary.setWordBE(m_address, value);
}

// Update the word at the requested address (big endian)
void SaveBinary::Iterator::setWordBE(uint32_t address, uint16_t value) {
	// seek to address
	seek(address);
	m_saveBinary.setWordBE(m_address, value);
}

// set the specified bit in the byte at the current address
void SaveBinary::Iterator::setBit(uint8_t bit) {
	uint8_t value = m_saveBinary.getByte(m_address);
	value |= (1 << bit);
	m_saveBinary.setByte(m_address, value);
}

// reset the specified bit in the byte at the current address
void SaveBinary::Iterator::resetBit(uint8_t bit) {
	uint8_t value = m_saveBinary.getByte(m_address);
	value &= ~(1 << bit);
	m_saveBinary.setByte(m_address, value);
}

// reset the specified bit in the byte at the requested address
void SaveBinary::Iterator::resetBit(uint32_t address, uint8_t bit) {
	// seek to address
	seek(address);
	uint8_t value = m_saveBinary.getByte(m_address);
	value &= ~(1 << bit);
	m_saveBinary.setByte(m_address, value);
}

// set the specified bit in the byte at the requested address
void SaveBinary::Iterator::setBit(uint32_t address, uint8_t bit) {
	// seek to address
	seek(address);
	uint8_t value = m_saveBinary.getByte(m_address);
	value |= (1 << bit);
	m_saveBinary.setByte(m_address, value);
}

// Move the iterator to the next byte
void SaveBinary::Iterator::next() {
	++m_address;
}

// Move the iterator to the previous byte
void SaveBinary::Iterator::prev() {
	--m_address;
}

// Move the iterator to the specified address
void SaveBinary::Iterator::seek(uint32_t address) {
	if (m_address == address) {
		//js_error <<  "Iterator is already at the requested address: " << std::hex << address << std::endl;
		return;
	}
	m_address = address;
}

// Get the current address
uint32_t SaveBinary::Iterator::getAddress() const {
	return m_address;
}

// Check if the iterator is at the end
bool SaveBinary::Iterator::isEnd() const {
	return m_address >= m_saveBinary.m_data.size();
}

// copy specified number of bytes from input iterator to this iterator starting at current address
void SaveBinary::Iterator::copy(Iterator& it, uint32_t numBytes) {
	// copy bytes
	for (uint32_t i = 0; i < numBytes; ++i) {
		if (it.isEnd()) {
			break;
		}
		setByte(it.getByte());
		it.next();
		next();
	}
}

// copy specified number of bytes from input iterator to this iterator starting at specified address
void SaveBinary::Iterator::copy(Iterator& it, uint32_t address, uint32_t numBytes) {
	// move to specified address
	seek(address);
	// copy bytes
	copy(it, numBytes);
}

// Return the current address
uint32_t SaveBinary::Iterator::getAddress() {
	return m_address;
}
