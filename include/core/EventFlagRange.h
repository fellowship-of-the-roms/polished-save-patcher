#pragma once

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <limits>

/// A consecutive run of old event IDs with consecutive destinations in the new ROM.
struct EventFlagRange {
	uint16_t firstSource, lastSource, firstDestination;
};

/// Translate one event through disjoint ranges sorted by source ID.
/// Gaps, including retired events, return the historical 0xffff sentinel.
template <std::size_t N>
uint16_t mapEventFlag(const EventFlagRange (&ranges)[N], uint16_t source) {
	const auto range = std::lower_bound(std::begin(ranges), std::end(ranges), source,
		[](const EventFlagRange& entry, uint16_t id) { return entry.lastSource < id; });
	if (range == std::end(ranges) || source < range->firstSource) {
		return std::numeric_limits<uint16_t>::max();
	}
	return range->firstDestination + (source - range->firstSource);
}
