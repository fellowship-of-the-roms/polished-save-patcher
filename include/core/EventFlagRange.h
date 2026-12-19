#pragma once

#include "CommonPatchFunctions.h"

/// Bill's visibility flags in each destination layout.
struct BillEvents {
	unsigned neverMet, hiddenInEcruteak;
};
inline constexpr BillEvents BILL_V8_V9{1718, 1719}, BILL_V10_V11{1770, 1771};

/// A consecutive run of old event IDs with consecutive destinations in the new ROM.
struct EventFlagRange {
	uint16_t firstSource, lastSource;
	uint16_t firstDestination = firstSource; // Omit for an unchanged range.
};

/// These releases translate events one-to-one. A duplicated destination would
/// silently merge unrelated story flags when both sources are set.
template <std::size_t N>
constexpr bool validEventRanges(const EventFlagRange (&ranges)[N], unsigned eventCount) {
	for (std::size_t i = 0; i < N; ++i) {
		const auto& range = ranges[i];
		if (range.firstSource > range.lastSource || range.lastSource >= eventCount) return false;
		if (i && ranges[i - 1].lastSource >= range.firstSource) return false;
		const unsigned last = range.firstDestination + range.lastSource - range.firstSource;
		if (last >= eventCount) return false;
		for (std::size_t j = 0; j < i; ++j) {
			const auto& prior = ranges[j];
			const unsigned priorLast = prior.firstDestination + prior.lastSource - prior.firstSource;
			if (range.firstDestination <= priorLast && prior.firstDestination <= last) return false;
		}
	}
	return true;
}

/// Rebuild wEventFlags from assigned ranges, including identity mappings.
/// The final bit of the last byte is padding in all five layouts.
template <auto& ranges>
void remapEventFlags(SourceDest& sd, BillEvents bill) {
	constexpr unsigned NUM_EVENTS = 2303;
	static_assert(validEventRanges(ranges, NUM_EVENTS), "Overlapping or invalid event migration");
	const auto source = sd.sourceSym.getPlayerDataAddress("wEventFlags");
	const auto dest = sd.destSym.getPlayerDataAddress("wEventFlags");
	clearDataBlock(sd, dest, sd.destSym.getPlayerDataAddress("wCurBox") - dest);
	for (const auto& range : ranges) {
		for (unsigned bit = range.firstSource; bit <= range.lastSource; ++bit) {
			if (isFlagBitSet(sd.sourceSave, source, bit)) {
				setFlagBit(sd.destSave, dest, range.firstDestination + bit - range.firstSource);
			}
		}
	}

	// Before visiting Ecruteak, v7 hid Bill in both locations. The scene that
	// showed him no longer runs, even on saves upgraded by earlier patchers.
	constexpr unsigned GOT_EEVEE = 84;
	if (isFlagBitSet(sd.destSave, dest, bill.neverMet) && !isFlagBitSet(sd.destSave, dest, GOT_EEVEE)) {
		clearFlagBit(sd.destSave, dest, bill.hiddenInEcruteak);
	}
}
