#pragma once

#include "core/CommonPatchFunctions.h"

/// A one-off repair edits a copy in the original save format and signs its two game-data blocks.
struct SaveRepair {
	static SaveRepair forVersion8(const SaveBinary& source, SaveBinary& target);
	static SaveRepair forVersion9(const SaveBinary& source, SaveBinary& target);

	/// Require the selected repair's exact version and both source checksums.
	bool validate() const;
	/// Keep recovery data in sync with the repaired primary copy.
	[[nodiscard]] bool finish() const;

	SaveBinary& target;
	const SymbolDatabase symbols;
	SaveBinary::Iterator cursor{target, 0};

private:
	SaveRepair(const SaveBinary& source, SaveBinary& target, uint16_t version,
	           const unsigned char* symbolData, size_t symbolLength);
	const uint16_t version;
};
